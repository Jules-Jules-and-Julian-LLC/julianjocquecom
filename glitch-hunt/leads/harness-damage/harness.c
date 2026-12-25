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
#include "overlays/actors/ovl_En_Knight/z_en_knight.h"
#include "overlays/actors/ovl_Boss_03/z_boss_03.h"
#include "overlays/actors/ovl_Boss_Hakugin/z_boss_hakugin.h"
#include "overlays/actors/ovl_Bg_Dblue_Waterfall/z_bg_dblue_waterfall.h"
#include "overlays/actors/ovl_En_Arrow/z_en_arrow.h"
#include "overlays/actors/ovl_En_Boom/z_en_boom.h"
#include "overlays/actors/ovl_Obj_Syokudai/z_obj_syokudai.h"
#include "zelda_arena.h"

int printf(const char* fmt, ...);
extern void* stdout;
int setvbuf(void*, char*, int, unsigned int);
void exit(int);
int strcmp(const char*, const char*);
long strtol(const char*, char**, int);

extern ActorProfile En_M_Thunder_Profile, Obj_Aqua_Profile, En_Elf_Profile, En_Boom_Profile, En_Arrow_Profile, En_Fish_Profile,
    En_Mushi2_Profile, En_Ot_Profile, En_Dnp_Profile, En_Zoraegg_Profile, En_Torch2_Profile, Eff_Change_Profile,
    Oceff_Wipe5_Profile, Obj_Syokudai_Profile, Obj_Hugebombiwa_Profile, Obj_Hamishi_Profile, Obj_Bombiwa_Profile, Obj_Snowball_Profile;

#include "build/ovl_bytes.h" /* real instruction bytes of the overlays, made by build_ido.sh */
#include "assets/objects/gameplay_keep/gameplay_keep.h"

/* Animation data needs the ROM. These zero-filled headers only keep the real SkelAnime code from reading address 0. */
static s16 sNoFrames[512];
static JointIndex sNoJoints[64];
AnimationHeader gameplay_keep_Anim_0128BC = { { 20 }, sNoFrames, sNoJoints, 0 }, gameplay_keep_Anim_012860 = { { 20 }, sNoFrames, sNoJoints, 0 };
static LodLimb sArrowLimb = { { 0, 0, 0 }, 0xFF, 0xFF, { NULL, NULL } }; /* one empty limb: the arrow's shape does not matter, its hit area is set by code */
static void* sArrowLimbs[] = { &sArrowLimb };
SkeletonHeader gameplay_keep_Skel_014560 = { sArrowLimbs, 1 };
AnimationHeader gameplay_keep_Anim_029140 = { { 20 }, sNoFrames, sNoJoints, 0 };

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
    { ACTOR_EN_TORCH2, &En_Torch2_Profile, 0x4C0, ALLOCTYPE_NORMAL, "En_Torch2" },
    { ACTOR_EFF_CHANGE, &Eff_Change_Profile, 0x520, ALLOCTYPE_NORMAL, "Eff_Change" },
    { ACTOR_OCEFF_WIPE5, &Oceff_Wipe5_Profile, 0x17A0, ALLOCTYPE_ABSOLUTE, "Oceff_Wipe5" },
    { ACTOR_OBJ_SYOKUDAI, &Obj_Syokudai_Profile, 0xD00, ALLOCTYPE_NORMAL, "Obj_Syokudai" },
    { ACTOR_OBJ_HUGEBOMBIWA, &Obj_Hugebombiwa_Profile, 0x24E0, ALLOCTYPE_NORMAL, "Obj_Hugebombiwa" },
    { ACTOR_OBJ_HAMISHI, &Obj_Hamishi_Profile, 0x1130, ALLOCTYPE_NORMAL, "Obj_Hamishi" },
    { ACTOR_OBJ_BOMBIWA, &Obj_Bombiwa_Profile, 0x1130, ALLOCTYPE_NORMAL, "Obj_Bombiwa" },
    { ACTOR_OBJ_SNOWBALL, &Obj_Snowball_Profile, 0x2BB0, ALLOCTYPE_NORMAL, "Obj_Snowball" },
};

