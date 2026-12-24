/* Harness A (native, -m32, ASan+UBSan): the REAL entrance table and accessors, enumerated over all 65536 values.
 * The game source is included unmodified so sanitizer reports carry z_scene_table.c:line. */
#include "global.h"
#include "src/code/z_scene_table.c"
#include "counts.h"

int printf(const char*, ...);
int __asan_address_is_poisoned(void const volatile* addr);
void nw_stub_hit(const char* n) { (void)n; }

/* Entrance_Create / Entrance_CreateFromSpawn are two one-line functions at z_scene.c:603 and :610; the rest of
 * z_scene.c needs the whole engine, so only the bit layout is re-stated here and checked against ENTRANCE(). */
static unsigned short nwCreate(int scene, int spawn, int layer) { return (scene << 9) | (spawn << 4) | layer; }

int main(void) {
    unsigned e;
    unsigned nDesigned = 0, nMismatch = 0, nCalled = 0, nPoison = 0, nUndesignedCalled = 0, nNull = 0, nSceneOob = 0;
    unsigned long long h = 1469598103934665603ULL;

    if (ARRAY_COUNT(sSceneEntranceTable) != NW_NUM_SCENES) { printf("FAIL: table count %d != parsed %d\n", (int)ARRAY_COUNT(sSceneEntranceTable), NW_NUM_SCENES); return 1; }
    if (nwCreate(ENTR_SCENE_SOUTH_CLOCK_TOWN, 9, 0) != ENTRANCE(SOUTH_CLOCK_TOWN, 9)) { printf("FAIL: bit layout\n"); return 1; }
    if (sizeof(EntranceTableEntry) != 4 || sizeof(SceneEntranceTableEntry) != 12 || sizeof(void*) != 4) { printf("FAIL: layout sizes\n"); return 1; }

    for (e = 0; e < 0x10000; e++) {
        unsigned s = e >> 9, sp = (e >> 4) & 0x1F, l = e & 0xF;
        int designed;
        if (s >= ARRAY_COUNT(sSceneEntranceTable)) { nSceneOob++; continue; }     /* UBSan index-out-of-bounds at z_scene_table.c:2680 */
        if (sSceneEntranceTable[s].table == NULL) { nNull++; continue; }          /* NULL deref at z_scene_table.c:2681 */
        if (sSceneEntranceTable[s].tableCount != (unsigned)nwSpawnCount[s]) { printf("FAIL: spawn count scene %x\n", s); return 1; }
        designed = (sp < (unsigned)nwSpawnCount[s]) && (l < nwLayerCount[s][sp]);
        if (designed) {
            /* real accessors, in bounds: must be sanitizer-clean */
            int sid = Entrance_GetSceneId(e), abs_ = Entrance_GetSceneIdAbsolute(e), spn = Entrance_GetSpawnNum(e), fl = Entrance_GetTransitionFlags(e);
            nDesigned++; nCalled++;
            if (abs_ != (sid < 0 ? -sid : sid)) nMismatch++;
            printf("D %04X %d %d %04X\n", e, sid, spn, fl & 0xFFFF);
            h = (h ^ (unsigned)(sid * 65536 + spn * 257 + fl)) * 1099511628211ULL;
        } else {
            /* not designed: step through the same pointer chain, asking ASan about each address before touching it */
            EntranceTableEntry** tp = sSceneEntranceTable[s].table;
            if (__asan_address_is_poisoned(&tp[sp])) { nPoison++; continue; }
            if (sp >= (unsigned)nwSpawnCount[s]) continue; /* lands in another native global: layout differs from console, do not follow */
            if (__asan_address_is_poisoned(&tp[sp][l])) { nPoison++; continue; }
            nUndesignedCalled++;
        }
    }
    printf("SUMMARY designed=%u accessor_calls=%u abs_mismatch=%u null_table_values=%u scene_oob_values=%u asan_poisoned_steps=%u undesigned_unpoisoned_layer=%u hash=%llx\n",
           nDesigned, nCalled * 4, nMismatch, nNull, nSceneOob, nPoison, nUndesignedCalled, h);
    return 0;
}

#ifdef NW_PROBE
/* built separately: actually execute one undesigned value through the real accessor to capture the sanitizer report */
#endif
