/* Real Link, real guards of Igos du Ikana, real cursed man of the Swamp Spider House. No game file.
 * REAL (unmodified decomp code, x86): z_player.c, z_actor.c, z_collision_check.c, z_bgcheck.c, z_en_knight.c (Igos and both guards), z_en_ssh.c, z_en_arrow.c, z_en_m_thunder.c (spin wave), z_en_m_fire1.c (the flash of a Deku Nut).
 * STAND-INS: the rooms, camera, sound, effects, magic meter, curtains (a flag), animation poses. What the game takes from drawn models is set by Draw() below:
 * Link's feet, head, hands and blade; the guards' body, shield and sword spheres. */
#include "global.h"
#include "sim.h"
#include "overlays/actors/ovl_En_Knight/z_en_knight.h"
#include "overlays/actors/ovl_En_Ssh/z_en_ssh.h"
#include "overlays/actors/ovl_En_Arrow/z_en_arrow.h"
extern int printf(const char*, ...); extern int strcmp(const char*, const char*); extern int atoi(const char*); extern void* memset(void*, int, unsigned int);
extern ActorOverlay gActorOverlayTable[]; extern ActorProfile En_Knight_Profile, En_Ssh_Profile, En_Arrow_Profile, En_M_Fire1_Profile, En_M_Thunder_Profile; extern AnimationHeader* gAllAnims[];
extern EnKnight *sIgosInstance, *sThinKnightInstance, *sWideKnightInstance, *sTargetKnight; extern u8 sSpawnIndex;
void EnKnight_SetColliderSphere(EnKnight*, s32, ColliderJntSph*, Vec3f*); s32 func_80126440(PlayState*, ColliderQuad*, WeaponInfo*, Vec3f*, Vec3f*);
extern int dladdr(const void*, void*);
static const char* LinkAct(void) { struct { const char* f; void* b; const char* s; void* a; } i; return dladdr((void*)gP->actionFunc, &i) && i.s ? i.s : "?"; }
#define ACT(n) void EnKnight_##n(EnKnight*, PlayState*);
ACT(Stunned) ACT(RecoilFromDamage) ACT(LookAtOther) ACT(FallOver) ACT(Die) ACT(Dead) ACT(Blocking) ACT(Wait) ACT(GetBackUp) ACT(Strafe) ACT(TurnToPlayer) ACT(ApproachPlayer) ACT(Retreat) ACT(March) ACT(HeavyAttack) ACT(LowSwing) ACT(BasicSwing) ACT(JumpAttack) ACT(TelegraphHeavyAttack) ACT(JumpBackwards)
void EnKnight_IgosSitting(EnKnight*, PlayState*); void EnSsh_Wait(EnSsh*, PlayState*);
#include "assets/objects/gameplay_keep/gameplay_keep.h"
static s16 sNoFrames[512]; static JointIndex sNoJoints[64];
AnimationHeader gameplay_keep_Anim_0128BC = { { 20 }, sNoFrames, sNoJoints, 0 }, gameplay_keep_Anim_012860 = { { 20 }, sNoFrames, sNoJoints, 0 };
static LodLimb sArrowLimb = { { 0, 0, 0 }, 0xFF, 0xFF, { NULL, NULL } }; static void* sArrowLimbs[] = { &sArrowLimb }; SkeletonHeader gameplay_keep_Skel_014560 = { sArrowLimbs, 1 };
void Overlay_Load(void) {} s16 CutsceneManager_IsNext(s16 id) { return true; }
s32 Camera_ChangeMode(Camera* c, s16 mode) { c->mode = mode; return mode; } s32 Camera_CheckValidMode(Camera* c, s16 mode) { return 1; }
s32 Magic_Consume(PlayState* p, s16 amount, s16 type) { return true; }
static void Nothing(Actor* a, PlayState* p) {} static ActorProfile sDummy[8]; static int sNd;
static void Prof(int id, ActorProfile* p, int cat, int size) { ActorOverlay* e = &gActorOverlayTable[id]; if (p == NULL) { p = &sDummy[sNd++]; memset(p, 0, sizeof(*p)); p->id = id; p->type = cat; p->objectId = GAMEPLAY_KEEP; p->instanceSize = size; p->init = p->destroy = p->update = Nothing; } e->profile = p; }
static Mesh sM;
static const f32 sHead[5] = { 124 - 10, 80 - 10, 68 - 10, 36 - 10, 44 - 10 }; /* head joint: the game's own height per form (z_actor.c Player_GetHeight) less the 10 it adds */
static int sHeadAdd, sArrowY = 40; static f32 sBlade = 45;
static int Alive(Actor* x) { int c; Actor* a; for (c = 0; c < ACTORCAT_MAX; c++) for (a = gPlay.actorCtx.actorLists[c].first; a; a = a->next) if (a == x) return 1; return 0; }
static Actor* Find(int id) { int c; Actor* a; for (c = 0; c < ACTORCAT_MAX; c++) for (a = gPlay.actorCtx.actorLists[c].first; a; a = a->next) if (a->id == id) return a; return NULL; }
static Vec3f Off(Actor* a, f32 fwd, f32 side, f32 up) { f32 s = Math_SinS(a->shape.rot.y), c = Math_CosS(a->shape.rot.y); Vec3f v = { a->world.pos.x + s * fwd + c * side, a->world.pos.y + up, a->world.pos.z + c * fwd - s * side }; return v; }
static void KnightPose(EnKnight* k) { Actor* a = &k->actor; Vec3f v; a->focus.pos = Off(a, 0, 0, 60); v = Off(a, 0, 0, 45); EnKnight_SetColliderSphere(k, 0, &k->bodyCollider, &v); v = Off(a, 0, 0, 26); EnKnight_SetColliderSphere(k, 1, &k->bodyCollider, &v);
    v = Off(a, k->shieldColliderActive ? 26 : 0, k->shieldColliderActive ? 0 : 40, 36); EnKnight_SetColliderSphere(k, 0, &k->shieldCollider, &v); v = Off(a, k->swordColliderActive ? 50 : 0, k->swordColliderActive ? 0 : -40, 36); EnKnight_SetColliderSphere(k, 0, &k->swordCollider, &v); }