/* ---------- stand-ins that matter ---------- */
size_t Overlay_Load(uintptr_t vs, uintptr_t ve, void* vram, void* vramEnd, void* ram) {
    s32 i;
    s32 k;
    /* The heap block for the overlay is real. Bytes not known are marked 0x11; the first 0x240 come from the matching build. */
    memset(ram, 0x11, (uintptr_t)vramEnd - (uintptr_t)vram);
    for (i = 0; i < ARRAY_COUNT(sOvl); i++) {
        ActorOverlay* e = &gActorOverlayTable[sOvl[i].id];
        if (e->vramStart == vram) {
            for (k = 0; sOvlBytes[k].name != NULL; k++) if (strcmp(sOvlBytes[k].name, sOvl[i].name) == 0) memcpy(ram, sOvlBytes[k].b, 0x240); e->profile = (ActorProfile*)((uintptr_t)sOvl[i].prof + ((uintptr_t)vram - (uintptr_t)ram)); }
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
/* the values the game keeps while it runs at its normal 20 fps (R_UPDATE_RATE 3) */
f32 gFramerateDivisorF = 3.0f, gFramerateDivisorHalf = 1.5f, gFramerateDivisorThird = 1.0f;
/* a flat floor at y = 0 */
static CollisionPoly sFloor = { 0, { 0, 1, 2 }, { 0, 0x7FFF, 0 }, 0 };
f32 BgCheck_EntityRaycastFloor1(CollisionContext* c, CollisionPoly** o, Vec3f* pos) { *o = &sFloor; return 0.0f; }
f32 BgCheck_EntityRaycastFloor2(PlayState* p, CollisionContext* c, CollisionPoly** o, Vec3f* pos) { *o = &sFloor; return 0.0f; }
f32 BgCheck_EntityRaycastFloor3(CollisionContext* c, CollisionPoly** o, s32* b, Vec3f* pos) { *o = &sFloor; return 0.0f; }
f32 BgCheck_EntityRaycastFloor5(CollisionContext* c, CollisionPoly** o, s32* b, Actor* a, Vec3f* pos) { *o = &sFloor; return 0.0f; }
f32 BgCheck_EntityRaycastFloor5_2(PlayState* p, CollisionContext* c, CollisionPoly** o, s32* b, Actor* a, Vec3f* pos) { *o = &sFloor; return 0.0f; }
/* The player's Magic_Consume with a full meter: always allowed */
s32 Magic_Consume(PlayState* p, s16 a, s16 t) { return true; }

static GraphicsContext sGfx; static Gfx sDL[2][0x2000]; static MtxF sMtxStack[20];
void* THA_AllocTailAlign16(TwoHeadArena* t, size_t n) { return sMtxStack; }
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
static u32 sRead, sCodeOnBase; /* word at the stored pointer when the victim resumes; overlay code landed on the block */

static void NoUpdate(Actor* a, PlayState* p) {}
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
            /* Other contents: real allocation and real Init only. Their Update needs animation data from the ROM. */
            if (sItem != NULL && C.item != ACTOR_OBJ_AQUA && C.item != ACTOR_EN_ELF) sItem->update = NoUpdate;
        }
        if (sFrame == C.freeze + C.spawn && C.item >= 0) sCodeOnBase = gActorOverlayTable[C.item].loadedRamAddr == (void*)sBase;
        if (sFrame == C.freeze + C.unfreeze) { if (sBase != NULL) sRead = *(u32*)(sBase + 0x15C); p->unk_AA5 = 0; p->stateFlags1 &= ~(PLAYER_STATE1_10000000 | PLAYER_STATE1_20000000); }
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
static s32 sOutcome;
static ActorProfile* sKnightHost;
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

    C = cfg; sWave = sVictim = sItem = NULL; sBase = NULL; sWaveFreed = -1; sSeed = 1; sRead = sCodeOnBase = 0;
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
    Actor_SetMovementScale(3); /* z_play.c does this every frame: 1.5 movement steps per frame at 20 fps */ play->state.gfxCtx = &sGfx; Matrix_Init(&play->state); CollisionCheck_InitContext(play, &play->colChkCtx);

    sLink = (Player*)Actor_Spawn(&play->actorCtx, play, ACTOR_PLAYER, 0, 0, 0, 0, 0, 0, 0);
    sLink->bodyPartsPos[PLAYER_BODYPART_WAIST].y = 28.0f;
    if (cfg.item == ACTOR_EN_ELF) { ActorOverlay* e = &gActorOverlayTable[ACTOR_EN_ELF]; e->loadedRamAddr = ZeldaArena_MallocR(0x4B50); e->numLoaded = 1; /* Tatl keeps this overlay loaded */
        e->profile = (ActorProfile*)((uintptr_t)&En_Elf_Profile + ((uintptr_t)e->vramStart - (uintptr_t)e->loadedRamAddr)); }
    if (cfg.victim == ACTOR_EN_KNIGHT) gActorOverlayTable[ACTOR_EN_KNIGHT].profile = sKnightHost;
    sOutcome = 0;
    sVictim = Actor_Spawn(&play->actorCtx, play, cfg.victim, cfg.dist, 0, 0, 0, 1, 0, cfg.victimParams);
    if (cfg.hole) { /* a free block of exactly cfg.hole bytes, with a used block after it */
        fill = ZeldaArena_Malloc(cfg.hole); guard = ZeldaArena_Malloc(0x20); ZeldaArena_Free(fill);
    }
    if (cfg.victim != ACTOR_EN_KNIGHT) ce = VictimElem(&cb);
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
        if (sOutcome || !Alive(sVictim) || sVictim->update == NULL || Flags_GetSwitch(play, SWITCH_FLAG)) { broke = sFrame; break; }
    }
    if (cfg.verbose) printf(broke >= 0 ? "  frame %3d  VICTIM BROKEN: update gone or switch flag set, with no explosive anywhere\n" : "  victim never broke\n", broke);
    return broke;
}

static const char* Where(void) {
    if (sItem == NULL) return "-";
    return (u8*)sItem == sBase ? "same block" : sCodeOnBase ? "its CODE took the block" : "elsewhere";
}

/* ================= part 2: other victims =================
 * The bosses need object files for their full Init, so a small host actor owns the REAL struct and the REAL collider
 * init data and calls the REAL damage function, in the real category (so the real freeze rules apply). */
extern ColliderJntSphInit sBodyColliderJntSphInit, Gyorg_sBodyJntSphInit, Gyorg_sHeadJntSphInit, Goht_sJntSphInit;
extern DamageTable Goht_sDamageTable;
extern ActorProfile Bg_Dblue_Waterfall_Profile;
void EnKnight_UpdateDamageFallenOver(EnKnight*, PlayState*); void EnKnight_Die(EnKnight*, PlayState*);
void Boss03_UpdateCollision(Boss03*, PlayState*); void Boss03_Stunned(Boss03*, PlayState*); void Boss03_DeathCutscene(Boss03*, PlayState*);
s32 BossHakugin_UpdateDamage(BossHakugin*, PlayState*); void BossHakugin_Run(BossHakugin*, PlayState*); void BossHakugin_Downed(BossHakugin*, PlayState*);
void func_80B84AEC(BgDblueWaterfall*, PlayState*);

