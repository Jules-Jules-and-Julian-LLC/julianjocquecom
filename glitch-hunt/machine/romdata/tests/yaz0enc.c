/* A real Yaz0 compressor for the synthetic test images (hash chains, 4 KiB window, matches of 3 to 273 bytes).
 * Not used by extract.py. `seed` != 0 makes some choices at random (literal instead of match, shorter match, farther
 * match), so that all legal forms of the format turn up, not only the ones a greedy compressor picks. */
#include <stdlib.h>
#include <string.h>

typedef unsigned char u8;
#define HASH(p) (((p)[0] << 8 | (p)[1]) ^ ((p)[2] << 3))
static unsigned rnd(unsigned* s) { *s ^= *s << 13; *s ^= *s >> 17; *s ^= *s << 5; return *s; }

/* dst must hold 16 + size + size / 8 + 16 bytes. Returns the compressed length, padded to 16 like the real build. */
int yaz0_encode(const u8* src, int size, u8* dst, unsigned seed) {
    int *head = malloc(65536 * sizeof(int)), *prev = malloc((size + 1) * sizeof(int));
    int at = 0, out = 16, group = 0, bit = 0, i;
    unsigned s = seed;

    memset(head, 0xFF, 65536 * sizeof(int));
    memcpy(dst, "Yaz0", 4);
    dst[4] = size >> 24; dst[5] = size >> 16; dst[6] = size >> 8; dst[7] = size;
    memset(dst + 8, 0, 8);
    while (at < size) {
        int best = 0, from = 0, tries = 64, n;
        if (bit == 0) { group = out++; dst[group] = 0; bit = 8; }
        bit--;
        if (at + 3 <= size) {
            int c = head[HASH(src + at)];
            while (c >= 0 && at - c <= 4096 && tries--) {
                for (n = 0; n < 273 && at + n < size && src[c + n] == src[at + n]; n++) {}
                if (n > best) { best = n; from = c; if (seed && rnd(&s) % 8 == 0) break; }
                c = prev[c];
            }
        }
        if (best >= 3 && seed && rnd(&s) % 16 == 0) best = 3 + rnd(&s) % (best - 2);
        if (best >= 3 && !(seed && rnd(&s) % 32 == 0)) {
            int back = at - from - 1;
            if (best < 18) dst[out++] = (best - 2) << 4 | back >> 8;
            else dst[out++] = back >> 8;
            dst[out++] = back;
            if (best >= 18) dst[out++] = best - 18;
        } else {
            best = 1;
            dst[group] |= 1 << bit;
            dst[out++] = src[at];
        }
        for (i = 0; i < best; i++, at++) {
            if (at + 3 <= size) {
                int h = HASH(src + at);
                prev[at] = head[h];
                head[h] = at;
            }
        }
    }
    while (out & 15) dst[out++] = 0;
    free(head); free(prev);
    return out;
}
