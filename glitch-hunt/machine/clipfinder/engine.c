/*
 * clipfinder engine: loads one scene mesh into the game's own collision code and looks for places where a rolling
 * Goron goes through a wall (lead c014-0). Usage and the input format: README.md, clipfinder.py.
 *
 * REAL game code, compiled unmodified from the decomp (build.sh): z_player.c, z_player_lib.c, z_actor.c, z_bgcheck.c,
 * z_bg_collect.c, sys_math3d.c, sys_math_atan.c, z_lib.c and the maths files. Every frame of every simulated roll is one
 * call of the real Player_UpdateCommon; every probe below is one of the game's own BgCheck_* functions.
 * NOT game code: this file and the generated stand-ins (animation, camera, audio, effects), as in the c014-0 harness.
 */
#include "z64player.h"
#include "global.h"
#include "z64horse.h"

extern int printf(const char*, ...);
extern void* calloc(unsigned int, unsigned int);
extern void* realloc(void*, unsigned int);
extern void* memset(void*, int, unsigned int);
extern void* memcpy(void*, const void*, unsigned int);
extern int strcmp(const char*, const char*);
extern int atoi(const char*);
extern double atof(const char*);
extern void* fopen(const char*, const char*);
extern unsigned fread(void*, unsigned, unsigned, void*);
extern int fclose(void*);
extern int clock(void);
extern void exit(int);
extern void qsort(void*, unsigned, unsigned, int (*)(const void*, const void*));

/* from the real z_player.c / z_player_lib.c */
void Player_UpdateCommon(Player* this, PlayState* play, Input* input);
void Player_Action_Idle(Player* this, PlayState* play);
void Player_Action_96(Player* this, PlayState* play);
s32 Player_SetAction(PlayState* play, Player* this, PlayerActionFunc actionFunc, s32 arg3);
void Player_InitItemAction(PlayState* play, Player* this, PlayerItemAction itemAction);
void func_808309CC(PlayState* play, Player* this);
extern PlayerAgeProperties sPlayerAgeProperties[PLAYER_FORM_MAX];
void func_80123140(PlayState* play, Player* player);

/* ---- hand-written stand-ins (same as the c014-0 harness) ---- */
SaveContext gSaveContext;
RegEditor* gRegEditor;
static s16 gCamYaw;
static Camera sCam;
s16 Camera_GetInputDirYaw(Camera* c) { return gCamYaw; }
Camera* Play_GetCamera(PlayState* p, s16 id) { return &sCam; }
s32 PlayerAnimation_Update(PlayState* p, SkelAnime* s) { return true; }
s16 CutsceneManager_GetCurrentCsId(void) { return -1; }
void* THA_AllocTailAlign(TwoHeadArena* t, size_t n, uintptr_t m) { return calloc(1, n + 16); }
void* THA_AllocTailAlign16(TwoHeadArena* t, size_t n) { return calloc(1, n + 16); }
void bzero(void* p, unsigned int n) { memset(p, 0, n); }
f32 __libm_qnan_f = __builtin_nanf("");
static u8 sEffect[0x400];
void* Effect_GetByIndex(s32 i) { return sEffect; }

static PlayState* play;
static Player* pl;
#define CC (&play->colCtx)
#define H 26.8f      /* height of the game's wall test above the feet (z_player.c:11708) */
#define RAD 19.5f    /* Goron wallCheckRadius (z_player.c:867) */

/* ---- scene ---- */
static int nV, nP, nS, nW, nSp;
static Vec3s* sVtx;
static CollisionPoly* sPoly;
static SurfaceType* sSurf;
static WaterBox* sWater;
static Vec3f* sSpawn;
static CollisionHeader sHeader;
static f32 gMinY;

static int idx(CollisionPoly* p) { return (p >= sPoly && p < sPoly + nP) ? (int)(p - sPoly) : -1; }
static int isFloor(int i) { return sPoly[i].normal.y > 16383 && !(sPoly[i].flags_vIA & 0x4000); }
static int isWall(int i) { return sPoly[i].normal.y <= 16383 && sPoly[i].normal.y >= -26213 && !(sPoly[i].flags_vIA & 0x4000); }
static Vec3s* vtx(int p, int k) { return &sVtx[(k == 0 ? sPoly[p].flags_vIA : k == 1 ? sPoly[p].flags_vIB : sPoly[p].vIC) & 0x1FFF]; }
static int exitOf(int p) { return p < 0 ? 0 : (sSurf[sPoly[p].type].data[0] >> 8) & 0x1F; }
static int propOf(int p) { return p < 0 ? 0 : (sSurf[sPoly[p].type].data[0] >> 26) & 0xF; }
static int isVoid(int p) { int q = propOf(p); return q == 5 || q == 12 || q == 13; } /* z_player.c:6494: falling in = respawn */

static void setScene(CollisionHeader* h, int sceneId) {
    memset(CC, 0, sizeof(*CC));
    play->sceneId = sceneId;
    BgCheck_Allocate(CC, play, h); /* real */
}

static void loadScene(const char* fn) {
    int hd[13], *b, i, n;
    void* f = fopen(fn, "rb");

    if (!f || fread(hd, 4, 13, f) != 13 || hd[0] != 0x434C4950) { printf("{\"error\": \"cannot read %s\"}\n", fn); exit(2); }
    nV = hd[2]; nP = hd[3]; nS = hd[4]; nW = hd[5]; nSp = hd[6];
    sVtx = calloc(nV + 1, sizeof(Vec3s)); sPoly = calloc(nP + 1, sizeof(CollisionPoly));
    sSurf = calloc(nS + 1, sizeof(SurfaceType)); sWater = calloc(nW + 1, sizeof(WaterBox)); sSpawn = calloc(nSp + 1, sizeof(Vec3f));
    n = nV * 3 + nP * 8 + nS * 2 + nW * 6 + nSp * 3;
    b = calloc(n + 1, 4);
    if (fread(b, 4, n, f) != n) { printf("{\"error\": \"short file %s\"}\n", fn); exit(2); }
    fclose(f);
    for (i = 0; i < nV; i++, b += 3) { sVtx[i].x = b[0]; sVtx[i].y = b[1]; sVtx[i].z = b[2]; }
    for (i = 0; i < nP; i++, b += 8) {
        sPoly[i].type = b[0]; sPoly[i].flags_vIA = b[1]; sPoly[i].flags_vIB = b[2]; sPoly[i].vIC = b[3];
        sPoly[i].normal.x = b[4]; sPoly[i].normal.y = b[5]; sPoly[i].normal.z = b[6]; sPoly[i].dist = b[7];
    }
    for (i = 0; i < nS; i++, b += 2) { sSurf[i].data[0] = b[0]; sSurf[i].data[1] = b[1]; }
    for (i = 0; i < nW; i++, b += 6) {
        sWater[i].minPos.x = b[0]; sWater[i].minPos.y = b[1]; sWater[i].minPos.z = b[2];
        sWater[i].xLength = b[3]; sWater[i].zLength = b[4];
        sWater[i].properties = b[5] | (WATERBOX_ROOM_ALL << 13); /* count water in every room, loaded or not */
    }
    for (i = 0; i < nSp; i++, b += 3) { sSpawn[i].x = b[0]; sSpawn[i].y = b[1]; sSpawn[i].z = b[2]; }
    sHeader.minBounds.x = hd[7]; sHeader.minBounds.y = hd[8]; sHeader.minBounds.z = hd[9];
    sHeader.maxBounds.x = hd[10]; sHeader.maxBounds.y = hd[11]; sHeader.maxBounds.z = hd[12];
    sHeader.numVertices = nV; sHeader.vtxList = sVtx; sHeader.numPolygons = nP; sHeader.polyList = sPoly;
    sHeader.surfaceTypeList = sSurf; sHeader.numWaterBoxes = nW; sHeader.waterBoxes = sWater;
    gMinY = hd[8];
    setScene(&sHeader, hd[1]);
}