static void PlaceSpheres(ColliderJntSph* c, Actor* a) {
    s32 i;
    for (i = 0; i < c->count; i++) { Sphere16* w = &c->elements[i].dim.worldSphere; w->center.x = a->world.pos.x; w->center.y = 28; w->center.z = a->world.pos.z; w->radius = 40; }
}
static void Knight_Init(Actor* a, PlayState* p) { EnKnight* k = (EnKnight*)a; Collider_InitAndSetJntSph(p, &k->bodyCollider, a, &sBodyColliderJntSphInit, k->bodyColliderElements); PlaceSpheres(&k->bodyCollider, a); a->flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED; }
static void Knight_Update(Actor* a, PlayState* p) { /* the branch EnKnight_Update takes for a fallen knight: z_en_knight.c:3762-3766 */
    EnKnight* k = (EnKnight*)a; if (k->invincibilityTimer) k->invincibilityTimer--;
    EnKnight_UpdateDamageFallenOver(k, p); if (k->actionFunc == EnKnight_Die) sOutcome = 1;
    CollisionCheck_SetAC(p, &p->colChkCtx, &k->bodyCollider.base);
}
static void Gyorg_Init(Actor* a, PlayState* p) { Boss03* g = (Boss03*)a; Collider_InitAndSetJntSph(p, &g->bodyCollider, a, &Gyorg_sBodyJntSphInit, g->bodyColliderElements); PlaceSpheres(&g->bodyCollider, a); Collider_InitAndSetJntSph(p, &g->headCollider, a, &Gyorg_sHeadJntSphInit, g->headColliderElements); /* head never registered: body hits only */ { static Vec3s j[64], m[64]; g->skelAnime.jointTable = j; g->skelAnime.morphTable = m; } a->colChkInfo.health = 10; g->waterHeight = 430.0f; g->actionFunc = Boss03_Stunned; a->flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED; }
static s32 sHealth;
static void Gyorg_Update(Actor* a, PlayState* p) { /* stunned Gyorg, player as Fierce Deity or 50+ units under water */
    Boss03* g = (Boss03*)a; if (g->unk_25C) g->unk_25C--;
    Boss03_UpdateCollision(g, p); sHealth = (s8)a->colChkInfo.health; if (g->actionFunc == Boss03_DeathCutscene) sOutcome = 1;
    CollisionCheck_SetAC(p, &p->colChkCtx, &g->bodyCollider.base);
}
static CollisionCheckInfoInit sGohtInfo = { 30, 80, 100, MASS_IMMOVABLE };
static void Goht_Init(Actor* a, PlayState* p) { BossHakugin* g = (BossHakugin*)a; Collider_InitAndSetJntSph(p, &g->bodyCollider, a, &Goht_sJntSphInit, g->bodyColliderElements); PlaceSpheres(&g->bodyCollider, a); CollisionCheck_SetInfo(&a->colChkInfo, &Goht_sDamageTable, &sGohtInfo); g->actionFunc = BossHakugin_Run; a->flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED; }
static void Goht_Update(Actor* a, PlayState* p) { BossHakugin* g = (BossHakugin*)a; if (g->disableBodyCollidersTimer) g->disableBodyCollidersTimer--; BossHakugin_UpdateDamage(g, p); sHealth = a->colChkInfo.health; if (sHealth == 0) sOutcome = 1; if (!g->disableBodyCollidersTimer) CollisionCheck_SetAC(p, &p->colChkCtx, &g->bodyCollider.base); }

static ActorProfile sHostKnight = { ACTOR_EN_KNIGHT, ACTORCAT_BOSS, 0, GAMEPLAY_KEEP, sizeof(EnKnight), Knight_Init, NULL, Knight_Update, NULL };
static ActorProfile sHostGyorg = { ACTOR_BOSS_03, ACTORCAT_BOSS, 0, GAMEPLAY_KEEP, sizeof(Boss03), Gyorg_Init, NULL, Gyorg_Update, NULL };
static ActorProfile sHostGoht = { ACTOR_BOSS_HAKUGIN, ACTORCAT_BOSS, 0, GAMEPLAY_KEEP, sizeof(BossHakugin), Goht_Init, NULL, Goht_Update, NULL };

/* A stand-in projectile with the real block size, real collider offset and real damage flag of Link's projectile. It touches the
 * victim on exactly one collision pass, frame `hit`, then dies `life` frames later. ITEMACTION category, like the real ones. */
typedef struct { const char* name; s32 size, colOff; u32 flags; s32 life; } Shot;
static const Shot sShots[] = { { "arrow", 0x278, 0x1A8, 0x20, 1 }, { "sword beam", 0x1C4, 0x144, 0x02000000, 1 } };
static const Shot* sShot;
static s32 sHitFrame;
static void Shot_Update(Actor* a, PlayState* p) {
    ColliderCylinder* c = (ColliderCylinder*)((u8*)a + sShot->colOff);
    if (sFrame == sHitFrame - 1) { c->dim.pos.x = sVictim->world.pos.x; c->dim.pos.y = 0; c->dim.pos.z = sVictim->world.pos.z; CollisionCheck_SetAT(p, &p->colChkCtx, &c->base); }
    if (sFrame == sHitFrame + sShot->life) Actor_Kill(a);
}
static void Shot_Init(Actor* a, PlayState* p) {
    static ColliderCylinderInit init = { { COL_MATERIAL_NONE, AT_ON | AT_TYPE_PLAYER, AC_NONE, OC1_NONE, OC2_NONE, COLSHAPE_CYLINDER }, { ELEM_MATERIAL_UNK2, { 0, 0, 2 }, { 0, 0, 0 }, ATELEM_ON, ACELEM_NONE, OCELEM_NONE }, { 30, 80, 0, { 0, 0, 0 } } };
    ColliderCylinder* c = (ColliderCylinder*)((u8*)a + sShot->colOff);
    init.elem.atDmgInfo.dmgFlags = sShot->flags; Collider_InitCylinder(p, c); Collider_SetCylinder(p, c, a, &init); a->room = -1; a->flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
}
static ActorProfile sShotProfile = { ACTOR_EN_ARROW, ACTORCAT_ITEMACTION, 0, GAMEPLAY_KEEP, 0, Shot_Init, NULL, Shot_Update, NULL };

typedef struct { const char* name; s16 id; s32 params; s32 spawn, unfreeze; } Content;
static const Content sContents[] = {
    { "nothing", -1, 0, 76, 120 }, { "water", ACTOR_OBJ_AQUA, 0, 76, 120 }, { "fairy", ACTOR_EN_ELF, 1, 37, 131 }, { "bugs", ACTOR_EN_MUSHI2, 0, 76, 120 },
    { "fish", ACTOR_EN_FISH, 0, 76, 120 }, { "egg", ACTOR_EN_ZORAEGG, 0, 76, 120 }, { "princess", ACTOR_EN_DNP, 0, 76, 120 }, { "seahorse", ACTOR_EN_OT, 0, 76, 120 } };

/* one shot, bottle action on the hit frame, content spawned by the real Actor_Spawn. overlayCase: the free block is the big area at
 * the end of the heap, so the content's overlay takes the old block; else a hole just big enough for the content's instance. */
