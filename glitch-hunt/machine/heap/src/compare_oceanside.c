/* Same random sequences as tools/ocean_driver.cpp, on this simulator, printed in the same format. */
#include <stddef.h>
#include "heapsim.h"
static unsigned long long S; static unsigned rnd(void) { S ^= S << 13; S ^= S >> 7; S ^= S << 17; return (unsigned)(S >> 16); }
static World w; static SceneDef s;
static void smoke(void) { w_spawn(&w, 0x9, w.cur, 0, 2); w_explode(&w); }
int main(int argc, char** argv) {
    load_actors("data/actors.txt"); load_scene(&s, argv[1]); int seqs = atoi(argv[2]), start = atoi(argv[3]);
    for (int q = 0; q < seqs; q++) {
        S = 0x9E3779B97F4A7C15ull * (unsigned long long)(q + 1);
        memset(&w, 0, offsetof(World, h)); h_init(&w.h, 0, ARENA_SIZE, 16); w.cur = (int8_t)start; w.prev = -1; /* no player block */
        w_transitions(&w, &s); w_setup(&w, &s, 1, 1);
        int steps = 1 + (int)(rnd() % 6);
        for (int i = 0; i < steps; i++) {
            int nt = 0, c[16];
            for (int t = 0; t < s.ntrans; t++) if (s.t[t].id == 0x18 && (s.t[t].a == w.cur || s.t[t].b == w.cur)) c[nt++] = t;
            int nb = rnd() % 4; for (int b = 0; b < nb; b++) w_spawn(&w, 0x9, w.cur, 0, 2);
            if (rnd() % 2) smoke();
            int pl = c[rnd() % (unsigned)nt]; int to = s.t[pl].a == w.cur ? s.t[pl].b : s.t[pl].a;
            w_change(&w, &s, to, pl, rnd() % 2 ? RC_SPAWN_LATE : 0);
        }
        printf("seq %d\n", q);
        for (int i = 0; i < w.h.n; i++) { Node* n = &w.h.nd[i]; if (!n->isFree && n->addr < ARENA_SIZE / 2) printf("%06X %03X %c\n", n->addr + 16, n->id, n->kind == K_OVL ? 'O' : n->kind == K_LEAK ? 'E' : 'A'); }
    }
    return 0;
}