/* ---- the collision call of the player, watched ---- */
static int gHide; /* control: hand the collision call the flags of a player who is not rolling */
static struct { int hit, wall, floor, level; Vec3f from, to, at; f32 dy; } gEv;

void __real_Actor_UpdateBgCheckInfo(PlayState*, Actor*, f32, f32, f32, u32);
void __wrap_Actor_UpdateBgCheckInfo(PlayState* p, Actor* a, f32 h, f32 r, f32 c, u32 fl) {
    Vec3f next = a->world.pos, prev = a->prevPos;

    if (gHide && (fl & UPDBGCHECKINFO_FLAG_200)) {
        fl = (fl & ~(UPDBGCHECKINFO_FLAG_100 | UPDBGCHECKINFO_FLAG_200)) | UPDBGCHECKINFO_FLAG_8;
    }
    __real_Actor_UpdateBgCheckInfo(p, a, h, r, c, fl);
    gEv.hit = 0;
    /* the cause: the wall test met a floor first, so the wall result was thrown away (z_actor.c:1712-1721) */
    if ((fl & UPDBGCHECKINFO_FLAG_200) && (a->bgCheckFlags & BGCHECKFLAG_PLAYER_1000) && !(a->bgCheckFlags & BGCHECKFLAG_WALL) &&
        (a->wallPoly != NULL) && (a->wallPoly->normal.y > 0)) {
        Vec3f A = prev, B = a->world.pos, at;
        CollisionPoly* q = NULL;
        s32 bg;

        gEv.level = (h + (next.y - prev.y)) >= 5.0f;
        A.y = next.y + h;
        if (!gEv.level && BgCheck_EntityLineTest3(CC, &prev, &next, &at, &q, 1, 1, 0, 1, &bg, a, 1.0f)) A.y = at.y - 1.0f + h;
        B.y = A.y;
        /* did the move go through the front of a wall at the height the game tests? */
        if (BgCheck_EntityLineTest3(CC, &A, &B, &at, &q, 1, 0, 0, 1, &bg, a, 1.0f)) {
            gEv.hit = 1; gEv.wall = idx(q); gEv.floor = idx(a->wallPoly);
            gEv.from = prev; gEv.to = a->world.pos; gEv.at = at; gEv.dy = next.y - prev.y;
        }
    }
}

/* ---- player ---- */
static u16 sPrevBtn;
static void step(u16 btn, s8 sx, s8 sy) {
    Input in;

    memset(&in, 0, sizeof(in));
    in.cur.button = btn;
    in.press.button = btn & ~sPrevBtn;
    in.rel.button = sPrevBtn & ~btn;
    in.cur.stick_x = in.rel.stick_x = sx;
    in.cur.stick_y = in.rel.stick_y = sy;
    sPrevBtn = btn;
    Player_UpdateCommon(pl, play, &in);
    pl->actor.colChkInfo.displacement.x = pl->actor.colChkInfo.displacement.y = pl->actor.colChkInfo.displacement.z = 0;
}

static void spawnGoron(const Vec3f* pos, s16 yaw, int magic) {
    memset(pl, 0, sizeof(*pl));
    gSaveContext.save.playerForm = PLAYER_FORM_GORON;
    gSaveContext.save.saveInfo.playerData.health = 0x30;
    gSaveContext.save.saveInfo.playerData.healthCapacity = 0x30;
    gSaveContext.save.saveInfo.playerData.magic = magic ? 0x30 : 0;
    pl->actor.id = ACTOR_PLAYER;
    pl->actor.category = ACTORCAT_PLAYER;
    pl->transformation = PLAYER_FORM_GORON;
    pl->ageProperties = &sPlayerAgeProperties[PLAYER_FORM_GORON];
    pl->currentBoots = pl->prevBoots = PLAYER_BOOTS_GORON;
    pl->actor.floorBgId = pl->actor.wallBgId = BGCHECK_SCENE;
    pl->csId = CS_ID_NONE;
    pl->actor.world.pos = *pos;
    pl->actor.world.rot.y = pl->actor.shape.rot.y = pl->yaw = yaw;
    pl->actor.home.pos = pl->actor.prevPos = pl->actor.world.pos;
    pl->actor.bgCheckFlags = BGCHECKFLAG_GROUND;
    pl->actor.terminalVelocity = -20.0f;
    pl->fallStartHeight = pos->y;
    pl->unk_D68 = pos->y;
    func_80123140(play, pl);  /* real */
    Actor_SetMovementScale(3); /* real; 20 fps */
    pl->itemAction = pl->heldItemAction = PLAYER_IA_NONE;
    pl->heldItemId = ITEM_NONE;
    Player_InitItemAction(play, pl, PLAYER_IA_NONE); /* real */
    func_808309CC(play, pl);                         /* real */
    Player_SetAction(play, pl, Player_Action_Idle, 1); /* real */
    gCamYaw = yaw;
    sPrevBtn = 0;
}

static void cleanPlay(void) { /* undo what touching an exit or a void sets */
    play->transitionTrigger = 0; play->transitionMode = 0; gSaveContext.respawnFlag = 0;
}

/* a Goron that has been rolling straight on flat ground long enough: [0] plain, [1] spiked. Made by the real code. */
static Player sSnap[2];
static f32 sNeed[2]; /* straight distance from standing still until full speed (and spikes) */
static void makeSnaps(void) {
    static Vec3s v[4] = { { -30000, 0, -30000 }, { -30000, 0, 30000 }, { 30000, 0, 30000 }, { 30000, 0, -30000 } };
    static CollisionPoly q[2] = { { 0, { 0, 1, 2 }, { 0, 32767, 0 }, 0 }, { 0, { 0, 2, 3 }, { 0, 32767, 0 }, 0 } };
    static SurfaceType s[1];
    static CollisionHeader h;
    Vec3f o = { 0, 0, 0 };
    int k, f;

    h.minBounds = v[0]; h.maxBounds = v[2]; h.numVertices = 4; h.vtxList = v; h.numPolygons = 2; h.polyList = q; h.surfaceTypeList = s;
    setScene(&h, 0x0A);
    for (k = 0; k < 2; k++) {
        spawnGoron(&o, 0, k);
        for (f = 1; f < 160; f++) {
            step((f >= 3) ? BTN_A : 0, 0, 60);
            if (!sNeed[k] && pl->speedXZ > (k ? 17.99f : 15.59f) && (!k || (pl->stateFlags3 & PLAYER_STATE3_80000))) sNeed[k] = pl->actor.world.pos.z;
        }
        sSnap[k] = *pl;
    }
}

/* the game's own floor raycast for the player. up = how far above p to start */
static int floorAt(const Vec3f* p, f32 up, f32* y) {
    Vec3f q = *p;
    CollisionPoly* fp;
    s32 bg;

    q.y += up;
    *y = BgCheck_EntityRaycastFloor5_2(play, CC, &fp, &bg, &pl->actor, &q);
    return (*y <= BGCHECK_Y_MIN) ? -1 : idx(fp);
}
/* the game's own line test. walls only, front faces only. returns polygon or -1 */
static int wallBetween(f32 ax, f32 az, f32 bx, f32 bz, f32 y) {
    Vec3f a, b, at;
    CollisionPoly* q;
    s32 bg;

    a.x = ax; a.y = y; a.z = az; b.x = bx; b.y = y; b.z = bz;
    return BgCheck_EntityLineTest3(CC, &a, &b, &at, &q, 1, 0, 0, 1, &bg, &pl->actor, 1.0f) ? idx(q) : -1;
}
static f32 planeDist(int p, const Vec3f* v) {
    CollisionPoly* q = &sPoly[p];
    return Math3D_DistPlaneToPos(COLPOLY_GET_NORMAL(q->normal.x), COLPOLY_GET_NORMAL(q->normal.y), COLPOLY_GET_NORMAL(q->normal.z), q->dist, (Vec3f*)v);
}

