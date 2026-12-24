/* Harness A2: the entrance part of the REAL Play_Init (z_play.c), cut out at build time by tools/extract.py
 * (two line ranges, original text and line numbers kept) and run for every entrance value, every pending
 * cutscene index, both game-mode classes, all 16 temple-cleared combinations, with and without the ocarina.
 * The table lookups at the end are captured instead of executed, so out-of-table values are recorded, not read. */
#include "global.h"
/* the two game-state headers z_play.c itself includes for the lines below */
#include "overlays/gamestates/ovl_daytelop/z_daytelop.h"
#include "overlays/gamestates/ovl_opening/z_opening.h"
#include "counts.h"
int printf(const char*, ...);
void* calloc(unsigned, unsigned);
void nw_stub_hit(const char* n) { (void)n; }

/* the real Entrance_Create (z_scene.c), cut out at build time like the Play_Init ranges */
#include "entrance_create.inc"

static int nwEff;
static s32 nwAbsScene(int e) { nwEff = e; return 0; }
static void nwSpawnScene(PlayState* this, s32 a, s32 b) { (void)this; (void)a; (void)b; }
#define Entrance_GetSceneIdAbsolute(e) nwAbsScene(e)
#define Entrance_GetSpawnNum(e) 0
#define Play_SpawnScene nwSpawnScene

static void nwPlayInitEntrance(PlayState* this) {
    GraphicsContext* gfxCtx = NULL;
    s32 i;
    s32 scene;
    u8 sceneLayer;
    (void)gfxCtx; (void)i;
#include "play_init_a.inc"
#include "play_init_b.inc"
    (void)sceneLayer;
}
#undef Entrance_GetSceneIdAbsolute
#undef Entrance_GetSpawnNum
#undef Play_SpawnScene

static int designed(unsigned e) {
    unsigned s = (e & 0xFFFF) >> 9, sp = (e >> 4) & 0x1F, l = e & 0xF;
    if (e > 0xFFFF) return 0;
    return s < NW_NUM_SCENES && nwSpawnCount[s] >= 0 && sp < (unsigned)nwSpawnCount[s] && l < nwLayerCount[s][sp];
}

int main(void) {
    static const int csIdx[] = { 0xFFEF, 0x0000, 0xFFF0, 0xFFF1, 0xFFF2, 0xFFF3, 0xFFF4, 0xFFF5, 0xFFF6, 0xFFF7, 0xFFF8,
                                 0xFFF9, 0xFFFA, 0xFFFB, 0xFFFC, 0xFFFD, 0xFFFE, 0xFFFF };
    PlayState* play = calloc(1, sizeof(PlayState));
    unsigned e, c, gm, fl, oc;
    unsigned long long runs = 0, early = 0, over16 = 0;
    unsigned long long badNormal = 0, badPending = 0, baseDesigned = 0;
    for (e = 0; e < 0x10000; e++) {
        int baseOk = designed(e);
        for (c = 0; c < ARRAY_COUNT(csIdx); c++) for (gm = 0; gm < 2; gm++) for (fl = 0; fl < 16; fl++) for (oc = 0; oc < 2; oc++) {
            gSaveContext.save.entrance = e;
            gSaveContext.nextCutsceneIndex = csIdx[c];
            gSaveContext.save.cutsceneIndex = 0;
            gSaveContext.gameMode = gm ? GAMEMODE_OWL_SAVE : GAMEMODE_NORMAL;
            gSaveContext.respawnFlag = 0;
            gSaveContext.nextDayTime = NEXT_TIME_NONE;
            gSaveContext.save.time = CLOCK_TIME(12, 0);
            if (fl & 1) SET_WEEKEVENTREG(WEEKEVENTREG_CLEARED_WOODFALL_TEMPLE); else CLEAR_WEEKEVENTREG(WEEKEVENTREG_CLEARED_WOODFALL_TEMPLE);
            if (fl & 2) SET_WEEKEVENTREG(WEEKEVENTREG_CLEARED_SNOWHEAD_TEMPLE); else CLEAR_WEEKEVENTREG(WEEKEVENTREG_CLEARED_SNOWHEAD_TEMPLE);
            if (fl & 4) SET_WEEKEVENTREG(WEEKEVENTREG_CLEARED_GREAT_BAY_TEMPLE); else CLEAR_WEEKEVENTREG(WEEKEVENTREG_CLEARED_GREAT_BAY_TEMPLE);
            if (fl & 8) SET_WEEKEVENTREG(WEEKEVENTREG_CLEARED_STONE_TOWER_TEMPLE); else CLEAR_WEEKEVENTREG(WEEKEVENTREG_CLEARED_STONE_TOWER_TEMPLE);
            gSaveContext.save.saveInfo.inventory.items[SLOT_OCARINA] = oc ? ITEM_OCARINA_OF_TIME : ITEM_NONE;
            nwEff = -1;
            nwPlayInitEntrance(play);
            runs++;
            if (nwEff < 0) { early++; continue; }
            if (nwEff > 0xFFFF) over16++;
            if (baseOk && (e & 0xF) == 0) {
                baseDesigned++;
                if (!designed(nwEff)) {
                    if (gm == 0 && c == 0) { badNormal++; printf("N %04X fl%X oc%u -> %04X\n", e, fl, oc, nwEff & 0xFFFF); }
                    else badPending++;
                }
            }
            /* the 12 Song of Soaring / owl-save destinations (z_en_test7.c:631-673, z_sram_NES.c:1215-1305) under every pending index */
            if (gm == 0 && oc == 1 && (e == ENTRANCE(GREAT_BAY_COAST, 11) || e == ENTRANCE(ZORA_CAPE, 6) || e == ENTRANCE(SNOWHEAD, 3) ||
                e == ENTRANCE(MOUNTAIN_VILLAGE_WINTER, 8) || e == ENTRANCE(MOUNTAIN_VILLAGE_SPRING, 8) || e == ENTRANCE(SOUTH_CLOCK_TOWN, 9) ||
                e == ENTRANCE(MILK_ROAD, 4) || e == ENTRANCE(WOODFALL, 4) || e == ENTRANCE(SOUTHERN_SWAMP_POISONED, 10) ||
                e == ENTRANCE(SOUTHERN_SWAMP_CLEARED, 10) || e == ENTRANCE(IKANA_CANYON, 4) || e == ENTRANCE(STONE_TOWER, 3) || e == ENTRANCE(IKANA_CANYON, 6)))
                printf("O %04X %04X %X %04X\n", e, csIdx[c], fl, nwEff & 0xFFFF);
            /* one line per (entrance, pending index) for the default flags, for the cross-check with the model */
            if (fl == 0 && oc == 1 && gm == 0 && baseOk && (e & 0xF) == 0) printf("L %04X %04X %04X\n", e, csIdx[c], nwEff & 0xFFFF);
        }
    }
    printf("SUMMARY play_init_runs=%llu early_return=%llu effective_over_16bit=%llu designed_layer0_base_runs=%llu not_designed_with_no_pending_cutscene=%llu not_designed_with_pending_or_nonnormal_mode=%llu\n",
           runs, early, over16, baseDesigned, badNormal, badPending);
    return 0;
}
