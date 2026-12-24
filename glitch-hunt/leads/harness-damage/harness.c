/*
 * Native proof for the "bottle damage overwrite" glitch and its relatives.
 *
 * REAL game code (compiled unmodified from the decomp as big-endian MIPS): the heap (__osMalloc.c, z_malloc.c), all hit
 * detection (z_collision_check.c), the actor loop, freezing, spawning and deletion (z_actor.c), the spin wave
 * (EnMThunder), the poured water (ObjAqua), the released fairy (EnElf) and the victims' own Init/Update.
 * STAND-INS: Link (only the state flags and spawns that z_player.c does, on the same frame numbers), a flat floor at
 * y = 0, a cutscene manager that always says yes, the draw pass (only its isDrawn bookkeeping), sound, effects, lights.
 * No ROM, no game data.
 */
#include "global.h"
#include "overlays/actors/ovl_En_M_Thunder/z_en_m_thunder.h"
#include "overlays/actors/ovl_Obj_Aqua/z_obj_aqua.h"
#include "overlays/actors/ovl_En_Elf/z_en_elf.h"
#include "overlays/actors/ovl_Obj_Hugebombiwa/z_obj_hugebombiwa.h"
#include "overlays/actors/ovl_Obj_Hamishi/z_obj_hamishi.h"
#include "overlays/actors/ovl_Obj_Bombiwa/z_obj_bombiwa.h"
#include "overlays/actors/ovl_Obj_Snowball/z_obj_snowball.h"
#include "zelda_arena.h"

int printf(const char* fmt, ...);
extern void* stdout;
int setvbuf(void*, char*, int, unsigned int);
void exit(int);
int strcmp(const char*, const char*);
long strtol(const char*, char**, int);

extern ActorProfile En_M_Thunder_Profile, Obj_Aqua_Profile, En_Elf_Profile, En_Boom_Profile, En_Arrow_Profile, En_Fish_Profile,
    En_Mushi2_Profile, En_Ot_Profile, En_Dnp_Profile, En_Zoraegg_Profile, En_Torch2_Profile, Eff_Change_Profile,
    Obj_Hugebombiwa_Profile, Obj_Hamishi_Profile, Obj_Bombiwa_Profile, Obj_Snowball_Profile;

/* ---------- globals the game code expects ---------- */
ActorOverlay gActorOverlayTable[ACTOR_ID_MAX];
ActorId gMaxActorId = ACTOR_ID_MAX;
SaveContext gSaveContext;
static RegEditor sRegs;
RegEditor* gRegEditor = &sRegs;
uintptr_t gSegments[NUM_SEGMENTS];
static PlayState sPlay;
static u8 sHeap[0x60000] __attribute__((aligned(16)));

/* real US overlay sizes: tools/disasm/n64-us (vram end - vram start) */
typedef struct { s16 id; ActorProfile* prof; u32 size; u8 alloc; const char* name; } Ovl;
static Ovl sOvl[] = {
    { ACTOR_EN_M_THUNDER, &En_M_Thunder_Profile, 0x1FA0, ALLOCTYPE_PERMANENT, "En_M_Thunder" },
    { ACTOR_OBJ_AQUA, &Obj_Aqua_Profile, 0xDD0, ALLOCTYPE_NORMAL, "Obj_Aqua" },
    { ACTOR_EN_ELF, &En_Elf_Profile, 0x4B50, ALLOCTYPE_NORMAL, "En_Elf" },
    { ACTOR_EN_BOOM, &En_Boom_Profile, 0xCE0, ALLOCTYPE_PERMANENT, "En_Boom" },
    { ACTOR_EN_ARROW, &En_Arrow_Profile, 0x22D0, ALLOCTYPE_PERMANENT, "En_Arrow" },
    { ACTOR_EN_FISH, &En_Fish_Profile, 0x28C0, ALLOCTYPE_NORMAL, "En_Fish" },
    { ACTOR_EN_MUSHI2, &En_Mushi2_Profile, 0x37F0, ALLOCTYPE_NORMAL, "En_Mushi2" },
    { ACTOR_EN_OT, &En_Ot_Profile, 0x35A0, ALLOCTYPE_NORMAL, "En_Ot" },
    { ACTOR_EN_DNP, &En_Dnp_Profile, 0x15D0, ALLOCTYPE_NORMAL, "En_Dnp" },
    { ACTOR_EN_ZORAEGG, &En_Zoraegg_Profile, 0x27A0, ALLOCTYPE_NORMAL, "En_Zoraegg" },
    { ACTOR_EN_TORCH2, &En_Torch2_Profile, 0x740, ALLOCTYPE_NORMAL, "En_Torch2" },
    { ACTOR_EFF_CHANGE, &Eff_Change_Profile, 0x9E0, ALLOCTYPE_NORMAL, "Eff_Change" },
    { ACTOR_OBJ_HUGEBOMBIWA, &Obj_Hugebombiwa_Profile, 0x24E0, ALLOCTYPE_NORMAL, "Obj_Hugebombiwa" },
    { ACTOR_OBJ_HAMISHI, &Obj_Hamishi_Profile, 0x1130, ALLOCTYPE_NORMAL, "Obj_Hamishi" },
    { ACTOR_OBJ_BOMBIWA, &Obj_Bombiwa_Profile, 0x1130, ALLOCTYPE_NORMAL, "Obj_Bombiwa" },
    { ACTOR_OBJ_SNOWBALL, &Obj_Snowball_Profile, 0x2BB0, ALLOCTYPE_NORMAL, "Obj_Snowball" },
};

