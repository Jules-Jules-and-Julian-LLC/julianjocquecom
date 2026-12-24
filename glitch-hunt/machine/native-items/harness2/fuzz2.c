/* Host half of the full-player harness: coverage-guided random search over player-level actions, a table of
 * distinct violations, a supervisor that survives crashes and hangs, and a minimiser that finds the shortest
 * action list still showing each violation. No game headers here. */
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
#include "../harness2/oracle_ids.h"

void G_Init(void); void G_Reset(int kind); int G_Step(unsigned char op, unsigned char a, unsigned char b);
void G_CheckInvariants(unsigned char op);
int G_Describe(char* buf, int n, unsigned char op, unsigned char a, unsigned char b);
int G_DumpState(char* buf, int n); int G_DumpActors(char* buf, int n);
const char* G_KindName(int k); unsigned long G_Frames(void);
extern int gOobThisCase;

#define MAXACT 40
#define MAXCORPUS 6000
#define MAXHITS 400
#define MAPSZ (1 << 18)
typedef struct { unsigned char op, a, b; } Act;
typedef struct { unsigned char kind, n; Act a[MAXACT]; } Case;
typedef struct {
    int used, kind; char file[120]; unsigned line, col; char what[180];
    unsigned long long count; long firstVal, minVal, maxVal; Case first;
    Case min; int minDone; long minVal2; char state[500]; double foundAt; unsigned long long foundCase; int seededCorpus; char lastOob[80];
} Hit;
typedef struct {
    unsigned long long rng, execs, steps, applied, frames;
    unsigned char virgin[MAPSZ], cur[MAPSZ];
    unsigned prev; int edges;
    Case corpus[MAXCORPUS]; int ncorpus, nseeds;
    Hit hits[MAXHITS]; int nhits;
    Case current; int curStep;
    int probe, probeIdx, probeFired, caseNewHit; long probeVal;
    int crashes, hangs; Case crashCases[64]; char lastOob[80]; double t0;
} Fuzz;
static Fuzz* F;
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }

void __sanitizer_cov_trace_pc(void) {
    unsigned pc = (unsigned)(unsigned long)__builtin_return_address(0);
    unsigned cur = (pc ^ (pc >> 13)) * 2654435761u;
    cur >>= 14;
    if (F) { F->cur[(cur ^ F->prev) & (MAPSZ - 1)] = 1; F->prev = cur >> 1; }
}
const char* __asan_default_options(void) { return "halt_on_error=0:detect_leaks=0:log_path=/dev/null:print_legend=0:quarantine_size_mb=8:malloc_context_size=2:allocator_may_return_null=1"; }
extern void __asan_set_error_report_callback(void (*)(const char*));
static void asan_cb(const char* rep) {
    char file[120] = "?", what[170] = ""; unsigned line = 0; const char* p = strstr(rep, "SUMMARY: AddressSanitizer: ");
    const char* q = strstr(rep, "is located ");
    if (p) { char kind[40]; p += 27; if (sscanf(p, "%39s %119[^: \n]:%u", kind, file, &line) >= 1) snprintf(what, sizeof(what), "%s", kind); }
    if (q) { int n = strlen(what); const char* e = strchr(q, '\n'); int len = e ? (int)(e - q) : 60; if (len > 150 - n) len = 150 - n; if (len > 0) { what[n] = ' '; memcpy(what + n + 1, q, len); what[n + 1 + len] = 0; } }
    Hit_Record(4, file, line, 0, 0, what);
}
static unsigned rnd(void) { F->rng ^= F->rng << 13; F->rng ^= F->rng >> 7; F->rng ^= F->rng << 17; return (unsigned)(F->rng >> 16); }

