/* The whole trick with the game's REAL Link, driven by stick and buttons only.
 * REAL (unmodified decomp code, compiled for x86): z_player.c, z_actor.c, z_collision_check.c, the heap (__osMalloc.c, z_malloc.c),
 * the spin wave, arrow and Deku bubble, the poured water, the fish's Init, the boulder, torch and waterfall.
 * STAND-INS: flat room, camera, cutscene manager (always says yes), sound, effects, animation poses (lengths are real), and the position
 * of the held arrow or bubble (sShotY above Link's feet), which the game takes from Link's drawn hand. Overlay code is not relocated: its block is
 * allocated at its real size and its first 0x240 bytes are the console's instruction words (build_ido.sh). No ROM, no game data. */
#include "global.h"
#include "sim.h"
#include "zelda_arena.h"
#include "overlays/actors/ovl_En_M_Thunder/z_en_m_thunder.h"
#include "overlays/actors/ovl_Obj_Aqua/z_obj_aqua.h"
#include "overlays/actors/ovl_En_Arrow/z_en_arrow.h"
#include "overlays/actors/ovl_Obj_Hugebombiwa/z_obj_hugebombiwa.h"
#include "overlays/actors/ovl_Obj_Syokudai/z_obj_syokudai.h"
#include "overlays/actors/ovl_En_Knight/z_en_knight.h"
#include "overlays/actors/ovl_Bg_Dblue_Waterfall/z_bg_dblue_waterfall.h"
extern int printf(const char*, ...); extern int sprintf(char*, const char*, ...); extern int strcmp(const char*, const char*); extern void* memset(void*, int, unsigned int);
extern ActorOverlay gActorOverlayTable[];
extern ActorProfile En_Mushi2_Profile, En_M_Thunder_Profile, Obj_Aqua_Profile, En_Arrow_Profile, En_Fish_Profile, Obj_Hugebombiwa_Profile, Obj_Syokudai_Profile, Bg_Dblue_Waterfall_Profile;
#include "build/ovl_bytes.h"
#include "assets/objects/gameplay_keep/gameplay_keep.h"
static s16 sNoFrames[512]; static JointIndex sNoJoints[64];
AnimationHeader gameplay_keep_Anim_0128BC = { { 20 }, sNoFrames, sNoJoints, 0 }, gameplay_keep_Anim_012860 = { { 20 }, sNoFrames, sNoJoints, 0 };
static LodLimb sArrowLimb = { { 0, 0, 0 }, 0xFF, 0xFF, { NULL, NULL } }; static void* sArrowLimbs[] = { &sArrowLimb };
SkeletonHeader gameplay_keep_Skel_014560 = { sArrowLimbs, 1 };

#define FLAG 5
typedef struct { s16 id; ActorProfile* prof; u32 size; u8 alloc; const char* name; } Ovl;   /* sizes: tools/disasm/n64-us */
static ActorProfile sFish, sBugs; /* their real Init; their Update is left out, it plays no part */
static const Ovl sOvl[] = {
    { ACTOR_EN_M_THUNDER, &En_M_Thunder_Profile, 0x1FA0, ALLOCTYPE_PERMANENT, "En_M_Thunder" }, { ACTOR_EN_ARROW, &En_Arrow_Profile, 0x22D0, ALLOCTYPE_PERMANENT, "En_Arrow" },
    { ACTOR_OBJ_AQUA, &Obj_Aqua_Profile, 0xDD0, ALLOCTYPE_NORMAL, "Obj_Aqua" }, { ACTOR_EN_FISH, &sFish, 0x28C0, ALLOCTYPE_NORMAL, "En_Fish" }, { ACTOR_EN_MUSHI2, &sBugs, 0x37F0, ALLOCTYPE_NORMAL, "En_Mushi2" },
    { ACTOR_OBJ_HUGEBOMBIWA, &Obj_Hugebombiwa_Profile, 0x24E0, ALLOCTYPE_NORMAL, "Obj_Hugebombiwa" }, { ACTOR_OBJ_SYOKUDAI, &Obj_Syokudai_Profile, 0xD00, ALLOCTYPE_NORMAL, "Obj_Syokudai" },
    { ACTOR_BG_DBLUE_WATERFALL, &Bg_Dblue_Waterfall_Profile, 0x1110, ALLOCTYPE_NORMAL, "Bg_Dblue_Waterfall" } };