/* ---------- stand-ins that matter ---------- */
size_t Overlay_Load(uintptr_t vs, uintptr_t ve, void* vram, void* vramEnd, void* ram) {
    s32 i;
    /* The heap block for the overlay is real. Its code bytes are not available without a ROM, so they are marked 0x11. */
    memset(ram, 0x11, (uintptr_t)vramEnd - (uintptr_t)vram);
    for (i = 0; i < ARRAY_COUNT(sOvl); i++) {
        ActorOverlay* e = &gActorOverlayTable[sOvl[i].id];
        if (e->vramStart == vram) { e->profile = (ActorProfile*)((uintptr_t)sOvl[i].prof + ((uintptr_t)vram - (uintptr_t)ram)); }
    }
    return 0;
}
s32 Object_GetSlot(ObjectContext* c, s16 id) { return 0; }
s32 Object_IsLoaded(ObjectContext* c, s32 slot) { return true; }
s16 CutsceneManager_IsNext(s16 csId) { return true; }
void osCreateMesgQueue(OSMesgQueue* q, OSMesg* m, s32 n) {}
s32 osSendMesg(OSMesgQueue* q, OSMesg m, s32 f) { return 0; }
s32 osRecvMesg(OSMesgQueue* q, OSMesg* m, s32 f) { return 0; }
bool Play_InCsMode(PlayState* this) { return (this->csCtx.state != CS_STATE_IDLE) || Player_InCsMode(this); } /* z_play.c:1517 */
void bzero(void* p, unsigned int n) { memset(p, 0, n); }
void bcopy(const void* s, void* d, unsigned int n) { memmove(d, s, n); }
double sin(double); double cos(double);
s16 sins(u16 a) { return sin(a * (3.14159265358979 / 32768.0)) * 32767.0; }
s16 coss(u16 a) { return cos(a * (3.14159265358979 / 32768.0)) * 32767.0; }
static u32 sSeed = 1;
u32 Rand_Next(void) { return sSeed = sSeed * 1664525 + 1013904223; }
f32 Rand_ZeroOne(void) { return (Rand_Next() >> 9) / 8388608.0f; }
f32 Rand_ZeroFloat(f32 f) { return Rand_ZeroOne() * f; }
f32 Rand_CenteredFloat(f32 f) { return (Rand_ZeroOne() - 0.5f) * f; }
/* The player's Magic_Consume with a full meter: always allowed */
s32 Magic_Consume(PlayState* p, s16 a, s16 t) { return true; }

/* ---------- the stand-in Link ---------- */
typedef struct {
    s32 wave;      /* frame the spin is released */
    s32 freeze;    /* frame the bottle action starts: z_player.c:7970 sets the two flags. -1 = never */
    s32 spawn;     /* frames after `freeze` that the bottle spawns its content: 76 pour (17911), 37 fairy (17891) */
    s32 unfreeze;  /* frames after `freeze` that Player_SetAction clears the flags (120 pour, 131 fairy) */
    s16 item;      /* actor spawned */
    s16 itemParams;
    s32 hole;      /* size in bytes of the free block the wave is allocated in; 0 = the big free area at the end */
    s16 victim;
    s32 victimParams;
    f32 dist;
    s32 verbose;
} Cfg;
static Cfg C;
static s32 sFrame;
static Player* sLink;
static Actor *sWave, *sVictim, *sItem;
static u8* sBase;
static s32 sWaveFreed;