/* reads triaged by hand as harmless (see findings.md): they do not mark what follows as tainted */
static int benign(const char* file, unsigned line) {
    const char* f = strrchr(file, '/'); f = f ? f + 1 : file;
    return !strcmp(f, "z_parameter.c") && (line == 2551 || line == 2553 || line == 2897 || line == 2051);
}
void Hit_Record(int kind, const char* file, unsigned line, unsigned col, long value, const char* what) {
    int i; Hit* h;
    if (!F) return;
    if (kind != HIT_INVARIANT && !benign(file, line)) { const char* f = strrchr(file, '/'); snprintf(F->lastOob, sizeof(F->lastOob), "%s:%u", f ? f + 1 : file, line); }
    for (i = 0; i < F->nhits; i++) { h = &F->hits[i]; if (h->kind == kind && h->line == line && h->col == col && !strcmp(h->file, file)) break; }
    if (F->probe) { if (i == F->probeIdx) { F->probeFired = 1; F->probeVal = value; } return; }
    if (i == F->nhits) {
        if (F->nhits >= MAXHITS) return;
        h = &F->hits[F->nhits]; memset(h, 0, sizeof(*h));
        h->used = 1; h->kind = kind; h->line = line; h->col = col;
        snprintf(h->file, sizeof(h->file), "%s", file); snprintf(h->what, sizeof(h->what), "%s", what ? what : "");
        h->firstVal = h->minVal = h->maxVal = value;
        h->first = F->current; h->first.n = F->curStep + 1; h->foundAt = now() - F->t0; h->foundCase = F->execs; h->seededCorpus = F->nseeds > 0;
        snprintf(h->lastOob, sizeof(h->lastOob), "%s", F->lastOob);
        F->nhits++; F->caseNewHit = 1;
    }
    h = &F->hits[i]; h->count++;
    if (value < h->minVal) h->minVal = value;
    if (value > h->maxVal) h->maxVal = value;
}
static void on_alarm(int sig) { (void)sig; _exit(77); }

static void run_case(const Case* c) {
    int i;
    F->current = *c; F->curStep = 0; F->lastOob[0] = 0;
    G_Reset(c->kind);
    for (i = 0; i < c->n; i++) {
        F->curStep = i;
        if (G_Step(c->a[i].op, c->a[i].a, c->a[i].b)) F->applied++;
        { unsigned short env[14]; __asm__ volatile("fnstenv %0\n\tfninit" : "=m"(env)); if (env[4] != 0xFFFF) Hit_Record(HIT_INVARIANT, "harness-x87", c->a[i].op, 0, env[4], "float stack left dirty: a stub has the wrong return type"); }
        G_CheckInvariants(c->a[i].op);
        F->steps++;
    }
    F->execs++; F->frames += G_Frames(); /* counted since G_Reset */
}

