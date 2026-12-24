/*
 * Lead c144-0: a Beamos killed by an explosion while Link is being hookshot-pulled to it drags Link up with its head.
 *
 * REAL game code run here, whole files, compiled unmodified from the decomp (see build.sh):
 *   z_en_vm.c (Beamos), z_arms_hook.c (hookshot tip), z_en_bom.c (bomb), z_en_bom_chu.c (Bombchu), z_player.c and
 *   z_player_lib.c (Link), z_actor.c (Actor_UpdateAll, Actor_Draw, spawn/kill, movement, background checks),
 *   z_collision_check.c (who hits whom), z_bgcheck.c (floors, walls, ceilings), z_skelanime.c, sys_matrix.c, math, qrand.
 *
 * GLUE written for this harness (not game code), all of it in this file and host.c:
 *   - runFrame(): the order of calls of Play_UpdateMain (z_play.c:986-1010, 1027) reduced to collision checks,
 *     Actor_UpdateAll, the finishing-blow freeze, the animation queue, then Actor_Draw for each drawn actor.
 *   - SYNTHETIC ROOM: flat floor, optional block with a ledge, optional ceiling. No ROM scene data is used.
 *   - SYNTHETIC BEAMOS SKELETON: the game's 10 limbs, head-root joint at headH units above the base (default 70,
 *     see leads/c144-0.md for where 70 comes from). The real skeleton is ROM data.
 *   - Model_PlayerDraw(): stands in for Player_Draw. It only places the right hand (and the hook while it is still in
 *     the hand, aimed at the target). Real hand poses are ROM data. The end point of a pull does not use the hand.
 *   - culling is forced to "in view" (the camera is not modelled).
 */
#include "global.h"
#include "overlays/actors/ovl_En_Vm/z_en_vm.h"
#include "overlays/actors/ovl_Arms_Hook/z_arms_hook.h"
#include "overlays/actors/ovl_En_Bom/z_en_bom.h"
#include "overlays/actors/ovl_En_Bom_Chu/z_en_bom_chu.h"
#include "assets/objects/gameplay_keep/gameplay_keep.h"

extern int host_printf(const char* fmt, ...);
extern void* host_calloc(unsigned n);
extern void host_free(void* p);
extern double host_arg(int argc, char** argv, const char* key, double dflt);
extern void host_stub_report(void);

/* real functions called directly */
void Player_Init(Actor* thisx, PlayState* play);
void Player_Destroy(Actor* thisx, PlayState* play);
void Player_Update(Actor* thisx, PlayState* play);
void Player_InitItemAction(PlayState* play, Player* this, PlayerItemAction itemAction);
bool func_80831194(PlayState* play, Player* this); /* the real "let go of the hook" step, z_player.c:4284 */
void Player_Action_HookshotFly(Player* this, PlayState* play);
void Player_Action_25(Player* this, PlayState* play);
void Player_Action_Idle(Player* this, PlayState* play);
s32 Player_UpperAction_8(Player* this, PlayState* play);
void Player_SetUpperAction(PlayState* play, Player* this, PlayerUpperActionFunc f);
void ArmsHook_Shoot(ArmsHook* this, PlayState* play);
void func_808CCCF0(EnVm* this, PlayState* play); /* Beamos death flight */
void Actor_Draw(PlayState* play, Actor* actor);
extern ActorProfile En_Vm_Profile, Arms_Hook_Profile, En_Bom_Profile, En_Bom_Chu_Profile;

/* ---------------------------------------------------------------- data and services owned by parts not built */
static RegEditor sRegs;
RegEditor* gRegEditor = &sRegs;
uintptr_t gSegments[NUM_SEGMENTS];
f32 gFramerateDivisorHalf = 1.5f;
f32 gFramerateDivisorThird = 1.0f;
ActorOverlay gActorOverlayTable[ACTOR_ID_MAX];
static u8 sObjectSpace[64];
static Lights sLights;
static u8 sEffect[4096];

s32 Object_GetSlot(ObjectContext* o, s16 id) { return 0; }
s32 Object_IsLoaded(ObjectContext* o, s32 slot) { return true; }
void* ZeldaArena_Malloc(size_t n) { return host_calloc(n); }
void* ZeldaArena_MallocR(size_t n) { return host_calloc(n); }
void ZeldaArena_Free(void* p) { host_free(p); }
void* THA_AllocTailAlign(TwoHeadArena* t, size_t n, uintptr_t mask) { return host_calloc(n + 16); }
void* THA_AllocTailAlign16(TwoHeadArena* t, size_t n) { return host_calloc(n + 16); }
Camera* Play_GetCamera(PlayState* play, s16 id) { return &play->mainCamera; }
s16 CutsceneManager_GetCurrentCsId(void) { return CS_ID_NONE; }
s16 Play_GetOriginalSceneId(s16 id) { return id; }
Lights* LightContext_NewLights(LightContext* l, GraphicsContext* g) { return &sLights; }
void* Effect_GetByIndex(s32 i) { return sEffect; }
/* GLUE: stands in for loading one frame of a Link animation from the ROM. Every frame is the neutral pose: root at the
 * skeleton's own base offset, all limbs straight. So poses never add false root movement to Link's position. */
