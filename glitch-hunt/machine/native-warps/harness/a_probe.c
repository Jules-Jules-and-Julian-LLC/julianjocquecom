/* Runs ONE entrance value through the real, unmodified accessors so ASan/UBSan print the exact game line. */
#include "global.h"
#include "src/code/z_scene_table.c"
int printf(const char*, ...);
unsigned long strtoul(const char*, char**, int);
void nw_stub_hit(const char* n) { (void)n; }
int main(int argc, char** argv) {
    unsigned e = argc > 1 ? strtoul(argv[1], 0, 16) : 0;
    printf("entrance %04X -> sceneId %d spawn %d flags %04X\n", e, Entrance_GetSceneId(e), Entrance_GetSpawnNum(e), Entrance_GetTransitionFlags(e) & 0xFFFF);
    return 0;
}