static s32 sTrace;
static s32 sFreezeAt;
static long sJmp[128] __attribute__((aligned(16)));
int __sigsetjmp(void*, int) __attribute__((returns_twice)); void siglongjmp(void*, int); void* signal(int, void*);
static void OnCrash(int n) { siglongjmp(sJmp, 1); }
static void BlankInit(Actor* a, PlayState* p) {}
static ActorProfile sBlank[ARRAY_COUNT(sOvl)];
static const char* CrossRun(s16 victim, ActorProfile* host, s32 vparams, const Shot* shot, const Content* c, s32 overlayCase, u32* read, u32* dmg) {
    PlayState* play = &sPlay; void *fill; s32 i, sz, off; Actor* att;
    memset(play, 0, sizeof(*play)); memset(&gSaveContext, 0, sizeof(gSaveContext)); memset(gActorOverlayTable, 0, sizeof(gActorOverlayTable)); memset(sHeap, 0, sizeof(sHeap));
    gSegments[0] = 0x80000000; R_UPDATE_RATE = 3; sSeed = 1; sOutcome = 0; sHealth = -99; sWave = sVictim = sItem = NULL; sBase = NULL; sShot = shot; sHitFrame = 14;
    memset(&C, 0, sizeof(C)); C.wave = -5; C.freeze = sFreezeAt ? sFreezeAt : 14; C.spawn = c->spawn; C.unfreeze = c->unfreeze; C.item = c->id; C.itemParams = c->params;
    for (i = 0; i < ARRAY_COUNT(sOvl); i++) { ActorOverlay* e = &gActorOverlayTable[sOvl[i].id]; e->vramStart = (void*)(0x80800000 + i * 0x10000); e->vramEnd = (u8*)e->vramStart + sOvl[i].size; e->profile = sOvl[i].prof; e->allocType = sOvl[i].alloc; }
    gActorOverlayTable[ACTOR_PLAYER].profile = &sLinkProfile;
    if (host != NULL) { memset(&gActorOverlayTable[victim], 0, sizeof(ActorOverlay)); gActorOverlayTable[victim].profile = host; }
    memset(&gActorOverlayTable[ACTOR_EN_ARROW], 0, sizeof(ActorOverlay)); sShotProfile.instanceSize = shot->size; gActorOverlayTable[ACTOR_EN_ARROW].profile = &sShotProfile;
    ZeldaArena_Init(sHeap, sizeof(sHeap)); Actor_SetMovementScale(3); /* z_play.c does this every frame: 1.5 movement steps per frame at 20 fps */ play->state.gfxCtx = &sGfx; Matrix_Init(&play->state); CollisionCheck_InitContext(play, &play->colChkCtx);
    sLink = (Player*)Actor_Spawn(&play->actorCtx, play, ACTOR_PLAYER, 0, 0, 0, 0, 0, 0, 0); sLink->transformation = PLAYER_FORM_FIERCE_DEITY;
    if (c->id == ACTOR_EN_ELF) { gActorOverlayTable[ACTOR_EN_ELF].loadedRamAddr = ZeldaArena_MallocR(0x4B50); gActorOverlayTable[ACTOR_EN_ELF].numLoaded = 1; /* Tatl keeps this overlay loaded */
        gActorOverlayTable[ACTOR_EN_ELF].profile = (ActorProfile*)((uintptr_t)&En_Elf_Profile + ((uintptr_t)gActorOverlayTable[ACTOR_EN_ELF].vramStart - (uintptr_t)gActorOverlayTable[ACTOR_EN_ELF].loadedRamAddr)); }
    sVictim = Actor_Spawn(&play->actorCtx, play, victim, 150, 0, 0, 0, 1, 0, vparams);
    if (!overlayCase) {
        sz = shot->size; for (i = 0; i < ARRAY_COUNT(sOvl); i++) if (sOvl[i].id == c->id && sOvl[i].prof->instanceSize > sz) sz = sOvl[i].prof->instanceSize;
        fill = ZeldaArena_Malloc((sz + 0xF) & ~0xF); ZeldaArena_Malloc(0x20); ZeldaArena_Free(fill);
    }
    att = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_ARROW, 0, 0, 0, 0, 0, 0, 0); sBase = (u8*)att; off = shot->colOff + 0x18; *read = *dmg = 0;
    for (sFrame = 0; sFrame < 170 && !sOutcome; sFrame++) {
        CollisionCheck_AT(play, &play->colChkCtx); CollisionCheck_OC(play, &play->colChkCtx); CollisionCheck_Damage(play, &play->colChkCtx); CollisionCheck_ClearContext(play, &play->colChkCtx);
        play->gameplayFrames++; Actor_UpdateAll(play, &play->actorCtx); DrawPass(play);
        if (sTrace && sItem != NULL && c->id == ACTOR_EN_ELF && sFrame >= C.freeze + C.spawn && sFrame % 8 == 0) printf("    [fairy] frame %d on block=%d alive=%d curFrame word=%08X playSpeed word=%08X params=%d\n", sFrame, (u8*)sItem == sBase, Alive(sItem), *(u32*)&((EnElf*)sItem)->skelAnime.curFrame, *(u32*)&((EnElf*)sItem)->skelAnime.playSpeed, sItem->params);
        if (sFrame == C.freeze + C.unfreeze - 1) { *read = *(u32*)(sBase + off); *dmg = sBase[off + 5]; }
        if (victim == ACTOR_BG_DBLUE_WATERFALL && ((BgDblueWaterfall*)sVictim)->actionFunc == func_80B84AEC) sOutcome = 1;
        if (victim < 0x400 && host == NULL && victim != ACTOR_BG_DBLUE_WATERFALL && (!Alive(sVictim) || sVictim->update == NULL || Flags_GetSwitch(play, SWITCH_FLAG))) sOutcome = 1;
        if (victim == ACTOR_OBJ_SNOWBALL && Alive(sVictim) && (sVictim->flags & ACTOR_FLAG_UPDATE_CULLING_DISABLED)) sOutcome = 1;
    }
    return sOutcome ? "YES" : ".";
}
static const char* Cross(s16 victim, ActorProfile* host, s32 vparams, const Shot* shot, const Content* c, s32 overlayCase, u32* read, u32* dmg) {
    const char* r; s32 i; ActorProfile* old[ARRAY_COUNT(sOvl)];
    for (i = 0; i < ARRAY_COUNT(sOvl); i++) { old[i] = sOvl[i].prof; if (overlayCase && c->id != ACTOR_OBJ_AQUA && c->id != ACTOR_EN_ELF && sOvl[i].id == c->id) { sBlank[i] = *sOvl[i].prof; sBlank[i].init = BlankInit; sBlank[i].update = NoUpdate; sBlank[i].destroy = NULL; sOvl[i].prof = &sBlank[i]; } }
    signal(11, OnCrash); signal(10, OnCrash);
    if (__sigsetjmp(sJmp, 1)) { r = "n/a"; *read = *dmg = 0xDEAD; } else r = CrossRun(victim, host, vparams, shot, c, overlayCase, read, dmg);
    for (i = 0; i < ARRAY_COUNT(sOvl); i++) sOvl[i].prof = old[i];
    return r;
}
/* A probe that behaves like every victim here (use AC_HIT in Update, then register again), placed in a chosen category. */
static s32 sProbeFrame;
static void Probe_Init(Actor* a, PlayState* p) { static ColliderCylinderInit i = { { COL_MATERIAL_NONE, AT_NONE, AC_ON | AC_TYPE_PLAYER, OC1_NONE, OC2_NONE, COLSHAPE_CYLINDER }, { ELEM_MATERIAL_UNK0, { 0, 0, 0 }, { 0xF7CFFFFF, 0, 0 }, ATELEM_NONE, ACELEM_ON, OCELEM_NONE }, { 40, 80, 0, { 0, 0, 0 } } };
    ColliderCylinder* c = (ColliderCylinder*)((u8*)a + 0x144); Collider_InitCylinder(p, c); Collider_SetCylinder(p, c, a, &i); Collider_UpdateCylinder(a, c); a->flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED; }
