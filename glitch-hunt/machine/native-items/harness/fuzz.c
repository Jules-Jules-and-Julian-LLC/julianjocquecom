/* Host half: coverage-guided random search over player-action sequences, hit table,
 * crash-surviving supervisor, and greedy minimiser. No game headers here. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <signal.h>
#include "hits.h"

void G_Init(void); void G_Reset(int kind); int G_Step(unsigned char op, unsigned char a, unsigned char b);
void G_PreStep(void); void G_CheckInvariants(unsigned char op);
int G_Describe(char* buf, int n, unsigned char op, unsigned char a, unsigned char b);
int G_DumpState(char* buf, int n);
extern int gLoose, gOobThisCase;

#define MAXACT 48
#define MAXCORPUS 4096
#define MAXHITS 512
#define MAPSZ 65536
#define OP_MAX 11
typedef struct { unsigned char op, a, b; } Act;
typedef struct { unsigned char kind, n; Act a[MAXACT]; } Case;
typedef struct {
    int used, kind; char file[120]; unsigned line, col; char what[100];
    unsigned long long count; long firstVal, minVal, maxVal; Case first; int firstStep;
    Case min; int minDone; char state[400];
} Hit;
typedef struct {
    unsigned long long rng, execs, steps, applied;
    unsigned char virgin[MAPSZ], cur[MAPSZ];
    unsigned prev; int edges;
    Case corpus[MAXCORPUS]; int ncorpus;
    Hit hits[MAXHITS]; int nhits;
    Case current; int curStep;
    int probe; int probeIdx; int probeFired; int caseNewHit;
    int crashes; Case crashCases[64];
} Fuzz;
static Fuzz* F;

void __sanitizer_cov_trace_pc(void) {
    unsigned pc = (unsigned)(unsigned long)__builtin_return_address(0);
    unsigned cur = (pc ^ (pc >> 13)) * 2654435761u;
    cur >>= 16;
    if (F) { F->cur[(cur ^ F->prev) & (MAPSZ - 1)] = 1; F->prev = cur >> 1; }
}

/* AddressSanitizer runs in recover mode: every distinct faulting PC is reported once per process,
 * recorded here with the case that triggered it, and execution continues (as the console would). */
const char* __asan_default_options(void) { return "halt_on_error=0:detect_leaks=0:log_path=asan_log:print_legend=0"; }
extern void __asan_set_error_report_callback(void (*)(const char*));
static void asan_cb(const char* rep) {
    char file[120] = "?", what[100] = ""; unsigned line = 0; const char* p = strstr(rep, "SUMMARY: AddressSanitizer: ");
    const char* q = strstr(rep, "is located ");
    if (p) { char kind[40]; p += 27; if (sscanf(p, "%39s %119[^: \n]:%u", kind, file, &line) >= 1) snprintf(what, sizeof(what), "%s", kind); }
    if (q) { int n = strlen(what); const char* e = strchr(q, '\n'); int len = e ? (int)(e - q) : 60; if (len > 90 - n) len = 90 - n; if (len > 0) { what[n] = ' '; memcpy(what + n + 1, q, len); what[n + 1 + len] = 0; } }
    Hit_Record(4, file, line, 0, 0, what);
}

static unsigned rnd(void) {
    F->rng ^= F->rng << 13; F->rng ^= F->rng >> 7; F->rng ^= F->rng << 17;
    return (unsigned)(F->rng >> 16);
}

void Hit_Record(int kind, const char* file, unsigned line, unsigned col, long value, const char* what) {
    int i; Hit* h;
    if (kind == HIT_OOB) gOobThisCase = 1;
    for (i = 0; i < F->nhits; i++) {
        h = &F->hits[i];
        if (h->kind == kind && h->line == line && h->col == col && !strcmp(h->file, file)) break;
    }
    if (F->probe) { if (i == F->probeIdx) F->probeFired = 1; return; }
    if (i == F->nhits) {
        if (F->nhits >= MAXHITS) return;
        h = &F->hits[F->nhits++];
        memset(h, 0, sizeof(*h));
        h->used = 1; h->kind = kind; h->line = line; h->col = col;
        snprintf(h->file, sizeof(h->file), "%s", file);
        snprintf(h->what, sizeof(h->what), "%s", what ? what : "");
        h->firstVal = h->minVal = h->maxVal = value;
        h->first = F->current; h->first.n = F->curStep + 1; h->firstStep = F->curStep;
        F->caseNewHit = 1;
    }
    h = &F->hits[i];
    h->count++;
    if (value < h->minVal) h->minVal = value;
    if (value > h->maxVal) h->maxVal = value;
}

