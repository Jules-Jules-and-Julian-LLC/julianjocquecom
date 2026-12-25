/* How often does the held-second-arrow chain line up in a real scene's heap?
 * Uses the heap simulator of machine/heap (heapsim.h, read-only; the walk through heap states is adapted from its holes.c).
 * Room lists are transcribed by hand from Project Oceanside, not read from a game.
 * usage: second_arrow scene.txt FROM TO SIZE(264 fire, 164 ice) DROP(0|1) [MAX]
 * For every heap state: arrow 1, effect 1, (DROP: an item appears), effect 1 freed, arrow 2, effect 2; the chain needs effect 2 on
 * effect 1's address P. Then effect 2 and arrow 1 are freed, Link walks FROM -> TO with arrow 2 drawn, and whatever sits at P is counted. */
#include <stddef.h>
#include "../../../machine/heap/src/heapsim.h"
static SceneDef S; static int R, TO, DROP, maxc = 3; static uint32_t SZ;
static World st[24]; static uint64_t* vis; static uint64_t vmask = (1u << 22) - 1, nst, nsame, ntry, nhit;
typedef struct { int id, slot, src; uint64_t n; } Rec; static Rec rec[512]; static int nrec;
static uint64_t hashw(const World* w) {
    uint64_t h = 0x9E3779B97F4A7C15ull;
#define MIX(v) (h = (h ^ (uint64_t)(v)) * 0xD6E8FEB86659FD93ull, h ^= h >> 32)
    for (int i = 0; i < w->h.n; i++) MIX(((uint64_t)w->h.nd[i].addr << 32) ^ ((uint64_t)w->h.nd[i].size << 12) ^ (uint64_t)(w->h.nd[i].id & 0xFFF));
    MIX(w->cur); for (int r = 0; r < S.nroom; r++) { MIX(w->gone[r][0]); MIX(w->gone[r][1]); }
    return h | 1;
}
static int mark(uint64_t h) { uint64_t i = (h >> 20) & vmask; for (int k = 0; k < 64; k++, i = (i + 1) & vmask) { if (!vis[i]) { vis[i] = h; return 0; } if (vis[i] == h) return 1; } return 0; }
static void shot(const World* w0) {
    static World w, v; w_copy(&w, w0); nst++;
    uint32_t a1 = h_malloc(&w.h, 0x278, 0xF, K_INST), p = h_malloc(&w.h, SZ, 0x7D, K_INST), a2, e2;
    if (DROP) w_spawn(&w, 0xE, w.cur, 0, 2);
    h_free(&w.h, p); a2 = h_malloc(&w.h, 0x278, 0xF, K_INST); e2 = h_malloc(&w.h, SZ, 0x7D, K_INST); (void)a2;
    if (e2 != p) return;
    nsame++; h_free(&w.h, e2); h_free(&w.h, a1);
    for (int q = 0; q < S.ntrans; q++) for (int dr = 0; dr < 2; dr++) {
        if (S.t[q].b < 0 || !((S.t[q].a == R && S.t[q].b == TO) || (S.t[q].b == R && S.t[q].a == TO))) continue;
        w_copy(&v, &w); w_change(&v, &S, TO, q, dr); ntry++;
        for (int k = 0; k < v.na; k++) if (v.a[k].addr == p) {
            int i; for (i = 0; i < nrec; i++) if (rec[i].id == v.a[k].id && rec[i].slot == v.a[k].slot && rec[i].src == v.a[k].src) break;
            if (i == nrec && nrec < 512) rec[nrec++] = (Rec){ v.a[k].id, v.a[k].slot, v.a[k].src, 0 };
            rec[i].n++; nhit++;
        }
    }
}
static void walk(int d, int left) {
    World* w = &st[d]; World* n = &st[d + 1];
    if (mark(hashw(w))) return;
    if (w->cur == R) shot(w);
    if (left <= 0) return;
    for (int k = 0; k < w->na; k++) { /* break something breakable */
        const Act* a = &w->a[k]; if (a->room != w->cur || (a->src != 0 && a->src != 3) || (a->src == 0 && !(S.r[w->cur].a[a->slot].flags & F_BREAK))) continue;
        w_copy(n, w); if (a->src == 0) setgone(n, w->cur, a->slot); w_delete(n, k); walk(d + 1, left - 1);
    }
    for (int p = 0; p < S.ntrans; p++) { /* walk to another room */
        if (S.t[p].b < 0 || (S.t[p].a != w->cur && S.t[p].b != w->cur)) continue;
        int to = S.t[p].a == w->cur ? S.t[p].b : S.t[p].a; w_copy(n, w); w_change(n, &S, to, p, RC_DRAWN); walk(d + 1, left - 1);
    }
}
static int cmp(const void* a, const void* b) { const Rec *x = a, *y = b; return x->n < y->n ? 1 : x->n > y->n ? -1 : 0; }
int main(int c, char** v) {
    char path[512]; if (c < 6) return 1;
    snprintf(path, sizeof path, "%s/../../machine/heap/data/actors.txt", v[0][0] == '/' ? HERE : HERE); load_actors(path); load_scene(&S, v[1]);
    R = atoi(v[2]); TO = atoi(v[3]); SZ = strtoul(v[4], 0, 16); DROP = atoi(v[5]); if (c > 6) maxc = atoi(v[6]);
    vis = calloc(vmask + 1, 8);
    for (int s = 0; s < S.nroom; s++) { memset(&st[0], 0, sizeof(World)); w_enter(&st[0], &S, s, 0x10, 0); walk(0, maxc); }
    qsort(rec, nrec, sizeof(Rec), cmp);
    printf("%-24s %d>%d %-4s %-9s states %6llu | effect 2 on effect 1's place %5.1f%% | then at that place after the walk (share of all tries):", S.name, R, TO, SZ == 0x264 ? "fire" : "ice", DROP ? "item drop" : "", (unsigned long long)nst, 100.0 * nsame / (nst ? nst : 1));
    { double all = nst && nsame ? (double)ntry / nsame * nst : 1; for (int i = 0; i < nrec && i < 4; i++) printf(" %s%s%s %.1f%%", g_name[rec[i].id], rec[i].src == 1 ? ":" : "", rec[i].src == 1 ? S.t[rec[i].slot].tag : "", 100.0 * rec[i].n / all); }
    printf("\n"); return 0;
}