static void Probe_Update(Actor* a, PlayState* p) { ColliderCylinder* c = (ColliderCylinder*)((u8*)a + 0x144); if ((c->base.acFlags & AC_HIT) && sProbeFrame < 0) sProbeFrame = sFrame; c->base.acFlags &= ~AC_HIT; CollisionCheck_SetAC(p, &p->colChkCtx, &c->base); }
static void Order(void) {
    static ActorProfile prof = { ACTOR_EN_KNIGHT, 0, 0, GAMEPLAY_KEEP, 0x200, Probe_Init, NULL, Probe_Update, NULL };
    static const struct { const char* n; u8 cat; } K[] = { { "SWITCH", ACTORCAT_SWITCH }, { "BG", ACTORCAT_BG }, { "NPC", ACTORCAT_NPC }, { "ENEMY", ACTORCAT_ENEMY }, { "PROP", ACTORCAT_PROP }, { "ITEMACTION", ACTORCAT_ITEMACTION }, { "BOSS", ACTORCAT_BOSS } };
    s32 k, d; u32 r, m;
    for (k = 0; k < ARRAY_COUNT(K); k++) { printf("  %-11s", K[k].n); prof.type = K[k].cat;
        for (d = 1; d >= -1; d--) { sProbeFrame = -1; sFreezeAt = 14 + d; CrossRun(ACTOR_EN_KNIGHT, &prof, 0, &sShots[1], &sContents[0], 0, &r, &m); printf("  %s: %s", d == 1 ? "hit 1 frame BEFORE the action starts" : d == 0 ? "hit on the SAME frame" : "hit 1 frame AFTER", sProbeFrame > 20 ? "KEPT until the action ends" : sProbeFrame >= 0 ? "used at once" : "never hit"); }
        printf("\n"); }
    sFreezeAt = 0;
}
static void Matrix(void) {
    static const struct { const char* name; s16 id; ActorProfile* host; s32 params; } V[] = {
        { "bronze boulder", ACTOR_OBJ_HAMISHI, NULL, SWITCH_FLAG }, { "large snowball", ACTOR_OBJ_SNOWBALL, NULL, SWITCH_FLAG },
        { "fallen Igos knight dies", ACTOR_EN_KNIGHT, &sHostKnight, 0 }, { "stunned Gyorg dies (hp 10)", ACTOR_BOSS_03, &sHostGyorg, 0 }, { "running Goht dies (hp 30)", ACTOR_BOSS_HAKUGIN, &sHostGoht, 0 },
        { "Great Bay waterfall freezes", ACTOR_BG_DBLUE_WATERFALL, &Bg_Dblue_Waterfall_Profile, 0 }, { "Great Bay waterfall thaws", ACTOR_BG_DBLUE_WATERFALL, &Bg_Dblue_Waterfall_Profile, 0x100 } };
    s32 a, o, c, v; u32 rd, dm;
    for (a = 0; a < ARRAY_COUNT(sShots); a++) for (o = 0; o < 2; o++) {
        printf("\n  attacker: %s, %s\n    %-28s", sShots[a].name, o ? "old block is at the end of the heap (content's CODE lands on it)" : "old block is a snug hole (content ITSELF lands on it)", "content");
        for (c = 0; c < ARRAY_COUNT(sContents); c++) printf("%-10s", sContents[c].name); printf("\n    %-28s", "victim reads (hex)");
        for (c = 0; c < ARRAY_COUNT(sContents); c++) { Cross(ACTOR_EN_KNIGHT, &sHostKnight, 0, &sShots[a], &sContents[c], o, &rd, &dm); printf("%08X  ", rd); }
        printf("\n    %-28s", "damage byte"); for (c = 0; c < ARRAY_COUNT(sContents); c++) { Cross(ACTOR_EN_KNIGHT, &sHostKnight, 0, &sShots[a], &sContents[c], o, &rd, &dm); printf("%-10d", dm); }
        for (v = 0; v < ARRAY_COUNT(V); v++) { printf("\n    %-28s", V[v].name); for (c = 0; c < ARRAY_COUNT(sContents); c++) printf("%-10s", Cross(V[v].id, V[v].host, V[v].params, &sShots[a], &sContents[c], o, &rd, &dm)); }
        printf("\n");
    }
}

/* ================= part 3: the REAL arrow, Deku bubble and Zora fin =================
 * EnArrow / EnBoom run complete: Init, Update, and their real Draw through the real Actor_Draw, because that is where the game
 * sets their hit area. The stand-in Link only does what z_player.c does around them: hold, release, the unk_D57 countdown. */
typedef struct { const char* name; s16 id, params; s32 d57, off; } Real;
typedef struct { const char* name; s16 id; s32 params, spawn, unfreeze, song; } Bottle;
typedef struct { const char* name; s16 id; ActorProfile* host; s32 params; f32 dist, y, vy; } Target; /* vy: height of the target's origin. The waterfall's hit area hangs 150 to 740 units below its origin */
typedef struct { s32 hit, dead, codeOn, instOn; u32 read, dmg; const char* res; } Out;
static const Real sReal[] = { { "plain arrow", ACTOR_EN_ARROW, ARROW_TYPE_NORMAL, 4, 0x1C0 }, { "Deku bubble", ACTOR_EN_ARROW, ARROW_TYPE_DEKU_BUBBLE, 20, 0x1C0 }, { "Zora fin", ACTOR_EN_BOOM, 0, 20, 0x15C } };
static const Bottle sBottles[] = { { "nothing", -1, 0, 76, 120, 0 }, { "water", ACTOR_OBJ_AQUA, 0, 76, 120, 0 }, { "fish", ACTOR_EN_FISH, 0, 76, 120, 0 }, { "bugs", ACTOR_EN_MUSHI2, 0, 76, 120, 0 }, { "egg", ACTOR_EN_ZORAEGG, 0, 76, 120, 0 },
    { "princess", ACTOR_EN_DNP, 0, 76, 120, 0 }, { "seahorse", ACTOR_EN_OT, 0, 76, 120, 0 }, { "fairy", ACTOR_EN_ELF, 1, 37, 131, 0 }, { "Elegy 1st", ACTOR_EN_TORCH2, 0, 170, 251, 1 }, { "Elegy 2nd", ACTOR_EFF_CHANGE, 0, 170, 251, 1 } };