static int startRoll(int spiked, const Vec3f* pos, s16 yaw) {
    CollisionPoly* fp;
    s32 bg;
    Vec3f q = *pos;

    *pl = sSnap[spiked];
    cleanPlay();
    gSaveContext.save.saveInfo.playerData.magic = spiked ? 0x30 : 0;
    pl->actor.world.pos = pl->actor.home.pos = pl->actor.prevPos = *pos;
    pl->yaw = pl->actor.world.rot.y = pl->actor.shape.rot.y = pl->actor.home.rot.y = yaw;
    pl->fallStartHeight = pos->y;
    pl->unk_D68 = pos->y;
    q.y += 20.0f;
    pl->actor.floorHeight = BgCheck_EntityRaycastFloor5_2(play, CC, &fp, &bg, &pl->actor, &q);
    if (fp == NULL) return 0;
    pl->actor.floorPoly = fp;
    pl->actor.wallPoly = NULL;
    gCamYaw = yaw;
    sPrevBtn = BTN_A;
    return 1;
}

enum { E_NONE, E_FLOOR, E_WATER, E_EXIT, E_VOIDFLOOR, E_OUT };
typedef struct {
    int ok, frame, wall, floor, level, launchPoly;
    Vec3f from, to, at, launch; /* launch = last position on the ground before leaving it */
    f32 dy;
    int end, endPoly;           /* what the player is on after the clip */
    Vec3f endPos;
} Tr;

#define MAXREC 200
static f32 sRec[MAXREC][3];
static int sRecN, sRecCross;

/* one roll with the real player code: A held, stick straight ahead. settle > 0: after the clip, follow the player until he
 * stands on something or has fallen for `settle` frames */
static Tr roll(int spiked, const Vec3f* start, s16 yaw, int maxF, int landStop, int settle) {
    Tr t;
    int f, after = 0, air = 0, landed = 0;

    memset(&t, 0, sizeof(t));
    t.wall = t.floor = t.endPoly = t.launchPoly = -1;
    sRecN = 0; sRecCross = -1;
    if (!startRoll(spiked, start, yaw)) return t;
    t.launch = *start;
    t.launchPoly = idx(pl->actor.floorPoly);
    for (f = 1; f <= maxF + settle; f++) {
        int g;

        gEv.hit = 0;
        step(BTN_A, 0, 60);
        g = (pl->actor.bgCheckFlags & BGCHECKFLAG_GROUND) != 0;
        if (sRecN < MAXREC) { sRec[sRecN][0] = pl->actor.world.pos.x; sRec[sRecN][1] = pl->actor.world.pos.y; sRec[sRecN][2] = pl->actor.world.pos.z; sRecN++; }
        if (t.frame) {
            after++;
            if (after == 2) t.ok = planeDist(t.wall, &pl->actor.world.pos) < 0.0f;
            if (after >= 2 && (!t.ok || !settle)) break;
        } else if (gEv.hit) {
            t.frame = f; t.wall = gEv.wall; t.floor = gEv.floor; t.level = gEv.level;
            t.from = gEv.from; t.to = gEv.to; t.at = gEv.at; t.dy = gEv.dy;
            sRecCross = sRecN - 1;
        }
        if (t.frame) {
            if (settle && t.end == E_NONE) {
                if (g || (pl->actor.bgCheckFlags & BGCHECKFLAG_WATER)) {
                    t.endPoly = idx(pl->actor.floorPoly); t.endPos = pl->actor.world.pos;
                    t.end = exitOf(t.endPoly) ? E_EXIT : isVoid(t.endPoly) ? E_VOIDFLOOR : (pl->actor.bgCheckFlags & BGCHECKFLAG_WATER) && pl->actor.depthInWater > 20.0f ? E_WATER : E_FLOOR;
                } else if (after >= settle || pl->actor.world.pos.y < gMinY - 400.0f) {
                    t.end = E_OUT; t.endPos = pl->actor.world.pos;
                }
            }
            if (t.end != E_NONE && after >= 8) break;
            continue;
        }
        if (pl->actor.bgCheckFlags & BGCHECKFLAG_WALL) break;
        if (pl->actionFunc != Player_Action_96) break;
        if (f > maxF) break;
        if (g) {
            if (air >= 5 && ++landed > landStop) break;
            if (!landed) { air = 0; t.launch = pl->actor.world.pos; t.launchPoly = idx(pl->actor.floorPoly); }
            if (exitOf(idx(pl->actor.floorPoly))) break;
        } else {
            air++;
            if (landed) { landed = 0; }
        }
        if (pl->actor.world.pos.y < gMinY - 100.0f) break;
    }
    return t;
}

/* ---- groups of polygons ---- */
static int* gWallGrp; /* wall polygons of one flat face share a number */
static int find(int* u, int i) { while (u[i] != i) { u[i] = u[u[i]]; i = u[i]; } return i; }
static int samePlane(int a, int b, f32 tol) {
    f32 d = ((f32)sPoly[a].normal.x * sPoly[b].normal.x + (f32)sPoly[a].normal.y * sPoly[b].normal.y + (f32)sPoly[a].normal.z * sPoly[b].normal.z) / (32767.0f * 32767.0f);
    return d > tol && ABS_ALT(sPoly[a].dist - sPoly[b].dist) <= 3;
}
static int *vHead, *vNext, *cId; /* corner lists per distinct coordinate */
static int nC;
static int cmpV(const void* a, const void* b) {
    Vec3s *p = &sVtx[*(int*)a], *q = &sVtx[*(int*)b];
    return p->x != q->x ? p->x - q->x : p->y != q->y ? p->y - q->y : p->z - q->z;
}
static void buildGroups(void) {
    int *o = calloc(nV + 1, 4), i, k, j, m;

    cId = calloc(nV + 1, 4);
    for (i = 0; i < nV; i++) o[i] = i;
    qsort(o, nV, 4, cmpV);
    for (i = 0; i < nV; i++) { if (i && cmpV(&o[i], &o[i - 1])) nC++; cId[o[i]] = nC; }
    nC++;
    vHead = calloc(nC + 1, 4); vNext = calloc(nP * 3 + 3, 4);
    for (i = 0; i <= nC; i++) vHead[i] = -1;
    for (i = 0; i < nP; i++) for (k = 0; k < 3; k++) { int c = cId[vtx(i, k) - sVtx]; vNext[i * 3 + k] = vHead[c]; vHead[c] = i * 3 + k; }
    gWallGrp = calloc(nP + 1, 4);
    for (i = 0; i < nP; i++) gWallGrp[i] = i;
    for (i = 0; i < nC; i++) for (j = vHead[i]; j >= 0; j = vNext[j]) for (m = vNext[j]; m >= 0; m = vNext[m]) {
        int a = j / 3, b = m / 3;
        if (isWall(a) && isWall(b) && samePlane(a, b, 0.9995f)) gWallGrp[find(gWallGrp, a)] = find(gWallGrp, b);
    }
    for (i = 0; i < nP; i++) gWallGrp[i] = find(gWallGrp, i);
}
/* the other floor polygon on edge (corner k -> k+1) of polygon i, or -1 */
static int across(int i, int k) {
    int a = cId[vtx(i, k) - sVtx], b = cId[vtx(i, (k + 1) % 3) - sVtx], j, m;

    for (j = vHead[a]; j >= 0; j = vNext[j]) {
        int q = j / 3;
        if (q == i || !isFloor(q)) continue;
        for (m = 0; m < 3; m++) if (cId[vtx(q, m) - sVtx] == b) return q;
    }
    return -1;
}