static Act rand_act(void) {
    static const unsigned char w[] = { OP2_INPUT, OP2_INPUT, OP2_INPUT, OP2_INPUT, OP2_INPUT, OP2_INPUT, OP2_INPUT, OP2_INPUT, OP2_INPUT, OP2_INPUT, OP2_WAIT, OP2_WAIT, OP2_WAIT, OP2_WAIT,
        OP2_MENU, OP2_MENU, OP2_MENU, OP2_MENU, OP2_TALK, OP2_TALK, OP2_TALK, OP2_ROOM, OP2_ROOM, OP2_PROP, OP2_PROP, OP2_GIFT, OP2_DROP, OP2_HIT, OP2_TIME, OP2_SOT, OP2_SOAR, OP2_MINIGAME };
    Act a; a.op = w[rnd() % sizeof(w)]; a.a = rnd(); a.b = rnd();
    if (a.op == OP2_INPUT) {
        unsigned btn = rnd() % 3 == 0 ? rnd() % 11 : (rnd() % 2 ? 3 + rnd() % 3 : 0), st = rnd() % 2 ? 1 + rnd() % 8 : 0;
        a.a = btn | (st << 4); a.b = (rnd() % 4 ? 0 : rnd() % 8) | ((rnd() % 8) << 3);
    }
    if (a.op == OP2_MENU) a.b = rnd() % 4 == 0;
    if (a.op == OP2_WAIT && rnd() % 2) { a.a = 1 + rnd() % 3; a.b = rnd() % 4 ? 0 : rnd() % 4; }
    return a;
}
static void mutate(Case* c) {
    int k, m = 1 + rnd() % 5;
    while (m--) switch (rnd() % 8) {
        case 0: case 1: if (c->n < MAXACT) { k = rnd() % (c->n + 1); memmove(&c->a[k + 1], &c->a[k], (c->n - k) * sizeof(Act)); c->a[k] = rand_act(); c->n++; } break;
        case 2: if (c->n > 1) { k = rnd() % c->n; memmove(&c->a[k], &c->a[k + 1], (c->n - k - 1) * sizeof(Act)); c->n--; } break;
        case 3: if (c->n) c->a[rnd() % c->n] = rand_act(); break;
        case 4: if (c->n) c->a[rnd() % c->n].a = rnd(); break;
        case 5: if (c->n) { k = rnd() % c->n; if (c->a[k].op == OP2_INPUT) c->a[k].b = (rnd() % 8) << 3; else c->a[k].b = rnd(); } break;
        case 6: if (c->n < MAXACT) c->a[c->n++] = rand_act(); break;
        case 7: if (F->ncorpus) { const Case* o = &F->corpus[rnd() % F->ncorpus]; k = rnd() % (o->n + 1); if (rnd() % 2) c->n = c->n ? rnd() % c->n : 0; while (k < o->n && c->n < MAXACT) c->a[c->n++] = o->a[k++]; } break;
    }
}
static void fuzz_one(void) {
    Case c; int i, isNew = 0;
    if (F->ncorpus && rnd() % 12) { c = F->corpus[rnd() % 3 ? rnd() % F->ncorpus : F->ncorpus - 1 - rnd() % (F->ncorpus < 64 ? F->ncorpus : 64)]; mutate(&c); if (rnd() % 24 == 0) c.kind = rnd() % 3; }
    else { c.kind = (rnd() % 8 == 0) ? 0 : 1 + rnd() % 2; if (rnd() % 24 == 0) c.kind = 3; c.n = 4 + rnd() % (MAXACT - 4); for (i = 0; i < c.n; i++) c.a[i] = rand_act(); }
    memset(F->cur, 0, MAPSZ); F->prev = 0; F->caseNewHit = 0;
    run_case(&c);
    { unsigned* a = (unsigned*)F->cur; int w, j; for (w = 0; w < MAPSZ / 4; w++) if (a[w]) for (j = w * 4; j < w * 4 + 4; j++) if (F->cur[j] && !F->virgin[j]) { F->virgin[j] = 1; F->edges++; isNew = 1; } }
    if (isNew || F->caseNewHit) { if (F->ncorpus < MAXCORPUS) F->corpus[F->ncorpus++] = c; else F->corpus[rnd() % MAXCORPUS] = c; }
}
static int fires(const Case* c, int idx) {
    pid_t p; int st;
    F->probe = 1; F->probeIdx = idx; F->probeFired = 0;
    if (F->hits[idx].kind == 4) { if ((p = fork()) == 0) { alarm(20); run_case(c); _exit(0); } waitpid(p, &st, 0); }
    else run_case(c);
    F->probe = 0;
    return F->probeFired;
}
static void minimise(int idx) {
    Hit* h = &F->hits[idx]; Case c = h->first, t; int i, changed = 1, k;
    if (!fires(&c, idx)) { h->min = c; h->minDone = -1; return; }
    for (k = 1; k <= 2; k++) if (c.kind == 3) { t = c; t.kind = k; if (fires(&t, idx)) c = t; }
    for (i = 1; i <= c.n; i++) { t = c; t.n = i; if (fires(&t, idx)) { c = t; break; } }
    while (changed) {
        changed = 0;
        for (k = c.n / 2; k >= 1; k /= 2) for (i = c.n - k; i >= 0; i--) { /* drop runs of k actions */
            if (i + k > c.n) continue;
            t = c; memmove(&t.a[i], &t.a[i + k], (t.n - i - k) * sizeof(Act)); t.n -= k;
            if (fires(&t, idx)) { c = t; changed = 1; }
        }
        for (i = 0; i < c.n; i++) { /* simpler inputs: shorter holds, no idle tail, stick or button alone */
            if (c.a[i].op == OP2_INPUT) {
                if (c.a[i].b) { t = c; t.a[i].b = 0; if (fires(&t, idx)) { c = t; changed = 1; } else if (c.a[i].b & 7) { t = c; t.a[i].b &= ~7; if (fires(&t, idx)) { c = t; changed = 1; } } }
                if ((c.a[i].a & 15) && (c.a[i].a >> 4)) { t = c; t.a[i].a &= 0xF0; if (fires(&t, idx)) { c = t; changed = 1; } else { t = c; t.a[i].a &= 0x0F; if (fires(&t, idx)) { c = t; changed = 1; } } }
                if ((c.a[i].a >> 4) >= 5) for (k = 1; k <= 4; k++) { t = c; t.a[i].a = (t.a[i].a & 15) | (k << 4); if (fires(&t, idx)) { c = t; changed = 1; break; } }
            } else if ((c.a[i].op == OP2_MENU || c.a[i].op == OP2_ROOM || c.a[i].op == OP2_TALK) && c.a[i].b) { t = c; t.a[i].b = 0; if (fires(&t, idx)) { c = t; changed = 1; } }
        }
    }
    fires(&c, idx); h->minVal2 = F->probeVal;
    G_DumpState(h->state, sizeof(h->state));
    h->min = c; h->minDone = 1;
}
static void json_str(FILE* f, const char* s) { fputc('"', f); for (; *s; s++) { if (*s == '"' || *s == '\\') fputc('\\', f); if ((unsigned char)*s >= 32) fputc(*s, f); } fputc('"', f); }
static void write_report(const char* path, double secs) {
    static const char* kinds[] = { "out_of_bounds_index", "shift_out_of_range", "divide_by_zero", "oracle", "address_sanitizer" };
    FILE* f = fopen(path, "w"); int i, j; char buf[256];
    if (!f) return;
    fprintf(f, "{\n \"seconds\": %.0f, \"cases\": %llu, \"actions\": %llu, \"actions_applied\": %llu, \"game_frames\": %llu,\n \"edges\": %d, \"corpus\": %d, \"hand_written_seeds\": %d, \"worker_deaths\": %d, \"hangs\": %d,\n \"hits\": [\n",
            secs, F->execs, F->steps, F->applied, F->frames, F->edges, F->ncorpus, F->nseeds, F->crashes, F->hangs);
    for (i = 0; i < F->nhits; i++) {
        Hit* h = &F->hits[i]; const Case* c = (h->minDone == 1) ? &h->min : &h->first;
        fprintf(f, "  {\"kind\": \"%s\", \"where\": ", kinds[h->kind]); json_str(f, h->file);
        fprintf(f, ", \"line\": %u, \"sub\": %u, \"what\": ", h->line, h->col); json_str(f, h->what);
        fprintf(f, ", \"count\": %llu, \"first_value\": \"0x%lX\", \"min_value\": \"0x%lX\", \"max_value\": \"0x%lX\", \"found_after_s\": %.1f, \"found_at_case\": %llu, \"origin\": \"%s\", \"earlier_bad_access\": ",
                h->count, h->firstVal, h->minVal, h->maxVal, h->foundAt, h->foundCase, h->seededCorpus ? "seeded corpus" : "unseeded"); json_str(f, h->lastOob);
        fprintf(f, ", \"minimised\": %d, \"minimised_value\": \"0x%lX\", \"start\": ", h->minDone, h->minVal2); json_str(f, G_KindName(c->kind)); fprintf(f, ", \"start_kind\": %d, \"state_at_hit\": ", c->kind);
        json_str(f, h->state); fprintf(f, ", \"raw\": \"");
        for (j = 0; j < c->n; j++) fprintf(f, "%02x%02x%02x", c->a[j].op, c->a[j].a, c->a[j].b);
        fprintf(f, "\", \"sequence\": [");
        for (j = 0; j < c->n; j++) { G_Describe(buf, sizeof(buf), c->a[j].op, c->a[j].a, c->a[j].b); if (j) fputc(',', f); json_str(f, buf); }
        fprintf(f, "]}%s\n", i + 1 < F->nhits ? "," : "");
    }
    fprintf(f, " ]\n}\n"); fclose(f);
}
static int parse_case(Case* c, int kind, const char* h) {
    int i, n = strlen(h) / 6; unsigned v; if (n > MAXACT) n = MAXACT;
    c->kind = kind; c->n = n;
    for (i = 0; i < n; i++) { sscanf(h + i * 6, "%6x", &v); c->a[i].op = v >> 16; c->a[i].a = v >> 8; c->a[i].b = v; }
    return n;
}
int main(int argc, char** argv) {
    double secs, last; int i; char path[300];
    F = mmap(0, sizeof(Fuzz), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0); memset(F, 0, sizeof(*F));
    if (argc < 4) { fprintf(stderr, "usage: fuzz2 run <seconds> <seed> <out.json> [seeds.txt]\n       fuzz2 replay <start kind 0-3> <rawhex>\n"); return 2; }
    if (!strcmp(argv[1], "replay")) {
        Case c; char buf[700]; int n = parse_case(&c, atoi(argv[2]), argv[3]); F->rng = 1;
        G_Init(); __asan_set_error_report_callback(asan_cb);
        F->current = c; G_Reset(c.kind);
        printf("start: %s\n", G_KindName(c.kind)); G_DumpState(buf, sizeof(buf)); printf("   %s\n", buf);
        for (i = 0; i < n; i++) {
            int nh = F->nhits, ok; char d[256]; unsigned long f0 = G_Frames();
            F->curStep = i; ok = G_Step(c.a[i].op, c.a[i].a, c.a[i].b); G_CheckInvariants(c.a[i].op);
            G_Describe(d, sizeof(d), c.a[i].op, c.a[i].a, c.a[i].b); G_DumpState(buf, sizeof(buf));
            printf("%2d [%lu frames] %s%s\n   %s\n", i, G_Frames() - f0, d, ok ? "" : " (not applicable)", buf);
            { unsigned short env[14]; __asm__ volatile("fnstenv %0\n\tfldenv %0" : "=m"(env)); if (env[4] != 0xFFFF) printf("   x87 stack not empty: tag word %04X\n", env[4]); }
            if (argc > 4) { static char ab[4000]; G_DumpActors(ab, sizeof(ab)); printf("%s", ab); }
            for (; nh < F->nhits; nh++) printf("   HIT %s:%u/%u value=0x%lX %s\n", F->hits[nh].file, F->hits[nh].line, F->hits[nh].col, F->hits[nh].firstVal, F->hits[nh].what);
        }
        return 0;
    }
    if (argc < 5) return 2;
    secs = atof(argv[2]);
    F->rng = strtoull(argv[3], 0, 10) * 0x9E3779B97F4A7C15ULL + 88172645463325252ULL; F->t0 = last = now();
    if (argc > 5) { FILE* s = fopen(argv[5], "r"); char l[1024], hex[1024]; int k; while (s && fgets(l, sizeof(l), s)) if (sscanf(l, "%d %1023[0-9a-f]", &k, hex) == 2 && F->ncorpus < MAXCORPUS) { parse_case(&F->corpus[F->ncorpus++], k, hex); F->nseeds++; } if (s) fclose(s); }
    G_Init(); __asan_set_error_report_callback(asan_cb);
    if (getenv("NOMIN")) fprintf(stderr, "no minimising\n");
    for (;;) {
        pid_t pid = fork(); int st;
        if (pid == 0) {
            signal(SIGALRM, on_alarm);
            for (i = 0; ; i++) { alarm(8); fuzz_one(); if (now() - F->t0 >= secs) _exit(0); if (i > 20000) _exit(3); }
        }
        waitpid(pid, &st, 0);
        if (WIFEXITED(st) && WEXITSTATUS(st) == 0) break;
        if (!(WIFEXITED(st) && WEXITSTATUS(st) == 3)) {
            if (WIFEXITED(st) && WEXITSTATUS(st) == 77) F->hangs++;
            if (F->crashes < 64) { F->crashCases[F->crashes] = F->current; F->crashCases[F->crashes].n = F->curStep + 1; }
            F->crashes++; F->rng += 0x1234567ULL * F->crashes; F->probe = 0;
            if (F->crashes <= 12) { int j; fprintf(stderr, "[worker died: status 0x%X, #%d] replay %d ", st, F->crashes, F->current.kind); for (j = 0; j <= F->curStep; j++) fprintf(stderr, "%02x%02x%02x", F->current.a[j].op, F->current.a[j].a, F->current.a[j].b); fprintf(stderr, "\n"); }
        }
        if (now() - last > 20) { write_report(argv[4], now() - F->t0); last = now(); }
        if (now() - F->t0 >= secs || F->crashes > 5000) break;
    }
    secs = now() - F->t0;
    write_report(argv[4], secs);
    if (!getenv("NOMIN")) for (i = 0; i < F->nhits; i++) { pid_t p = fork(); if (p == 0) { signal(SIGALRM, on_alarm); alarm(90); minimise(i); _exit(0); } waitpid(p, 0, 0); F->probe = 0; }
    write_report(argv[4], secs);
    snprintf(path, sizeof(path), "%s.crashes", argv[4]);
    { FILE* f = fopen(path, "w"); int j, k; if (f) { for (k = 0; k < F->crashes && k < 64; k++) { Case* c = &F->crashCases[k]; fprintf(f, "%d ", c->kind); for (j = 0; j < c->n; j++) fprintf(f, "%02x%02x%02x", c->a[j].op, c->a[j].a, c->a[j].b); fputc('\n', f); } fclose(f); } }
    printf("cases=%llu actions=%llu applied=%llu frames=%llu edges=%d corpus=%d hits=%d deaths=%d hangs=%d\n", F->execs, F->steps, F->applied, F->frames, F->edges, F->ncorpus, F->nhits, F->crashes, F->hangs);
    return 0;
}