extern Vec3s sPlayerSkeletonBaseTransl; /* real, z_player.c:11007 */
s32 DmaMgr_RequestAsync(DmaRequest* req, void* vram, uintptr_t vrom, size_t size, UNK_TYPE4 unused, OSMesgQueue* queue,
                        OSMesg msg) {
    bzero(vram, size);
    *(Vec3s*)vram = sPlayerSkeletonBaseTransl;
    return 0;
}
s16 Camera_GetInputDirYaw(Camera* camera) { return -0x8000; } /* camera behind Link, looking at the Beamos */
u8 Item_CheckObtainability(u8 item) { return ITEM_NONE; }
s32 Inventory_GetBtnBItem(PlayState* play) { return ITEM_NONE; } /* nothing on B */
f32 sqrtf(f32 x) { return __builtin_sqrtf(x); }

/* ---------------------------------------------------------------- synthetic Beamos skeleton and animation */
#define DL_DUMMY ((Gfx*)sObjectSpace)
StandardLimb gBeamosRootLimb = { { 0, 0, 0 }, 1, LIMB_DONE, NULL };
StandardLimb gBeamosHeadRootLimb = { { 0, 5000, 0 }, 2, 9, NULL };
StandardLimb gBeamosTopEyelidRootLimb = { { 0, 0, 0 }, 3, 5, NULL };
StandardLimb gBeamosTopEyelidWrapperLimb = { { 0, 0, 0 }, 4, LIMB_DONE, NULL };
StandardLimb gBeamosTopEyelidLimb = { { 0, 0, 0 }, LIMB_DONE, LIMB_DONE, NULL };
StandardLimb gBeamosBottomEyelidRootLimb = { { 0, 0, 0 }, 6, 8, NULL };
StandardLimb gBeamosBottomEyelidWrapperLimb = { { 0, 0, 0 }, 7, LIMB_DONE, NULL };
StandardLimb gBeamosBottomEyelidLimb = { { 0, 0, 0 }, LIMB_DONE, LIMB_DONE, NULL };
StandardLimb gBeamosEyeLimb = { { 0, 0, 0 }, LIMB_DONE, LIMB_DONE, NULL };
StandardLimb gBeamosBodyLimb = { { 0, 0, 0 }, LIMB_DONE, LIMB_DONE, NULL };
static void* sBeamosLimbs[] = {
    &gBeamosRootLimb,       &gBeamosHeadRootLimb,         &gBeamosTopEyelidRootLimb,       &gBeamosTopEyelidWrapperLimb,
    &gBeamosTopEyelidLimb,  &gBeamosBottomEyelidRootLimb, &gBeamosBottomEyelidWrapperLimb, &gBeamosBottomEyelidLimb,
    &gBeamosEyeLimb,        &gBeamosBodyLimb,
};
SkeletonHeader gBeamosSkel = { sBeamosLimbs, 10 };
static s16 sZeroFrames[4];
static JointIndex sZeroJoints[16];
AnimationHeader gBeamosAnim = { { 8 }, sZeroFrames, sZeroJoints, 1 };

/* minimal Link skeleton header (limb count only; poses are ROM data, Link is not drawn by game code here) */
static StandardLimb sLinkLimb = { { 0, 0, 0 }, LIMB_DONE, LIMB_DONE, NULL };
static void* sLinkLimbs[32];

/* ---------------------------------------------------------------- synthetic room */
static Vec3s sVtx[64];
static CollisionPoly sPoly[64];
static SurfaceType sSurf[1];
static CollisionHeader sHeader;
static int sNumV, sNumP;