/* ---- where can you walk? ---- */
enum { M_WALK = 1, M_DROP = 2, M_CLIMB = 4, M_JUMP = 8, M_LADDER = 16 };
typedef struct { int to; short kind; int next; } Link;
static Link* sLink; static int nLink, capLink; static int* sLinkHead; static int* gComp; /* walking component */
static f32* sArea;
static void link(int a, int b, int kind) {
    int j;
    if (a == b || b < 0 || a < 0) return;
    for (j = sLinkHead[a]; j >= 0; j = sLink[j].next) if (sLink[j].to == b) { sLink[j].kind |= kind; return; }
    if (nLink == capLink) { capLink = capLink ? capLink * 2 : 65536; sLink = realloc(sLink, capLink * sizeof(Link)); }
    sLink[nLink].to = b; sLink[nLink].kind = kind; sLink[nLink].next = sLinkHead[a]; sLinkHead[a] = nLink++;
}
static f32 standY(const Vec3f* p, f32 y) { /* height you are at: on the floor, or floating */
    f32 s; WaterBox* w;
    if (BgCheck_GetWaterSurfaceNoBgIdAlt(play, CC, p->x, p->z, &s, &w) && s > y + 30.0f) return s;
    return y;
}
static int climbable(int w) { return (sPoly[w].type < nS) && (SurfaceType_GetWallFlags(CC, &sPoly[w], BGCHECK_SCENE) & (WALL_FLAG_1 | WALL_FLAG_2 | WALL_FLAG_3)); }
static void linkEdge(int f, Vec3f p, f32 ox, f32 oz) {
    static const f32 K[] = { 3.0f, 12.0f, 25.0f }, UP[] = { 19.0f, 112.0f }, J[] = { 60.0f, 100.0f, 140.0f };
    int k, s, open = 0, w;
    f32 y0 = standY(&p, p.y), h;
    Vec3f q;

    w = wallBetween(p.x - ox * 2, p.z - oz * 2, p.x + ox * 25, p.z + oz * 25, y0 + H);
    if (w >= 0 && climbable(w)) { link(f, nP + gWallGrp[w], M_LADDER); link(nP + gWallGrp[w], f, M_LADDER); }
    for (k = 0; k < 3; k++) for (s = 0; s < 2; s++) {
        int g; f32 up;
        q.x = p.x + ox * K[k]; q.z = p.z + oz * K[k]; q.y = y0;
        g = floorAt(&q, UP[s], &h);
        if (g < 0 || !isFloor(g)) continue;
        h = standY(&q, h);
        up = h - y0;
        if (wallBetween(p.x - ox * 2, p.z - oz * 2, q.x, q.z, (up > 0 ? h : y0) + H) >= 0) continue;
        if (up > 111.0f) continue; /* highest ledge any normal form can grab (z_player.c unk_0C; human 71) */
        if (up > -19.0f && up < 19.0f) open = 1;
        link(f, g, up > 19.0f ? M_CLIMB : up < -19.0f ? M_DROP : M_WALK);
    }
    if (!open && wallBetween(p.x - ox * 2, p.z - oz * 2, p.x + ox * 25, p.z + oz * 25, y0 + H) < 0) {
        for (k = 0; k < 3; k++) { /* running jump over a gap */
            int g;
            q.x = p.x + ox * J[k]; q.z = p.z + oz * J[k]; q.y = y0;
            if (wallBetween(p.x - ox * 2, p.z - oz * 2, q.x, q.z, y0 + H + 10.0f) >= 0) break;
            g = floorAt(&q, 40.0f, &h);
            if (g >= 0 && isFloor(g)) link(f, g, M_JUMP);
        }
    }
}
static void edgeInfo(int i, int k, Vec3f* a, Vec3f* b, f32* ox, f32* oz, f32* len) {
    Vec3s *p = vtx(i, k), *q = vtx(i, (k + 1) % 3), *r = vtx(i, (k + 2) % 3);
    f32 dx = q->x - p->x, dz = q->z - p->z, l = sqrtf(dx * dx + dz * dz);

    a->x = p->x; a->y = p->y; a->z = p->z; b->x = q->x; b->y = q->y; b->z = q->z;
    *len = l;
    if (l < 0.5f) { *ox = *oz = 0; return; }
    *ox = dz / l; *oz = -dx / l;
    if (*ox * (r->x - p->x) + *oz * (r->z - p->z) > 0) { *ox = -*ox; *oz = -*oz; }
}
static void buildWalk(void) {
    int i, k, j, n;

    sLinkHead = calloc(nP * 2 + 2, 4); gComp = calloc(nP + 1, 4); sArea = calloc(nP + 1, sizeof(f32));
    for (i = 0; i < nP * 2 + 2; i++) sLinkHead[i] = -1;
    for (i = 0; i < nP; i++) {
        Vec3s *a = vtx(i, 0), *b = vtx(i, 1), *c = vtx(i, 2);
        gComp[i] = i;
        sArea[i] = isFloor(i) ? fabsf((f32)(b->x - a->x) * (c->z - a->z) - (f32)(c->x - a->x) * (b->z - a->z)) * 0.5f : 0.0f;
    }
    for (i = 0; i < nP; i++) {
        if (!isFloor(i)) continue;
        for (k = 0; k < 3; k++) {
            Vec3f a, b, p; f32 ox, oz, len; int q = across(i, k);
            edgeInfo(i, k, &a, &b, &ox, &oz, &len);
            if (len < 0.5f) continue;
            if (q >= 0) { /* shared edge: walkable unless a wall stands on it */
                for (j = 0; j < 3; j++) {
                    f32 t = 0.2f + 0.3f * j;
                    p.x = a.x + (b.x - a.x) * t; p.y = a.y + (b.y - a.y) * t; p.z = a.z + (b.z - a.z) * t;
                    if (wallBetween(p.x - ox * 4, p.z - oz * 4, p.x + ox * 4, p.z + oz * 4, p.y + H) < 0) { link(i, q, M_WALK); break; }
                }
                if (j < 3) continue;
            }
            n = (int)(len / 40.0f) + 2;
            for (j = 0; j < n; j++) {
                f32 t = (j + 0.5f) / n;
                p.x = a.x + (b.x - a.x) * t; p.y = a.y + (b.y - a.y) * t; p.z = a.z + (b.z - a.z) * t;
                linkEdge(i, p, ox, oz);
            }
        }
    }
    for (i = 0; i < nP; i++) { /* floors at the top and foot of climbable walls */
        if (!isWall(i) || !climbable(i)) continue;
        for (k = 0; k < 3; k++) for (j = -1; j <= 1; j += 2) {
            Vec3f p; f32 h; int g;
            p.x = vtx(i, k)->x + COLPOLY_GET_NORMAL(sPoly[i].normal.x) * 12 * j; p.z = vtx(i, k)->z + COLPOLY_GET_NORMAL(sPoly[i].normal.z) * 12 * j; p.y = vtx(i, k)->y;
            g = floorAt(&p, 20.0f, &h);
            if (g >= 0 && isFloor(g) && fabsf(h - p.y) < 40.0f) { link(nP + gWallGrp[i], g, M_LADDER); link(g, nP + gWallGrp[i], M_LADDER); }
        }
    }
    for (i = 0; i < nP; i++) for (j = sLinkHead[i]; j >= 0; j = sLink[j].next)
        if ((sLink[j].kind & M_WALK) && sLink[j].to < nP) gComp[find(gComp, i)] = find(gComp, sLink[j].to);
    for (i = 0; i < nP; i++) gComp[i] = find(gComp, i);
}
static int* sQueue;
static void flood(u8* seen, int from, int kinds) { /* adds to seen. exits and void floors are entered but not crossed */
    int a = 0, b = 0, j;
    if (from < 0) return;
    if (!sQueue) sQueue = calloc(nP * 2 + 2, 4);
    if (seen[from]) return;
    seen[from] = 1; sQueue[b++] = from;
    while (a < b) {
        int i = sQueue[a++];
        if (i < nP && (exitOf(i) || isVoid(i)) && i != from) continue;
        for (j = sLinkHead[i]; j >= 0; j = sLink[j].next)
            if ((sLink[j].kind & kinds) && !seen[sLink[j].to]) { seen[sLink[j].to] = 1; sQueue[b++] = sLink[j].to; }
    }
}

