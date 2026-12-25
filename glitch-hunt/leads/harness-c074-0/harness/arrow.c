/* Lead c074-0: a fired magic arrow kills whatever sits where its flame used to be.
 * Everything that moves here is the game's own code (see build.sh); this file builds the room, presses the buttons,
 * and prints what is stored at the flame's old address. */
#include "global.h"
#include "sim.h"
#include "overlays/actors/ovl_En_Arrow/z_en_arrow.h"
#include "overlays/actors/ovl_Arrow_Fire/z_arrow_fire.h"
#include "libc64/os_malloc.h"
#include "overlays/actors/ovl_En_Holl/z_en_holl.h"
#include "overlays/actors/ovl_Obj_Switch/z_obj_switch.h"
#define OBJSWITCH_PARAMS_CRYSTAL (OBJSWITCH_TYPE_CRYSTAL | (OBJSWITCH_SUBTYPE_TOGGLE << 4) | (1 << 8))
extern int printf(const char*, ...);
extern int strcmp(const char*, const char*);
extern int atoi(const char*);
extern void* memset(void*, int, unsigned int);
extern Arena sZeldaArena;
extern void EnArrow_Draw(Actor*, PlayState*);
extern void ArrowFire_Draw(Actor*, PlayState*);

/* ---- stand-ins for the draw pass ---- */
static Gfx sGfxBuf[4][0x4000];
static f32 sAimPitch; /* set by the harness when the camera code that aims in first person is not running */
s32 gVerbose = 1;
Gfx* Gfx_SetupDL57(Gfx* g) { return g; }
s32 gBowCamOk; /* 1: the camera allows first-person aiming (normal play) */
s32 Camera_CheckValidMode(Camera* c, s16 m) { return gBowCamOk; }
s16 CutsceneManager_IsNext(s16 id) { return true; }
s32 Camera_ChangeMode(Camera* camera, s16 mode) { return gBowCamOk ? mode : 0; }

static MtxF sMtxStack[20];
/* Actor_DrawAll in outline: who counts as "drawn" (that delays an actor's removal by a frame), and the two draw
 * functions that matter: the arrow's own draw sets its hit box. The player's model is not drawn, so the nocked arrow
 * is put 44 units up and 20 ahead of him, pointing where he aims (z_player_lib.c:3732-3750 does this from his hand). */
void Sim_DrawPass(void) {
    PlayState* play = &gPlay; GraphicsContext* g = play->state.gfxCtx; Actor* a; s32 c;
    g->polyOpa.p = sGfxBuf[0]; g->polyXlu.p = sGfxBuf[1]; g->overlay.p = sGfxBuf[2]; g->polyOpa.d = &sGfxBuf[3][0x4000];
    if (gP->heldActor != NULL && (gP->stateFlags3 & PLAYER_STATE3_40)) {
        Actor* h = gP->heldActor; s16 yaw = gP->actor.shape.rot.y;
        h->world.pos.x = gP->actor.world.pos.x + 20.0f * Math_SinS(yaw);
        h->world.pos.y = gP->actor.world.pos.y + 44.0f;
        h->world.pos.z = gP->actor.world.pos.z + 20.0f * Math_CosS(yaw);
        h->world.rot.x = (gP->unk_AA5 == PLAYER_UNKAA5_3) ? gP->actor.focus.rot.x : (s16)sAimPitch;
        h->world.rot.y = (gP->unk_AA5 == PLAYER_UNKAA5_3) ? gP->actor.focus.rot.y : yaw;
        h->world.rot.z = 0; h->shape.rot = h->world.rot;
    }
    for (c = 0; c < ACTORCAT_MAX; c++) {
        for (a = play->actorCtx.actorLists[c].first; a != NULL; a = a->next) {
            a->isDrawn = false;
            a->flags |= ACTOR_FLAG_INSIDE_CULLING_VOLUME; /* everything is on screen */
            if (a->init == NULL && a->draw != NULL) {
                a->isDrawn = true;
                if (a->id == ACTOR_EN_ARROW) {
                    ((EnArrow*)a)->arrow.skelAnime.skeleton = NULL; /* no model */
                    Matrix_SetTranslateRotateYXZ(a->world.pos.x, a->world.pos.y, a->world.pos.z, &a->shape.rot);
                    Matrix_Scale(a->scale.x, a->scale.y, a->scale.z, MTXMODE_APPLY);
                    EnArrow_Draw(a, play);
                }
            }
        }
    }
}

/* ---- room lists for the game's own room-change code ---- */
typedef struct { s16 id, params; Vec3s pos; } Ent;
static ActorEntry sEnt[8][64]; static int sNEnt[8];
static TransitionActorEntry sTrans[8]; static int sNTrans;
static RomFile sRomFiles[8];
s32 Scene_ExecuteCommands(PlayState* play, SceneCmd* seg) { /* what the room file's header does: hand over its actor list */
    s32 r = play->roomCtx.curRoom.num;
    play->numSetupActors = sNEnt[r]; play->setupActorList = sEnt[r]; play->actorCtx.halfDaysBit = 0; /* z_scene.c:181 */
    return 0;
}
static void addEnt(int room, int id, int params, int x, int y, int z) {
    ActorEntry* e = &sEnt[room][sNEnt[room]++];
    memset(e, 0, sizeof(*e)); e->id = id; e->params = params; e->pos.x = x; e->pos.y = y; e->pos.z = z;
    e->rot.x = 7; e->rot.z = 0x7F; e->rot.y = 0x7F; /* every half-day, no cutscene */
}
static int addTrans(int id, int params, int r0, int r1, int x, int y, int z) {
    TransitionActorEntry* t = &sTrans[sNTrans];
    memset(t, 0, sizeof(*t)); t->sides[0].room = r0; t->sides[1].room = r1; t->id = id; t->params = params; t->pos.x = x; t->pos.y = y; t->pos.z = z;
    t->rotY = 0x7F;
    return sNTrans++;
}