static u8 sHeap[0x60000] __attribute__((aligned(16)));
static Mesh sMesh; static GraphicsContext sGfx; static Gfx sDL[2][0x2000]; static Actor* sV; static f32 sShotY; static int sQuiet;
size_t Overlay_Load(uintptr_t vs, uintptr_t ve, void* vram, void* vramEnd, void* ram) {
    s32 i, k, j; memset(ram, 0x11, (uintptr_t)vramEnd - (uintptr_t)vram);
    for (i = 0; i < ARRAY_COUNT(sOvl); i++) { ActorOverlay* e = &gActorOverlayTable[sOvl[i].id]; if (e->vramStart != vram) continue;
        for (k = 0; sOvlBytes[k].name != NULL; k++) if (strcmp(sOvlBytes[k].name, sOvl[i].name) == 0) for (j = 0; j < 0x90; j++) { const u8* b = (const u8*)&sOvlBytes[k].b[j * 4]; ((u32*)ram)[j] = b[0] << 24 | b[1] << 16 | b[2] << 8 | b[3]; }
        e->profile = (ActorProfile*)((uintptr_t)sOvl[i].prof + ((uintptr_t)vram - (uintptr_t)ram)); }
    return 0;
}
s16 CutsceneManager_IsNext(s16 id) { return true; }
s32 Camera_ChangeMode(Camera* c, s16 mode) { c->mode = mode; return mode; } /* the camera accepts every mode, so aiming without Z goes to first person */
s32 Camera_CheckValidMode(Camera* c, s16 mode) { return 1; }
s32 Magic_Consume(PlayState* p, s16 amount, s16 type) { return true; } /* the magic meter code is not linked: a full meter always says yes */
/* A fallen knight of Igos: the real struct, hit-sphere data and damage function; a small host stands in for the rest (his models need the game file).
 * Same branch as z_en_knight.c:3762-3766. */
extern ColliderJntSphInit sBodyColliderJntSphInit; void EnKnight_UpdateDamageFallenOver(EnKnight*, PlayState*); void EnKnight_Die(EnKnight*, PlayState*);
static void Knight_Init(Actor* a, PlayState* p) { EnKnight* k = (EnKnight*)a; int i; Collider_InitAndSetJntSph(p, &k->bodyCollider, a, &sBodyColliderJntSphInit, k->bodyColliderElements);
    for (i = 0; i < k->bodyCollider.count; i++) { Sphere16* w = &k->bodyCollider.elements[i].dim.worldSphere; w->center.x = a->world.pos.x; w->center.y = 28; w->center.z = a->world.pos.z; w->radius = 40; } }