static int V(int x, int y, int z) {
    sVtx[sNumV].x = x; sVtx[sNumV].y = y; sVtx[sNumV].z = z;
    return sNumV++;
}
static void tri(int a, int b, int c) {
    CollisionPoly* p = &sPoly[sNumP++];
    double ax = sVtx[a].x, ay = sVtx[a].y, az = sVtx[a].z;
    double ux = sVtx[b].x - ax, uy = sVtx[b].y - ay, uz = sVtx[b].z - az;
    double vx = sVtx[c].x - ax, vy = sVtx[c].y - ay, vz = sVtx[c].z - az;
    double nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
    double l = __builtin_sqrt(nx * nx + ny * ny + nz * nz), d;

    nx /= l; ny /= l; nz /= l;
    d = -(nx * ax + ny * ay + nz * az);
    p->flags_vIA = a; p->flags_vIB = b; p->vIC = c;
    p->normal.x = (s16)(nx * 32767.0); p->normal.y = (s16)(ny * 32767.0); p->normal.z = (s16)(nz * 32767.0);
    p->dist = (s16)(d < 0 ? d - 0.5 : d + 0.5);
}
static void quad(int a, int b, int c, int d) { tri(a, b, c); tri(a, c, d); }
/* floor patch facing up, ceiling patch facing down, wall patch facing +z / -z */
static void floorAt(int x0, int x1, int z0, int z1, int y) { quad(V(x0, y, z0), V(x0, y, z1), V(x1, y, z1), V(x1, y, z0)); }
static void ceilAt(int x0, int x1, int z0, int z1, int y) { quad(V(x0, y, z0), V(x1, y, z0), V(x1, y, z1), V(x0, y, z1)); }
static void wallPosZ(int x0, int x1, int y0, int y1, int z) { quad(V(x0, y0, z), V(x1, y0, z), V(x1, y1, z), V(x0, y1, z)); }

/* ---------------------------------------------------------------- run state */
static PlayState* play;
static Player* link;
static EnVm* beamos;
static ArmsHook* hook;
static GraphicsContext sGfxCtx;
static Gfx* sGfxBuf[4];
#define GFXN 0x4000
static Vec3f sAim; /* where the hook is aimed while in the hand */
static f32 sHandUp = 30.0f, sHandFwd = 15.0f;

/* GLUE: hand position and, while the hook is still held, its position and direction (z_player_lib.c:3845-3863) */
static void Model_PlayerDraw(Actor* thisx, PlayState* p) {
    Player* pl = (Player*)thisx;

    thisx->focus.pos = thisx->world.pos; /* Link's eyes, which lock-on looks from; 40 units up is a stand-in */
    thisx->focus.pos.y += 40.0f;
    pl->rightHandWorld.pos.x = thisx->world.pos.x + Math_SinS(thisx->shape.rot.y) * sHandFwd;
    pl->rightHandWorld.pos.y = thisx->world.pos.y + sHandUp;
    pl->rightHandWorld.pos.z = thisx->world.pos.z + Math_CosS(thisx->shape.rot.y) * sHandFwd;
    if ((pl->heldActor != NULL) && (pl->heldActor->id == ACTOR_ARMS_HOOK)) {
        Actor* h = pl->heldActor;

        h->world.pos = pl->rightHandWorld.pos;
        h->world.rot.x = Math_Vec3f_Pitch(&h->world.pos, &sAim);
        h->world.rot.y = Math_Vec3f_Yaw(&h->world.pos, &sAim);
        h->world.rot.z = 0;
        h->shape.rot = h->world.rot;
    }
}

ActorProfile Player_Profile = { ACTOR_PLAYER, ACTORCAT_PLAYER,
    ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_FRIENDLY | ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED |
        ACTOR_FLAG_UPDATE_DURING_SOARING_AND_SOT_CS | ACTOR_FLAG_UPDATE_DURING_OCARINA | ACTOR_FLAG_CAN_PRESS_SWITCHES |
        ACTOR_FLAG_MINIMAP_ICON_ENABLED, /* z_player_call.c:4-7 */
    GAMEPLAY_KEEP, sizeof(Player), Player_Init, Player_Destroy, Player_Update, Model_PlayerDraw };

static void drawAll(void) {
    int c;
    Actor* a;

    sGfxCtx.polyOpa.p = sGfxBuf[0]; sGfxCtx.polyOpa.d = sGfxBuf[0] + GFXN;
    sGfxCtx.polyXlu.p = sGfxBuf[1]; sGfxCtx.polyXlu.d = sGfxBuf[1] + GFXN;
    sGfxCtx.overlay.p = sGfxBuf[2]; sGfxCtx.overlay.d = sGfxBuf[2] + GFXN;
    for (c = 0; c < ACTORCAT_MAX; c++) {
        for (a = play->actorCtx.actorLists[c].first; a != NULL; a = a->next) {
            a->flags |= ACTOR_FLAG_INSIDE_CULLING_VOLUME; /* GLUE: camera not modelled */
            a->isDrawn = false;
            if ((a->init == NULL) && (a->draw != NULL)) {
                a->shape.shadowDraw = NULL; /* shadows need lights and textures; no effect on positions */
                Actor_Draw(play, a);        /* real */
            }
        }
    }
}

