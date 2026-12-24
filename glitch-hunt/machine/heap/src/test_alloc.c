/* Randomised comparison of heapsim.h's allocator with the game's own __osMalloc.c, compiled unmodified for 32 bits. */
#include <stddef.h>
#include "heapsim.h"
/* the real allocator's view (N64 US layout) */
typedef struct RNode { int16_t magic, isFree; uint32_t size; struct RNode *next, *prev; } RNode;
typedef struct { RNode* head; char rest[64]; } RArena;
extern void __osMallocInit(void*, void*, uint32_t); extern void* __osMalloc(void*, uint32_t);
extern void* __osMallocR(void*, uint32_t); extern void __osFree(void*, void*);
void osCreateMesgQueue(void* a, void* b, int c) { (void)a; (void)b; (void)c; }
int osSendMesg(void* a, void* b, int c) { (void)a; (void)b; (void)c; return 0; }
int osRecvMesg(void* a, void* b, int c) { (void)a; (void)b; (void)c; return 0; }
void rcp_dummy(void) {}
static uint64_t S = 88172645463325252ull;
static uint32_t rnd(void) { S ^= S << 13; S ^= S >> 7; S ^= S << 17; return (uint32_t)(S >> 16); }
int main(int argc, char** argv) {
    long ops = argc > 1 ? atol(argv[1]) : 1000000, done = 0, seqs = 0, fails = 0, splits0 = 0;
    static Heap h; RArena ar; uint32_t* live = malloc(4 * 4096);
    char* mem = aligned_alloc(16, 0x100000);
    if (sizeof(RNode) != 16) { printf("node size %u\n", (unsigned)sizeof(RNode)); return 1; }
    while (done < ops) {
        uint32_t size = 0x8000 + (rnd() % 0x20000 & ~15u); int nl = 0; seqs++;
        __osMallocInit(&ar, mem, size); h_init(&h, 0, size, 16);
        for (int k = 0; k < 2000 && done < ops; k++, done++) {
            uint32_t op = rnd() % 100;
            if (op < 52 || !nl) {
                uint32_t sz = rnd() % 8 ? rnd() % 0x900 : rnd() % 0x4000; int R = rnd() % 6 == 0;
                char* p = R ? __osMallocR(&ar, sz) : __osMalloc(&ar, sz);
                uint32_t q = R ? h_mallocR(&h, sz, 1, K_INST) : h_malloc(&h, sz, 1, K_INST);
                if ((p ? (uint32_t)(p - mem) : 0) != q) { printf("ADDRESS MISMATCH op %ld\n", done); return 1; }
                if (!p) fails++; else if (nl < 4096) live[nl++] = q;
            } else { int i = (int)(rnd() % (uint32_t)nl); __osFree(&ar, mem + live[i]); h_free(&h, live[i]); live[i] = live[--nl]; }
            int i = 0; /* every node compared after every operation */
            for (RNode* n = ar.head; n; n = n->next, i++) {
                if (i >= h.n || (uint32_t)((char*)n - mem) != h.nd[i].addr || n->size != h.nd[i].size || (n->isFree != 0) != h.nd[i].isFree) { printf("NODE MISMATCH op %ld\n", done); return 1; }
                if (n->prev && n->prev->next != n) { printf("LINK\n"); return 1; }
            }
            if (i != h.n) { printf("COUNT MISMATCH\n"); return 1; }
            if (h.n > MAXN - 8) break;
        }
    }
    (void)splits0;
    printf("OK: %ld operations in %ld random sequences, every node compared after every operation; %ld out-of-memory results also equal\n", done, seqs, fails);
    return 0;
}