static void Link_Init(Actor* a, PlayState* play) { a->flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED; }
static void Link_Update(Actor* a, PlayState* play) {
    Player* p = (Player*)a;
    if (sFrame == C.wave) {
        p->meleeWeaponAnimation = PLAYER_MWA_SPIN_ATTACK_1H;
        p->stateFlags2 |= PLAYER_STATE2_20000;           /* z_player.c:10782 */
        sWave = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_M_THUNDER, 0, 28, 0, 0, 0, 0, 1 /* gilded = 1, no magic cost */);
        sBase = (u8*)sWave;
    }
    if (C.freeze >= 0) {
        if (sFrame == C.freeze) { p->unk_AA5 = PLAYER_UNKAA5_5; p->stateFlags1 |= PLAYER_STATE1_10000000 | PLAYER_STATE1_20000000; }
        if (sFrame == C.freeze + C.spawn && C.item >= 0) {
            sItem = Actor_Spawn(&play->actorCtx, play, C.item, 20, 30, 0, 0, 0, 0, C.itemParams);
        }
        if (sFrame == C.freeze + C.unfreeze) { p->unk_AA5 = 0; p->stateFlags1 &= ~(PLAYER_STATE1_10000000 | PLAYER_STATE1_20000000); }
    }
}
static ActorProfile sLinkProfile = { ACTOR_PLAYER, ACTORCAT_PLAYER, 0, GAMEPLAY_KEEP, sizeof(Player), Link_Init, NULL, Link_Update, NULL };

/* The isDrawn bookkeeping of Actor_DrawAll (z_actor.c:3160) without drawing */
static void DrawPass(PlayState* play) {
    s32 c; Actor* a;
    for (c = 0; c < ACTORCAT_MAX; c++) for (a = play->actorCtx.actorLists[c].first; a != NULL; a = a->next) {
        a->flags |= ACTOR_FLAG_INSIDE_CULLING_VOLUME; /* everything is on screen in this set-up */
        a->isDrawn = (a->init == NULL) && (a->draw != NULL);
    }
}

static ColliderElement* VictimElem(Collider** base) {
    if (sVictim->id == ACTOR_OBJ_HUGEBOMBIWA) { *base = &((ObjHugebombiwa*)sVictim)->collider.base; return &((ObjHugebombiwa*)sVictim)->collider.elem; }
    if (sVictim->id == ACTOR_OBJ_HAMISHI) { *base = &((ObjHamishi*)sVictim)->collider.base; return &((ObjHamishi*)sVictim)->collider.elem; }
    if (sVictim->id == ACTOR_OBJ_BOMBIWA) { *base = &((ObjBombiwa*)sVictim)->collider.base; return &((ObjBombiwa*)sVictim)->collider.elem; }
    *base = &((ObjSnowball*)sVictim)->collider.base; return &((ObjSnowball*)sVictim)->collider.elements[0].base;
}
static s32 Alive(Actor* t) {
    s32 c; Actor* a;
    for (c = 0; c < ACTORCAT_MAX; c++) for (a = sPlay.actorCtx.actorLists[c].first; a != NULL; a = a->next) if (a == t) return true;
    return false;
}
#define SWITCH_FLAG 5