static int sFrame, sActorFrames;
/* GLUE: Play_UpdateMain, z_play.c:983-1027, reduced to the calls that move or hit actors */
static void runFrame(void) {
    AnimTaskQueue_Reset(&play->animTaskQueue);
    play->gameplayFrames++;
    if ((play->actorCtx.freezeFlashTimer != 0) && (play->actorCtx.freezeFlashTimer-- < 5)) {
        /* the game stands still for these frames */
    } else {
        CollisionCheck_AT(play, &play->colChkCtx);
        CollisionCheck_OC(play, &play->colChkCtx);
        CollisionCheck_Damage(play, &play->colChkCtx);
        CollisionCheck_ClearContext(play, &play->colChkCtx);
        Actor_UpdateAll(play, &play->actorCtx);
        sActorFrames++;
    }
    AnimTaskQueue_Update(play, &play->animTaskQueue);
    drawAll();
    sFrame++;
}

static Actor* findId(int cat, int id) {
    Actor* a;
    for (a = play->actorCtx.actorLists[cat].first; a != NULL; a = a->next)
        if (a->id == id) return a;
    return NULL;
}

static const char* linkState(void) {
    if (link->actionFunc == Player_Action_HookshotFly) return "PULLED";
    if (link->actionFunc == Player_Action_25) return "falling";
    if (link->stateFlags1 & PLAYER_STATE1_2000) return "HANGING";
    if (link->actor.bgCheckFlags & BGCHECKFLAG_GROUND) return "ground";
    return "other";
}

typedef struct {
    f32 dist, headH, aimH, bombX, bombZ, blockTop, blockZ, ceilY, upperFloor, baseY;
    int shoot, kind, verbose, frames, seed, stickFwd;
    int pad, fB, fA, fC, fC2, hold, back; /* pad=1: everything is done with buttons (see runPad) */
} Cfg;
typedef struct {
    int attach, die, arrive, died, detachedBySelf;
    f32 anchor0, peakHook, releaseY, releaseX, releaseZ, peakLink, restY, restZ;
    f32 pullStep, pullUp, afterStep, relSpeedXZ, relVelY; /* units per game update */
    int crushed; /* game set BGCHECKFLAG_CRUSHED on Link at least once */
    const char* rest;
} Out;

static void setup(const Cfg* c) {
    Input* in;
    int i;

    play = host_calloc(sizeof(PlayState));
    bzero(&gSaveContext, sizeof(gSaveContext));
    bzero(&sGfxCtx, sizeof(sGfxCtx));
    for (i = 0; i < 4; i++) if (sGfxBuf[i] == NULL) sGfxBuf[i] = host_calloc((GFXN + 64) * sizeof(Gfx));
    for (i = 0; i < NUM_SEGMENTS; i++) gSegments[i] = (uintptr_t)(i << 24) - K0BASE; /* native pointers map to themselves */
    play->state.gfxCtx = &sGfxCtx;
    Matrix_Init(&play->state); /* real */
    play->state.framerateDivisor = 3; /* 20 fps, the normal rate */
    Actor_SetMovementScale(play->state.framerateDivisor);
    R_UPDATE_RATE = 3;
    for (i = 0; i < ARRAY_COUNT(play->objectCtx.slots); i++) play->objectCtx.slots[i].segment = sObjectSpace;
    for (i = 0; i < ARRAY_COUNT(play->playerCsIds); i++) play->playerCsIds[i] = CS_ID_NONE;
    for (i = 0; i < NUM_CAMS; i++) play->cameraPtrs[i] = &play->mainCamera;
    play->roomCtx.curRoom.num = 0;
    play->roomCtx.prevRoom.num = -1;
    gSaveContext.save.playerForm = PLAYER_FORM_HUMAN;
    gSaveContext.save.saveInfo.playerData.health = 0x30;
    gSaveContext.save.saveInfo.playerData.healthCapacity = 0x30;
    for (i = 0; i < ARRAY_COUNT(gSaveContext.save.saveInfo.equips.buttonItems[0]); i++)
        gSaveContext.save.saveInfo.equips.buttonItems[0][i] = ITEM_NONE;
    gSaveContext.save.saveInfo.equips.buttonItems[0][EQUIP_SLOT_C_LEFT] = ITEM_HOOKSHOT;
    gSaveContext.save.saveInfo.equips.cButtonSlots[0][EQUIP_SLOT_C_LEFT] = SLOT_HOOKSHOT;
    gSaveContext.save.saveInfo.inventory.items[SLOT_HOOKSHOT] = ITEM_HOOKSHOT;

    for (i = 0; i < ARRAY_COUNT(sLinkLimbs); i++) sLinkLimbs[i] = &sLinkLimb;
    for (i = 0; i < PLAYER_FORM_MAX; i++) {
        gPlayerSkeletons[i]->sh.segment = sLinkLimbs;
        gPlayerSkeletons[i]->sh.limbCount = PLAYER_LIMB_MAX - 1;
        gPlayerSkeletons[i]->dListCount = 18;
    }
    gBeamosHeadRootLimb.jointPos.y = (s16)(c->headH / 0.014f + 0.5f);

    gActorOverlayTable[ACTOR_PLAYER].profile = &Player_Profile;
    gActorOverlayTable[ACTOR_EN_VM].profile = &En_Vm_Profile;
    gActorOverlayTable[ACTOR_ARMS_HOOK].profile = &Arms_Hook_Profile;
    gActorOverlayTable[ACTOR_EN_BOM].profile = &En_Bom_Profile;
    gActorOverlayTable[ACTOR_EN_BOM_CHU].profile = &En_Bom_Chu_Profile;

    /* room: Beamos at the origin, Link on the +z side looking at it (towards -z) */
    sNumV = sNumP = 0;
    floorAt(-1500, 1500, -1500, 1500, 0);
    if (c->baseY > 0) { /* the Beamos stands on a block this high */
        floorAt(-60, 60, -60, 60, c->baseY);
        wallPosZ(-60, 60, 0, c->baseY, 60);
    }
    if (c->blockTop > 0) { /* a ledge behind the Beamos: wall face at z = blockZ, top at blockTop */
        wallPosZ(-400, 400, 0, c->blockTop, c->blockZ);
        floorAt(-400, 400, -900, c->blockZ, c->blockTop);
    }
    if (c->ceilY > 0) {
        ceilAt(-1500, 1500, -1500, 1500, c->ceilY);
        if (c->upperFloor > 0) floorAt(-1500, 1500, -1500, 1500, c->ceilY + c->upperFloor);
    }
    bzero(&sHeader, sizeof(sHeader));
    sHeader.minBounds.x = sHeader.minBounds.z = -1500; sHeader.minBounds.y = -200;
    sHeader.maxBounds.x = sHeader.maxBounds.z = 1500; sHeader.maxBounds.y = 1200;
    sHeader.numVertices = sNumV; sHeader.vtxList = sVtx;
    sHeader.numPolygons = sNumP; sHeader.polyList = sPoly;
    sHeader.surfaceTypeList = sSurf;
    BgCheck_Allocate(&play->colCtx, play, &sHeader);                 /* real */
    CollisionCheck_InitContext(play, &play->colChkCtx);              /* real */
    in = CONTROLLER1(&play->state);
    bzero(in, sizeof(Input));
    Rand_Seed(c->seed);
}

