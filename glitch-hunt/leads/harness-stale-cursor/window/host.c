/* Plain-C side of the harness (system headers cannot be mixed with the game's own libc headers). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdarg.h>

extern struct { const char* name; int* n; } gStubTable[];

int host_printf(const char* fmt, ...) { va_list a; int r; va_start(a, fmt); r = vprintf(fmt, a); va_end(a); return r; }
void* host_calloc(unsigned n) { return calloc(1, n ? n : 1); }
void host_free(void* p) { free(p); }
double host_arg(int argc, char** argv, const char* key, double dflt) {
    int i; size_t k = strlen(key);
    for (i = 1; i < argc; i++) if (!strncmp(argv[i], key, k) && argv[i][k] == '=') return atof(argv[i] + k + 1);
    return dflt;
}
void host_stub_report(void) {
    int i, c = 0;
    printf("stand-ins called (not game code):");
    for (i = 0; gStubTable[i].name; i++) if (*gStubTable[i].n) { printf(" %s=%d", gStubTable[i].name, *gStubTable[i].n); c++; }
    printf("\n");
}
float __libm_qnan_f = NAN; /* src/libultra/gu/libm_vals.s: only returned for NaN input */
void bzero(void* p, size_t n) { memset(p, 0, n); }
void bcopy(const void* s, void* d, size_t n) { memmove(d, s, n); }