/* ---- finding candidates ---- */
#define NDIR 128
static f32 dX[NDIR], dZ[NDIR];
typedef struct { Vec3f p; int poly; short dir, spiked, level, run, n; int mask; int wall; Vec3f at, from, to; int endPoly; } Hit;
static Hit* sHit; static int nHit, capHit;
static int cSamples, cTraces, cCoarse, cSims;
static int gPart, gParts = 1;

static void addHit(Hit h) {
    if (nHit == capHit) { capHit = capHit ? capHit * 2 : 4096; sHit = realloc(sHit, capHit * sizeof(Hit)); }
    sHit[nHit++] = h;
}

/* fast look ahead without the player code: same steps as the real roll, game's own line tests. 1 = lands hard enough with
 * a wall within reach. Tolerances are wide on purpose: the real code decides afterwards. */
static int trace(const Vec3f* p, int d, int spiked, f32 ph, f32 cp, f32 sp, f32* fallOut) {
    f32 B = spiked ? 18.0f : 15.6f, g = spiked ? -1.0f : -1.4f, sx = B * cp * 1.5f, vy = B * sp, y, py, x, z, px, pz, dy = 0, h;
    int n;
    Vec3f q;

    cTraces++;
    y = p->y - (sx - ph) * (sp / cp);
    vy -= 1.4f;
    py = y; y += vy * 1.5f;
    x = p->x + dX[d] * ph; z = p->z + dZ[d] * ph;
    if (vy < 0) vy = 0;
    q.x = x; q.y = py; q.z = z;
    if (floorAt(&q, 50.0f, &h) >= 0 && h >= y) { *fallOut = 0; return 0; }
    for (n = 2; n < 70; n++) {
        px = x; pz = z; py = y;
        vy += g; if (vy < -20.0f) vy = -20.0f;
        dy = vy * 1.5f; y += dy; x += dX[d] * sx; z += dZ[d] * sx;
        *fallOut = dy;
        if (dy < -21.8f) {
            Vec3f a, b, at; CollisionPoly* fp; s32 bg;
            a.x = px; a.y = py; a.z = pz; b.x = x; b.y = y; b.z = z;
            if (BgCheck_EntityLineTest3(CC, &a, &b, &at, &fp, 0, 1, 0, 1, &bg, &pl->actor, 1.0f))
                return wallBetween(px - dX[d] * 6, pz - dZ[d] * 6, x + dX[d] * 7, z + dZ[d] * 7, at.y + 25.8f) >= 0;
            if (y < gMinY) return 0;
        } else {
            q.x = x; q.y = py; q.z = z;
            if (floorAt(&q, 50.0f, &h) >= 0 && h >= y) return 0;
        }
        if (wallBetween(px, pz, x - dX[d] * 8, z - dZ[d] * 8, y + H) >= 0) return 0;
    }
    return 0;
}

/* how many full steps of run-up exist behind p? (3, 2, 1 or 0) */
static int runup(const Vec3f* p, int d, f32 sx, f32 tanp) {
    int k; f32 h, y = p->y; Vec3f q;
    for (k = 1; k <= 4; k++) {
        q.x = p->x - dX[d] * sx * k; q.z = p->z - dZ[d] * sx * k; q.y = y;
        if (floorAt(&q, 40.0f, &h) < 0 || fabsf(h - (k == 1 ? p->y - tanp * sx : y)) > 38.0f) break;
        if (wallBetween(q.x, q.z, q.x + dX[d] * sx, q.z + dZ[d] * sx, (h > y ? h : y) + H) >= 0) break;
        y = h;
    }
    return k > 1 ? (k - 2 > 0 ? k - 2 : 0) : -1; /* one step is kept for the start offset */
}

static void place(Vec3f* s, const Vec3f* p, int d, f32 back, f32 up) {
    f32 h;
    s->x = p->x - dX[d] * back; s->z = p->z - dZ[d] * back; s->y = p->y;
    if (floorAt(s, up, &h) >= 0) s->y = h;
}

#define NPH 9
/* the real player code on 9 start offsets that cover one full step */
static void coarse(const Vec3f* p, int poly, int d, int spiked, int level, int run, f32 sx, int maxF) {
    Hit h; int k;

    cCoarse++;
    memset(&h, 0, sizeof(h));
    for (k = 0; k < NPH; k++) {
        Vec3f s; Tr t;
        place(&s, p, d, sx * run + sx * (k + 0.5f) / NPH, 60.0f);
        cSims++;
        t = roll(spiked, &s, (s16)(d * (65536 / NDIR)), maxF, 1, 0);
        if (t.ok) {
            if (!h.n) { h.wall = t.wall; h.at = t.at; h.from = t.from; h.to = t.to; h.level = t.level; }
            h.n++; h.mask |= 1 << k;
        }
    }
    if (h.n) {
        f32 y; Vec3f q = h.to;
        h.p = *p; h.poly = poly; h.dir = d; h.spiked = spiked; h.run = run;
        h.endPoly = floorAt(&q, 50.0f, &y);
        addHit(h);
    }
}

static void findLaunches(void) { /* every edge or crest a Goron can roll off */
    int i, k, j, d, s, m, nn = 0;

    for (i = 0; i < nP; i++) {
        f32 nx, ny, nz;
        if (!isFloor(i) || exitOf(i)) continue;
        nx = COLPOLY_GET_NORMAL(sPoly[i].normal.x); ny = COLPOLY_GET_NORMAL(sPoly[i].normal.y); nz = COLPOLY_GET_NORMAL(sPoly[i].normal.z);
        for (k = 0; k < 3; k++) {
            Vec3f a, b, p; f32 ox, oz, len; int q, n;
            edgeInfo(i, k, &a, &b, &ox, &oz, &len);
            if (len < 2.0f) continue;
            q = across(i, k);
            if (q >= 0) { /* shared edge: only a crest (ground falls away on the other side) can launch */
                f32 lo = 0; for (m = 0; m < 3; m++) { Vec3f c; f32 pd; c.x = vtx(q, m)->x; c.y = vtx(q, m)->y; c.z = vtx(q, m)->z; pd = planeDist(i, &c); if (pd < lo) lo = pd; }
                if (lo > -3.0f) continue;
            }
            n = (int)(len / 26.0f) + 1;
            for (j = 0; j < n; j++) {
                f32 t = (j + 0.5f) / n, h;
                if ((nn++ % gParts) != gPart) continue;
                p.x = a.x + (b.x - a.x) * t; p.y = a.y + (b.y - a.y) * t; p.z = a.z + (b.z - a.z) * t;
                if (q < 0) { /* floor simply goes on in another polygon? */
                    Vec3f o1 = p, o2 = p; f32 h1, h2;
                    o1.x += ox * 6; o1.z += oz * 6; o2.x += ox * 30; o2.z += oz * 30;
                    if (floorAt(&o1, 10.0f, &h1) >= 0 && fabsf(h1 - (p.y - 6 * (nx * ox + nz * oz) / ny)) < 3.0f &&
                        floorAt(&o2, 20.0f, &h2) >= 0 && h2 > p.y - 30 * (nx * ox + nz * oz) / ny - 6.0f) continue;
                }
                cSamples++;
                for (d = 0; d < NDIR; d++) {
                    f32 tanp, cp, sp;
                    if (dX[d] * ox + dZ[d] * oz < 0.08f) continue;
                    if (wallBetween(p.x - dX[d] * 3, p.z - dZ[d] * 3, p.x + dX[d] * 14, p.z + dZ[d] * 14, p.y + H) >= 0) continue;
                    tanp = -(nx * dX[d] + nz * dZ[d]) / ny; cp = 1.0f / sqrtf(1 + tanp * tanp); sp = tanp * cp;
                    for (s = 1; s >= 0; s--) {
                        f32 sx = (s ? 27.0f : 23.4f) * cp, fall; int ok = 0, r;
                        for (m = 0; m < 4 && !ok; m++) {
                            ok = trace(&p, d, s, sx * (m + 0.5f) / 4, cp, sp, &fall);
                            if (!ok && m == 0 && fall > -14.0f) break; /* lands long before it falls fast enough */
                        }
                        if (!ok) continue;
                        r = runup(&p, d, sx, tanp);
                        if (r < 0) continue;
                        coarse(&p, i, d, s, 0, r, sx, 75);
                    }
                }
            }
        }
    }
}