static void on_alarm(int sig) { static const char m[] = "[HANG: a case ran longer than 5 s]\n"; (void)sig; if (write(2, m, sizeof(m) - 1)) {} _exit(77); }

static void run_case(const Case* c) {
    int i;
    F->current = *c;
    G_Reset(c->kind);
    for (i = 0; i < c->n; i++) {
        F->curStep = i;
        G_PreStep();
        if (G_Step(c->a[i].op, c->a[i].a, c->a[i].b)) F->applied++;
        G_CheckInvariants(c->a[i].op);
        F->steps++;
    }
    F->execs++;
}

static Act rand_act(void) {
    static const unsigned char w[] = { 0,0,0,0,0,0,0,0,0,0,0,0, 1,1,1,1,1,1, 2,2,2, 3,3, 4, 5, 6, 7, 8, 9, 10 };
    Act a; a.op = w[rnd() % sizeof(w)]; a.a = rnd(); a.b = rnd();
    if (a.op == 0) a.b = (rnd() % 4 == 0) ? rnd() % 16 : rnd() % 3;
    return a;
}

static void mutate(Case* c) {
    int k, m = 1 + rnd() % 4;
    while (m--) {
        switch (rnd() % 6) {
            case 0: if (c->n < MAXACT) { k = rnd() % (c->n + 1); memmove(&c->a[k + 1], &c->a[k], (c->n - k) * sizeof(Act)); c->a[k] = rand_act(); c->n++; } break;
            case 1: if (c->n > 1) { k = rnd() % c->n; memmove(&c->a[k], &c->a[k + 1], (c->n - k - 1) * sizeof(Act)); c->n--; } break;
            case 2: if (c->n) c->a[rnd() % c->n] = rand_act(); break;
            case 3: if (c->n) c->a[rnd() % c->n].a = rnd(); break;
            case 4: if (c->n < MAXACT) c->a[c->n++] = rand_act(); break;
            case 5: if (F->ncorpus) { const Case* o = &F->corpus[rnd() % F->ncorpus]; k = rnd() % (o->n + 1); while (k < o->n && c->n < MAXACT) c->a[c->n++] = o->a[k++]; } break;
        }
    }
}

static void fuzz_one(void) {
    Case c; int i, isNew = 0;
    if (F->ncorpus && rnd() % 10) { c = F->corpus[rnd() % F->ncorpus]; mutate(&c); }
    else { c.kind = rnd() % 4 == 0; c.n = 1 + rnd() % MAXACT; for (i = 0; i < c.n; i++) c.a[i] = rand_act(); }
    memset(F->cur, 0, MAPSZ); F->prev = 0; F->caseNewHit = 0;
    run_case(&c);
    for (i = 0; i < MAPSZ; i++) if (F->cur[i] && !F->virgin[i]) { F->virgin[i] = 1; F->edges++; isNew = 1; }
    if ((isNew || F->caseNewHit) && F->ncorpus < MAXCORPUS) F->corpus[F->ncorpus++] = c;
    else if (isNew) F->corpus[rnd() % MAXCORPUS] = c;
}

static int fires(const Case* c, int idx) {
    F->probe = 1; F->probeIdx = idx; F->probeFired = 0;
    if (F->hits[idx].kind == 4) { /* ASan only reports a PC once per process: probe in a fresh child */
        pid_t p = fork(); if (p == 0) { run_case(c); _exit(0); } waitpid(p, 0, 0);
    } else run_case(c);
    F->probe = 0;
    return F->probeFired;
}