/* ---- looking at the heap ---- */
static ArenaNode* nodeOf(void* p) {
    ArenaNode* n;
    for (n = sZeldaArena.head; n != NULL; n = n->next) {
        if ((u32)p >= (u32)(n + 1) && (u32)p < (u32)(n + 1) + n->size) return n;
    }
    return NULL;
}
static Actor* actorAt(void* p) {
    s32 c; Actor* a;
    for (c = 0; c < ACTORCAT_MAX; c++) for (a = gPlay.actorCtx.actorLists[c].first; a != NULL; a = a->next) if (a == p) return a;
    return NULL;
}
static const char* ownerName(void* p, char* buf) {
    extern int sprintf(char*, const char*, ...);
    ArenaNode* n = nodeOf(p); Actor* a; s32 i;
    if (n == NULL) { sprintf(buf, "heap header"); return buf; }
    if (n->isFree) { sprintf(buf, "free"); return buf; }
    a = actorAt(n + 1);
    if (a != NULL) { sprintf(buf, "%s%s%s", Glue_ActorName(a->id), (void*)a == p ? "" : " (middle)", a->update == NULL ? " [deleted, not yet freed]" : ""); return buf; }
    for (i = 0; i < ACTOR_ID_MAX; i++) if (gActorOverlayTable[i].loadedRamAddr == (void*)(n + 1)) { sprintf(buf, "code of %s +0x%X", Glue_ActorName(i), (u32)p - (u32)(n + 1)); return buf; }
    sprintf(buf, "other data"); return buf;
}
static void dumpHeap(void) {
    ArenaNode* n; char b[96]; int k = 0;
    for (n = sZeldaArena.head; n != NULL; n = n->next, k++) printf("    +%05X size %05X %s\n", (u32)(n + 1) - (u32)gZeldaHeap, n->size, n->isFree ? "free" : ownerName(n + 1, b));
}
static int heapBad(void) { ArenaNode* n; for (n = sZeldaArena.head; n != NULL; n = n->next) if (n->magic != 0x7373) return 1; return 0; }
static int count(int id) { s32 c, k = 0; Actor* a; for (c = 0; c < ACTORCAT_MAX; c++) for (a = gPlay.actorCtx.actorLists[c].first; a; a = a->next) k += (a->id == id && a->update != NULL); return k; }

/* ---- room: Link on a bank at height 0, water below or beside ---- */
static Mesh sMesh;
static u8 sHudPics[0x8000]; /* the A button label is written here; nothing reads it */
static void quad(int x0, int x1, int z0, int z1, int y) {
    double a[3] = { x0, y, z0 }, b[3] = { x0, y, z1 }, c[3] = { x1, y, z1 }, d[3] = { x1, y, z0 };
    Mesh_Quad(&sMesh, a, b, c, d, 0);
}
static void room(int bankEnd, int waterY, int waterZ0, int waterZ1) {
    Mesh_Clear(&sMesh);
    quad(-2000, 2000, -6000, bankEnd, 0);              /* the bank Link stands on */
    quad(-2000, 2000, bankEnd, 9000, -3000);           /* the lake bed */
    if (waterZ1 > waterZ0) Mesh_Water(&sMesh, -2000, waterZ0, 4000, waterZ1 - waterZ0, waterY);
    Mesh_Finish(&sMesh);
}
static Pad pad(int x, int y, int btn) { Pad p; p.x = x; p.y = y; p.btn = btn; return p; }
static void start(int item) {
    PlayState* play = &gPlay; int i;
    sNTrans = 0; memset(sNEnt, 0, sizeof(sNEnt)); memset(sTrans, 0, sizeof(sTrans));
    Sim_LoadScene(&sMesh);
    Matrix_Init(&play->state);
    { /* the chest's opening animation lives in the cartridge; give the loader one all-zero frame so its start-up can run */
        extern AnimationHeader gBoxChestOpenAnim; static s16 zero[0x100];
        gBoxChestOpenAnim.common.frameCount = 1; gBoxChestOpenAnim.frameData = zero; gBoxChestOpenAnim.jointIndices = (JointIndex*)zero; gBoxChestOpenAnim.staticIndexMax = 0x100;
    }
    play->interfaceCtx.doActionSegment = play->interfaceCtx.iconItemSegment = play->interfaceCtx.parameterSegment = (void*)sHudPics;
    play->transitionActors.list = sTrans; play->transitionActors.count = 0;
    for (i = 0; i < 8; i++) { sRomFiles[i].vromStart = 0x1000 * i; sRomFiles[i].vromEnd = 0x1000 * i + 0x100; }
    play->roomList.romFiles = sRomFiles; play->roomList.count = 8;
    play->roomCtx.bufPtrs[0] = play->roomCtx.bufPtrs[1] = &sHudPics[0x6000];
    gSaveContext.save.playerForm = PLAYER_FORM_HUMAN;
    gSaveContext.magicCapacity = 0x60;
    gSaveContext.save.saveInfo.inventory.items[SLOT_BOW] = ITEM_BOW;
    Inventory_ChangeUpgrade(UPG_QUIVER, 1); gSaveContext.save.saveInfo.inventory.ammo[SLOT_BOW] = 30;
    BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_LEFT) = item;
    C_SLOT_EQUIP(0, EQUIP_SLOT_C_LEFT) = SLOT_ARROW_FIRE;
    gSaveContext.hudVisibility = HUD_VISIBILITY_ALL;
    Sim_Spawn(PLAYER_FORM_HUMAN, 0, 0, 0, 0);
    for (i = 0; i < 20; i++) Sim_Step(pad(0, 0, 0)); /* let him settle */
}

/* the arrow we are watching */
static EnArrow* A1; static ArrowFire* F1; static void* X;
static int alive(void* p, int id) { Actor* a = actorAt(p); return a != NULL && a->id == id && a->update != NULL; }

/* hold Z + C-left until a magic arrow sits on the string and its flame exists; returns the frames it took */
static void bowState(int i) {
    printf("   frame %d: item %d held %d heldId 0x%X unk_ACC %d unk_ACE %d unk_B28 %d AA5 %d heldActor %p flags1 %08X flags3 %08X magic state %d amount %d ammo %d\n", i, gP->itemAction, gP->heldItemAction, gP->heldItemId, gP->unk_ACC, gP->unk_ACE, gP->unk_B28, gP->unk_AA5, gP->heldActor, gP->stateFlags1, gP->stateFlags3, gSaveContext.magicState, gSaveContext.save.saveInfo.playerData.magic, AMMO(ITEM_BOW));
}
static int nock(int btn) {
    int i;
    for (i = 1; i < 80; i++) {
        Sim_Step(pad(0, 0, btn));
        if (gVerbose > 1) bowState(i);
        if (gP->heldActor != NULL && gP->heldActor->id == ACTOR_EN_ARROW && gP->heldActor->child != NULL && gP->unk_ACE > 0) return i;
    }
    return -1;
}
static const char* actName(void) {
    EnArrow* a = A1;
    extern void func_8088ACE0(EnArrow*, PlayState*); extern void func_8088B6B0(EnArrow*, PlayState*); extern void func_8088B630(EnArrow*, PlayState*); extern void func_8088A594(EnArrow*, PlayState*);
    return a->actionFunc == func_8088ACE0 ? "flying" : a->actionFunc == func_8088B6B0 ? "falling" : a->actionFunc == func_8088B630 ? "stuck" : a->actionFunc == func_8088A594 ? "nocked" : "?";
}
static void line(int f) {
    char b[96];
    if (!gVerbose) return;
    if (alive(A1, ACTOR_EN_ARROW)) printf("  frame %3d  arrow %-7s time left %2d  pos y %7.1f z %7.1f%s  | flame's address holds: %s\n", f, actName(), A1->unk_260, A1->actor.world.pos.y, A1->actor.world.pos.z,
                                  (A1->actor.bgCheckFlags & BGCHECKFLAG_WATER) ? " HAS MET WATER" : "", ownerName(X, b));
    else printf("  frame %3d  arrow gone                                              | flame's address holds: %s\n", f, ownerName(X, b));
}


