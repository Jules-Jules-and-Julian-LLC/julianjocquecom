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
#include <unistd.h>
#include <sys/wait.h>
/* every run in its own process: the game's static variables start fresh each time */
int host_run(void (*fn)(void*, void*), void* arg, void* res, int size) {
    int p[2], st; pid_t pid; fflush(stdout); if (pipe(p)) return 1;
    pid = fork();
    if (!pid) { close(p[0]); alarm(20); fn(arg, res); fflush(stdout); if (write(p[1], res, size) != size) _exit(3); _exit(0); }
    close(p[1]); { int n = 0, k; while (n < size && (k = read(p[0], (char*)res + n, size - n)) > 0) n += k; st = n != size; } close(p[0]);
    waitpid(pid, &p[0], 0); if (st) printf("  [run died, status %d]\n", p[0]); return st;
}
int host_fmt(char* b, const char* f, int x, int y) { return sprintf(b, f, x, y); }