static int sSwing; static GraphicsContext sGfx; static Gfx sDL[2][0x2000];
static void Draw(void) { /* what the drawing pass would have written */
    int i, c; Actor* a; Player* p = gP; f32 head = sHead[p->transformation] + sHeadAdd;
    for (i = 0; i < PLAYER_BODYPART_MAX; i++) p->bodyPartsPos[i] = p->actor.world.pos;
    p->bodyPartsPos[PLAYER_BODYPART_HEAD].y += (p->stateFlags3 & PLAYER_STATE3_1000) ? 24 : head; p->bodyPartsPos[PLAYER_BODYPART_LEFT_FOOT].y += 3; p->bodyPartsPos[PLAYER_BODYPART_RIGHT_FOOT].y += 3; p->bodyPartsPos[PLAYER_BODYPART_WAIST].y += head * 0.6f;
    p->bodyPartsPos[PLAYER_BODYPART_RIGHT_HAND] = p->bodyPartsPos[PLAYER_BODYPART_LEFT_HAND] = Off(&p->actor, 12, 0, 34); p->actor.focus.pos = p->bodyPartsPos[PLAYER_BODYPART_HEAD];
    if (p->meleeWeaponState > 0 && p->meleeWeaponAnimation < PLAYER_MWA_SPIN_ATTACK_1H) { s16 t = 0x2C00 - 0x1600 * sSwing++; f32 cs = Math_CosS(t), sn = Math_SinS(t); Vec3f tip = Off(&p->actor, 10 + sBlade * cs, sBlade * sn, 34), base = Off(&p->actor, 10, 0, 34); /* a level slash from one side to the other */
        func_80126440(&gPlay, &p->meleeWeaponQuads[0], &p->meleeWeaponInfo[1], &tip, &base); base.y -= 10; tip.y -= 10; func_80126440(&gPlay, &p->meleeWeaponQuads[1], &p->meleeWeaponInfo[2], &tip, &base); } else { sSwing = 0; p->meleeWeaponInfo[1].active = p->meleeWeaponInfo[2].active = 0; }
    for (c = 0; c < ACTORCAT_MAX; c++) for (a = gPlay.actorCtx.actorLists[c].first; a; a = a->next) { a->flags |= ACTOR_FLAG_INSIDE_CULLING_VOLUME; a->isDrawn = a->init == NULL && a->draw != NULL; if (a->id == ACTOR_EN_KNIGHT && a->init == NULL && a->params < 100) KnightPose((EnKnight*)a); }
    if ((a = p->heldActor) != NULL && a->id == ACTOR_EN_ARROW) { a->world.pos = p->actor.world.pos; a->world.pos.y += sArrowY; a->world.rot.x = 0; a->world.rot.y = a->shape.rot.y = p->actor.shape.rot.y; }
    sGfx.polyOpa.p = sDL[0]; sGfx.polyOpa.d = sDL[0] + 0x2000; sGfx.polyXlu.p = sDL[1]; sGfx.polyXlu.d = sDL[1] + 0x2000; gPlay.state.gfxCtx = &sGfx;
    if ((a = Find(ACTOR_EN_ARROW)) != NULL && a->init == NULL && a->draw != NULL) Actor_Draw(&gPlay, a); /* places the arrow's hit area */
}
static void Step(Pad q) { gPlay.state.frames++; Sim_Step(q); Draw(); }
static Pad P(int x, int y, int b) { Pad q; q.x = x; q.y = y; q.btn = b; return q; }
/* stick that points at a place: the camera is turned there, stick straight up */
static Pad Go(f32 x, f32 z, int mag, int b) { gSim.camYaw = Math_Atan2S_XY(z - gP->actor.world.pos.z, x - gP->actor.world.pos.x); return P(0, mag, b); }
static f32 DistTo(Actor* a) { f32 x = a->world.pos.x - gP->actor.world.pos.x, z = a->world.pos.z - gP->actor.world.pos.z; return sqrtf(x * x + z * z); }
static void Box(double x0, double x1, double y0, double y1, double z0, double z1) { double v[8][3] = { { x0, y0, z0 }, { x1, y0, z0 }, { x1, y0, z1 }, { x0, y0, z1 }, { x0, y1, z0 }, { x1, y1, z0 }, { x1, y1, z1 }, { x0, y1, z1 } };
    Mesh_Quad(&sM, v[4], v[7], v[6], v[5], 0); Mesh_Quad(&sM, v[0], v[4], v[5], v[1], 0); Mesh_Quad(&sM, v[1], v[5], v[6], v[2], 0); Mesh_Quad(&sM, v[2], v[6], v[7], v[3], 0); Mesh_Quad(&sM, v[3], v[7], v[4], v[0], 0); }