/* =============================== one shot, start to finish =============================== */
#define NOWATER -9999
typedef struct {
    int item;               /* ITEM_BOW_FIRE or ITEM_BOW_ICE */
    int pitch;              /* aim in tenths of a degree below (+) or above (-) level */
    int target;             /* 1: a crystal switch stands in the line of fire (real Obj_Switch) */
    int waterY;             /* height of the surface */
    int victim, vparams;    /* actor the game spawns later */
    int spawnAt;            /* ... on this frame (frames are counted from the release = 0) */
    int first;              /* 1: another actor of that kind already stands in the room, so its code is already loaded */
    int clear;              /* control: forget the flame's address as soon as the flame is gone */
    int freezeAt, freezeFor;/* a cutscene starts on this frame and lasts this long */
} Shot;
typedef struct { int hit, dying, freed, gone, water, spawned, atX, killed; const char* killedWhat; float y[140], z[140]; int n; } Res;
static ActorEntry sLate[1];
/* let the game's own room-start code (Actor_SpawnSetupActors, z_actor.c) create one actor on this frame */
static void spawnLate(int id, int params, int x, int y, int z) {
    memset(sLate, 0, sizeof(sLate));
    sLate[0].id = id; sLate[0].params = params; sLate[0].pos.x = x; sLate[0].pos.y = y; sLate[0].pos.z = z; sLate[0].rot.x = 7; sLate[0].rot.y = sLate[0].rot.z = 0x7F;
    gPlay.setupActorList = sLate; gPlay.numSetupActors = 1; gPlay.actorCtx.halfDaysBit = 0;
}
#define DEG10(d) ((int)((d) * 65536.0 / 3600.0))
#define EYE 44.0
static double tanq(double d) { double r = d * 3.14159265 / 1800.0; return r + r * r * r / 3 + 2 * r * r * r * r * r / 15; }
static void placeTarget(int pitch, int dist) { /* on the line of fire */
    Actor_Spawn(&gPlay.actorCtx, &gPlay, ACTOR_OBJ_SWITCH, 0, EYE - tanq(pitch) * (dist - 20) - 25, dist, 0, 0, 0, OBJSWITCH_PARAMS_CRYSTAL);
}
static void run(const Shot* s, Res* r) {
    int f, i; char b[96];
    memset(r, 0, sizeof(*r)); r->hit = r->dying = r->freed = r->gone = r->water = r->spawned = r->killed = -1;
    room(300, s->waterY == NOWATER ? 0 : s->waterY, (s->target && s->waterY < -10) ? -3000 : 300, /* a bounced arrow falls through floors, so water under the bank counts too */
          s->waterY == NOWATER ? -3000 : 8900);
    start(s->item);
    if (s->first) Actor_Spawn(&gPlay.actorCtx, &gPlay, s->victim, 1500, 0, -3000, 0, 0, 0, s->vparams);
    if (s->target) placeTarget(s->pitch, s->target > 1 ? s->target : 600);
    sAimPitch = DEG10(s->pitch);
    if (nock(BTN_CLEFT | BTN_Z) < 0) Sim_Fatal("no arrow on the string");
    A1 = (EnArrow*)gP->heldActor; F1 = (ArrowFire*)A1->actor.child; X = F1;
    for (f = 0; f < 140; f++) {
        int flameThere = alive(X, s->item == ITEM_BOW_FIRE ? ACTOR_ARROW_FIRE : ACTOR_ARROW_ICE), victimThere;
        Actor* v; static int before;
        if (f == s->spawnAt && s->victim) { before = count(s->victim); spawnLate(s->victim, s->vparams, 300, 0, -300); r->spawned = f; }
        if (s->freezeFor && f == s->freezeAt) Player_SetCsActionWithHaltedActors(&gPlay, NULL, PLAYER_CSACTION_WAIT);
        if (s->freezeFor && f == s->freezeAt + s->freezeFor) Player_SetCsActionWithHaltedActors(&gPlay, NULL, PLAYER_CSACTION_END);
        victimThere = s->victim && alive(X, s->victim);
        Sim_Step(pad(0, 0, BTN_Z));
        r->y[f] = A1->actor.world.pos.y; r->z[f] = A1->actor.world.pos.z; r->n = f;
        if (r->hit < 0 && alive(A1, ACTOR_EN_ARROW) && !strcmp(actName(), "falling")) r->hit = f;
        if (r->dying < 0 && flameThere && !alive(X, s->item == ITEM_BOW_FIRE ? ACTOR_ARROW_FIRE : ACTOR_ARROW_ICE)) r->dying = f;
        if (r->dying >= 0 && r->freed < 0) { ArenaNode* n = nodeOf(X); if (n && n->isFree) { r->freed = f; if (s->clear) A1->actor.child = (Actor*)1; } }
        if (s->clear && r->freed == f && alive(A1, ACTOR_EN_ARROW)) A1->actor.child = NULL;
        if (r->water < 0 && r->gone < 0 && (A1->actor.bgCheckFlags & BGCHECKFLAG_WATER)) r->water = f;
        if (r->gone < 0 && !alive(A1, ACTOR_EN_ARROW)) r->gone = f;
        if (s->victim && f >= s->spawnAt && s->spawnAt >= 0) {
            if (f == s->spawnAt || victimThere) {
                v = actorAt(X);
                if (v != NULL && v->id == s->victim) r->atX = 1;
            }
            if (r->killed < 0 && count(s->victim) <= before) { r->killed = f; r->atX = 1; }
        }
        line(f);
        if (heapBad()) Sim_Fatal("heap damaged");
        if (r->gone >= 0 && f > r->gone + 3) break;
    }
}
/* water level at which the arrow is first found under the surface by the check on frame w (dry = same shot without water).
 * In flight the check comes before the move, after a bounce it comes after the move. */
