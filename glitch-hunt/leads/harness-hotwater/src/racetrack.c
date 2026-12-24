/* Third check: the REAL Doggy Racetrack owner (z_en_aob_01.c), started with every value the dog-race state can hold.
 * Scooping hot spring water with the bottle in slot 4 (Light Arrow) leaves state 1, which the game never sets itself.
 * Only her start-up code runs here (animation, collision set-up and dog spawning are stubs; made-up empty paths). */
#include "global.h"
#include "overlays/actors/ovl_En_Aob_01/z_en_aob_01.h"
#include "harness.h"
extern void* calloc(unsigned int, unsigned int);
extern int printf(const char*, ...);
extern int fflush(void*);
extern ActorProfile En_Aob_01_Profile;

SaveContext gSaveContext;
#define NPATHS ((int)(sizeof(((EnAob01*)0)->dogPaths) / sizeof(Path*)))
static Path sPaths[16];
Path* SubS_GetPathByIndex(PlayState* play, s16 pathIndex, s16 max) { return &sPaths[pathIndex % NPATHS]; }
f32 Rand_ZeroFloat(f32 f) { return 0.0f; }
Actor* Actor_SpawnAsChildAndCutscene(ActorContext* actorCtx, PlayState* play, s16 index, f32 x, f32 y, f32 z, s16 rotX, s16 rotY,
                                     s16 rotZ, s32 params, u32 csId, u32 halfDaysBits, Actor* parent) { return calloc(1, 4096); }

int main(int argc, char** argv) {
    int s, crash = argc > 1;
    PlayState* play = calloc(1, sizeof(PlayState));
    play->actorCtx.actorLists[ACTORCAT_PLAYER].first = calloc(1, sizeof(Player));
    gRegEditor = calloc(1, sizeof(RegEditor));
    for (s = 0; s < NPATHS; s++) sPaths[s].additionalPathIndex = s + 1 < NPATHS ? s + 1 : ADDITIONAL_PATH_INDEX_NONE;
    printf("== Doggy Racetrack owner: which start-up states give her something to do? ==\n");
    for (s = 0; s < 8; s++) {
        EnAob01* a = calloc(1, En_Aob_01_Profile.instanceSize); /* the game zero-fills a new actor (z_actor.c:3537) */
        if (crash && s != 1) continue;
        a->actor.id = En_Aob_01_Profile.id;
        gSaveContext.eventInf[0] = s;
        En_Aob_01_Profile.init(&a->actor, play);
        printf("  dog race state %d: action function %s%s\n", s, a->actionFunc != NULL ? "set" : "NOT SET (address 0)",
               s == 1 ? "   <- the state a slot-4 scoop leaves" : "");
        fflush(0);
        if (crash) { printf("  now calling her real Update once...\n"); fflush(0); En_Aob_01_Profile.update(&a->actor, play); printf("  survived\n"); }
    }
    return 0;
}