static void Floor(double e, double y) { double a[3] = { -e, y, -e }, b[3] = { -e, y, e }, c[3] = { e, y, e }, d[3] = { e, y, -e }; Mesh_Quad(&sM, a, b, c, d, 0); }
static void Ceil(double e, double y) { double a[3] = { -e, y, -e }, b[3] = { -e, y, e }, c[3] = { e, y, e }, d[3] = { e, y, -e }; Mesh_Quad(&sM, d, c, b, a, 0); }
static void Load(void) { Mesh_Finish(&sM); Sim_LoadScene(&sM); Matrix_Init(&gPlay.state); sNd = 0; gPlay.sceneId = SCENE_KAKUSIANA;
    Prof(ACTOR_EN_KNIGHT, &En_Knight_Profile, 0, 0); Prof(ACTOR_EN_SSH, &En_Ssh_Profile, 0, 0); Prof(ACTOR_EN_ARROW, &En_Arrow_Profile, 0, 0); Prof(ACTOR_EN_M_FIRE1, &En_M_Fire1_Profile, 0, 0); Prof(ACTOR_BOSS_06, NULL, ACTORCAT_BOSS, 0x400); Prof(ACTOR_EN_TEST, NULL, ACTORCAT_ITEMACTION, 0x400); Prof(ACTOR_ARROW_FIRE, NULL, ACTORCAT_ITEMACTION, 0x400); Prof(ACTOR_EN_M_THUNDER, &En_M_Thunder_Profile, 0, 0); }
#include "knights.inc"
#include "spider.inc"
int main(int argc, char** argv) { const char* w = argc > 1 ? argv[1] : ""; int n = argc > 2 ? atoi(argv[2]) : 0;
    if (argc > 3) for (AnimationHeader** a = gAllAnims; *a; a++) (*a)->common.frameCount = (*a)->common.frameCount * atoi(argv[3]) / 100 + 1; /* animation lengths in percent */
    if (!strcmp(w, "knights")) Knights(n); else if (!strcmp(w, "arrows")) Arrows(); else if (!strcmp(w, "trace")) KnightTrace(n); else if (!strcmp(w, "nut")) NutTrace(n); else if (!strcmp(w, "pound")) PoundTrace(); else if (!strcmp(w, "walls")) Walls(); else if (!strcmp(w, "touch")) { Touch(4, 0); Touch(4, 10); Touch(1, 0); Touch(1, 10); } else if (!strcmp(w, "strace")) STrace(n); else if (!strcmp(w, "spider")) Spider(n); else printf("usage: rig knights|trace|spider [n]\n"); return 0; }
