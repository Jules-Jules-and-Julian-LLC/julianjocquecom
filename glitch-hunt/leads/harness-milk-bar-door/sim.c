/* Sandbox core: world set-up, room builder, one-frame step, snapshots. Harness code, not game code.
 * The frame order in Sim_Step is Play_UpdateMain's (src/code/z_play.c:937-1027), calling the real functions. */
#include "global.h"
#include "sim.h"
extern int printf(const char*, ...);
extern void exit(int);
extern void* memset(void*, int, unsigned int);
extern void* memcpy(void*, const void*, unsigned int);
extern int memcmp(const void*, const void*, unsigned int);
extern void* mmap(void*, unsigned int, int, int, int, long);
extern double sqrt(double); extern double floor(double);
extern ActorProfile Player_Profile;
extern ActorOverlay gActorOverlayTable[];
extern u8 gArena[]; extern u32 gArenaPos;
extern u8 __data_start[], _end[];

Sim gSim;
PlayState gPlay;
Player* gP;
static GraphicsContext sGfxCtx;

void Sim_Fatal(const char* m) { printf("FATAL %s\n", m); exit(3); }

/* ---- room builder: writes the runtime CollisionHeader format ---- */
void Mesh_Clear(Mesh* m) { memset(m, 0, sizeof(*m)); m->ns = 1; }
int Mesh_Vtx(Mesh* m, double x, double y, double z) {
    int i; Vec3s v;
    v.x = (s16)floor(x + 0.5); v.y = (s16)floor(y + 0.5); v.z = (s16)floor(z + 0.5);
    for (i = 0; i < m->nv; i++) if (m->v[i].x == v.x && m->v[i].y == v.y && m->v[i].z == v.z) return i;
    if (m->nv >= SIM_MAXV) Sim_Fatal("too many vertices");
    m->v[m->nv] = v; return m->nv++;
}
/* normal from the vertex order, quantised like COLPOLY_SNORMAL (truncate n*32767); plane distance rounded to s16 */
int Mesh_Tri(Mesh* m, int a, int b, int c, int type) {
    CollisionPoly* p = &m->p[m->np];
    double ax = m->v[a].x, ay = m->v[a].y, az = m->v[a].z;
    double ux = m->v[b].x - ax, uy = m->v[b].y - ay, uz = m->v[b].z - az;
    double vx = m->v[c].x - ax, vy = m->v[c].y - ay, vz = m->v[c].z - az;
    double nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
    double l = sqrt(nx * nx + ny * ny + nz * nz);
    if (l < 1e-6) return -1;
    if (m->np >= SIM_MAXP) Sim_Fatal("too many polygons");
    nx /= l; ny /= l; nz /= l;
    p->type = type; p->flags_vIA = a; p->flags_vIB = b; p->vIC = c;
    p->normal.x = (s16)(nx * 32767.0); p->normal.y = (s16)(ny * 32767.0); p->normal.z = (s16)(nz * 32767.0);
    p->dist = (s16)floor(-(nx * ax + ny * ay + nz * az) + 0.5);
    return m->np++;
}
void Mesh_Quad(Mesh* m, const double* a, const double* b, const double* c, const double* d, int type) {
    int i = Mesh_Vtx(m, a[0], a[1], a[2]), j = Mesh_Vtx(m, b[0], b[1], b[2]), k = Mesh_Vtx(m, c[0], c[1], c[2]), l = Mesh_Vtx(m, d[0], d[1], d[2]);
    Mesh_Tri(m, i, j, k, type); Mesh_Tri(m, i, k, l, type);
}
void Mesh_Water(Mesh* m, double x, double z, double w, double l, double y) {
    WaterBox* b = &m->w[m->nw++];
    b->minPos.x = x; b->minPos.y = y; b->minPos.z = z; b->xLength = w; b->zLength = l;
    b->properties = 0x3F << 13;
}
void Mesh_Finish(Mesh* m) {
    int i; Vec3s lo = { 32000, 32000, 32000 }, hi = { -32000, -32000, -32000 };
    for (i = 0; i < m->nv; i++) {
        lo.x = MIN(lo.x, m->v[i].x); lo.y = MIN(lo.y, m->v[i].y); lo.z = MIN(lo.z, m->v[i].z);
        hi.x = MAX(hi.x, m->v[i].x); hi.y = MAX(hi.y, m->v[i].y); hi.z = MAX(hi.z, m->v[i].z);
    }
    m->h.minBounds = lo; m->h.maxBounds = hi;
    m->h.numVertices = m->nv; m->h.vtxList = m->v; m->h.numPolygons = m->np; m->h.polyList = m->p;
    m->h.surfaceTypeList = m->s; m->h.bgCamList = NULL; m->h.numWaterBoxes = m->nw; m->h.waterBoxes = m->w;
}