#define REL 3 /* frame on which bow or bubble is let go */
static const Real* sR; static const Bottle* sB; static f32 sShotY; static Actor* sShotA; static s32 sFar;
static void Link2_Update(Actor* a, PlayState* play) {
    Player* p = (Player*)a; s32 t = sFrame - C.freeze;
    if (p->unk_D57 != 0) p->unk_D57--;                                                             /* z_player.c:12422 */
    if (sR->id == ACTOR_EN_ARROW) {
        if (sFrame == 0) { sShotA = Actor_SpawnAsChild(&play->actorCtx, a, play, sR->id, 0, sShotY, 0, 0, 0x4000, 0, sR->params); sBase = (u8*)sShotA; }
        if (sFrame == REL) { sShotA->parent = NULL; a->child = NULL; p->unk_D57 = sR->d57; }       /* z_player.c:4314-4318 */
    } else if (sFrame == REL) { sShotA = Actor_Spawn(&play->actorCtx, play, sR->id, 0, sShotY, 0, 0, 0x4000, 0, sR->params); sBase = (u8*)sShotA; p->unk_D57 = sR->d57; }
    if (C.freeze < 0) return;
    if (t == 0) { p->unk_AA5 = PLAYER_UNKAA5_5; p->stateFlags1 |= PLAYER_STATE1_10000000 | PLAYER_STATE1_20000000; }
    if (sB->song && t == 40) Actor_Spawn(&play->actorCtx, play, ACTOR_OCEFF_WIPE5, 0, 0, 0, 0, 0, 0, 3); /* the song's light, real, 100 frames */
    if (t == sB->spawn && sB->id >= 0) {
        sItem = Actor_Spawn(&play->actorCtx, play, sB->id, 20, 30, 0, 0, 0, 0, sB->params);
        sCodeOnBase = gActorOverlayTable[sB->id].loadedRamAddr == (void*)sBase;
        if (sItem != NULL && sB->id != ACTOR_OBJ_AQUA && sB->id != ACTOR_EN_ELF) sItem->update = NoUpdate;
    }
    if (t == sB->unfreeze) { p->unk_AA5 = 0; p->stateFlags1 &= ~(PLAYER_STATE1_10000000 | PLAYER_STATE1_20000000); }
}
static void RealGo(const Real* r, const Target* t, const Bottle* b, s32 gap, s32 freeze, s32 verbose, Out* o) {
    PlayState* play = &sPlay; void* fill; s32 i, was = false; static ActorProfile link; static Camera cam;
    memset(play, 0, sizeof(*play)); memset(&gSaveContext, 0, sizeof(gSaveContext)); memset(gActorOverlayTable, 0, sizeof(gActorOverlayTable)); memset(sHeap, 0, sizeof(sHeap));
    gSegments[0] = 0x80000000; R_UPDATE_RATE = 3; sSeed = 1; sOutcome = 0; sHealth = -99; sWave = sVictim = sItem = sShotA = NULL; sBase = NULL; sR = r; sB = b; sShotY = t->y; sCodeOnBase = 0;
    memset(&C, 0, sizeof(C)); C.wave = -5; C.freeze = freeze; C.item = b->id; o->hit = o->dead = -1; o->read = o->dmg = 0;
    for (i = 0; i < NUM_CAMS; i++) play->cameraPtrs[i] = &cam;
    play->state.gfxCtx = &sGfx; Matrix_Init(&play->state);
    for (i = 0; i < ARRAY_COUNT(sOvl); i++) { ActorOverlay* e = &gActorOverlayTable[sOvl[i].id]; e->vramStart = (void*)(0x80800000 + i * 0x10000); e->vramEnd = (u8*)e->vramStart + sOvl[i].size; e->profile = sOvl[i].prof; e->allocType = sOvl[i].alloc; }
    link = sLinkProfile; link.update = Link2_Update; gActorOverlayTable[ACTOR_PLAYER].profile = &link;
    if (t->host != NULL) { memset(&gActorOverlayTable[t->id], 0, sizeof(ActorOverlay)); gActorOverlayTable[t->id].profile = t->host; }
    ZeldaArena_Init(sHeap, sizeof(sHeap)); Actor_SetMovementScale(3); /* z_play.c does this every frame: 1.5 movement steps per frame at 20 fps */ play->state.gfxCtx = &sGfx; Matrix_Init(&play->state); CollisionCheck_InitContext(play, &play->colChkCtx);
    sLink = (Player*)Actor_Spawn(&play->actorCtx, play, ACTOR_PLAYER, 0, 0, 0, 0, 0, 0, 0); sLink->transformation = PLAYER_FORM_FIERCE_DEITY;
    if (b->id == ACTOR_EN_ELF) { ActorOverlay* e = &gActorOverlayTable[ACTOR_EN_ELF]; e->loadedRamAddr = ZeldaArena_MallocR(0x4B50); e->numLoaded = 1; e->profile = (ActorProfile*)((uintptr_t)&En_Elf_Profile + ((uintptr_t)e->vramStart - (uintptr_t)e->loadedRamAddr)); }
    sVictim = Actor_Spawn(&play->actorCtx, play, t->id, t->dist, t->vy, 0, 0, 1, 0, t->params);
    if (gap) { fill = ZeldaArena_Malloc(gap); ZeldaArena_Malloc(0x20); ZeldaArena_Free(fill); }
    for (sFrame = 0; sFrame < 400 && !sOutcome; sFrame++) {
        s32 frozen;
        CollisionCheck_AT(play, &play->colChkCtx); CollisionCheck_OC(play, &play->colChkCtx); CollisionCheck_Damage(play, &play->colChkCtx); CollisionCheck_ClearContext(play, &play->colChkCtx);
        if (o->hit < 0 && sShotA != NULL && o->dead < 0) { ColliderQuad* q = (ColliderQuad*)((u8*)sShotA + r->off - 0x18); if (q->base.atFlags & AT_HIT) { o->hit = sFrame; if (freeze < 0) return; if (verbose) printf("  frame %3d  it touches the target; the target's kept address = heap+0x%X\n", sFrame - REL, (u32)(sBase + r->off - sHeap)); } }
        play->gameplayFrames++; Actor_UpdateAll(play, &play->actorCtx); DrawPass(play);
        sGfx.polyOpa.p = sDL[0]; sGfx.polyOpa.d = sDL[0] + 0x2000; sGfx.polyXlu.p = sDL[1]; sGfx.polyXlu.d = sDL[1] + 0x2000;
        if (sShotA != NULL && o->dead < 0) { if (!Alive(sShotA)) { o->dead = sFrame; if (verbose) printf("  frame %3d  it is gone from memory\n", sFrame - REL); } else if (sShotA->init == NULL && sShotA->draw != NULL) Actor_Draw(play, sShotA); }
        frozen = (sLink->stateFlags1 & PLAYER_STATE1_10000000) != 0;
        if (verbose) {
            if (sFrame == REL) printf("  frame   0  %s let go; it lives at heap+0x%X, hit data there = 0x%08X\n", r->name, (u32)(sBase - sHeap), *(u32*)(sBase + r->off));
            if (frozen && !was) printf("  frame %3d  bottle (or ocarina) starts, target frozen\n", sFrame - REL);
            if (sItem != NULL && sFrame == freeze + b->spawn) printf("  frame %3d  %s released; %s; the kept address now holds 0x%08X\n", sFrame - REL, b->name, sCodeOnBase ? "its program was loaded EXACTLY onto the old block" : (u8*)sItem == sBase ? "it lies EXACTLY on the old block" : "it landed elsewhere", *(u32*)(sBase + r->off));
            if (!frozen && was) printf("  frame %3d  action over, target runs again\n", sFrame - REL);
        }
        was = frozen;
        if (freeze >= 0 && sFrame == freeze + b->unfreeze - 1) { o->read = *(u32*)(sBase + r->off); o->dmg = sBase[r->off + 5]; o->codeOn = sCodeOnBase; }
        if (t->id == ACTOR_BG_DBLUE_WATERFALL) { if (((BgDblueWaterfall*)sVictim)->actionFunc == func_80B84AEC) sOutcome = 1; }
        else if (t->id == ACTOR_OBJ_SYOKUDAI) { if (((ObjSyokudai*)sVictim)->snuffTimer != 0) sOutcome = 1; }
        else if (t->host == NULL && (!Alive(sVictim) || sVictim->update == NULL || Flags_GetSwitch(play, SWITCH_FLAG))) sOutcome = 1;
        else if (t->id == ACTOR_OBJ_SNOWBALL && (sVictim->flags & ACTOR_FLAG_UPDATE_CULLING_DISABLED)) sOutcome = 1;
        if (sOutcome && verbose) printf("  frame %3d  RESULT: %s\n", sFrame - REL, t->name);
    }
    if (!sOutcome && verbose) printf("  nothing happened\n");
}
/* One run without a bottle finds the frame of the hit, a second run starts the bottle on that frame. */
static void RealTry(const Real* r, const Target* t, const Bottle* b, s32 gap, s32 verbose, Out* o) {
    s32 i; ActorProfile* old[ARRAY_COUNT(sOvl)];
    for (i = 0; i < ARRAY_COUNT(sOvl); i++) { old[i] = sOvl[i].prof; if (b->id != ACTOR_OBJ_AQUA && b->id != ACTOR_EN_ELF && b->id != ACTOR_EN_TORCH2 && sOvl[i].id == b->id) { sBlank[i] = *sOvl[i].prof; sBlank[i].init = BlankInit; sBlank[i].update = NoUpdate; sBlank[i].destroy = NULL; sOvl[i].prof = &sBlank[i]; } }
    signal(11, OnCrash); signal(10, OnCrash);
    if (__sigsetjmp(sJmp, 1)) { o->res = "n/a"; o->read = 0xDEAD; }
    else { RealGo(r, t, b, gap, -1, false, o); i = o->hit; if (i < 0) o->res = "miss"; else { RealGo(r, t, b, gap, i, verbose, o); o->res = sOutcome ? "YES" : "."; } }
    for (i = 0; i < ARRAY_COUNT(sOvl); i++) sOvl[i].prof = old[i];
}
static const Target sTargets[] = {
    { "Great Bay waterfall freezes", ACTOR_BG_DBLUE_WATERFALL, &Bg_Dblue_Waterfall_Profile, 0, 100, 40, 150 }, { "Great Bay waterfall thaws", ACTOR_BG_DBLUE_WATERFALL, &Bg_Dblue_Waterfall_Profile, 0x100, 100, 40, 150 },
    { "torch lights", ACTOR_OBJ_SYOKUDAI, NULL, 0x207F, 100, 60 }, { "fallen Igos knight dies", ACTOR_EN_KNIGHT, &sHostKnight, 0, 100, 40 }, { "bronze boulder breaks", ACTOR_OBJ_HAMISHI, NULL, SWITCH_FLAG, 100, 40 },
    { "large snowball breaks", ACTOR_OBJ_SNOWBALL, NULL, SWITCH_FLAG, 100, 40 }, { "ordinary boulder breaks", ACTOR_OBJ_BOMBIWA, NULL, SWITCH_FLAG, 100, 40 }, { "giant boulder breaks", ACTOR_OBJ_HUGEBOMBIWA, NULL, SWITCH_FLAG, 150, 40 } };