static Out run(const Cfg* c) {
    Out o;
    Actor* bomb = NULL;
    int f, fired = 0, wasPulled = 0;

    bzero(&o, sizeof(o));
    o.attach = o.die = o.arrive = -1;
    o.rest = "?";
    setup(c);
    beamos = (EnVm*)Actor_Spawn(&play->actorCtx, play, ACTOR_EN_VM, 0.0f, c->baseY, 0.0f, 0, 0, 0, 0);
    link = (Player*)Actor_Spawn(&play->actorCtx, play, ACTOR_PLAYER, 0.0f, 0.0f, c->dist, 0, -0x8000, 0,
                                PLAYER_PARAMS(0xFF, PLAYER_START_MODE_D));
    sAim.x = 0.0f; sAim.y = c->baseY + c->aimH; sAim.z = 0.0f;
    drawAll();
    sFrame = sActorFrames = 0;
    for (f = 0; f < 40; f++) runFrame(); /* settle: Link ignores items and Z for about 20 frames after appearing */

    /* Link has the hookshot out: real item code spawns the tip as a child actor and holds it */
    link->heldItemId = ITEM_HOOKSHOT;
    link->nextModelGroup = Player_ActionToModelGroup(link, PLAYER_IA_HOOKSHOT);
    Player_InitItemAction(play, link, PLAYER_IA_HOOKSHOT);
    Player_SetUpperAction(play, link, Player_UpperAction_8);
    hook = (ArmsHook*)link->heldActor;
    runFrame();

    if (c->kind == 1) { /* a normal bomb, released at frame 0 beside the Beamos, real 70-frame fuse */
        bomb = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_BOM, c->bombX, c->baseY, c->bombZ, 0, 0, 0, BOMB_TYPE_BODY);
    } else if (c->kind == 2) { /* a Bombchu, released from where Link stands, runs to the Beamos by itself */
        bomb = Actor_SpawnAsChild(&play->actorCtx, &link->actor, play, ACTOR_EN_BOM_CHU, link->actor.world.pos.x, 0.0f,
                                  link->actor.world.pos.z, 0, link->actor.shape.rot.y, 0, 0);
        bomb->parent = NULL; /* let go of it, as Player does */
        link->actor.child = &hook->actor;
    }
    sFrame = sActorFrames = 0;
    if (c->verbose)
        host_printf("frame | Link y    z       state    | hook y     z      | Beamos y  vel.y | notes\n");
    for (f = 0; f < c->frames; f++) {
        const char* note = "";
        int hooked0 = (hook != NULL) && (hook->attachedActor != NULL);
        int flying0 = beamos && (beamos->actionFunc == func_808CCCF0);
        Vec3f before = link->actor.world.pos;
        f32 step;

        if (!fired && (sActorFrames == c->shoot)) {
            func_80831194(play, link); /* real: lets go of the hook, which then flies on its own */
            fired = 1;
            note = "hook fired";
        }
        CONTROLLER1(&play->state)->rel.stick_y = CONTROLLER1(&play->state)->cur.stick_y = (c->stickFwd && wasPulled) ? 60 : 0; /* only once the pull has begun */
        runFrame();
        if (beamos && !findId(ACTORCAT_ENEMY, ACTOR_EN_VM)) beamos = NULL;
        if (hook && !findId(ACTORCAT_ITEMACTION, ACTOR_ARMS_HOOK)) hook = NULL;
        if (!hooked0 && hook && hook->attachedActor) { note = "HOOK ATTACHED"; o.attach = sActorFrames; o.anchor0 = hook->actor.world.pos.y; }
        if (!flying0 && beamos && beamos->actionFunc == func_808CCCF0) { note = "BEAMOS KILLED"; o.die = sActorFrames; o.died = 1; }
        if (hooked0 && hook && !hook->attachedActor) note = "hook let go of the Beamos";
        if (wasPulled && (link->actionFunc != Player_Action_HookshotFly) && (o.arrive < 0)) {
            note = "LINK RELEASED";
            o.arrive = sActorFrames;
            o.relSpeedXZ = link->speedXZ; o.relVelY = link->actor.velocity.y;
            o.releaseX = link->actor.world.pos.x; o.releaseY = link->actor.world.pos.y; o.releaseZ = link->actor.world.pos.z;
        }
        if (link->actor.bgCheckFlags & BGCHECKFLAG_CRUSHED) o.crushed = 1;
        step = Math_Vec3f_DistXYZ(&before, &link->actor.world.pos);
        if (link->actionFunc == Player_Action_HookshotFly) {
            wasPulled = 1;
            if (step > o.pullStep) o.pullStep = step;
            if (link->actor.world.pos.y - before.y > o.pullUp) o.pullUp = link->actor.world.pos.y - before.y;
        } else if ((o.arrive >= 0) && (sActorFrames > o.arrive) && (sActorFrames <= o.arrive + 6)) {
            step = Math_Vec3f_DistXZ(&before, &link->actor.world.pos);
            if (step > o.afterStep) o.afterStep = step;
        }
        if (link->actor.world.pos.y > o.peakLink) o.peakLink = link->actor.world.pos.y;
        if (hook && wasPulled && (o.arrive < 0) && (hook->actor.world.pos.y > o.peakHook)) o.peakHook = hook->actor.world.pos.y;
        if (c->verbose && fired)
            host_printf("%5d | %7.1f %7.1f %-8s | %7.1f %7.1f %s | %7.1f %6.1f  | %s\n", sActorFrames, link->actor.world.pos.y,
                        link->actor.world.pos.z, linkState(), hook ? hook->actor.world.pos.y : 0.0f,
                        hook ? hook->actor.world.pos.z : 0.0f, (hook && hook->attachedActor) ? "on" : "  ",
                        beamos ? beamos->actor.world.pos.y : -1.0f, beamos ? beamos->actor.velocity.y : 0.0f, note);
        if ((o.arrive >= 0) && (sActorFrames > o.arrive + 3) &&
            ((link->actor.bgCheckFlags & BGCHECKFLAG_GROUND) || (link->stateFlags1 & PLAYER_STATE1_2000)))
            break;
    }
    o.rest = linkState();
    o.restY = link->actor.world.pos.y;
    o.restZ = link->actor.world.pos.z;
    return o;
}