/* ---- world ---- */
void Sim_LoadScene(Mesh* m) {
    PlayState* play = &gPlay; int i;
    gArenaPos = 0;
    memset(play, 0, sizeof(*play));
    memset(&gSaveContext, 0, sizeof(gSaveContext));
    for (i = 0; i < NUM_SEGMENTS; i++) gSegments[i] = ((u32)i << 24) - K0BASE;  /* identity for native pointers */
    play->state.gfxCtx = &sGfxCtx;
    play->state.framerateDivisor = 3; R_UPDATE_RATE = 3;
    play->sceneId = SCENE_TOWN;           /* East Clock Town (only the id and the default collision grid; the geometry is made up) */
    play->cameraPtrs[0] = &play->mainCamera;
    play->roomCtx.curRoom.num = 0; play->roomCtx.prevRoom.num = -1;
    gSaveContext.gameMode = GAMEMODE_NORMAL;
    gSaveContext.save.saveInfo.playerData.health = 0x140; gSaveContext.save.saveInfo.playerData.healthCapacity = 0x140;
    gSaveContext.save.saveInfo.playerData.magicLevel = 2; gSaveContext.save.saveInfo.playerData.magic = 0x60;
    gSaveContext.save.saveInfo.playerData.isMagicAcquired = true; gSaveContext.save.saveInfo.playerData.isDoubleMagicAcquired = true;
    SET_EQUIP_VALUE(EQUIP_TYPE_SWORD, EQUIP_VALUE_SWORD_KOKIRI);
    SET_EQUIP_VALUE(EQUIP_TYPE_SHIELD, EQUIP_VALUE_SHIELD_HERO);
    memset(gSaveContext.save.saveInfo.equips.buttonItems, ITEM_NONE, sizeof(gSaveContext.save.saveInfo.equips.buttonItems));
    BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_B) = ITEM_SWORD_KOKIRI;
    gActorOverlayTable[ACTOR_PLAYER].profile = &Player_Profile;
    CollisionCheck_InitContext(play, &play->colChkCtx);
    AnimTaskQueue_Reset(&play->animTaskQueue);
    BgCheck_Allocate(&play->colCtx, play, &m->h);
    gP = NULL;
}
Player* Sim_Spawn(int form, float x, float y, float z, int yaw) {
    PlayState* play = &gPlay;
    gSaveContext.save.playerForm = form;
    if (form != PLAYER_FORM_HUMAN) {
        BUTTON_ITEM_EQUIP(CUR_FORM, EQUIP_SLOT_B) = (form == PLAYER_FORM_FIERCE_DEITY) ? ITEM_SWORD_DEITY : ITEM_NONE;
    }
    Actor_SetMovementScale(play->state.framerateDivisor);
    gP = (Player*)Actor_Spawn(&play->actorCtx, play, ACTOR_PLAYER, x, y, z, 0, yaw, 0, PLAYER_PARAMS(0xFF, PLAYER_START_MODE_D));
    if (gP == NULL) Sim_Fatal("player did not spawn");
    Attention_Init(&play->actorCtx.attention, &gP->actor, play);
    gSim.frame = 0;
    return gP;
}
void Sim_Step(Pad pad) {
    PlayState* play = &gPlay; Input* in = CONTROLLER1(&play->state);
    in->prev = in->cur;
    in->cur.button = pad.btn; in->cur.stick_x = pad.x; in->cur.stick_y = pad.y;
    in->press.button = in->cur.button & ~in->prev.button; in->rel.button = ~in->cur.button & in->prev.button;
    in->rel.stick_x = pad.x; in->rel.stick_y = pad.y;
    Actor_SetMovementScale(play->state.framerateDivisor);
    AnimTaskQueue_Reset(&play->animTaskQueue);
    play->gameplayFrames++;
    CollisionCheck_AT(play, &play->colChkCtx);
    CollisionCheck_OC(play, &play->colChkCtx);
    CollisionCheck_Damage(play, &play->colChkCtx);
    CollisionCheck_ClearContext(play, &play->colChkCtx);
    Actor_UpdateAll(play, &play->actorCtx);
    AnimTaskQueue_Update(play, &play->animTaskQueue);
    gSim.frame++;
}

/* ---- snapshots: all game and harness statics between __data_start and _end, page by page ---- */
#define PG 4096
static u8* const* sSlots(void) { return NULL; }
extern u8* gSnap[]; 
u8* gSnap[4]; u32 gSnapArena[4];
static u32 regionLen(void) { return (u32)(_end - __data_start); }
void Sim_Save(int s) {
    if (gSnap[s] == NULL) {
        u8* p = mmap(0, regionLen(), 3, 0x22, -1, 0); int i;
        gSnap[s] = p;
    }
    gSnapArena[s] = gArenaPos;
    memcpy(gSnap[s], __data_start, regionLen());
}
void Sim_Load(int s) {
    u8* snap[4]; u32 ar[4]; u32 n = regionLen(), i; u8* src = gSnap[s];
    u32 arLo = ((u8*)gArena - __data_start), used = MAX(gArenaPos, gSnapArena[s]);
    memcpy(snap, gSnap, sizeof(snap)); memcpy(ar, gSnapArena, sizeof(ar));
    for (i = 0; i < n; i += PG) {
        u32 l = MIN(PG, n - i);
        if (i > arLo + used + PG && i + PG < arLo + SIM_ARENA_SIZE) continue;
        if (memcmp(__data_start + i, src + i, l)) memcpy(__data_start + i, src + i, l);
    }
    memcpy(gSnap, snap, sizeof(snap)); memcpy(gSnapArena, ar, sizeof(ar));
}
/* MADE-UP forward motion for the "walk through the door" animation only: gSim.doorWalk units spread evenly over its real length.
 * The true distance is in the ROM. */
extern void Player_Action_36(Player*, PlayState*);
void Sim_SyntheticRoot(unsigned off, short* d) {
    LinkAnimationHeader* h; u32 base, f, last;
    if (gP == NULL || gP->actionFunc != Player_Action_36 || gSim.doorWalk == 0) return;
    h = Lib_SegmentedToVirtual(gP->skelAnime.animation); base = (uintptr_t)h->segmentVoid & 0xFFFFFF; last = h->common.frameCount - 1;
    if (off < base) return;
    f = (off - base) / (PLAYER_LIMB_MAX * 6 + 2); if (f <= last) d[2] = (short)(gSim.doorWalk * 100.0f * f / last);
}