/* returns the frame on which the victim broke, or -1 */
static s32 Run(Cfg cfg) {
    PlayState* play = &sPlay;
    void *guard, *fill;
    s32 i, broke = -1, frozenPrev = false, waveDead = false;
    Collider* cb; ColliderElement* ce;

    C = cfg; sWave = sVictim = sItem = NULL; sBase = NULL; sWaveFreed = -1; sSeed = 1;
    memset(play, 0, sizeof(*play)); memset(&gSaveContext, 0, sizeof(gSaveContext));
    memset(gActorOverlayTable, 0, sizeof(gActorOverlayTable)); memset(sHeap, 0, sizeof(sHeap));
    gSegments[0] = 0x80000000; /* native addresses resolve to themselves through the segment macros */
    R_UPDATE_RATE = 3;
    gSaveContext.save.saveInfo.playerData.isMagicAcquired = true; gSaveContext.magicState = MAGIC_STATE_IDLE;
    for (i = 0; i < ARRAY_COUNT(sOvl); i++) {
        ActorOverlay* e = &gActorOverlayTable[sOvl[i].id];
        e->vramStart = (void*)(0x80800000 + i * 0x10000); e->vramEnd = (u8*)e->vramStart + sOvl[i].size;
        e->profile = sOvl[i].prof; e->allocType = sOvl[i].alloc;
    }
    gActorOverlayTable[ACTOR_PLAYER].profile = &sLinkProfile;
    ZeldaArena_Init(sHeap, sizeof(sHeap));
    CollisionCheck_InitContext(play, &play->colChkCtx);

    sLink = (Player*)Actor_Spawn(&play->actorCtx, play, ACTOR_PLAYER, 0, 0, 0, 0, 0, 0, 0);
    sLink->bodyPartsPos[PLAYER_BODYPART_WAIST].y = 28.0f;
    sVictim = Actor_Spawn(&play->actorCtx, play, cfg.victim, cfg.dist, 0, 0, 0, 1, 0, cfg.victimParams);
    if (cfg.hole) { /* a free block of exactly cfg.hole bytes, with a used block after it */
        fill = ZeldaArena_Malloc(cfg.hole); guard = ZeldaArena_Malloc(0x20); ZeldaArena_Free(fill);
    }
    ce = VictimElem(&cb);
    for (sFrame = 0; sFrame < 260; sFrame++) {
        s32 frozen, waveWasThere = sWave != NULL && !waveDead;
        CollisionCheck_AT(play, &play->colChkCtx); CollisionCheck_OC(play, &play->colChkCtx);
        CollisionCheck_Damage(play, &play->colChkCtx); CollisionCheck_ClearContext(play, &play->colChkCtx);
        play->gameplayFrames++;
        Actor_UpdateAll(play, &play->actorCtx);
        DrawPass(play);
        frozen = (sLink->stateFlags1 & PLAYER_STATE1_10000000) != 0;
        if (cfg.verbose && sBase == NULL) {
            if (frozen && !frozenPrev) printf("  frame %3d  bottle action starts, victim frozen; hit latched = %s\n", sFrame, (cb->acFlags & AC_HIT) ? "yes" : "no");
        } else if (cfg.verbose) {
            if (sFrame == cfg.wave) printf("  frame %3d  spin wave spawned at heap+0x%X; its hit data (+0x15C) = 0x%08X, damage byte (+0x161) = %d\n", sFrame, (u32)(sBase - sHeap), *(u32*)(sBase + 0x15C), sBase[0x161]);
            if (frozen && !frozenPrev) printf("  frame %3d  bottle action starts, victim frozen; hit latched = %s, stored pointer = heap+0x%X (wave+0x%X)\n", sFrame, (cb->acFlags & AC_HIT) ? "yes" : "no", (u32)((u8*)ce->acHitElem - sHeap), (u32)((u8*)ce->acHitElem - sBase));
        }
        if (waveWasThere && !Alive(sWave)) {
            waveDead = true; sWaveFreed = sFrame;
            if (cfg.verbose) printf("  frame %3d  spin wave deleted, its block is free\n", sFrame);
        }
        if (cfg.verbose && sBase != NULL && sItem != NULL && sFrame == cfg.freeze + cfg.spawn)
            printf("  frame %3d  bottle content spawned at heap+0x%X (%s the wave's block); word the victim will read = 0x%08X, damage byte = %d\n", sFrame, (u32)((u8*)sItem - sHeap), (u8*)sItem == sBase ? "EXACTLY" : "not", *(u32*)(sBase + 0x15C), sBase[0x161]);
        if (cfg.verbose && sBase != NULL && !frozen && frozenPrev) printf("  frame %3d  bottle action over, victim runs again; it read 0x%08X\n", sFrame, *(u32*)(sBase + 0x15C));
        frozenPrev = frozen;
        if (!Alive(sVictim) || sVictim->update == NULL || Flags_GetSwitch(play, SWITCH_FLAG)) { broke = sFrame; break; }
    }
    if (cfg.verbose) printf(broke >= 0 ? "  frame %3d  VICTIM BROKEN: update gone or switch flag set, with no explosive anywhere\n" : "  victim never broke\n", broke);
    return broke;
}