static void minimise(int idx) {
    Hit* h = &F->hits[idx]; Case c = h->first, t; int i, changed = 1;
    if (!fires(&c, idx)) { h->min = c; h->minDone = -1; return; }
    if (c.kind) { t = c; t.kind = 0; if (fires(&t, idx)) c = t; }
    while (changed) {
        changed = 0;
        for (i = c.n - 1; i >= 0; i--) {
            t = c; memmove(&t.a[i], &t.a[i + 1], (t.n - i - 1) * sizeof(Act)); t.n--;
            if (fires(&t, idx)) { c = t; changed = 1; }
        }
        for (i = 0; i < c.n; i++) if (c.a[i].op % OP_MAX == 0 && (c.a[i].b & 15)) {
            t = c; t.a[i].b = 0; if (fires(&t, idx)) { c = t; changed = 1; }
        }
    }
    /* truncate after the first step at which it fires, and capture the state there */
    for (i = 1; i <= c.n; i++) { t = c; t.n = i; if (fires(&t, idx)) { c = t; break; } }
    fires(&c, idx);
    G_DumpState(h->state, sizeof(h->state));
    h->min = c; h->minDone = 1;
}

static void json_str(FILE* f, const char* s) { fputc('"', f); for (; *s; s++) { if (*s == '"' || *s == '\\') fputc('\\', f); fputc(*s, f); } fputc('"', f); }

static void write_report(const char* path, double secs, int final) {
    static const char* kinds[] = { "out_of_bounds_index", "shift_out_of_range", "divide_by_zero", "invariant", "address_sanitizer" };
    FILE* f = fopen(path, "w"); int i, j; char buf[256];
    if (!f) return;
    fprintf(f, "{\n \"loose_model\": %d, \"seconds\": %.0f, \"cases\": %llu, \"actions\": %llu, \"actions_applied\": %llu,\n \"edges\": %d, \"corpus\": %d, \"asan_crashes\": %d,\n \"hits\": [\n",
            gLoose, secs, F->execs, F->steps, F->applied, F->edges, F->ncorpus, F->crashes);
    for (i = 0; i < F->nhits; i++) {
        Hit* h = &F->hits[i]; const Case* c = (h->minDone == 1) ? &h->min : &h->first;
        fprintf(f, "  {\"kind\": \"%s\", \"where\": ", kinds[h->kind]); json_str(f, h->file);
        fprintf(f, ", \"line\": %u, \"col\": %u, \"what\": ", h->line, h->col); json_str(f, h->what);
        fprintf(f, ", \"count\": %llu, \"first_value\": %ld, \"min_value\": %ld, \"max_value\": %ld, \"minimised\": %d, \"start\": \"%s\", \"state_at_hit\": ",
                h->count, h->firstVal, h->minVal, h->maxVal, h->minDone, c->kind ? "debug save (Sram_InitDebugSave)" : "new file (Sram_InitNewSave)");
        json_str(f, h->state);
        fprintf(f, ", \"raw\": \"");
        for (j = 0; j < c->n; j++) fprintf(f, "%02x%02x%02x", c->a[j].op, c->a[j].a, c->a[j].b);
        fprintf(f, "\", \"sequence\": [");
        for (j = 0; j < c->n; j++) { G_Describe(buf, sizeof(buf), c->a[j].op, c->a[j].a, c->a[j].b); if (j) fputc(',', f); json_str(f, buf); }
        fprintf(f, "]}%s\n", i + 1 < F->nhits ? "," : "");
    }
    fprintf(f, " ]\n}\n");
    fclose(f);
    (void)final;
}