static void findSlopes(void) { /* level ground: a steep floor in front of a wall, or a wall standing on a steep floor */
    int i, d, s, nn = 0;

    for (i = 0; i < nP; i++) {
        f32 nx, ny, nz, x, z, nxz, x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f; int k;
        if (!isFloor(i) || sPoly[i].normal.y > 26213) continue; /* steeper than 37 degrees */
        nx = COLPOLY_GET_NORMAL(sPoly[i].normal.x); ny = COLPOLY_GET_NORMAL(sPoly[i].normal.y); nz = COLPOLY_GET_NORMAL(sPoly[i].normal.z);
        nxz = sqrtf(nx * nx + nz * nz);
        for (k = 0; k < 3; k++) { Vec3s* v = vtx(i, k); if (v->x < x0) x0 = v->x; if (v->x > x1) x1 = v->x; if (v->z < z0) z0 = v->z; if (v->z > z1) z1 = v->z; }
        for (x = (f32)((int)(x0 / 12)) * 12 - 6; x <= x1 + 6; x += 12) for (z = (f32)((int)(z0 / 12)) * 12 - 6; z <= z1 + 6; z += 12) {
            Vec3f p; f32 h;
            p.x = CLAMP(x, x0 + 1, x1 - 1); p.z = CLAMP(z, z0 + 1, z1 - 1);
            p.y = -(nx * p.x + nz * p.z + sPoly[i].dist) / ny;
            if (floorAt(&p, 4.0f, &h) != i) continue;
            if ((nn++ % gParts) != gPart) continue;
            for (d = 0; d < NDIR; d += 2) {
                f32 up = -(nx * dX[d] + nz * dZ[d]) / nxz; /* 1 = straight up the slope */
                if (up < 0.25f && ny > 0.62f) continue;
                if (wallBetween(p.x, p.z, p.x + dX[d] * 40, p.z + dZ[d] * 40, p.y + 3.0f) < 0 && wallBetween(p.x, p.z, p.x + dX[d] * 40, p.z + dZ[d] * 40, p.y + H) < 0) continue;
                for (s = 1; s >= 0; s--) {
                    f32 sx = s ? 27.0f : 23.4f; Vec3f e; int r;
                    /* the roll must be able to come from behind p */
                    for (r = 2; r >= 1; r--) {
                        f32 y2; int k2, good = 1;
                        for (k2 = 1; k2 <= r + 1; k2++) {
                            e.x = p.x - dX[d] * sx * k2; e.z = p.z - dZ[d] * sx * k2; e.y = p.y;
                            if (floorAt(&e, 45.0f, &y2) < 0) good = 0;
                        }
                        if (good) break;
                    }
                    if (r < 1) continue;
                    coarse(&p, i, d, s, 1, r, sx, 7);
                }
            }
        }
    }
}

/* ---- results ---- */
typedef struct { Hit best; int hits, comp, lcomp, bn; f32 score, pick; Vec3f lo, hi; } Spot;
static Spot* sSpot; static int nSpot, capSpot;
static f32 straightRun(const Vec3f* p, s16 yaw, f32 max);

static void cluster(void) {
    int i, j, *own = calloc(nHit + 1, 4);
    for (i = 0; i < nHit; i++) {
        Hit* h = &sHit[i];
        int comp = h->endPoly < 0 ? -1 : gComp[h->endPoly], lc = gComp[h->poly];
        for (j = 0; j < nSpot; j++) {
            Spot* s = &sSpot[j];
            if (s->best.spiked == h->spiked && s->best.level == h->level && gWallGrp[s->best.wall] == gWallGrp[h->wall] && s->comp == comp && s->lcomp == lc) break;
        }
        if (j == nSpot) {
            if (nSpot == capSpot) { capSpot = capSpot ? capSpot * 2 : 256; sSpot = realloc(sSpot, capSpot * sizeof(Spot)); }
            memset(&sSpot[nSpot], 0, sizeof(Spot));
            sSpot[nSpot].best = *h; sSpot[nSpot].comp = comp; sSpot[nSpot].lcomp = lc; sSpot[nSpot].lo = sSpot[nSpot].hi = h->at; nSpot++;
        }
        sSpot[j].hits++; own[i] = j;
        if (h->n > sSpot[j].bn) sSpot[j].bn = h->n;
        if (h->at.x < sSpot[j].lo.x) sSpot[j].lo.x = h->at.x; if (h->at.z < sSpot[j].lo.z) sSpot[j].lo.z = h->at.z;
        if (h->at.x > sSpot[j].hi.x) sSpot[j].hi.x = h->at.x; if (h->at.z > sSpot[j].hi.z) sSpot[j].hi.z = h->at.z;
    }
    /* which of the many lines to show: works for many start offsets, long straight run-up, middle of the usable stretch */
    for (i = 0; i < nHit; i++) {
        Hit* h = &sHit[i]; Spot* s = &sSpot[own[i]]; f32 pick, dx, dz, r, need;
        if (h->n < s->bn - 1) continue;
        dx = h->at.x - (s->lo.x + s->hi.x) * 0.5f; dz = h->at.z - (s->lo.z + s->hi.z) * 0.5f; r = sqrtf(SQ(s->hi.x - s->lo.x) + SQ(s->hi.z - s->lo.z)) * 0.5f + 1.0f;
        need = h->level ? 200.0f : sNeed[h->spiked] + 60.0f;
        pick = h->n * 6 - 8.0f * sqrtf(dx * dx + dz * dz) / r;
        if (pick + 26.0f <= s->pick) continue;
        pick += 26.0f * straightRun(&h->p, (s16)(h->dir * (65536 / NDIR)), need) / need;
        if (pick > s->pick) { s->pick = pick; s->best = *h; }
    }
}

static f32 dirRate(const Hit* h, f32 lat, f32 deg, int n, f32* bestPh, f32* window, int level) {
    /* share of n evenly spread start offsets that go through, for one line */
    s16 yaw = (s16)(h->dir * (65536 / NDIR) + (int)(deg * 182.04444f));
    f32 sx = Math_SinS(yaw), cz = Math_CosS(yaw), st, tanp, y;
    int k, ok = 0, run = 0, bestRun = 0, bestEnd = 0;
    Vec3f p = h->p;
    f32 nx = COLPOLY_GET_NORMAL(sPoly[h->poly].normal.x), ny = COLPOLY_GET_NORMAL(sPoly[h->poly].normal.y), nz = COLPOLY_GET_NORMAL(sPoly[h->poly].normal.z);

    tanp = level ? 0 : (nx * sx + nz * cz) / ny;
    st = (h->spiked ? 27.0f : 23.4f) / sqrtf(1 + tanp * tanp);
    p.x += cz * lat; p.z -= sx * lat;
    for (k = 0; k < n; k++) {
        Vec3f s; f32 back = st * h->run + st * (k + 0.5f) / n;
        Tr t;
        s.x = p.x - sx * back; s.z = p.z - cz * back; s.y = p.y;
        if (floorAt(&s, 60.0f, &y) < 0) { run = 0; continue; }
        s.y = y;
        cSims++;
        t = roll(h->spiked, &s, yaw, level ? 7 : 75, 1, 0);
        if (t.ok && gWallGrp[t.wall] == gWallGrp[h->wall]) { ok++; run++; if (run > bestRun) { bestRun = run; bestEnd = k; } } else run = 0;
    }
    if (bestPh) *bestPh = st * h->run + st * (bestEnd - (bestRun - 1) * 0.5f + 0.5f) / n;
    if (window) *window = st * bestRun / n;
    return (f32)ok / n;
}