static void Knight_Update(Actor* a, PlayState* p) { EnKnight* k = (EnKnight*)a; if (k->invincibilityTimer) k->invincibilityTimer--; EnKnight_UpdateDamageFallenOver(k, p); CollisionCheck_SetAC(p, &p->colChkCtx, &k->bodyCollider.base); }
static ActorProfile sKnight = { ACTOR_EN_KNIGHT, ACTORCAT_BOSS, 0x30, GAMEPLAY_KEEP, sizeof(EnKnight), Knight_Init, Actor_Noop, Knight_Update, NULL };
static int Alive(Actor* x) { int c; Actor* a; for (c = 0; c < ACTORCAT_MAX; c++) for (a = gPlay.actorCtx.actorLists[c].first; a; a = a->next) if (a == x) return 1; return 0; }
static Actor* Find(int id) { int c; Actor* a; for (c = 0; c < ACTORCAT_MAX; c++) for (a = gPlay.actorCtx.actorLists[c].first; a; a = a->next) if (a->id == id) return a; return NULL; }
static ColliderElement* Elem(void);
static ColliderCylinder* Cyl(void) { return sV->id == ACTOR_OBJ_HUGEBOMBIWA ? &((ObjHugebombiwa*)sV)->collider : sV->id == ACTOR_OBJ_SYOKUDAI ? &((ObjSyokudai*)sV)->flameCollider : &((BgDblueWaterfall*)sV)->collider; }
static ColliderElement* Elem(void) { return sV->id == ACTOR_EN_KNIGHT ? &((EnKnight*)sV)->bodyCollider.elements[0].base : &Cyl()->elem; }
static int Hit(void) { return (sV->id == ACTOR_EN_KNIGHT ? ((EnKnight*)sV)->bodyCollider.base.acFlags : Cyl()->base.acFlags) & AC_HIT; }
static int Done(void) { if (sV->id == ACTOR_EN_KNIGHT) return ((EnKnight*)sV)->actionFunc == EnKnight_Die; return !Alive(sV) || sV->update == NULL || (sV->id == ACTOR_OBJ_SYOKUDAI ? ((ObjSyokudai*)sV)->snuffTimer != 0 : Flags_GetSwitch(&gPlay, FLAG) != 0); }
static void Step(Pad p) { /* one game frame, then the parts of the drawing pass that matter here */
    int c; Actor* a; Sim_Step(p);
    for (c = 0; c < ACTORCAT_MAX; c++) for (a = gPlay.actorCtx.actorLists[c].first; a; a = a->next) { a->flags |= ACTOR_FLAG_INSIDE_CULLING_VOLUME; a->isDrawn = a->init == NULL && a->draw != NULL; }
    if ((a = gP->heldActor) != NULL) { a->world.pos = gP->actor.world.pos; a->world.pos.y += sShotY; a->world.rot.x = 0; a->world.rot.y = a->shape.rot.y = gP->actor.shape.rot.y; }
    sGfx.polyOpa.p = sDL[0]; sGfx.polyOpa.d = sDL[0] + 0x2000; sGfx.polyXlu.p = sDL[1]; sGfx.polyXlu.d = sDL[1] + 0x2000; gPlay.state.gfxCtx = &sGfx;
    if ((a = Find(ACTOR_EN_ARROW)) != NULL && a->init == NULL && a->draw != NULL) Actor_Draw(&gPlay, a);
}
static void World(int form, int cleft, int cright, int victim, int params, f32 z, f32 y, u32 gap) {
    double a[3] = { -3000, 0, -3000 }, b[3] = { -3000, 0, 3000 }, c[3] = { 3000, 0, 3000 }, d[3] = { 3000, 0, -3000 }; Pad n = { 0, 0, 0 }; int i; void* fill;
    memset(gActorOverlayTable, 0, sizeof(ActorOverlay) * ACTOR_ID_MAX); sFish = En_Fish_Profile; sFish.update = Actor_Noop; sBugs = En_Mushi2_Profile; sBugs.update = Actor_Noop; gActorOverlayTable[ACTOR_EN_KNIGHT].profile = &sKnight;
    for (i = 0; i < ARRAY_COUNT(sOvl); i++) { ActorOverlay* e = &gActorOverlayTable[sOvl[i].id]; e->vramStart = (void*)(0x80800000 + i * 0x10000); e->vramEnd = (u8*)e->vramStart + sOvl[i].size; e->profile = sOvl[i].prof; e->allocType = sOvl[i].alloc; }
    Mesh_Clear(&sMesh); Mesh_Quad(&sMesh, a, b, c, d, 0); Mesh_Finish(&sMesh); Sim_LoadScene(&sMesh); Matrix_Init(&gPlay.state);
    memset(sHeap, 0, sizeof(sHeap)); ZeldaArena_Init(sHeap, sizeof(sHeap));
    BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_LEFT) = cleft; BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_RIGHT) = cright; gSaveContext.save.saveInfo.inventory.items[SLOT_BOW] = ITEM_BOW; AMMO(ITEM_BOW) = 30;
    Sim_Spawn(form, 0, 0, 0, 0); if (form == PLAYER_FORM_DEKU) BUTTON_ITEM_EQUIP(CUR_FORM, EQUIP_SLOT_B) = ITEM_DEKU_NUT;
    sV = Actor_Spawn(&gPlay.actorCtx, &gPlay, victim, 0, y, z, 0, 0, 0, params);
    if (gap) { fill = ZeldaArena_Malloc(gap); ZeldaArena_Malloc(0x20); ZeldaArena_Free(fill); }
    for (i = 0; i < 40; i++) Step(n);
}
/* Frame 0 = the wave was made / the shot was let go. Press C-right (bottle) on frame `press` (0 = never) and follow what happens. */
static int Run(int press, Actor* atk, int hitOff, int content, unsigned short hold, int verbose) {
    int i, dead = 0, frozen = 0, was = 0, hit = 0, cont = 0; Pad p = { 0, 0, 0 }; u32* kept;
    for (i = 1; i < 260; i++) {
        p.btn = hold | ((press && i >= press && i < press + 4) ? BTN_CRIGHT : 0); Step(p);
        if (Done()) { if (verbose) printf("    frame %3d  RESULT: it works (%s)\n", i, sV->id == ACTOR_OBJ_HUGEBOMBIWA ? "boulder broken" : sV->id == ACTOR_OBJ_SYOKUDAI ? "torch lit" : sV->id == ACTOR_EN_KNIGHT ? "the knight dies" : "waterfall freezes, its switch flag is set"); return 1; }
        kept = (u32*)Elem()->acHitElem; frozen = (gP->stateFlags1 & PLAYER_STATE1_10000000) != 0;
        if (!hit && kept != NULL) { hit = 1; if (verbose) printf("    frame %3d  hit; the target keeps address heap+0x%X = attacker+0x%X, value there 0x%08X\n", i, (u32)((u8*)kept - sHeap), (u32)((u8*)kept - (u8*)atk), *kept); }
        if (verbose && frozen && !was) printf("    frame %3d  bottle action starts (Link's flags 0x%08X), hit waiting: %s\n", i, gP->stateFlags1, Hit() ? "yes" : "no");
        if (!dead && !Alive(atk)) { dead = 1; if (verbose) printf("    frame %3d  attacker deleted, its block is free\n", i); }
        if (dead && !cont && content && Find(content)) { cont = 1; if (verbose) printf("    frame %3d  bottle content made at heap+0x%X, its program at heap+0x%X; old block was heap+0x%X; kept address now holds 0x%08X\n", i, (u32)((u8*)Find(content) - sHeap), (u32)((u8*)gActorOverlayTable[content].loadedRamAddr - sHeap), (u32)((u8*)atk - sHeap), *(u32*)((u8*)atk + hitOff)); }
        if (verbose && was && !frozen) printf("    frame %3d  action over, target runs again\n", i);
        was = frozen;
    }
    if (verbose) printf("    RESULT: nothing happens\n"); return 0;
}
static void Sweep(const char* t, Actor* atk, int off, int content, unsigned short hold, int max, int show) {
    int k; Sim_Save(0); printf("\n%s\n  bottle pressed on frame: result ", t); for (k = 0; k <= max; k++) { Sim_Load(0); if (k) printf("%d:%s ", k, Run(k, atk, off, content, hold, 0) ? "WORKS" : "-"); else printf("never:%s ", Run(0, atk, off, content, hold, 0) ? "WORKS" : "-"); }
    printf("\n"); if (show) { Sim_Load(0); printf("  pressed on frame %d:\n", show); Run(show, atk, off, content, hold, 1); }
}
static Actor* Spin(unsigned short btn) { static const signed char dx[] = { 0, 60, 60, 60, 0, -60, -60, -60 }, dy[] = { 60, 60, 0, -60, -60, -60, 0, 60 }; int i; Pad p = { 0, 0, 0 };
    for (i = 0; i < 50; i++) { p.btn = i == 0 ? btn : 0; Step(p); }
    for (i = 0; i < 9 && !Find(ACTOR_EN_M_THUNDER); i++) { p.x = dx[(i * 2) & 7]; p.y = dy[(i * 2) & 7]; p.btn = i >= 5 ? btn : 0; Step(p); } return Find(ACTOR_EN_M_THUNDER); }