int main(int argc, char** argv) {
    double secs = argc > 2 ? atof(argv[2]) : 10; time_t t0 = time(0), last = t0; int i; char path[300];
    F = mmap(0, sizeof(Fuzz), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    memset(F, 0, sizeof(*F));
    if (argc < 5) { fprintf(stderr, "usage: fuzz run <seconds> <seed> <loose 0|1> <out.json>\n       fuzz replay <kind> <rawhex> <loose>\n"); return 2; }
    if (!strcmp(argv[1], "replay")) {
        Case c; const char* h = argv[3]; char buf[600]; int n = strlen(h) / 6; unsigned v;
        gLoose = atoi(argv[4]); c.kind = atoi(argv[2]); c.n = n; F->rng = 1;
        for (i = 0; i < n; i++) { sscanf(h + i * 6, "%6x", &v); c.a[i].op = v >> 16; c.a[i].a = v >> 8; c.a[i].b = v; }
        G_Init();
        __asan_set_error_report_callback(asan_cb);
        F->current = c; G_Reset(c.kind);
        G_DumpState(buf, sizeof(buf)); printf("start: %s\n", buf);
        for (i = 0; i < n; i++) {
            int nh = F->nhits, ok; char d[256];
            F->curStep = i; G_PreStep(); ok = G_Step(c.a[i].op, c.a[i].a, c.a[i].b); G_CheckInvariants(c.a[i].op);
            G_Describe(d, sizeof(d), c.a[i].op, c.a[i].a, c.a[i].b); G_DumpState(buf, sizeof(buf));
            printf("%2d %s%s\n   -> %s\n", i, d, ok ? "" : " (not applicable)", buf);
            for (; nh < F->nhits; nh++) printf("   HIT %s:%u:%u value=%ld %s\n", F->hits[nh].file, F->hits[nh].line, F->hits[nh].col, F->hits[nh].firstVal, F->hits[nh].what);
        }
        return 0;
    }
    F->rng = strtoull(argv[3], 0, 10) * 0x9E3779B97F4A7C15ULL + 88172645463325252ULL;
    gLoose = atoi(argv[4]);
    G_Init();
    __asan_set_error_report_callback(asan_cb);
    for (;;) {
        pid_t pid = fork(); int st;
        if (pid == 0) {
            signal(SIGALRM, on_alarm);
            for (;;) {
                alarm(5);
                fuzz_one();
                if ((F->execs & 1023) == 0 && difftime(time(0), t0) >= secs) _exit(0);
            }
        }
        waitpid(pid, &st, 0);
        if (WIFEXITED(st) && WEXITSTATUS(st) == 0) break;
        if (F->crashes < 64) F->crashCases[F->crashes] = F->current;
        F->crashes++;
        F->rng += 0x1234567 * F->crashes; F->probe = 0;
        { int j; fprintf(stderr, "[worker died: status %d, crash #%d at step %d of %d] replay %d ", st, F->crashes, F->curStep, F->current.n, F->current.kind);
          for (j = 0; j < F->current.n; j++) fprintf(stderr, "%02x%02x%02x", F->current.a[j].op, F->current.a[j].a, F->current.a[j].b);
          fprintf(stderr, "\n"); }
        if (difftime(time(0), last) > 20) { write_report(argv[5], difftime(time(0), t0), 0); last = time(0); }
        if (difftime(time(0), t0) >= secs || F->crashes > 2000) break;
    }
    write_report(argv[5], difftime(time(0), t0), 0);
    { /* minimise in a child per hit so a crash during minimisation is survivable */
        for (i = 0; i < F->nhits; i++) { pid_t p = fork(); if (p == 0) { minimise(i); _exit(0); } waitpid(p, 0, 0); }
    }
    { pid_t p = fork(); if (p == 0) { write_report(argv[5], difftime(time(0), t0), 1); _exit(0); } waitpid(p, 0, 0); }
    snprintf(path, sizeof(path), "%s.crashes", argv[5]);
    { FILE* f = fopen(path, "w"); int j, k; if (f) { for (k = 0; k < F->crashes && k < 64; k++) { Case* c = &F->crashCases[k]; fprintf(f, "%d ", c->kind); for (j = 0; j < c->n; j++) fprintf(f, "%02x%02x%02x", c->a[j].op, c->a[j].a, c->a[j].b); fputc('\n', f); } fclose(f); } }
    printf("cases=%llu actions=%llu applied=%llu edges=%d hits=%d crashes=%d\n", F->execs, F->steps, F->applied, F->edges, F->nhits, F->crashes);
    return 0;
}
