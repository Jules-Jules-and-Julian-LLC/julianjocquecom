/* Second proof: the REAL poured-water actor (z_obj_aqua.c) against the REAL ice block (z_obj_ice_poly.c) through the
 * REAL collision code (z_collision_check.c, sys_math3d.c). Stand-ins: a flat floor at y = 0 instead of a level, and a
 * cutscene manager that always says "go". Distances are game units (Link is about 44 units tall as a human). */
#include "global.h"
#include "overlays/actors/ovl_Obj_Aqua/z_obj_aqua.h"
#include "overlays/actors/ovl_Obj_Ice_Poly/z_obj_ice_poly.h"
#include "harness.h"
extern void* calloc(unsigned int, unsigned int);
extern void* memset(void*, int, unsigned int);
extern int printf(const char*, ...);
extern ActorProfile Obj_Aqua_Profile, Obj_Ice_Poly_Profile;
void Actor_SetMovementScale(s32 scale);

SaveContext gSaveContext; /* zero-filled: a fresh save, Snowhead not cleared */
static PlayState* sPlay;
static Player* sPlayer;
static ObjAqua* sAqua;
static ObjIcePoly* sIce;

void Actor_UpdateBgCheckInfo(PlayState* play, Actor* a, f32 h, f32 r, f32 c, u32 flags) {
    a->floorHeight = 0.0f;
    a->depthInWater = -32000.0f;
    a->bgCheckFlags &= ~(BGCHECKFLAG_GROUND | BGCHECKFLAG_WATER);
    if (a->world.pos.y <= 0.0f) { a->world.pos.y = 0.0f; a->bgCheckFlags |= BGCHECKFLAG_GROUND; }
}
f32 BgCheck_EntityRaycastFloor1(CollisionContext* c, CollisionPoly** p, Vec3f* v) { return 0.0f; }
s16 CutsceneManager_IsNext(s16 csId) { return 1; }

static void make(void* a, ActorProfile* prof, f32 x, f32 y, s16 params) {
    Actor* act = a;
    memset(a, 0, prof->instanceSize);
    act->id = prof->id; act->category = prof->type; act->params = params;
    act->init = prof->init; act->update = prof->update;
    act->world.pos.x = x; act->world.pos.y = y; act->home = act->world;
    act->scale.x = act->scale.y = act->scale.z = 0.01f;
    prof->init(act, sPlay);
}

/* pour water of the given type at horizontal distance d from the centre of the ice; returns frames until it starts to melt, or -1 */
static int pour(int type, int scale, f32 d, f32 handY, f32 iceY) {
    int f, hit = -1;
    CollisionCheckContext* ctx = &sPlay->colChkCtx;
    CollisionCheck_InitContext(sPlay, ctx);
    sPlay->sceneId = SCENE_HAKUGIN;
    make(sIce, &Obj_Ice_Poly_Profile, 0.0f, iceY, OBJICEPOLY_PARAMS(scale, OBJICEPOLY_SWITCH_FLAG_NONE));
    make(sAqua, &Obj_Aqua_Profile, d, handY, AQUA_PARAMS(type));
    sIce->unk_14A = 1;
    for (f = 0; f < 300; f++) {
        /* same order as Play_Update: last frame's collisions first, then the actors */
        CollisionCheck_AT(sPlay, ctx); CollisionCheck_OC(sPlay, ctx); CollisionCheck_Damage(sPlay, ctx); CollisionCheck_ClearContext(sPlay, ctx);
        if (sAqua->actor.update != NULL) sAqua->actor.update(&sAqua->actor, sPlay);
        if (sIce->actor.update != NULL) {
            ObjIcePolyActionFunc before = sIce->actionFunc;
            sIce->actor.update(&sIce->actor, sPlay);
            if (hit < 0 && sIce->actionFunc != before) hit = f;
        }
        if (sIce->actor.update == NULL) return hit; /* fully melted and gone */
        if (sAqua->actor.update == NULL && hit < 0) return -1;
    }
    return hit < 0 ? -1 : -2;
}

int main(void) {
    static const struct { int scale; const char* n; } sizes[] = {
        { 50, "frozen switch (Obj_Switch)" }, { 80, "frozen Goron Elder (En_Jg)" }, { 100, "frozen hookshot post (Obj_Hsblock)" }, { 200, "a block twice that size" } };
    int s, d, t;
    sPlay = calloc(1, sizeof(PlayState)); sPlayer = calloc(1, sizeof(Player));
    sAqua = calloc(1, sizeof(ObjAqua) + 64); sIce = calloc(1, sizeof(ObjIcePoly) + 64); gRegEditor = calloc(1, sizeof(RegEditor));
    sPlay->actorCtx.actorLists[ACTORCAT_PLAYER].first = &sPlayer->actor;
    Actor_SetMovementScale(3); /* 20 fps, as in play */
    printf("== hot and cold water on Obj_Ice_Poly; water released 35 units above the floor ==\n");
    for (s = 0; s < 4; s++) {
        int far[2] = { -1, -1 }, frames[2] = { -1, -1 };
        for (t = 0; t < 2; t++) for (d = 0; d <= 300; d++) { int r = pour(t, sizes[s].scale, d, 35.0f, 0.0f); if (r >= 0) { far[t] = d; if (d == 60) frames[t] = r; } }
        printf("  size %3d %-36s hot: melts up to %d units from the centre%s; cold: %s\n", sizes[s].scale, sizes[s].n, far[AQUA_TYPE_HOT], "",
               far[AQUA_TYPE_COLD] < 0 ? "never melts" : "MELTS");
    }
    printf("== ice on a ledge above the floor the water lands on (size 100, 60 units away) ==\n");
    for (s = 0; s < 3; s++) {
        static const f32 hand[] = { 35.0f, 55.0f, 75.0f };
        int best = -1;
        for (d = 0; d <= 150; d++) if (pour(AQUA_TYPE_HOT, 100, 60.0f, hand[s], d) >= 0) best = d;
        printf("  hand %2.0f units above the floor: reaches ice whose base is up to %d units up\n", hand[s], best);
    }
    printf("== which hit flags does the water carry, and is the hot kind different? ==\n");
    for (t = 0; t < 2; t++) {
        CollisionCheck_InitContext(sPlay, &sPlay->colChkCtx);
        make(sAqua, &Obj_Aqua_Profile, 0, 35, AQUA_PARAMS(t));
        printf("  %s: atFlags %02X, dmgFlags %08X, damage %d, height %d\n", t ? "hot " : "cold", sAqua->collider.base.atFlags,
               sAqua->collider.elem.atDmgInfo.dmgFlags, sAqua->collider.elem.atDmgInfo.damage, sAqua->collider.dim.height);
    }
    return 0;
}