static f32 straightRun(const Vec3f* p, s16 yaw, f32 max) { /* straight, open, walkable floor behind p */
    f32 sx = Math_SinS(yaw), cz = Math_CosS(yaw), L = 0, y = p->y, h; Vec3f q;
    while (L < max) {
        q.x = p->x - sx * (L + 20); q.z = p->z - cz * (L + 20); q.y = y;
        if (floorAt(&q, 22.0f, &h) < 0 || fabsf(h - y) > 22.0f) break;
        if (wallBetween(q.x, q.z, p->x - sx * L, p->z - cz * L, (h > y ? h : y) + H) >= 0 || wallBetween(p->x - sx * L, p->z - cz * L, q.x, q.z, (h > y ? h : y) + H) >= 0) break;
        y = h; L += 20;
    }
    return L;
}

static f32 standingRate(const Hit* h, s16 yaw, f32 lat, f32 dist, int n, Vec3f* first) { /* from standing still, real code all the way */
    f32 sx = Math_SinS(yaw), cz = Math_CosS(yaw), y; int k, ok = 0;
    for (k = 0; k < n; k++) {
        Vec3f s; int f, cross = 0, after = 0, w = -1, good = 0;
        f32 back = dist + (h->spiked ? 27.0f : 23.4f) * k / n;
        s.x = h->p.x + cz * lat - sx * back; s.z = h->p.z - sx * lat - cz * back; s.y = h->p.y;
        if (floorAt(&s, 400.0f, &y) < 0) continue;
        s.y = y;
        cleanPlay();
        spawnGoron(&s, yaw, h->spiked);
        for (f = 1; f < 400; f++) {
            gEv.hit = 0;
            step(f >= 3 ? BTN_A : 0, 0, 60);
            if (cross) { if (++after == 2) { good = planeDist(w, &pl->actor.world.pos) < 0; break; } continue; }
            if (gEv.hit) { cross = 1; w = gEv.wall; continue; }
            if (f > 12 && ((pl->actor.bgCheckFlags & BGCHECKFLAG_WALL) || pl->actionFunc != Player_Action_96)) break;
            if (pl->actor.world.pos.y < gMinY - 100) break;
        }
        if (good && gWallGrp[w] == gWallGrp[h->wall]) { if (!ok) *first = s; ok++; }
    }
    return (f32)ok / n;
}

static f32 sumArea(u8* s) { int i; f32 a = 0; for (i = 0; i < nP; i++) if (s[i]) a += sArea[i]; return a; }
static void printExits(const char* key, u8* a, u8* b, u8* c) { /* exits in a that are not in b or c */
    int i, first = 1, e; u8 in[32] = { 0 }, out[32] = { 0 };
    for (i = 0; i < nP; i++) if (a[i]) in[exitOf(i)] = 1;
    for (i = 0; i < nP; i++) if ((b && b[i]) || (c && c[i])) out[exitOf(i)] = 1;
    printf("\"%s\": [", key);
    for (e = 1; e < 32; e++) if (in[e] && !out[e]) { printf("%s%d", first ? "" : ", ", e); first = 0; }
    printf("], ");
}
static int cmpSpot(const void* a, const void* b) { f32 d = ((Spot*)b)->score - ((Spot*)a)->score; return d > 0 ? 1 : d < 0 ? -1 : 0; }

static void report(int maxSpots) {
    static const char* const EN[] = { "none", "floor", "water", "exit", "void floor", "out of bounds" };
    u8 *rs = calloc(nP * 2 + 2, 1), *rl = calloc(nP * 2 + 2, 1), *rlw = calloc(nP * 2 + 2, 1), *rt = calloc(nP * 2 + 2, 1);
    int i, j, k, m;

    for (i = 0; i < nSp; i++) { f32 h; int g = floorAt(&sSpawn[i], 60.0f, &h); if (g >= 0) flood(rs, g, 31); }
    /* cheap value guess to order the expensive measurements: far side not walkable from the start first */
    for (i = 0; i < nSpot; i++) {
        Spot* s = &sSpot[i];
        memset(rl, 0, nP * 2 + 2); flood(rl, s->best.poly, 31);
        s->score = s->best.n + (s->best.endPoly < 0 ? 5 : (!rl[s->best.endPoly] && !rs[s->best.endPoly]) ? 40 : !rl[s->best.endPoly] ? 30 : 0);
    }
    qsort(sSpot, nSpot, sizeof(Spot), cmpSpot);
    printf("\"spots_total\": %d, \"spots\": [", nSpot);
    for (i = 0; i < nSpot && i < maxSpots; i++) {
        Spot* s = &sSpot[i];
        Hit* h = &s->best;
        static const f32 LA[] = { -20, -10, 0, 10, 20 }, AN[] = { -4, -2, 0, 2, 4 };
        f32 best = -1, bl = 0, ba = 0, ph, win, r, human = 0, y, straight, stand = -1; int n = 0, hb = 0; Vec3f st, sf = { 0, 0, 0 }; Tr t; s16 yaw;
        u8 seenLine = 0;

        for (j = 0; j < 5; j++) for (k = 0; k < 5; k++) {
            r = dirRate(h, LA[j], AN[k], 14, NULL, NULL, h->level);
            human += r; n++;
            if (r - 0.0001f * (fabsf(LA[j]) + fabsf(AN[k])) > best) { best = r - 0.0001f * (fabsf(LA[j]) + fabsf(AN[k])); bl = LA[j]; ba = AN[k]; }
        }
        human /= n;
        best = dirRate(h, bl, ba, 108, &ph, &win, h->level);
        gHide = 1; { f32 c = 0; for (j = 0; j < 5; j++) for (k = 0; k < 5; k += 2) c += dirRate(h, LA[j], AN[k], 14, NULL, NULL, h->level); hb = (int)(c * 14 + 0.5f); } gHide = 0;
        yaw = (s16)(h->dir * (65536 / NDIR) + (int)(ba * 182.04444f));
        st.x = h->p.x + Math_CosS(yaw) * bl - Math_SinS(yaw) * ph; st.z = h->p.z - Math_SinS(yaw) * bl - Math_CosS(yaw) * ph; st.y = h->p.y;
        if (floorAt(&st, 60.0f, &y) >= 0) st.y = y;
        t = roll(h->spiked, &st, yaw, h->level ? 7 : 75, 1, 70);
        { Vec3f e = h->p; e.x += Math_CosS(yaw) * bl; e.z -= Math_SinS(yaw) * bl; straight = straightRun(&e, yaw, 2600.0f); }
        printf("%s\n{\"kind\": \"%s\", \"roll\": \"%s\", \"wall\": %d, \"wall_group\": %d, \"launch_poly\": %d, \"yaw\": %d, \"dir_deg\": %.1f, ",
               i ? "," : "", h->level ? "level" : "landing", h->spiked ? "spiked" : "plain", h->wall, gWallGrp[h->wall], h->poly, (u16)yaw, (u16)yaw / 182.04444f);
        printf("\"edge\": [%.1f, %.1f, %.1f], \"start\": [%.2f, %.2f, %.2f], ", h->p.x + Math_CosS(yaw) * bl, h->p.y, h->p.z - Math_SinS(yaw) * bl, st.x, st.y, st.z);
        printf("\"best_rate\": %.4f, \"window\": %.2f, \"aim_rate\": %.4f, \"control_hits\": %d, \"hits\": %d, ", best, win, human, hb, s->hits);
        printf("\"range\": [[%.0f, %.0f], [%.0f, %.0f]], \"straight\": %.0f, \"need\": %.0f, ", s->lo.x, s->lo.z, s->hi.x, s->hi.z, straight, sNeed[h->spiked]);
        /* frames before the wall and what is there */
        printf("\"through\": %s, \"wall_at\": [%.1f, %.1f, %.1f], \"from\": [%.1f, %.1f, %.1f], \"to\": [%.1f, %.1f, %.1f], \"fall_step\": %.1f, ", t.ok ? "true" : "false",
               t.at.x, t.at.y, t.at.z, t.from.x, t.from.y, t.from.z, t.to.x, t.to.y, t.to.z, t.dy);
        printf("\"behind\": \"%s\", \"behind_poly\": %d, \"behind_pos\": [%.1f, %.1f, %.1f], \"exit\": %d, ", EN[t.end], t.endPoly, t.endPos.x, t.endPos.y, t.endPos.z, t.end == E_EXIT ? exitOf(t.endPoly) : 0);
        printf("\"cross_index\": %d, \"path\": [[%.1f, %.1f, %.1f]", sRecCross + 1, st.x, st.y, st.z);
        for (m = 0; m < sRecN; m++) printf(", [%.1f, %.1f, %.1f]", sRec[m][0], sRec[m][1], sRec[m][2]);
        printf("], ");
        /* reach */
        memset(rl, 0, nP * 2 + 2); memset(rlw, 0, nP * 2 + 2); memset(rt, 0, nP * 2 + 2);
        flood(rl, h->poly, 31); flood(rlw, h->poly, M_WALK | M_DROP);
        if (t.endPoly >= 0) flood(rt, t.endPoly, 31);
        printf("\"walk\": %s, \"reach_start\": %s, \"reach_spawn\": %s, \"start_from_spawn\": %s, ", t.endPoly >= 0 && rlw[t.endPoly] ? "true" : "false",
               t.endPoly >= 0 && rl[t.endPoly] ? "true" : "false", t.endPoly >= 0 && rs[t.endPoly] ? "true" : "false", rs[h->poly] ? "true" : "false");
        { f32 na = 0, nb = 0; for (m = 0; m < nP; m++) if (rt[m]) { if (!rl[m]) nb += sArea[m]; if (!rl[m] && !rs[m]) na += sArea[m]; } printf("\"new_area\": %.0f, \"new_area_from_start\": %.0f, ", na, nb); }
        printExits("new_exits", rt, rl, rs); printExits("new_exits_from_start", rt, rl, NULL);
        /* from standing still, if the floor behind the edge is long enough */
        if (!h->level && t.ok) {
            f32 want = sNeed[h->spiked] + 30.0f;
            if (straight >= want + 27.0f) stand = standingRate(h, yaw, bl, want, 54, &sf);
        }
        printf("\"standing_rate\": %.4f, \"standing_start\": [%.2f, %.2f, %.2f]}", stand, sf.x, sf.y, sf.z);
    }
    printf("]");
}