/* Same scene, but Link does everything through controller 1, read by the game's own Player_Update:
 *   from frame 3 Z held: the game's own targeting code locks on to the Beamos (it must be within 350 units then)
 *   from frame 8 stick pulled back for `back` frames: Link walks backwards, still locked on
 *   frame fB     C-right (Bombchu) tapped
 *   frame fA     A tapped (set the Bombchu down)
 *   frame fC     C-left (Hookshot) tapped: takes it out and aims
 *   frame fC2    C-left pressed again and held for `hold` frames; letting go fires it
 * GLUE that remains: the aim (Model_PlayerDraw points the held hook at the target, as lock-on would) and a plain camera
 * 200 units behind Link looking at the Beamos, needed because lock-on only considers what is on screen. */
static int held(const Cfg* c, int f) {
    int b = (f >= 3) ? BTN_Z : 0;
    if (f == c->fB) b |= BTN_CRIGHT;
    if (f == c->fA) b |= BTN_A;
    if (f == c->fC) b |= BTN_CLEFT;
    if ((f >= c->fC2) && (f < c->fC2 + c->hold)) b |= BTN_CLEFT;
    return b;
}
static void runPad(const Cfg* c) {
    Input* in;
    Actor* chu = NULL;
    int f, prev = 0, tChu = -1, tRoll = -1, tDraw = -1, tFire = -1, tAttach = -1, tKill = -1, tEnd = -1, pulled = 0;
    f32 relY = 0, peak = 0, zFire = 0;
    int locked = 0;

    setup(c);
    gSaveContext.save.saveInfo.equips.buttonItems[0][EQUIP_SLOT_C_RIGHT] = ITEM_BOMBCHU;
    gSaveContext.save.saveInfo.equips.cButtonSlots[0][EQUIP_SLOT_C_RIGHT] = SLOT_BOMBCHU;
    gSaveContext.save.saveInfo.inventory.items[SLOT_BOMBCHU] = ITEM_BOMBCHU;
    gSaveContext.save.saveInfo.inventory.ammo[SLOT_BOMBCHU] = 10;
    in = CONTROLLER1(&play->state);
    beamos = (EnVm*)Actor_Spawn(&play->actorCtx, play, ACTOR_EN_VM, 0.0f, c->baseY, 0.0f, 0, 0, 0, 0);
    link = (Player*)Actor_Spawn(&play->actorCtx, play, ACTOR_PLAYER, 0.0f, 0.0f, c->dist, 0, -0x8000, 0,
                                PLAYER_PARAMS(0xFF, PLAYER_START_MODE_D));
    sAim.x = 0.0f; sAim.y = c->baseY + c->aimH; sAim.z = 0.0f;
    drawAll();
    for (f = 0; f < 40; f++) runFrame(); /* as in run() */
    sActorFrames = 0;
    for (f = 0; f < c->frames; f++) {
        int now = held(c, sActorFrames);

        MtxF* v = &play->viewProjectionMtxF;

        bzero(v, sizeof(MtxF));
        v->xx = 1.0f; v->yy = 1.0f; v->yw = -60.0f;
        v->zz = v->wz = -1.0f; v->zw = v->ww = link->actor.world.pos.z + 200.0f;
        in->rel.stick_y = in->cur.stick_y = ((sActorFrames >= 8) && (sActorFrames < 8 + c->back)) ? -60 : 0;
        in->cur.button = now;
        in->press.button = now & ~prev;
        prev = now;
        runFrame();
        if (!chu && (chu = findId(ACTORCAT_EXPLOSIVES, ACTOR_EN_BOM_CHU))) tChu = sActorFrames;
        if (chu && !findId(ACTORCAT_EXPLOSIVES, ACTOR_EN_BOM_CHU) && (tKill < 0) && (tRoll >= 0)) { /* it blew up */ }
        if (chu && (tRoll < 0) && (chu->parent == NULL) && findId(ACTORCAT_EXPLOSIVES, ACTOR_EN_BOM_CHU)) tRoll = sActorFrames;
        hook = (ArmsHook*)findId(ACTORCAT_ITEMACTION, ACTOR_ARMS_HOOK);
        if (hook && (tDraw < 0)) tDraw = sActorFrames;
        if (hook && (tFire < 0) && (hook->actionFunc == ArmsHook_Shoot)) { tFire = sActorFrames; zFire = link->actor.world.pos.z; }
        if (beamos && (link->focusActor == &beamos->actor)) locked = 1;
        if (hook && (tAttach < 0) && hook->attachedActor) tAttach = sActorFrames;
        if (beamos && !findId(ACTORCAT_ENEMY, ACTOR_EN_VM)) beamos = NULL;
        if (beamos && (tKill < 0) && (beamos->actionFunc == func_808CCCF0)) tKill = sActorFrames;
        if (link->actor.world.pos.y > peak) peak = link->actor.world.pos.y;
        if (link->actionFunc == Player_Action_HookshotFly) pulled = 1;
        else if (pulled && (tEnd < 0)) { tEnd = sActorFrames; relY = link->actor.world.pos.y; }
        if (c->verbose)
            host_printf("%4d | Link z=%6.1f y=%6.1f %-8s itemAction=%d | chu %s z=%6.1f | hook %s z=%6.1f y=%6.1f %s\n", sActorFrames,
                        link->actor.world.pos.z, link->actor.world.pos.y, linkState(), link->heldItemAction,
                        tRoll >= 0 ? "rolling" : (chu ? "held" : "-"),
                        (chu && findId(ACTORCAT_EXPLOSIVES, ACTOR_EN_BOM_CHU)) ? chu->world.pos.z : 0.0f,
                        hook ? (hook->actor.parent ? "in hand" : "flying") : "-", hook ? hook->actor.world.pos.z : 0.0f,
                        hook ? hook->actor.world.pos.y : 0.0f, (hook && hook->attachedActor) ? "STUCK" : "");
        if ((tEnd >= 0) && (sActorFrames > tEnd + 2)) break;
    }
    host_printf("PAD dist=%g fB=%d fA=%d fC=%d fC2=%d hold=%d | Bombchu in hand f%d, rolling f%d | hookshot out f%d, fired f%d, stuck f%d | Beamos killed f%d | "
                "pull ends f%d at y=%.1f | highest Link %.1f | %s, fired from %.0f units\n",
                c->dist, c->fB, c->fA, c->fC, c->fC2, c->hold, tChu, tRoll, tDraw, tFire, tAttach, tKill, tEnd, relY, peak,
                locked ? "locked on" : "NEVER locked on", zFire);
}