static int levelFor(const Res* dry, int w, int falling) {
    float a = falling ? dry->y[w - 1] : dry->y[w - 2], b = falling ? dry->y[w] : dry->y[w - 1];
    if (!(b < a - 2)) return NOWATER;
    return (int)((a + b) / 2);
}
static Shot straight(void) { Shot s; memset(&s, 0, sizeof(s)); s.item = ITEM_BOW_FIRE; s.pitch = 30; s.waterY = NOWATER; s.spawnAt = -1; return s; }
static Shot bounced(void) { Shot s = straight(); s.pitch = -120; s.target = 1; return s; }

/* ---- step 1: the proof and its controls ---- */
static void proof(void) {
    static struct { int id, params; const char* what; } v[] = {
        { ACTOR_DOOR_SHUTTER, 0, "a sliding door" }, { ACTOR_EN_HOLL, EN_HOLL_TYPE_TRANSPARENT << 7, "a loading plane" },
        { ACTOR_EN_BOX, 0, "a treasure chest" }, { ACTOR_OBJ_SWITCH, OBJSWITCH_PARAMS_CRYSTAL + 0x100, "a crystal switch" }, { ACTOR_EN_BOM, 0, "a bomb" },
    };
    Res dry, r; Shot s = straight(); int i, y13, y5, saveV = gVerbose; char b[96];
    gVerbose = 0; run(&s, &dry); y13 = levelFor(&dry, 13, 0); y5 = levelFor(&dry, 5, 0); gVerbose = saveV;
    printf("== A. Fire Arrow shot 3 degrees down over water; surface %d below Link's feet; a sliding door is created by the game's room-start code on frame 12\n", -y13);
    s.waterY = y13; s.victim = ACTOR_DOOR_SHUTTER; s.vparams = 0; s.spawnAt = 12; run(&s, &r);
    printf("  -> flame deleted itself on frame %d, its memory was freed on frame %d, the door got the same address: %s, arrow met water on frame %d, door deleted on frame %d\n\n", r.dying, r.freed, r.atX ? "yes" : "NO", r.water, r.killed);
    gVerbose = 0;
    printf("== B. the same with other actors (all real code)\n");
    for (i = 0; i < 5; i++) {
        int c0, c1;
        s = straight(); s.waterY = y13; s.victim = v[i].id; s.vparams = v[i].params; s.spawnAt = 12; s.first = 1;
        run(&s, &r); c1 = count(v[i].id); c0 = r.killed;
        s.clear = 1; run(&s, &r);
        printf("  %-17s (0x%03X bytes): deleted on frame %2d, left in room %d  | control, arrow forgets the flame: %s, left in room %d\n", v[i].what, Glue_InstSize(v[i].id), c0, c1, r.killed < 0 ? "not deleted" : "DELETED", count(v[i].id));
    }
    printf("\n== C. control: nothing takes the memory\n");
    s = straight(); s.waterY = y13; s.first = 0; run(&s, &r);
    printf("  arrow met water on frame %d; address holds %s; heap links intact: %s; Link and game keep running\n", r.water, ownerName(X, b), heapBad() ? "NO" : "yes");
    printf("== D. control: water met on frame 5, flame still alive\n");
    s = straight(); s.waterY = y5; s.victim = ACTOR_DOOR_SHUTTER; s.spawnAt = 12; run(&s, &r);
    printf("  arrow met water on frame %d; flame deleted on frame %d (normal behaviour), freed on frame %d; door created on frame 12 at that address: %s, deleted: %s\n", r.water, r.dying, r.freed, r.atX ? "yes" : "no", r.killed < 0 ? "no" : "YES");
}

/* the same shot aimed in first person with the stick (real aiming code), to check that the frames do not depend on the view */
static void firstPerson(void) {
    int i, f, dying = -1, freed = -1, gone = -1; int sTrace = gVerbose == 2; gVerbose = 0;
    room(300, 0, 300, -3000); start(ITEM_BOW_FIRE); gBowCamOk = 1; sAimPitch = 0;
    if (nock(BTN_CLEFT) < 0) { printf("== E. first person: no arrow\n"); gBowCamOk = 0; return; }
    for (i = 0; i < 12; i++) Sim_Step(pad(0, -20, BTN_CLEFT)); /* up a little, so the shot does not hit the ground */
    A1 = (EnArrow*)gP->heldActor; X = A1->actor.child; i = gP->unk_AA5 == PLAYER_UNKAA5_3;
    printf("== E. first-person aiming (%s), stick used to aim: %.1f degrees; ", i ? "yes" : "NO", gP->actor.focus.rot.x * 360.0 / 65536.0);
    for (f = 0; f < 30; f++) { Sim_Step(pad(0, 0, 0)); if (sTrace && f < 6) bowState(f); if (dying < 0 && !alive(X, ACTOR_ARROW_FIRE)) dying = f; if (freed < 0 && nodeOf(X)->isFree) freed = f; if (gone < 0 && !alive(A1, ACTOR_EN_ARROW)) gone = f; }
    printf("flame deleted on frame %d, freed on %d, arrow gone on %d\n", dying, freed, gone); gBowCamOk = 0;
}

/* ---- step 2: which frames work ---- */
static void table(Shot base, int w0, int w1, int s0, int s1, int falling) {
    Res dry, r; int w, sp; Shot s = base;
    gVerbose = 0; s.waterY = NOWATER; s.spawnAt = -1; s.victim = 0; run(&s, &dry);
    printf("  release = frame 0; hit frame %d; flame deleted %d, freed %d; arrow gone %d\n", dry.hit, dry.dying, dry.freed, dry.gone);
    printf("  new actor created on frame:  "); for (sp = s0; sp <= s1; sp++) printf("%3d", sp); printf("\n");
    for (w = w0; w <= w1; w++) {
        int lv = levelFor(&dry, w, falling);
        printf("  water met on frame %2d (%4.0f units away, surface %5d): ", w, dry.z[w - !falling], lv);
        if (lv == NOWATER) { printf("arrow not coming down\n"); continue; }
        for (sp = s0; sp <= s1; sp++) {
            s = base; s.waterY = lv; s.victim = ACTOR_EN_HOLL; s.vparams = EN_HOLL_TYPE_TRANSPARENT << 7; s.spawnAt = sp;
            run(&s, &r);
            printf("  %c", r.water != w ? '?' : r.killed >= 0 ? 'X' : r.atX ? '.' : '-');
        }
        printf("\n");
    }
    printf("  X = the new actor was deleted; . = it sat at the flame's address and survived; - = it got other memory\n");
}
static void windows(void) {
    Shot s;
    printf("== (a) straight shot, 3 degrees down\n"); table(straight(), 4, 16, 9, 16, 0);
    printf("\n== (b) arrow bounces off a crystal switch (12 degrees up, 600 units away) and falls\n"); table(bounced(), 46, 54, 34, 54, 1);
}


