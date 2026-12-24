/* Which later allocation takes the hole a freed block leaves behind?
 * usage: holes <scene.txt> <room> --size <hex> [--before <hex>] [events] [--max N] [--start r,r] [--dump]
 *   --size X    size in hex of the block that is freed (ArrowFire 264, ArrowIce/ArrowLight 164)
 *   --before Y  a block allocated just before X that stays alive (the arrow itself is 278; 0 = nothing)
 *   events, in order, after X was freed:
 *     --to R      walk into room R (every loading plane that leads there is tried)   --drop   item drops (En_Item00)
 *     --bomb      a bomb is placed    --explode  that bomb explodes (smoke)           --hook   hookshot is drawn
 *     --spawn ID  actor ID (hex) is spawned     --spawners  scripted spawners of the room fire (rocks, rupee clusters)
 *   --max N     how long the histories before the shot may be, in player actions (default 3)
 *   --start     rooms the scene can be entered in (default: all)
 * Every distinct heap state reachable with at most N actions (cross a loading plane, break or collect one thing, cross
 * with a bomb out or with 1-2 explosion clouds loaded) that ends in <room> is tried once. Output: for each event, which
 * actor instance starts EXACTLY on the freed address (that one is what Actor_Kill on a stale pointer deletes) and in
 * what share of the states; then blocks that merely overlap it. */