static void RealPart(void) {
    s32 r, b, t, i; Out o; const Bottle* fish = &sBottles[2]; const Bottle* bugs = &sBottles[3];
    printf("\nL. the real arrow, bubble and fin; frames count from the moment of release\n\nL1. plain arrow + bottled fish at an unlit torch, end of heap\n"); RealTry(&sReal[0], &sTargets[2], fish, 0, true, &o);
    printf("\nL2. control: same arrow, bottle action, nothing released\n"); RealTry(&sReal[0], &sTargets[2], &sBottles[0], 0, true, &o);
    printf("\nL2b. Deku bubble + bottled fish at a flowing Great Bay waterfall\n"); RealTry(&sReal[1], &sTargets[0], fish, 0, true, &o);
    printf("\nL2c. plain arrow at the same waterfall (it passes through, so it stays in memory)\n"); RealTry(&sReal[0], &sTargets[0], fish, 0, true, &o);
    printf("\nL2d. plain arrow + bugs at a fallen Igos knight\n"); RealTry(&sReal[0], &sTargets[3], bugs, 0, true, &o);
    printf("\nL3. Zora fin + fish at the same waterfall\n"); RealTry(&sReal[2], &sTargets[0], fish, 0, true, &o); printf("  fin gone during the bottle action: %s\n", o.dead >= 0 && o.dead < o.hit + 120 ? "yes" : "no, it hangs in the air");
    for (r = 0; r < 2; r++) {
        printf("\nL4. %s, end of heap\n  %-28s", sReal[r].name, "released"); for (b = 0; b < ARRAY_COUNT(sBottles); b++) printf("%-10s", sBottles[b].name);
        printf("\n  %-28s", "target reads"); for (b = 0; b < ARRAY_COUNT(sBottles); b++) { RealTry(&sReal[r], &sTargets[3], &sBottles[b], 0, false, &o); printf("%08X  ", o.read); }
        for (t = 0; t < ARRAY_COUNT(sTargets); t++) { printf("\n  %-28s", sTargets[t].name); for (b = 0; b < ARRAY_COUNT(sBottles); b++) { RealTry(&sReal[r], &sTargets[t], &sBottles[b], 0, false, &o); printf("%-10s", o.res); } }
        printf("\n");
    }
    printf("\nL5. size of the free gap the arrow was created in\n  %-10s%-22s%-22s%-22s%-22s%s\n", "gap", "waterfall + fish", "torch + fish", "knight + bugs", "bronze + bugs", "waterfall + Elegy 2nd");
    { static const s32 G[] = { 0x280, 0x400, 0x4B0, 0x510, 0x520, 0x800, 0x1000, 0x2000, 0x28B0, 0x28C0, 0x3000, 0x37E0, 0x37F0, 0x5000, 0 };
      for (i = 0; i < ARRAY_COUNT(G); i++) { printf("  0x%-8X", G[i]); RealTry(&sReal[1], &sTargets[0], fish, G[i], false, &o); printf("%-22s", o.res); RealTry(&sReal[0], &sTargets[2], fish, G[i], false, &o); printf("%-22s", o.res);
        RealTry(&sReal[0], &sTargets[3], bugs, G[i], false, &o); printf("%-22s", o.res); RealTry(&sReal[0], &sTargets[4], bugs, G[i], false, &o); printf("%-22s", o.res); RealTry(&sReal[1], &sTargets[0], &sBottles[9], G[i], false, &o); printf("%s\n", o.res); } }
    printf("\nL6. distance: frame of the hit after release, result with fish (arrow at a torch, bubble at a waterfall)\n ");
    for (r = 0; r < 2; r++) { printf(" %s:", sReal[r].name); for (i = 40; i <= 700; i += 60) { Target w = sTargets[r ? 0 : 2]; w.dist = i; RealTry(&sReal[r], &w, fish, 0, false, &o); if (o.hit >= 0) printf(" %d:f%d %s", i, o.hit - REL, o.res); else printf(" %d:miss", i); } printf("\n "); }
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
    if (argc > 4) { signal(11, 0); Order(); return 0; }
    if (argc > 3) { u32 r, d; signal(11, 0); CrossRun(ACTOR_BOSS_03, &sHostGyorg, 0, &sShots[1], &sContents[1], 1, &r, &d); return 0; }
    if (argc > 2) { u32 r, d; sTrace = 1; Cross(ACTOR_EN_KNIGHT, &sHostKnight, 0, &sShots[1], &sContents[2], 0, &r, &d); return 0; }
    if (argc > 1 && argv[1][0] == 'r') { RealPart(); return 0; }
    if (argc > 1) { Matrix(); return 0; }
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
      for (i = 0; i < ARRAY_COUNT(H); i++) { c = water; c.verbose = false; c.hole = H[i]; r = Run(c); printf("  %-12s 0x%-5X %-24s victim read 0x%08X  giant: %-7s", H[i] ? "hole" : "end of heap", H[i], Where(), sRead, r >= 0 ? "BREAKS" : "no");
        c.victim = ACTOR_OBJ_HAMISHI; c.dist = 90.0f; r = Run(c); printf(" bronze: %-7s", r >= 0 ? "BREAKS" : "no");
        c.victim = ACTOR_OBJ_BOMBIWA; r = Run(c); printf(" ordinary: %s\n", r >= 0 ? "BREAKS" : "no"); } }
    printf("\nG. other victims, spin + water, 0x300 hole\n");
    for (i = 0; i < ARRAY_COUNT(V); i++) { c = water; c.verbose = false; c.victim = V[i].id; c.victimParams = V[i].params; c.dist = V[i].dist; r = Run(c); printf("  %-42s %s", V[i].name, r >= 0 ? "BREAKS" : "no");
        c.item = -1; r = Run(c); printf("   (nothing poured: %s)\n", r >= 0 ? "BREAKS" : "no"); }
    printf("\nH. giant boulder, spin + released fairy (frame 37), end of heap / 0x300 hole\n");
    c = water; c.item = ACTOR_EN_ELF; c.itemParams = 1; c.spawn = 37; c.unfreeze = 131; c.hole = 0; Run(c); c.hole = 0x300; Run(c);
    printf("\nJ. fallen Igos knight, the real spin wave + water, end of heap: distance -> bottle frames 14/15 that kill it (sword hits not modelled)\n  ");
    sKnightHost = &sHostKnight; c = water; c.verbose = false; c.hole = 0; c.victim = ACTOR_EN_KNIGHT; c.victimParams = 0;
    { s32 d; for (d = 60; d <= 104; d += 2) { s32 a14, a15; c.dist = d; c.freeze = 14; a14 = Run(c) >= 0; c.freeze = 15; a15 = Run(c) >= 0; printf("%d:%s%s ", d, a14 ? "14" : "-", a15 ? "15" : "-"); } }
    printf("\n  any bottle frame 1-15 at distance 70: "); c.dist = 70.0f; for (i = 1; i <= 15; i++) { c.freeze = i; if (Run(c) >= 0) printf("%d ", i); }
    printf("\n\nI. one projectile hit, bottle action on the hit frame, then each bottle content\n"); Matrix();
    printf("\nK. which categories keep a hit through the bottle action (single hit on frame 14)\n"); Order();
    RealPart();
    return 0;
}