/* which aim and which water level work for a bounced arrow, for a target at three distances */
static void aim(void) {
    static int D[] = { 200, 400, 700 }; static int H[] = { 20, 50, 100, 200, 300, 500, 800 }; int d, h, p; Res r;
    gVerbose = 0;
    printf("Bounced Fire Arrow: aim (degrees above level) for which it meets water while the stale address is live (34 to 50 frames after the hit)\n");
    printf("  water below Link's feet:"); for (h = 0; h < 7; h++) printf("%14d", H[h]); printf("\n");
    for (d = 0; d < 3; d++) {
        printf("  target %3d units away   :", D[d]);
        for (h = 0; h < 7; h++) {
            int lo = 9999, hi = -9999;
            for (p = 0; p <= 200; p += 2) {
                Shot s = bounced(); s.pitch = -p; s.waterY = -H[h]; s.target = D[d]; run(&s, &r);
                if (r.hit >= 0 && r.water > r.freed && r.freed > 0) { if (p < lo) lo = p; if (p > hi) hi = p; }
            }
            printf("  %4.1f to %4.1f", lo / 10.0, hi / 10.0);
        }
        printf("\n");
    }
}

/* ---- (c) the arrow hangs in the air while Link is busy ---- */
static void frozen(void) {
    int k; Res r; Shot s; int last;
    gVerbose = 0;
    printf("== (c1) a cutscene takes control of Link on frame k and lasts 60 frames; the new actor appears 20 frames into it\n");
    for (k = 1; k <= 16; k++) {
        Res dry; int w, first = -1, n = 0, wl = -1; double z0 = 0, z1 = 0, zf;
        s = straight(); s.freezeAt = k; s.freezeFor = 60; run(&s, &dry);
        zf = dry.z[k + 30];
        for (w = k; w < dry.gone; w++) {
            int lv = levelFor(&dry, w, 0); if (lv == NOWATER || w < 2) continue;
            s = straight(); s.freezeAt = k; s.freezeFor = 60; s.waterY = lv; s.victim = ACTOR_EN_HOLL; s.vparams = EN_HOLL_TYPE_TRANSPARENT << 7; s.spawnAt = k + 20;
            run(&s, &r);
            if (r.water == w && r.killed >= 0 && w > 11) { if (first < 0) { first = w; z0 = dry.z[w - 1]; } wl = w; z1 = dry.z[w - 1]; n++; }
        }
        printf("  k = %2d: flame gone %d; arrow hangs %4.0f units away; deletes the new actor if it meets water %4.0f to %4.0f units away (frames %d to %d, %d frames)\n", k, dry.freed, zf, z0, z1, first, wl, n);
    }
}

/* walking: stick direction for a compass angle (camera looks along +z) */
static Pad toward(int yaw, int btn) { return pad((int)(-60 * Math_SinS(yaw)), (int)(60 * Math_CosS(yaw)), btn); }

/* (c2) a real sliding door behind Link's back: shoot, turn round, open it with A */
static void doorRun(int wait, int delay, int water, int clear, int verbose, int* pressF, int* res, int* freezeN) {
    int f, press = -1, wat = -1, froze = 0, upd = 0, spawnF = -1, killedF = -1; void* v = NULL; char b[96];
    extern s32 gLoadDelay;
    room(300, water, -3000, 8900); start(ITEM_BOW_FIRE); gLoadDelay = delay;
    addTrans(ACTOR_DOOR_SHUTTER, 0, 1, 0, 0, 0, -40);     /* rooms 1 (behind it) and 0 */
    addTrans(ACTOR_EN_HOLL, EN_HOLL_TYPE_TRANSPARENT << 7, 1, 2, 0, 0, -900); /* the next plane, room 1 to room 2 */
    gPlay.transitionActors.count = sNTrans; Actor_SpawnTransitionActors(&gPlay, &gPlay.actorCtx);
    sAimPitch = DEG10(30); if (nock(BTN_CLEFT | BTN_Z) < 0) Sim_Fatal("nock");
    A1 = (EnArrow*)gP->heldActor; F1 = (ArrowFire*)A1->actor.child; X = F1;
    for (f = 0; f < 200; f++) {
        Pad p; int before = A1->unk_260, pw;
        p = f == 0 ? pad(0, 0, BTN_Z) : (press < 0 && gP->doorType != PLAYER_DOORTYPE_SLIDING) ? toward(0x8000, 0) : pad(0, 0, 0); /* stops once he faces the door */
        if (press < 0 && gP->doorType == PLAYER_DOORTYPE_SLIDING && f >= wait) { p.btn = BTN_A; press = f; }
        if (press >= 0 && f == press + 1) p = pad(0, 0, 0);
        Sim_Step(p);
        if (alive(A1, ACTOR_EN_ARROW) && f > 0 && A1->unk_260 == before) froze++;
        if (wat < 0 && alive(A1, ACTOR_EN_ARROW) && (A1->actor.bgCheckFlags & BGCHECKFLAG_WATER)) wat = f;
        if (clear && nodeOf(X)->isFree && alive(A1, ACTOR_EN_ARROW) && A1->actor.child == X) A1->actor.child = NULL;
        { Actor* a = actorAt(X); if (spawnF < 0 && a && a->id == ACTOR_EN_HOLL) spawnF = f; if (spawnF >= 0 && killedF < 0 && (a == NULL || a->update == NULL)) killedF = f; }
        if (verbose && (f < 18 || f % 10 == 0 || f == press + 1 || f == wat || !alive(A1, ACTOR_EN_ARROW)))
            printf("  frame %3d  Link z %6.1f room %d  arrow %s time left %2d y %6.1f z %6.0f%s | flame's address: %s\n", f, gP->actor.world.pos.z, gPlay.roomCtx.curRoom.num, alive(A1, ACTOR_EN_ARROW) ? (A1->unk_260 == before ? "HANGS " : "flying") : "gone  ", A1->unk_260, A1->actor.world.pos.y, A1->actor.world.pos.z, wat == f ? " MEETS WATER" : "", ownerName(X, b));
        if (verbose > 1) { Actor* a; s32 c; for (c = 0; c < ACTORCAT_MAX; c++) for (a = gPlay.actorCtx.actorLists[c].first; a; a = a->next) if (a->id == ACTOR_EN_HOLL || a->id == ACTOR_DOOR_SHUTTER) printf("        %s at %p (X=%p) room %d z %.0f; prev room %d status %d\n", Glue_ActorName(a->id), a, X, a->room, a->world.pos.z, gPlay.roomCtx.prevRoom.num, gPlay.roomCtx.status); }
        if (!alive(A1, ACTOR_EN_ARROW) && f > 20) break;
    }
    gLoadDelay = 0;
    *pressF = press; *res = killedF >= 0 ? 2 : spawnF >= 0 ? 1 : 0; *freezeN = froze;
    if (verbose) printf("  A pressed on frame %d; the next room's loading plane %s\n", press, killedF >= 0 ? "WAS DELETED" : spawnF >= 0 ? "sat at the address and survived" : "got other memory");
}
static void door(void) {
    int p, r, z, d, w; int v = gVerbose; gVerbose = 0;
    printf("== (c2) Link has his back to a sliding door, shoots, turns round and opens it; room data arrives 8 frames after it is asked for\n");
    doorRun(0, 8, -100, 0, v, &p, &r, &z);
    printf("== same, arrow forgets the flame\n"); doorRun(0, 8, -100, 1, 0, &p, &r, &z); printf("  A on frame %d: %s\n", p, r == 2 ? "DELETED" : r == 1 ? "same address, survived" : "other memory");
    printf("== which frame for A, by how many frames the room takes to arrive (X = plane deleted, . = not)\n  frame of A:   "); for (w = 1; w <= 16; w++) printf("%3d", w); printf("\n");
    for (d = 0; d <= 10; d += 2) {
        printf("  %2d frames   : ", d);
        for (w = 1; w <= 16; w++) { doorRun(w, d, -100, 0, 0, &p, &r, &z); if (p != w) printf("  -"); else printf("  %c", r == 2 ? 'X' : '.'); }
        printf("\n");
    }
}