#include <stddef.h>
#include "heapsim.h"
static SceneDef S; static int R, nev, maxc = 3, starts = -1; static uint32_t X = 0x264, Y = 0x278;
static struct { char k; int v; } ev[16]; static int dump;
static World st[24]; static uint64_t* vis; static uint64_t vmask = (1u << 23) - 1;
static uint64_t total[16], simple[16], nstates;
typedef struct { int ev, id, room, slot, src, delta, kind; uint64_t n, n1; char how[40]; } Rec; static Rec rec[8192]; static int nrec;
static char how[40];
static uint64_t hashw(const World* w) {
    uint64_t h = 0x9E3779B97F4A7C15ull;
#define MIX(v) (h = (h ^ (uint64_t)(v)) * 0xD6E8FEB86659FD93ull, h ^= h >> 32)
    for (int i = 0; i < w->h.n; i++) MIX(((uint64_t)w->h.nd[i].addr << 32) ^ ((uint64_t)w->h.nd[i].size << 12) ^ (uint64_t)(w->h.nd[i].id & 0xFFF));
    MIX(w->cur); for (int r = 0; r < S.nroom; r++) { MIX(w->gone[r][0]); MIX(w->gone[r][1]); }
    return h | 1;
}
static int mark(uint64_t h) { uint64_t i = (h >> 20) & vmask; for (int k = 0; k < 64; k++, i = (i + 1) & vmask) { if (!vis[i]) { vis[i] = h; return 0; } if (vis[i] == h) return 1; } return 0; }
static void clearvis(void) { memset(vis, 0, 8 * (vmask + 1)); }
static void look(const World* w, uint32_t P, int e, int cost) {
    total[e]++; if (cost <= 1) simple[e]++;
    int d = 1 << 30, id = -1, room = 0, slot = 0, src = 0, kind = K_OTHER;
    int lo = 0; for (int i = 0; i < w->h.n; i++) if (w->h.nd[i].addr + w->h.hdr <= P + 0x138) lo = i; /* block that holds the bytes Actor_Kill clears (P+0x138, P+0x13C) */
    const Node* n = &w->h.nd[lo]; uint32_t T = n->addr + w->h.hdr;
    for (int k = 0; k < w->na; k++) if (w->a[k].addr == P) { d = 0; id = w->a[k].id; room = w->a[k].room; slot = w->a[k].slot; src = w->a[k].src; kind = K_INST; }
    if (d) { d = (int)P - (int)T; id = n->isFree ? -1 : n->id; kind = n->isFree ? 0 : n->kind; if (kind == K_INST) for (int k = 0; k < w->na; k++) if (w->a[k].addr == T) { room = w->a[k].room; slot = w->a[k].slot; src = w->a[k].src; }
             if (id < 0) { d = 0; room = slot = src = 0; } }
    int i; for (i = 0; i < nrec; i++) if (rec[i].ev == e && rec[i].id == id && rec[i].delta == d && rec[i].kind == kind && rec[i].room == room && rec[i].slot == slot && rec[i].src == src) break;
    if (i == nrec) { if (nrec == 8192) return; rec[nrec++] = (Rec){ e, id, room, slot, src, d, kind, 0, 0, "" }; snprintf(rec[i].how, sizeof rec[i].how, "%s", how); }
    rec[i].n++; if (cost <= 1) rec[i].n1++;
}
static void events(const World* w0, uint32_t P, int e, int cost) {
    if (e == nev) return;
    static World pool[17]; World* w = &pool[e]; char save[40]; memcpy(save, how, 40);
    if (ev[e].k == 't') {
        for (int p = 0; p < S.ntrans; p++) for (int dr = 1; dr >= 0; dr--) {
            if (S.t[p].b < 0 || !((S.t[p].a == w0->cur && S.t[p].b == ev[e].v) || (S.t[p].b == w0->cur && S.t[p].a == ev[e].v))) continue;
            w_copy(w, w0); w_change(w, &S, ev[e].v, p, dr); snprintf(how, sizeof how, "%s", S.t[p].tag);
            look(w, P, e, cost); events(w, P, e + 1, cost); memcpy(how, save, 40);
        }
        return;
    }
    w_copy(w, w0);
    if (ev[e].k == 'd') w_spawn(w, 0xE, w->cur, 0, 2); else if (ev[e].k == 'b') w_spawn(w, 0x9, -1, 0, 2); else if (ev[e].k == 'x') w_explode(w);
    else if (ev[e].k == 'h') w_spawn(w, 0x3D, -1, 0, 2); else if (ev[e].k == 's') w_spawn(w, ev[e].v, w->cur, 0, 2);
    else if (ev[e].k == 'k') { const RoomDef* r = &S.r[w->cur]; for (int i = 0; i < r->n; i++) if (r->a[i].nkid && !isgone(w, w->cur, i)) for (int j = 0; j < r->a[i].nkid; j++) w_spawn(w, r->a[i].kid, w->cur, i, 3); }
    look(w, P, e, cost); events(w, P, e + 1, cost);
}
static void shot(const World* w0, int cost) {
    static World w; w_copy(&w, w0); nstates++;
    if (Y) h_malloc(&w.h, Y, 0xF, K_INST);
    uint32_t P = h_malloc(&w.h, X, 0x7D, K_INST); h_free(&w.h, P);
    if (dump && nstates == 1) { printf("example state, freed block at %06X\n", P); w_print(&w, stdout); }
    events(&w, P, 0, cost);
}
static int haskids(int room) { for (int i = 0; i < S.r[room].n; i++) if (S.r[room].a[i].nkid) return 1; return 0; }
static void walk(int d, int left, int cost) {
    World* w = &st[d]; World* n = &st[d + 1];
    if (mark(hashw(w))) return;
    if (w->cur == R) shot(w, cost);
    if (left <= 0) return;
    for (int k = 0; k < w->na; k++) {
        const Act* a = &w->a[k]; if (a->room != w->cur || (a->src != 0 && a->src != 3) || (a->src == 0 && !(S.r[w->cur].a[a->slot].flags & F_BREAK))) continue;
        w_copy(n, w); if (a->src == 0) setgone(n, w->cur, a->slot); w_delete(n, k); walk(d + 1, left - 1, cost + 1);
    }
    for (int p = 0; p < S.ntrans; p++) {
        if (S.t[p].b < 0 || (S.t[p].a != w->cur && S.t[p].b != w->cur)) continue;
        int to = S.t[p].a == w->cur ? S.t[p].b : S.t[p].a;
        for (int x = 0; x < 4; x++) for (int sp = 0; sp <= haskids(to); sp++) {
            int c = 1 + (x == 3 ? 2 : x ? 1 : 0); if (c > left) continue;
            w_copy(n, w); if (x) for (int i = 0; i < (x == 3 ? 2 : 1); i++) w_spawn(n, 0x9, w->cur, 0, 2);
            if (x >= 2) for (int i = 0; i < x - 1; i++) w_explode(n);
            w_change(n, &S, to, p, RC_DRAWN | (sp ? RC_SPAWN_LATE : 0));
            for (int k = n->na - 1; k >= 0; k--) if (n->a[k].src == 2) w_delete(n, k);
            walk(d + 1, left - c, cost + c);
        }
    }
}
static int cmp(const void* a, const void* b) { const Rec *x = a, *y = b; return x->ev != y->ev ? x->ev - y->ev : x->n < y->n ? 1 : x->n > y->n ? -1 : 0; }
int main(int c, char** v) {
    if (c < 3) { fprintf(stderr, "usage: holes <scene.txt> <room> --size 264 [--before 278] [--to R|--drop|--bomb|--explode|--hook|--spawn ID|--spawners ...] [--max N] [--start r,r] [--dump] [--tsv]\n"); return 1; }
    int tsv = 0, only[16], no = 0; load_actors("data/actors.txt"); load_scene(&S, v[1]); R = atoi(v[2]);
    for (int i = 3; i < c; i++) {
#define IS(s) !strcmp(v[i], s)
        if (IS("--size")) X = strtoul(v[++i], 0, 16); else if (IS("--before")) Y = strtoul(v[++i], 0, 16); else if (IS("--max")) maxc = atoi(v[++i]);
        else if (IS("--to")) { ev[nev].k = 't'; ev[nev++].v = atoi(v[++i]); } else if (IS("--drop")) ev[nev++].k = 'd'; else if (IS("--bomb")) ev[nev++].k = 'b';
        else if (IS("--explode")) ev[nev++].k = 'x'; else if (IS("--hook")) ev[nev++].k = 'h'; else if (IS("--spawners")) ev[nev++].k = 'k';
        else if (IS("--spawn")) { ev[nev].k = 's'; ev[nev++].v = strtol(v[++i], 0, 16); } else if (IS("--dump")) dump = 1; else if (IS("--tsv")) tsv = 1;
        else if (IS("--start")) { char* p = v[++i]; for (char* q = strtok(p, ","); q; q = strtok(0, ",")) only[no++] = atoi(q); } else { fprintf(stderr, "unknown option %s\n", v[i]); return 1; }
    }
    vis = malloc(8 * (vmask + 1)); clearvis();
    if (!no) for (int r = 0; r < S.nroom; r++) if (S.r[r].n) only[no++] = r;
    for (int m = 0; m <= maxc; m++) { /* a state is tried again only while its shortest history has not used up the budget */
        if (m < maxc) continue;
        for (int i = 0; i < no; i++) { w_enter(&st[0], &S, only[i], 0x10, haskids(only[i])); walk(0, m, 0); }
    }
    qsort(rec, (size_t)nrec, sizeof(Rec), cmp);
    if (!tsv) printf("%s, room %d: %llu heap states (histories of up to %d actions), freed block 0x%X%s\n", S.name, R, (unsigned long long)nstates, maxc, X, Y ? ", with a live block allocated just before it" : "");
    static const char* en[256]; en['t'] = "walk to room"; en['d'] = "item drop"; en['b'] = "bomb placed"; en['x'] = "bomb explodes"; en['h'] = "hookshot drawn"; en['s'] = "spawn"; en['k'] = "spawners fire";
    for (int e = 0; e < nev; e++) {
        if (!tsv) printf("event %d: %s%s\n", e + 1, en[(int)ev[e].k], ev[e].k == 't' ? "" : "");
        for (int i = 0; i < nrec; i++) {
            const Rec* r = &rec[i]; if (r->ev != e) continue; double pc = 100.0 * r->n / total[e]; if (pc < 0.05 && !tsv) continue;
            const char* tag = r->kind == K_INST && r->src == 0 && r->id > 0 && r->room >= 0 ? S.r[r->room].a[r->slot].tag : r->src == 1 && r->id > 0 ? S.t[r->slot].tag : "";
            if (tsv) printf("%s\t%d\t%c%d\t%d\t%.2f\t%03X\t%s\t%d\t%d\t%d\t%s\t%s\n", S.name, R, ev[e].k, ev[e].v, e + 1, pc, r->id & 0xFFF, r->id < 0 ? "free" : g_name[r->id], r->kind, r->delta, r->slot, tag, r->how);
            else if (r->id < 0) printf("  %5.1f%%  still free (nothing allocated there)\n", pc);
            else printf("  %5.1f%%  %s %s %03X %s%s%s%s\n", pc, r->delta ? "overlaps:" : "EXACTLY:", r->kind == K_OVL ? "code overlay of" : r->kind == K_LEAK ? "leaked block of" : "actor", r->id, g_name[r->id], *tag ? " / " : "", tag, r->src == 3 ? " (spawned)" : ""), r->delta ? (void)printf("          (freed address = start of that block + 0x%X)\n", r->delta) : (void)0;
        }
    }
    return 0;
}