static const char* Where(void) {
    if (sItem == NULL) return "-";
    return (u8*)sItem == sBase ? "same block" : (gActorOverlayTable[C.item].loadedRamAddr == (void*)sBase) ? "its CODE took the block" : "elsewhere";
}

int main(int argc, char** argv) {
    Cfg water = { 0, 14, 76, 120, ACTOR_OBJ_AQUA, 0, 0x300, ACTOR_OBJ_HUGEBOMBIWA, SWITCH_FLAG, 150.0f, true };
    Cfg c; s32 i, r;
    static const struct { s16 id; s32 params; f32 dist; const char* name; } V[] = {
        { ACTOR_OBJ_HUGEBOMBIWA, SWITCH_FLAG, 150.0f, "giant boulder (racetrack / ranch road)" },
        { ACTOR_OBJ_HUGEBOMBIWA, 0x100 | SWITCH_FLAG, 200.0f, "giant snowball version" },
        { ACTOR_OBJ_HAMISHI, SWITCH_FLAG, 90.0f, "bronze boulder" },
        { ACTOR_OBJ_BOMBIWA, SWITCH_FLAG, 90.0f, "ordinary boulder, type 0" },
        { ACTOR_OBJ_BOMBIWA, 0x100 | SWITCH_FLAG, 90.0f, "ordinary boulder, type 1" },
    };
    setvbuf(stdout, 0, 2, 0);
    printf("sizes: EnMThunder 0x%X, ObjAqua 0x%X, EnElf 0x%X; dmgFlags offset 0x%X / 0x%X; big-endian: %s\n\n", sizeof(EnMThunder), sizeof(ObjAqua), sizeof(EnElf),
           __builtin_offsetof(EnMThunder, collider.elem.atDmgInfo.dmgFlags), __builtin_offsetof(ObjAqua, collider.elem.atDmgInfo.dmgFlags), (*(u8*)&(u32){ 1 }) ? "no" : "yes");

    printf("A. giant boulder, spin then spring water, wave allocated in a 0x300-byte hole\n"); Run(water);
    printf("\nB. control: same spin, no bottle\n"); c = water; c.freeze = -1; Run(c);
    printf("\nC. control: same spin and bottle freeze, but nothing is poured\n"); c = water; c.item = -1; Run(c);
    printf("\nD. control: pour with no spin first (water next to the boulder)\n"); c = water; c.wave = -5; Run(c);

    printf("\nE. first bottle frame, counted from the quick spin's wave (frame 0): which frames work\n  ");
    for (i = 1; i <= 20; i++) { c = water; c.verbose = false; c.freeze = i; r = Run(c); printf("%d:%s ", i, r >= 0 ? "BREAKS" : "no"); }
    printf("\n\nF. size of the free block the wave sat in -> where the water lands -> result\n");
    { static const s32 H[] = { 0x1D0, 0x1E0, 0x210, 0x280, 0x300, 0x400, 0x600, 0x800, 0xA00, 0xC00, 0xDC0, 0xDD0, 0xDE0, 0xE00, 0xF80, 0xF90, 0x1000, 0x2000, 0 };
      for (i = 0; i < ARRAY_COUNT(H); i++) { c = water; c.verbose = false; c.hole = H[i]; r = Run(c); printf("  %-22s 0x%-5X %-24s %s\n", H[i] ? "hole" : "end of heap", H[i], Where(), r >= 0 ? "BREAKS" : "no"); } }
    printf("\nG. other victims, spin + water, 0x300 hole\n");
    for (i = 0; i < ARRAY_COUNT(V); i++) { c = water; c.verbose = false; c.victim = V[i].id; c.victimParams = V[i].params; c.dist = V[i].dist; r = Run(c); printf("  %-42s %s", V[i].name, r >= 0 ? "BREAKS" : "no");
        c.item = -1; r = Run(c); printf("   (nothing poured: %s)\n", r >= 0 ? "BREAKS" : "no"); }
    printf("\nH. giant boulder, spin + released fairy (frame 37), end of heap / 0x300 hole\n");
    c = water; c.item = ACTOR_EN_ELF; c.itemParams = 1; c.spawn = 37; c.unfreeze = 131; c.hole = 0; Run(c); c.hole = 0x300; Run(c);
    return 0;
}