/* ---- (d) the second arrow, held on the string ---- */
static int sPressAt = -1, sQuiet, sChain; /* sPressAt: frame on which C is pressed again (-1: as soon as flame 1 is gone) */
static void second(const char* title, int item, int mode, int clear) {
    int fl = item == ITEM_BOW_FIRE ? ACTOR_ARROW_FIRE : ACTOR_ARROW_ICE, f, i, freed = -1, a2 = -1, f2 = -1, wat = -1, dead = -1, rel, wat2 = -1, killed = -1; Actor *A2 = NULL, *F2 = NULL, *p1, *v; char b[96];
    if (!sQuiet) printf("== %s%s\n", title, clear ? "  [control: arrow 1 forgets its flame]" : "");
    room(300, -93, -3000, 8900); start(item);
    if (mode == 2) { /* a pot stands between other things and has been broken: it leaves a gap of its own size */
        p1 = Actor_Spawn(&gPlay.actorCtx, &gPlay, ACTOR_OBJ_TSUBO, 900, 0, 0, 0, 0, 0, 0); Actor_Spawn(&gPlay.actorCtx, &gPlay, ACTOR_OBJ_TSUBO, 900, 0, 50, 0, 0, 0, 0);
        Actor_Kill(p1); for (i = 0; i < 3; i++) Sim_Step(pad(0, 0, 0));
    }
    placeTarget(-120, 600); sAimPitch = DEG10(-120);
    if (nock(BTN_CLEFT | BTN_Z) < 0) Sim_Fatal("nock");
    A1 = (EnArrow*)gP->heldActor; X = A1->actor.child;
    if (mode == 1) Actor_Spawn(&gPlay.actorCtx, &gPlay, ACTOR_EN_ITEM00, 900, 0, 0, 0, 0, 0, 0); /* something appears while the bow is drawn */
    for (f = 0; f < 70; f++) {
        Sim_Step(pad(0, 0, BTN_Z | ((sPressAt >= 0 ? f >= sPressAt : freed >= 0) ? BTN_CLEFT : 0)));
        if (gVerbose > 1 && f > 30) bowState(f);
        if (freed < 0 && nodeOf(X)->isFree) { freed = f; if (clear) A1->actor.child = NULL; }
        if (A2 == NULL && f > 1 && gP->heldActor && gP->heldActor->id == ACTOR_EN_ARROW && gP->heldActor != (Actor*)A1) { A2 = gP->heldActor; a2 = f; }
        if (A2 && F2 == NULL && actorAt(A2) == A2 && A2->child) { F2 = A2->child; f2 = f; }
        if (wat < 0 && alive(A1, ACTOR_EN_ARROW) && (A1->actor.bgCheckFlags & BGCHECKFLAG_WATER)) wat = f;
        if (F2 && dead < 0 && (actorAt(F2) == NULL || F2->update == NULL)) dead = f;
    }
    if (!sQuiet) printf("  flame 1 freed on frame %d; C held again from the next frame; arrow 2 on frame %d %s; flame 2 on frame %d %s\n", freed, a2, A2 == X ? "TAKES flame 1's place" : "in other memory", f2, F2 == X ? "TAKES flame 1's place" : "in other memory");
    if (!sQuiet) printf("  arrow 1 meets water on frame %d; now on the string: %s, its flame: %s\n", wat, gP->heldActor ? (gP->heldActor == A2 ? "arrow 2" : "a third arrow") : "nothing", (gP->heldActor == A2 && F2) ? (dead >= 0 ? "DELETED, but arrow 2 still points at it" : "still burning") : "-");
    if (!(gP->heldActor == A2 && A2 && F2 && dead >= 0)) { sChain = 0; if (!sQuiet) printf("  -> chain stops here (%s holds %s)\n", "old address", ownerName(X, b)); return; }
    sChain = 1; if (sQuiet) return;
    for (i = 0; i < 200; i++) Sim_Step(pad(0, 0, BTN_Z | BTN_CLEFT));
    if (!sQuiet) printf("  held for another 10 seconds: arrow 2 still on the string: %s\n", gP->heldActor == A2 ? "yes" : "no");
    X = F2; spawnLate(ACTOR_EN_HOLL, EN_HOLL_TYPE_TRANSPARENT << 7, 900, 0, 0); Sim_Step(pad(0, 0, BTN_Z | BTN_CLEFT));
    v = actorAt(X); if (!sQuiet) printf("  a loading plane is created now; at the old address: %s\n", v && v->id == ACTOR_EN_HOLL ? "yes" : "no");
    sAimPitch = item == ITEM_BOW_FIRE ? DEG10(80) : DEG10(-120); for (i = 0; i < 3; i++) Sim_Step(pad(0, 0, BTN_Z | BTN_CLEFT));
    A1 = (EnArrow*)A2;
    for (rel = 0; rel < 60; rel++) {
        Sim_Step(pad(0, 0, BTN_Z));
        if (wat2 < 0 && alive(A2, ACTOR_EN_ARROW) && (A2->bgCheckFlags & BGCHECKFLAG_WATER)) wat2 = rel;
        if (killed < 0 && count(ACTOR_EN_HOLL) == 0) killed = rel;
    }
    if (!sQuiet) printf("  arrow 2 shot %s: meets water %d frames after release, loading plane deleted: %s; heap links intact: %s\n", item == ITEM_BOW_FIRE ? "8 degrees down" : "at the target again", wat2, killed >= 0 ? "YES" : "no", heapBad() ? "NO" : "yes");
}

