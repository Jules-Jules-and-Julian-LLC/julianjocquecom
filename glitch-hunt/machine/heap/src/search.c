/* Search short action sequences for one that puts a useful actor under a stale held pointer.
 * usage: search <scene.txt> <start room> <max cost> <seconds> [min score] > hits.txt
 * One "action" is something the player does: break/collect one thing, cross one loading plane, grab, add one bomb to a
 * crossing, have hookshot or spin attack out during a crossing. Iterative deepening, so the first hit kept is a shortest one. */
#include <stddef.h>
#include <time.h>
#include "heapsim.h"
#define DMAX 14
enum { A_ENTER, A_BREAK, A_CROSS, A_GRAB, A_SLIDE, A_POST, A_ALL };
enum { X_NONE, X_SMOKE1, X_SMOKE2, X_SMOKE3, X_BOMB, X_HOOK, X_SPIN, X_FINS, X_N };
static const int xcost[X_N] = { 0, 1, 2, 3, 1, 1, 1, 1 };
typedef struct { uint8_t k, slot, src, plane, room, x, spawn, ord; int16_t id; } Step;
typedef struct { int8_t score; uint8_t dmg; char field[40], by[10]; } Tgt;
#define DN 1024
static Tgt* tgt[NACT][2]; /* [delta/16 + 16] */
static SceneDef S; static int minscore = 40;
static World st[DMAX * 2 + 4]; static Step seq[DMAX * 2 + 4];
static uint64_t nstate, nrel, ncheck, npair, ndup;
static double tend; static int stop;
typedef struct { int heldid, heldsrc, heldslot, tid, kind, delta, cost, len, tslot, troom, tsrc; Step s[DMAX * 2]; uint64_t count; } Hit;
#define MAXHIT 20000
static Hit* hits; static int nhit;
static uint64_t* vis; static uint64_t vmask;
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static uint64_t hashw(const World* w, uint64_t extra) {
    uint64_t h = 0x9E3779B97F4A7C15ull ^ extra;
#define MIX(v) (h = (h ^ (uint64_t)(v)) * 0xD6E8FEB86659FD93ull, h ^= h >> 32)
    for (int i = 0; i < w->h.n; i++) MIX(((uint64_t)w->h.nd[i].addr << 32) ^ ((uint64_t)w->h.nd[i].size << 12) ^ (uint64_t)(w->h.nd[i].id & 0xFFF));
    MIX(w->cur); for (int r = 0; r < S.nroom; r++) { MIX(w->gone[r][0]); MIX(w->gone[r][1]); }
    return h ? h : 1;
}
static int seen(uint64_t h, int left) { /* 1 if this state was already explored with at least this much budget left */
    uint64_t tag = h & ~15ull; uint64_t i = (h >> 20) & vmask;
    for (int k = 0; k < 8; k++, i = (i + 1) & vmask) {
        if (!vis[i]) { vis[i] = tag | (uint64_t)left; return 0; }
        if ((vis[i] & ~15ull) == tag) { if ((int)(vis[i] & 15) >= left) return 1; vis[i] = tag | (uint64_t)left; return 0; }
    }
    vis[i] = tag | (uint64_t)left; return 0;
}
static void check(const World* w, uint32_t P, int len, int cost) {
    const Step* g = NULL; for (int i = 0; i < len; i++) if (seq[i].k == A_GRAB) g = &seq[i];
    ncheck++;
    for (int k = 0; k < w->na + 1; k++) {
        int id, kind; uint32_t T;
        if (k < w->na) { id = w->a[k].id; T = w->a[k].addr; kind = 0; } else { id = 0x55; T = w->oaddr[0x55]; kind = 1; if (!T) continue; }
        npair++;
        int d = (int)P - (int)T; if (d < -0xC0 || d >= DN * 16 - 256 || (d & 15) || !tgt[id][kind]) continue;
        const Tgt* t = &tgt[id][kind][d / 16 + 16];
        if (t->score < minscore) continue;
        int h; for (h = 0; h < nhit; h++) if (hits[h].tid == id && hits[h].kind == kind && hits[h].delta == d && hits[h].heldid == g->id && hits[h].heldsrc == g->src && (hits[h].troom == w->cur)) break;
        if (h == nhit) {
            if (nhit == MAXHIT) continue;
            nhit++; hits[h] = (Hit){ g->id, g->src, g->slot, id, kind, d, cost, len, k < w->na ? w->a[k].slot : 0, w->cur, k < w->na ? w->a[k].src : 0, { { 0 } }, 0 };
            memcpy(hits[h].s, seq, sizeof(Step) * (size_t)len);
        }
        hits[h].count++;
    }
}
static int temps(World* w, int x) { /* before a crossing */
    if (x >= X_SMOKE1 && x <= X_SMOKE3) { int n = x - X_SMOKE1 + 1; for (int i = 0; i < n; i++) w_spawn(w, 0x9, w->cur, 0, 2); for (int i = 0; i < n; i++) w_explode(w); }
    else if (x == X_BOMB) w_spawn(w, 0x9, w->cur, 0, 2);
    else if (x == X_HOOK) w_spawn(w, 0x3D, -1, 0, 2);
    else if (x == X_SPIN) { w_spawn(w, 0x35, -1, 0, 2); w_spawn(w, 0x7B, -1, 0, 2); }
    else if (x == X_FINS) { w_spawn(w, 0x20, -1, 0, 2); w_spawn(w, 0x20, -1, 0, 2); }
    return !w->oom;
}
static void untemps(World* w) { for (int k = w->na - 1; k >= 0; k--) if (w->a[k].src == 2) w_delete(w, k); }
static int g_drawn = RC_DRAWN, g_early = 0;
static void cross(World* w, int plane, int spawn) {
    int to = S.t[plane].a == w->cur ? S.t[plane].b : S.t[plane].a;
    w_change(w, &S, to, plane, (spawn ? (g_early ? RC_SPAWN_EARLY : RC_SPAWN_LATE) : 0) | g_drawn);
    untemps(w);
}
static int haskids(int room) { for (int i = 0; i < S.r[room].n; i++) if (S.r[room].a[i].nkid) return 1; return 0; }
static void dfs(int d, int left, int cost, int phase, uint32_t P, int lastbreak) {
    World* w = &st[d];
    if (stop) return;
    if (!(++nstate & 1023) && now() > tend) { stop = 1; return; }
    if (seen(hashw(w, ((uint64_t)P << 20) ^ (uint64_t)(phase * 131 + (phase ? 0 : lastbreak + 2))), left)) { ndup++; return; }
    if (left <= 0) return;
    World* n = &st[d + 1];
    if (phase == 0) {
        int ord[64] = { 0 };
        for (int k = 0; k < w->na; k++) { /* break or collect one thing (kept in list order so each set is tried once) */
            const Act* a = &w->a[k]; if (a->room != w->cur || (a->src != 0 && a->src != 3)) continue;
            const RAct* ra = &S.r[w->cur].a[a->slot]; int brk = a->src == 0 ? (ra->flags & F_BREAK) : 1, o = 0;
            if (a->src == 3) o = ord[a->slot & 63]++;
            if (!brk || k <= lastbreak) continue;
            seq[d] = (Step){ A_BREAK, a->slot, a->src, 0, (uint8_t)w->cur, 0, 0, (uint8_t)o, a->id };
            w_copy(n, w); if (a->src == 0) setgone(n, w->cur, a->slot); w_delete(n, k);
            dfs(d + 1, left - 1, cost + 1, 0, 0, k - 1);
        }
        if (left >= 2) for (int k = 0; k < w->na; k++) { /* grab, then superslide out with at least one smoke loaded */
            const Act* a = &w->a[k]; if (a->room != w->cur || (a->src != 0 && a->src != 3)) continue;
            const RAct* ra = &S.r[w->cur].a[a->slot];
            if (!(a->src == 0 ? (ra->flags & F_HOLD) : (a->id == 0xB0 || a->id == 0x90))) continue;
            nrel++;
            for (int p = 0; p < S.ntrans; p++) {
                if (S.t[p].b < 0 || (S.t[p].a != w->cur && S.t[p].b != w->cur)) continue;
                for (int x = X_SMOKE1; x <= X_SMOKE3; x++) {
                    int c = 2 + (x - X_SMOKE1); if (c > left) break;
                    int to = S.t[p].a == w->cur ? S.t[p].b : S.t[p].a;
                    for (int sp = 0; sp <= haskids(to); sp++) {
                        seq[d] = (Step){ A_GRAB, a->slot, a->src, 0, (uint8_t)w->cur, 0, 0, 0, a->id };
                        seq[d + 1] = (Step){ A_SLIDE, 0, 0, (uint8_t)p, (uint8_t)to, (uint8_t)x, (uint8_t)sp, 0, 0 };
                        World* m = &st[d + 2]; w_copy(m, w);
                        if (!temps(m, x)) continue;
                        cross(m, p, sp); if (m->oom) continue;
                        check(m, a->addr, d + 2, cost + c);
                        dfs(d + 2, left - c, cost + c, 1, a->addr, -1);
                    }
                }
            }
        }
    }
    for (int p = 0; p < S.ntrans; p++) { /* walk through a loading plane */
        if (S.t[p].b < 0 || (S.t[p].a != w->cur && S.t[p].b != w->cur)) continue;
        int to = S.t[p].a == w->cur ? S.t[p].b : S.t[p].a;
        for (int x = 0; x < (phase ? 1 : X_N); x++) {
            int c = 1 + xcost[x]; if (c > left || (phase == 0 && left - c < 2)) continue;
            for (int sp = 0; sp <= haskids(to); sp++) {
                seq[d] = (Step){ phase ? A_POST : A_CROSS, 0, 0, (uint8_t)p, (uint8_t)to, (uint8_t)x, (uint8_t)sp, 0, 0 };
                w_copy(n, w); if (!temps(n, x)) continue;
                cross(n, p, sp); if (n->oom) continue;
                if (phase) check(n, P, d + 1, cost + c);
                dfs(d + 1, left - c, cost + c, phase, P, -1);
            }
        }
    }
}
/* replay a hit under other timing assumptions; returns 1 if the same target field still lines up */
static int replay(const Hit* h, int start, int drawn, int early, uint32_t shift, FILE* dump) {
    static World w; uint32_t P = 0; int sd = g_drawn, se = g_early, ok = 0; g_drawn = drawn ? RC_DRAWN : 0; g_early = early;
    memset(&w, 0, offsetof(World, h)); h_init(&w.h, 0, ARENA_SIZE, 0x10);
    if (shift) h_malloc(&w.h, shift, 0, K_OTHER);
    h_malloc(&w.h, 0xD80, 0, K_INST); h_malloc(&w.h, 0x2000, 0, K_OTHER); h_malloc(&w.h, 0x3800, 0, K_OTHER);
    w.cur = (int8_t)start; w.prev = -1; w_transitions(&w, &S); w_setup(&w, &S, haskids(start), 1);
    for (int i = 0; i < h->len; i++) {
        const Step* t = &h->s[i];
        if (t->k == A_BREAK || t->k == A_GRAB) {
            int o = 0, f = 0;
            for (int k = 0; k < w.na; k++) if (w.a[k].src == t->src && w.a[k].slot == t->slot && w.a[k].room == w.cur && (o++ == t->ord)) {
                if (t->k == A_GRAB) P = w.a[k].addr; else { if (t->src == 0) setgone(&w, w.cur, t->slot); w_delete(&w, k); } f = 1; break; }
            if (!f) goto out;
        } else { temps(&w, t->x); cross(&w, t->plane, t->spawn); }
    }
    for (int k = 0; k < w.na; k++) if (!h->kind && w.a[k].id == h->tid && (int)P - (int)w.a[k].addr == h->delta) ok = 1;
    if (h->kind && w.oaddr[0x55] && (int)P - (int)w.oaddr[0x55] == h->delta) ok = 1;
    if (dump) { fprintf(dump, "stale pointer %06X\n", P); w_print(&w, dump); }
out: g_drawn = sd; g_early = se; return ok;
}
static const char* xn[X_N] = { "", "1 smoke", "2 smokes", "3 smokes", "1 live bomb", "hookshot out", "spin attack charging", "Zora fins in flight" };
int main(int c, char** v) {
    if (c < 5) { fprintf(stderr, "usage\n"); return 1; }
    load_actors("data/actors.txt"); load_scene(&S, v[1]);
    int start = atoi(v[2]), maxc = atoi(v[3]); double secs = atof(v[4]); if (c > 5) minscore = atoi(v[5]);
    FILE* f = fopen("data/targets.txt", "r"); char ln[256];
    while (f && fgets(ln, sizeof ln, f)) {
        unsigned id; char k, ds[16], fl[64], by[16]; int sc, dm; if (ln[0] == '#' || sscanf(ln, "%x %c %15s %d %d %63s %15s", &id, &k, ds, &sc, &dm, fl, by) != 7) continue;
        int d = (int)strtol(ds, NULL, 16), o = k == 'O'; if (!tgt[id][o]) tgt[id][o] = calloc(DN, sizeof(Tgt));
        if (d / 16 + 16 >= DN) continue;
        Tgt* t = &tgt[id][o][d / 16 + 16]; t->score = (int8_t)sc; t->dmg = (uint8_t)dm; snprintf(t->field, sizeof t->field, "%s", fl); snprintf(t->by, sizeof t->by, "%s", by);
    }
    vmask = (1ull << 25) - 1; vis = malloc(8 * (vmask + 1)); hits = malloc(sizeof(Hit) * MAXHIT);
    double t0 = now(); tend = t0 + secs; int done = 0;
    for (int m = 2; m <= maxc && !stop; m++) {
        memset(vis, 0, 8 * (vmask + 1)); w_enter(&st[0], &S, start, 0x10, haskids(start));
        dfs(0, m, 0, 0, 0, -1); if (!stop) done = m;
        fprintf(stderr, "%s start %d cost %d: states %llu (dups %llu) grabs %llu end positions checked %llu pairs %llu hits %d %.0fs\n", S.name, start, m, (unsigned long long)nstate, (unsigned long long)ndup, (unsigned long long)nrel, (unsigned long long)ncheck, (unsigned long long)npair, nhit, now() - t0);
    }
    printf("#scene\t%s\tstart\t%d\tcomplete_to_cost\t%d\tstates\t%llu\tgrabs\t%llu\tchecked\t%llu\n", S.name, start, done, (unsigned long long)nstate, (unsigned long long)nrel, (unsigned long long)ncheck);
    for (int i = 0; i < nhit; i++) {
        Hit* h = &hits[i]; const Tgt* t = &tgt[h->tid][h->kind][h->delta / 16 + 16];
        printf("%d\t%d\t%s\t%03X\t%s\t%c\t%d\t%s\t%s\t%d\t%d\t%d\t%d\t%llu\t%d%d%d%d%d\t", h->cost, t->score, g_name[h->heldid], h->tid, g_name[h->tid], h->kind ? 'O' : 'I', h->delta, t->field, t->by, t->dmg, h->troom, h->tslot, h->tsrc, (unsigned long long)h->count,
               replay(h, start, 1, 0, 0, NULL), replay(h, start, 0, 0, 0, NULL), replay(h, start, 1, 1, 0, NULL), replay(h, start, 0, 1, 0, NULL), replay(h, start, 1, 0, 0x4B0, NULL));
        for (int j = 0; j < h->len; j++) {
            const Step* q = &h->s[j];
            if (q->k == A_BREAK) printf("break room%d %s#%d.%d%s; ", q->room, g_name[q->id], q->slot, q->ord, q->src == 3 ? "(spawned)" : "");
            else if (q->k == A_GRAB) printf("GRAB room%d %s#%d%s; ", q->room, g_name[q->id], q->slot, q->src == 3 ? "(spawned)" : "");
            else printf("%s %s to room%d%s%s%s; ", q->k == A_SLIDE ? "SUPERSLIDE" : q->k == A_POST ? "walk(carrying)" : "walk", S.t[q->plane].tag, q->room, q->x ? " with " : "", xn[q->x], haskids(q->room) ? (q->spawn ? " [spawner on]" : " [spawner off]") : "");
        }
        printf("\n");
    }
    return 0;
}