/* Hold B for n frames after the first slash, then let go; frame 0 = the frame B is let go */
static Actor* Charge(int n) { int i; Pad p = { 0, 0, 0 }; for (i = 0; i < 50; i++) { p.btn = i == 0 ? BTN_B : 0; Step(p); } p.btn = BTN_B; for (i = 0; i < n; i++) Step(p); p.btn = 0; Step(p); return Find(ACTOR_EN_M_THUNDER); }
static int sHoldFor = 40;
static Actor* Shoot(unsigned short btn, unsigned short z) { int i; Pad p = { 0, 0, 0 }; Actor* a; for (i = 0; i < sHoldFor; i++) { p.btn = z | btn; Step(p); } a = Find(ACTOR_EN_ARROW); p.btn = z; if (!z && !sQuiet) printf("\n(aiming in first person: %s)", gP->unk_AA5 == PLAYER_UNKAA5_3 ? "yes" : "NO"); for (i = 0; i < 12 && gP->unk_D57 == 0; i++) Step(p); return a; }
int main(void) {
    Actor* a; int i; static const struct { int item, content; const char* n; } W[] = { { ITEM_SPRING_WATER, ACTOR_OBJ_AQUA, "spring water" }, { ITEM_HOT_SPRING_WATER, ACTOR_OBJ_AQUA, "hot spring water" }, { ITEM_BOTTLE, 0, "control: empty bottle" } }, F[] = { { ITEM_FISH, ACTOR_EN_FISH, "a fish" }, { ITEM_SPRING_WATER, ACTOR_OBJ_AQUA, "control: spring water instead of a fish" } };
    printf("sizes and offsets here / on the console: wave 0x%X/0x1C4 hit data +0x%X/0x15C, water 0x%X/0x19C, arrow 0x%X/0x27C hit data +0x%X/0x1C0, boulder's kept address +0x%X/0x180\n", sizeof(EnMThunder), offsetof(EnMThunder, collider.elem.atDmgInfo), sizeof(ObjAqua), sizeof(EnArrow), offsetof(EnArrow, collider.elem.atDmgInfo), offsetof(ObjHugebombiwa, collider.elem.acHitElem));
    printf("\n=== KNOWN TRICK: Link, Kokiri Sword quick spin, giant boulder 100 units away ===");
    for (i = 0; i < 3; i++) { World(PLAYER_FORM_HUMAN, ITEM_BOW, W[i].item, ACTOR_OBJ_HUGEBOMBIWA, FLAG, 100, 0, 0x300); a = Spin(BTN_B); if (a) Sweep(W[i].n, a, 0x15C, W[i].content, 0, 20, 14); else printf("no wave\n"); }
    World(PLAYER_FORM_HUMAN, ITEM_BOW, ITEM_SPRING_WATER, ACTOR_OBJ_HUGEBOMBIWA, FLAG, 100, 0, 0); a = Spin(BTN_B); if (a) Sweep("control: spring water, but the wave sits in the big free area at the end of memory", a, 0x15C, ACTOR_OBJ_AQUA, 0, 20, 14);
    printf("\n=== OTHER SPINS: spring water, giant boulder 100 units away, 0x300 gap ===");
    for (i = 0; i < 4; i++) { static const char* const n[] = { "quick spin, Gilded Sword", "quick spin, Great Fairy's Sword", "quick spin, Kokiri Sword with the Great Spin upgrade", "quick spin, Great Fairy's Sword with the Great Spin upgrade" };
        World(PLAYER_FORM_HUMAN, (i & 1) ? ITEM_SWORD_GREAT_FAIRY : ITEM_BOW, ITEM_SPRING_WATER, ACTOR_OBJ_HUGEBOMBIWA, FLAG, 100, 0, 0x300); if (i == 0) { SET_EQUIP_VALUE(EQUIP_TYPE_SWORD, EQUIP_VALUE_SWORD_GILDED); BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_B) = ITEM_SWORD_GILDED; }
        if (i >= 2) SET_WEEKEVENTREG(WEEKEVENTREG_RECEIVED_GREAT_SPIN_ATTACK); a = Spin((i & 1) ? BTN_CLEFT : BTN_B); if (a) Sweep(n[i], a, 0x15C, ACTOR_OBJ_AQUA, 0, 22, 0); else printf("\n%s: no wave\n", n[i]); }
    for (i = 14; i <= 70; i += 8) { char t[200]; int up = i >= 54; World(PLAYER_FORM_HUMAN, ITEM_BOW, ITEM_SPRING_WATER, ACTOR_OBJ_HUGEBOMBIWA, FLAG, 140, 0, 0x300); if (up) SET_WEEKEVENTREG(WEEKEVENTREG_RECEIVED_GREAT_SPIN_ATTACK); a = Charge(i);
        if (a == NULL) { printf("\ncharged, B held %d frames: no wave left\n", i); continue; } sprintf(t, "charged, B held %d frames%s, %s", i, up ? ", Great Spin upgrade" : "", gP->meleeWeaponAnimation == PLAYER_MWA_BIG_SPIN_1H ? "big spin" : gP->meleeWeaponAnimation == PLAYER_MWA_SPIN_ATTACK_1H ? "small spin" : "no spin"); Sweep(t, a, 0x15C, ACTOR_OBJ_AQUA, 0, 22, 0); }
    printf("\n=== SISTER 1: Link, plain arrow, unlit torch 100 units away ===");
    for (i = 0; i < 2; i++) { World(PLAYER_FORM_HUMAN, ITEM_BOW, F[i].item, ACTOR_OBJ_SYOKUDAI, 0x207F, 100, 0, 0); sShotY = 60; a = Shoot(BTN_CLEFT, BTN_Z); if (a) Sweep(F[i].n, a, 0x1C0, F[i].content, BTN_Z, 8, 2); else printf("no arrow\n"); }
    World(PLAYER_FORM_HUMAN, ITEM_BOW, ITEM_FISH, ACTOR_OBJ_SYOKUDAI, 0x207F, 100, 0, 0); sShotY = 60; a = Shoot(BTN_CLEFT, 0); if (a) Sweep("a fish, aimed in first person without Z", a, 0x1C0, ACTOR_EN_FISH, 0, 8, 1);
    /* first person: the bottle button only ends the aiming, so leave the view with another button first */
    printf("\nfirst person, leave the view with another button, then press the bottle (fish, torch):\n");
    { static const struct { unsigned short b; const char* n; } X[] = { { BTN_A, "A" }, { BTN_R, "R" }, { BTN_Z, "Z" } }; int x, d, f, g, n; Pad q = { 0, 0, 0 };
      for (x = 0; x < 3; x++) for (d = 100; d <= 250; d += 150) { printf("  %s, torch %d units away:", X[x].n, d);
        World(PLAYER_FORM_HUMAN, ITEM_BOW, ITEM_FISH, ACTOR_OBJ_SYOKUDAI, 0x207F, d, 0, 0); sShotY = 60; sQuiet = 1; a = Shoot(BTN_CLEFT, 0); Sim_Save(0);
        for (f = 1; f <= 2; f++) for (g = f + 1; g <= 4; g++) { Sim_Load(0); for (n = 1; n < 200 && !Done(); n++) { q.btn = (n >= f && n < f + 2 ? X[x].b : 0) | (n >= g && n < g + 3 ? BTN_CRIGHT : 0); Step(q); } if (Done()) printf(" [%s on frame %d, bottle on frame %d] WORKS", X[x].n, f, g); }
        printf("\n"); } }
    printf("\nheight of the arrow above the ground -> result (bottle pressed on frame 2): "); for (i = 20; i <= 120; i += 10) { World(PLAYER_FORM_HUMAN, ITEM_BOW, ITEM_FISH, ACTOR_OBJ_SYOKUDAI, 0x207F, 100, 0, 0); sShotY = i; a = Shoot(BTN_CLEFT, BTN_Z); printf("%d:%s ", i, a && Run(2, a, 0x1C0, ACTOR_EN_FISH, BTN_Z, 0) ? "WORKS" : "-"); } printf("\n");
    { static const struct { int item, content; const char* n; } B[] = { { ITEM_BUG, ACTOR_EN_MUSHI2, "bugs" }, { ITEM_FISH, ACTOR_EN_FISH, "control: a fish instead of bugs" } };
    printf("\n=== SISTER 3: Link, plain arrow, fallen Igos knight 100 units away ===");
    for (i = 0; i < 2; i++) { World(PLAYER_FORM_HUMAN, ITEM_BOW, B[i].item, ACTOR_EN_KNIGHT, 0, 100, 0, 0); sShotY = 45; a = Shoot(BTN_CLEFT, BTN_Z); if (a) Sweep(B[i].n, a, 0x1C0, B[i].content, BTN_Z, 8, 2); else printf("no arrow\n"); } }
    printf("\n=== SISTER 2: Deku Link, bubble, flowing Great Bay waterfall 100 units away ===");
    for (i = 0; i < 2; i++) { World(PLAYER_FORM_DEKU, ITEM_NONE, F[i].item, ACTOR_BG_DBLUE_WATERFALL, FLAG, 100, 150, 0); sShotY = 40; a = Shoot(BTN_B, BTN_Z); if (a) Sweep(F[i].n, a, 0x1C0, F[i].content, BTN_Z, 12, 8); else printf("no bubble\n"); }
    World(PLAYER_FORM_DEKU, ITEM_NONE, ITEM_FISH, ACTOR_BG_DBLUE_WATERFALL, FLAG, 100, 150, 0); sShotY = 40; a = Shoot(BTN_B, 0); if (a) Sweep("a fish, aimed in first person without Z", a, 0x1C0, ACTOR_EN_FISH, 0, 12, 7);
    printf("\n=== DISTANCE (Z held): the bottle frames that work ===\nplain arrow + fish at a torch: ");
    for (i = 40; i <= 640; i += 60) { int k; World(PLAYER_FORM_HUMAN, ITEM_BOW, ITEM_FISH, ACTOR_OBJ_SYOKUDAI, 0x207F, i, 0, 0); sShotY = 60; a = Shoot(BTN_CLEFT, BTN_Z); Sim_Save(0); printf(" %d:", i); for (k = 1; k <= 8; k++) { Sim_Load(0); if (Run(k, a, 0x1C0, ACTOR_EN_FISH, BTN_Z, 0)) printf("f%d", k); } }
    for (sHoldFor = 6; sHoldFor <= 46; sHoldFor += 10) { printf("\nDeku bubble blown for %d frames + fish at a waterfall: ", sHoldFor);
        for (i = 60; i <= 300; i += 40) { int k; World(PLAYER_FORM_DEKU, ITEM_NONE, ITEM_FISH, ACTOR_BG_DBLUE_WATERFALL, FLAG, i, 150, 0); sShotY = 40; a = Shoot(BTN_B, BTN_Z); if (a == NULL) { printf(" no bubble"); break; } Sim_Save(0); printf(" %d:", i); for (k = 1; k <= 24; k++) { Sim_Load(0); if (Run(k, a, 0x1C0, ACTOR_EN_FISH, BTN_Z, 0)) printf("f%d", k); } } }
    printf("\n");
    return 0;
}