int main(int argc, char** argv) {
    Cfg c;
    Out o;
    const char* const kinds[] = { "no explosion (control)", "bomb beside the Beamos, 70-frame fuse", "Bombchu sent from Link's spot" };

    bzero(&c, sizeof(c));
    c.dist = host_arg(argc, argv, "dist", 700);     /* Link's distance from the Beamos */
    c.headH = host_arg(argc, argv, "headH", 70);    /* synthetic: head height above the base */
    c.aimH = host_arg(argc, argv, "aim", c.headH);  /* height aimed at (head = headH, body = about 32) */
    c.shoot = host_arg(argc, argv, "shoot", 40);    /* frame the hook is fired, counted from releasing the bomb */
    c.kind = host_arg(argc, argv, "kind", 1);
    c.bombX = host_arg(argc, argv, "bombX", 0);
    c.bombZ = host_arg(argc, argv, "bombZ", 50);    /* + is Link's side */
    c.blockTop = host_arg(argc, argv, "ledge", 0);
    c.blockZ = host_arg(argc, argv, "ledgeZ", -40);
    c.ceilY = host_arg(argc, argv, "ceil", 0);
    c.upperFloor = host_arg(argc, argv, "above", 0);
    c.baseY = host_arg(argc, argv, "base", 0);
    c.frames = host_arg(argc, argv, "frames", 200);
    c.seed = host_arg(argc, argv, "seed", 1);
    c.stickFwd = host_arg(argc, argv, "stick", 0);
    c.verbose = host_arg(argc, argv, "v", 0);
    sHandUp = host_arg(argc, argv, "handUp", 30);   /* synthetic: Link's right hand above his feet */
    sHandFwd = host_arg(argc, argv, "handFwd", 15); /* synthetic: and in front of him */

    c.pad = host_arg(argc, argv, "pad", 0);
    c.fB = host_arg(argc, argv, "fB", 20);
    c.fA = host_arg(argc, argv, "fA", 40);
    c.fC = host_arg(argc, argv, "fC", 60);
    c.fC2 = host_arg(argc, argv, "fC2", 75);
    c.hold = host_arg(argc, argv, "hold", 1);
    c.back = host_arg(argc, argv, "back", 0);
    if (c.pad) {
        runPad(&c);
        if (host_arg(argc, argv, "stubs", 0)) host_stub_report();
        return 0;
    }
    o = run(&c);
    host_printf("dist=%g headH=%g aim=%g shoot=%d %s | attach f%d at y=%.1f, killed f%d, released f%d at y=%.1f z=%.1f x=%.1f | "
                "highest hook point %.1f | highest Link %.1f | ends %s at y=%.1f z=%.1f | hearts lost %.2f | "
                "speed: pull %.1f per frame (up %.1f), on release speedXZ %.1f velY %.1f%s\n",
                c.dist, c.headH, c.aimH, c.shoot, kinds[c.kind], o.attach, o.anchor0, o.die, o.arrive, o.releaseY, o.releaseZ,
                o.releaseX, o.peakHook, o.peakLink, o.rest, o.restY, o.restZ,
                (0x30 - gSaveContext.save.saveInfo.playerData.health) / 16.0f, o.pullStep, o.pullUp, o.relSpeedXZ, o.relVelY,
                o.crushed ? " | CRUSHED FLAG SET" : "");
    if (host_arg(argc, argv, "stubs", 0)) host_stub_report();
    return 0;
}