/* (d5) the whole held-arrow chain with stick and buttons only: Ice Arrows, broken pot, real loading plane, target in each room */
static void heldWalk(int clear) {
    int f, i, a2 = -1, killed = -1, wat = -1, load = -1, at = 0; Actor *A2 = NULL, *p1; char b[96]; double x0, ty = EYE + tanq(120) * 580 - 25;
    room(300, -93, -3000, 8900); start(ITEM_BOW_ICE);
    p1 = Actor_Spawn(&gPlay.actorCtx, &gPlay, ACTOR_OBJ_TSUBO, 900, 0, 0, 0, 0, 0, 0); Actor_Spawn(&gPlay.actorCtx, &gPlay, ACTOR_OBJ_TSUBO, 900, 0, 50, 0, 0, 0, 0);
    addTrans(ACTOR_EN_HOLL, EN_HOLL_TYPE_TRANSPARENT << 7, 0, 1, 300, 0, 0); sTrans[0].rotY = (90 << 7) | 0x7F;
    addTrans(ACTOR_EN_HOLL, EN_HOLL_TYPE_TRANSPARENT << 7, 1, 2, 900, 0, 0); sTrans[1].rotY = (90 << 7) | 0x7F;
    addEnt(1, ACTOR_OBJ_SWITCH, OBJSWITCH_PARAMS_CRYSTAL + 0x200, 500, (int)ty, 600); addEnt(2, ACTOR_EN_GUARD_NUTS, 0, 1200, 0, 0);
    gPlay.transitionActors.count = sNTrans; Actor_SpawnTransitionActors(&gPlay, &gPlay.actorCtx);
    Actor_Kill(p1); for (i = 0; i < 3; i++) Sim_Step(pad(0, 0, 0)); /* the pot breaks */
    placeTarget(-120, 600); sAimPitch = DEG10(-120);
    if (nock(BTN_CLEFT | BTN_Z) < 0) Sim_Fatal("nock");
    A1 = (EnArrow*)gP->heldActor; X = A1->actor.child;
    for (f = 0; f < 70; f++) { /* shot 1; C held again once the first effect is gone */
        Sim_Step(pad(0, 0, BTN_Z | (f > 37 ? BTN_CLEFT : 0)));
        if (clear && nodeOf(X)->isFree && alive(A1, ACTOR_EN_ARROW)) A1->actor.child = NULL;
        if (A2 == NULL && f > 37 && gP->heldActor) { A2 = gP->heldActor; a2 = f; }
    }
    if (A2 == NULL) { printf("  no second arrow\n"); return; }
    x0 = gP->actor.world.pos.x;
    for (f = 0; f < 400 && gP->actor.world.pos.x < 496; f++) { Pad p = toward(0x4000, BTN_Z | BTN_CLEFT); Sim_Step(p); if (load < 0 && gPlay.roomCtx.curRoom.num == 1) load = f; if (alive(X, ACTOR_EN_HOLL)) at = 1; }
    printf("  %ssecond arrow on frame %d; Link sidesteps from x = %.0f to %.0f in %d frames with it drawn; still drawn: %s; room now %d; old address holds %s\n", clear ? "[control] " : "", a2, x0, gP->actor.world.pos.x, f, gP->heldActor == A2 ? "yes" : "no", gPlay.roomCtx.curRoom.num, ownerName(X, b));
    for (i = 0; i < 10; i++) Sim_Step(pad(0, 0, BTN_Z | BTN_CLEFT));
    for (f = 0; f < 60; f++) { Sim_Step(pad(0, 0, BTN_Z)); if (wat < 0 && alive(A2, ACTOR_EN_ARROW) && (A2->bgCheckFlags & BGCHECKFLAG_WATER)) wat = f; if (at && killed < 0 && !alive(X, ACTOR_EN_HOLL)) killed = f; }
    for (f = 0; f < 200 && gP->actor.world.pos.x < 1200; f++) Sim_Step(toward(0x4000, 0));
    printf("  %sarrow 2 meets water on frame %d after its release; next plane deleted: %s; Link walks on to x = %.0f (plane stood at 900): room %d, guards of room 2 present: %d\n", clear ? "[control] " : "", wat, killed >= 0 ? "YES" : "no", gP->actor.world.pos.x, gPlay.roomCtx.curRoom.num, count(ACTOR_EN_GUARD_NUTS));
}
static void held(void) {
    if (gVerbose != 2) gVerbose = 0;
    second("(d1) two Fire Arrows, nothing else happens in between", ITEM_BOW_FIRE, 0, 0);
    second("(d2) two Fire Arrows, an item drops while the first is drawn", ITEM_BOW_FIRE, 1, 0);
    second("(d2) two Fire Arrows, an item drops while the first is drawn", ITEM_BOW_FIRE, 1, 1);
    second("(d3) two Ice Arrows, nothing else", ITEM_BOW_ICE, 0, 0);
    second("(d4) two Ice Arrows, a pot was broken before", ITEM_BOW_ICE, 2, 0);
    second("(d4) two Ice Arrows, a pot was broken before", ITEM_BOW_ICE, 2, 1);
    { int p; printf("== which frame for pressing (and holding) C again, Ice Arrows, pot broken, hit on frame 4, first effect gone on frame 37, arrow 1 meets water on frame 50 (X = second arrow left with a dead effect)\n  frame: ");
      for (p = 1; p <= 53; p += 4) printf("%3d", p); printf("\n         "); sQuiet = 1; for (p = 1; p <= 53; p += 4) { sPressAt = p; second("", ITEM_BOW_ICE, 2, 0); printf("  %c", sChain ? 'X' : '.'); } sQuiet = 0; sPressAt = -1; printf("\n"); }
    printf("== (d5) (d4) with a real loading plane, stick and buttons only\n"); heldWalk(0); heldWalk(1);
}