/* ---- brute force: every direction from a dense grid of start points, real player code only ---- */
static void brute(int step1, int dirs, int maxF) {
    int i, d, s, k, n = 0; f32 x, z;

    printf("\"hits\": [");
    for (i = 0; i < nP; i++) {
        f32 x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f;
        if (!isFloor(i) || exitOf(i)) continue;
        for (k = 0; k < 3; k++) { Vec3s* v = vtx(i, k); if (v->x < x0) x0 = v->x; if (v->x > x1) x1 = v->x; if (v->z < z0) z0 = v->z; if (v->z > z1) z1 = v->z; }
        for (x = (f32)((int)(x0 / step1) - 1) * step1; x <= x1; x += step1) for (z = (f32)((int)(z0 / step1) - 1) * step1; z <= z1; z += step1) {
            Vec3f p; f32 h; int nn;
            p.x = x + 0.37f; p.z = z + 0.61f;
            p.y = -(COLPOLY_GET_NORMAL(sPoly[i].normal.x) * p.x + COLPOLY_GET_NORMAL(sPoly[i].normal.z) * p.z + sPoly[i].dist) / COLPOLY_GET_NORMAL(sPoly[i].normal.y);
            nn = (((int)(x / step1)) * 7919 + ((int)(z / step1)) * 104729 + i) & 0x7FFFFFFF;
            if ((nn % gParts) != gPart) continue;
            if (floorAt(&p, 4.0f, &h) != i || fabsf(h - p.y) > 3.0f) continue;
            for (d = 0; d < dirs; d++) for (s = 0; s < 2; s++) {
                Tr t; s16 yaw = (s16)((d * 65536) / dirs + (nn * 37) % (65536 / dirs));
                cSims++;
                t = roll(s, &p, yaw, maxF, 1000, 0);
                if (t.ok) {
                    f32 y; int e = floorAt(&t.to, 50.0f, &y);
                    printf("%s\n{\"roll\": \"%s\", \"kind\": \"%s\", \"wall\": %d, \"wall_group\": %d, \"wall_at\": [%.1f, %.1f, %.1f], \"start\": [%.2f, %.2f, %.2f], \"launch\": [%.1f, %.1f, %.1f], \"launch_poly\": %d, \"yaw\": %d, \"end_poly\": %d}", n++ ? "," : "",
                           s ? "spiked" : "plain", t.level ? "level" : "landing", t.wall, gWallGrp[t.wall], t.at.x, t.at.y, t.at.z, p.x, p.y, p.z, t.launch.x, t.launch.y, t.launch.z, t.launchPoly, (u16)yaw, e);
                }
            }
        }
    }
    printf("], ");
}

int main(int argc, char** argv) {
    const char* mode = argc > 2 ? argv[2] : "find";
    int i, t0 = clock(), t1, t2, t3;

    play = calloc(1, sizeof(PlayState));
    pl = calloc(1, sizeof(Player));
    gRegEditor = calloc(1, sizeof(RegEditor));
    play->actorCtx.actorLists[ACTORCAT_PLAYER].first = &pl->actor;
    play->actorCtx.actorLists[ACTORCAT_PLAYER].length = 1;
    play->cameraPtrs[0] = &sCam;
    play->roomCtx.prevRoom.num = -1;
    for (i = 0; i < NDIR; i++) { dX[i] = Math_SinS(i * (65536 / NDIR)); dZ[i] = Math_CosS(i * (65536 / NDIR)); }
    if (argc < 2) { printf("usage: clipfinder scene.bin [find|brute|walk] [part parts] ...\n"); return 1; }
    makeSnaps();
    loadScene(argv[1]);
    if (argc > 4) { gPart = atoi(argv[3]); gParts = atoi(argv[4]); }
    for (i = 5; i < argc; i++) if (!strcmp(argv[i], "hide")) gHide = 1;
    buildGroups();
    printf("{\"mode\": \"%s\", \"polys\": %d, \"nodes\": %d, \"nodes_max\": %d, \"need_spiked\": %.0f, \"need_plain\": %.0f, ", mode, nP, CC->polyNodes.count, CC->polyNodes.max, sNeed[1], sNeed[0]);
    if (!strcmp(mode, "brute")) {
        brute(argc > 6 ? atoi(argv[6]) : 25, argc > 7 ? atoi(argv[7]) : 32, argc > 8 ? atoi(argv[8]) : 60);
        printf("\"sims\": %d, \"seconds\": %.2f}\n", cSims, (clock() - t0) / 1e6);
        return 0;
    }
    buildWalk();
    t1 = clock();
    findLaunches();
    findSlopes();
    t2 = clock();
    cluster();
    { int save = gHide; gHide = 0; if (!save) report(argc > 6 ? atoi(argv[6]) : 120); else printf("\"spots\": []"); gHide = save; }
    t3 = clock();
    printf(", \"raw_hits\": [");
    for (i = 0; i < nHit; i++) printf("%s[%d, %d, %d, %d, %d, %.0f, %.0f, %.0f, %d]", i ? ", " : "", gWallGrp[sHit[i].wall], sHit[i].spiked, sHit[i].level, sHit[i].dir, sHit[i].n, sHit[i].at.x, sHit[i].at.y, sHit[i].at.z, sHit[i].endPoly);
    printf("], \"stats\": {\"edge_samples\": %d, \"traces\": %d, \"candidates\": %d, \"sims\": %d, \"walk_s\": %.2f, \"find_s\": %.2f, \"measure_s\": %.2f}}\n",
           cSamples, cTraces, cCoarse, cSims, (t1 - t0) / 1e6, (t2 - t1) / 1e6, (t3 - t2) / 1e6);
    return 0;
}