/* ---- end to end with buttons only: shoot a crystal switch, run through a loading plane, arrow falls into water ---- */
static int sWaterRoom = 0x3F; /* which room the water is listed for; 0x3F = all rooms */
typedef struct { int req, load, wat, killed, atX, room, guards, clear; float x; } Walk;
static void walk(int kind, int dist, int clear, int delay, int verbose, Walk* r) {
    extern s32 gLoadDelay; int f, had = 0; char b[96]; int watch = kind == 1 ? ACTOR_EN_FIREFLY : ACTOR_EN_HOLL; int prevCount = 0, spawnedCount = 0;
    memset(r, 0, sizeof(*r)); r->req = r->load = r->wat = r->killed = -1;
    room(300, -93, -3000, 8900); sMesh.w[0].properties = sWaterRoom << 13; start(ITEM_BOW_FIRE); gLoadDelay = delay;
    addTrans(ACTOR_EN_HOLL, EN_HOLL_TYPE_TRANSPARENT << 7, 0, 1, dist, 0, 0); sTrans[0].rotY = (90 << 7) | 0x7F;
    if (kind == 0) { addTrans(ACTOR_EN_HOLL, EN_HOLL_TYPE_TRANSPARENT << 7, 1, 2, dist + 450, 0, 0); sTrans[1].rotY = (90 << 7) | 0x7F; }
    Glue_SetCategory(ACTOR_EN_FIREFLY, ACTORCAT_ENEMY);
    if (kind == 1) { addEnt(1, ACTOR_EN_FIREFLY, 0, dist + 200, 0, 100); if (kind == 1) Actor_Spawn(&gPlay.actorCtx, &gPlay, ACTOR_EN_FIREFLY, -900, 0, 0, 0, 0, 0, 0); /* one of its kind on this side too, so its code is already loaded */ }
    addEnt(1, ACTOR_OBJ_TSUBO, 0, dist + 200, 0, 200);
    addEnt(2, ACTOR_EN_GUARD_NUTS, 0, dist + 600, 0, 0);
    gPlay.transitionActors.count = sNTrans; Actor_SpawnTransitionActors(&gPlay, &gPlay.actorCtx);
    placeTarget(-120, 600); sAimPitch = DEG10(-120); if (nock(BTN_CLEFT | BTN_Z) < 0) Sim_Fatal("nock");
    A1 = (EnArrow*)gP->heldActor; X = A1->actor.child;
    prevCount = count(watch);
    for (f = 0; f < 220; f++) {
        int c;
        Sim_Step(f == 0 ? pad(0, 0, BTN_Z) : toward(0x4000, 0));
        if (clear && nodeOf(X)->isFree && alive(A1, ACTOR_EN_ARROW) && A1->actor.child == X) A1->actor.child = NULL;
        if (r->req < 0 && gPlay.roomCtx.curRoom.num == 1) r->req = f;
        if (r->req >= 0 && r->load < 0 && gPlay.roomCtx.status == 0) r->load = f;
        if (r->wat < 0 && alive(A1, ACTOR_EN_ARROW) && (A1->actor.bgCheckFlags & BGCHECKFLAG_WATER)) r->wat = f;
        c = count(watch); if (c > prevCount) spawnedCount = 1; if (alive(X, watch)) r->atX = 1;
        if (r->killed < 0 && r->atX && !alive(X, watch) && r->wat == f) r->killed = f;
        prevCount = c;
        if (verbose && (f % 10 == 0 || f == r->req || f == r->load || f == r->wat || f == r->wat + 1)) printf("  frame %3d  Link x %6.1f  room %d%s  arrow y %7.1f%s | flame's address: %s\n", f, gP->actor.world.pos.x, gPlay.roomCtx.curRoom.num, gPlay.roomCtx.status ? " (loading)" : "", A1->actor.world.pos.y, r->wat == f ? " MEETS WATER" : alive(A1, ACTOR_EN_ARROW) ? "" : " (gone)", ownerName(X, b));
    }
    r->x = gP->actor.world.pos.x; r->room = gPlay.roomCtx.curRoom.num; r->guards = count(ACTOR_EN_GUARD_NUTS); r->clear = Flags_GetClearTemp(&gPlay, 1);
    gLoadDelay = 0;
}
static void endToEnd(void) {
    Walk r; int d, k, dl; gVerbose = 0;
    printf("== Link shoots a crystal switch 12 degrees above level, turns right and runs through a loading plane 280 units away (all input is stick and buttons)\n");
    walk(0, 280, 0, 2, 1, &r);
    printf("  -> next loading plane deleted on frame %d. Link keeps running to x = %.0f, past where it stood (x = 730): room number still %d, guards of room 2 present: %d\n", r.killed, r.x, r.room, r.guards);
    walk(0, 280, 1, 2, 0, &r);
    printf("  control (arrow forgets the flame): deleted %s; at x = %.0f room number %d, guards of room 2 present: %d\n\n", r.killed < 0 ? "no" : "YES", r.x, r.room, r.guards);
    walk(1, 280, 0, 2, 0, &r);
    printf("== same, but the next room has one enemy (same kind as one on this side) and no other loading plane: enemy deleted on frame %d, room counts as cleared: %s\n", r.killed, r.clear ? "yes" : "no");
    walk(1, 280, 1, 2, 0, &r); printf("  control: deleted %s, room counts as cleared: %s\n\n", r.killed < 0 ? "no" : "YES", r.clear ? "yes" : "no");
    printf("== does it matter which room the water is listed for? (same run)\n");
    { static int wr[] = { 0x3F, 1, 0 }; static const char* wn[] = { "all rooms", "the new room", "the old room" }; for (k = 0; k < 3; k++) { sWaterRoom = wr[k]; walk(0, 280, 0, 2, 0, &r); printf("  water listed for %-13s: next plane deleted: %s\n", wn[k], r.killed >= 0 ? "yes" : "no"); } sWaterRoom = 0x3F; printf("\n"); }
    printf("== how far from the plane he may stand when he lets go of the arrow (X = next plane deleted), by frames the room takes to load\n  distance:   "); for (d = 50; d <= 475; d += 25) printf("%4d", d); printf("\n");
    for (dl = 0; dl <= 9; dl += 3) { printf("  %d frames  : ", dl); for (d = 50; d <= 475; d += 25) { walk(0, d, 0, dl, 0, &r); printf("   %c", r.killed >= 0 ? 'X' : '.'); } printf("\n"); }
}

int main(int argc, char** argv) {
    extern void setbuf(void*, char*); extern void* stdout;
    const char* c = argc > 1 ? argv[1] : "proof";
    setbuf(stdout, NULL);
    if (argc > 2 && !strcmp(argv[2], "-v")) gVerbose = 2;
    if (!strcmp(c, "proof")) { int v = gVerbose; proof(); gVerbose = v; firstPerson(); }
    if (!strcmp(c, "windows")) windows();
    if (!strcmp(c, "aim")) aim();
    if (!strcmp(c, "frozen")) frozen();
    if (!strcmp(c, "door")) door();
    if (!strcmp(c, "held")) held();
    if (!strcmp(c, "walk")) endToEnd();
    return 0;
}
