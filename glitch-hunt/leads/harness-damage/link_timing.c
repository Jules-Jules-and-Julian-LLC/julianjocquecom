/* Link's side of the timing, with the game's REAL player code (z_player.c), driven only by stick and buttons.
 * Uses the objects of ../../machine/sandbox (read only). Question: on which frame after a spin, an arrow or a bubble does a press of
 * the bottle button start the bottle action? Projectiles and bottle contents are empty dummy actors here; harness.c has the real ones. */
#include "global.h"
#include "sim.h"
extern int printf(const char*, ...);
extern ActorOverlay gActorOverlayTable[];
extern int dladdr(const void*, void*);
/* name of the action function Link is running */
static const char* Action(void) { struct { const char* f; void* b; const char* s; void* a; } i; return dladdr((void*)gP->actionFunc, &i) && i.s ? i.s : "?"; }
static Mesh m;
static void DummyUpdate(Actor* a, PlayState* p) {}
static ActorProfile sDummy[3];
static int Count(int id) { int c, n = 0; Actor* a; for (c = 0; c < ACTORCAT_MAX; c++) for (a = gPlay.actorCtx.actorLists[c].first; a; a = a->next) n += a->id == id; return n; }
static void World(int form, int cleft, int sword) {
    static const s16 ids[3] = { ACTOR_EN_M_THUNDER, ACTOR_EN_ARROW, ACTOR_EN_FISH }; int i;
    double a[3] = { -3000, 0, -3000 }, b[3] = { -3000, 0, 3000 }, c[3] = { 3000, 0, 3000 }, d[3] = { 3000, 0, -3000 }; Pad n = { 0, 0, 0 };
    Mesh_Clear(&m); Mesh_Quad(&m, a, b, c, d, 0); Mesh_Finish(&m); Sim_LoadScene(&m);
    for (i = 0; i < 3; i++) { ActorProfile* q = &sDummy[i]; q->id = ids[i]; q->type = ACTORCAT_ITEMACTION; q->instanceSize = 0x400; q->objectId = GAMEPLAY_KEEP; q->init = DummyUpdate; q->destroy = DummyUpdate; q->update = DummyUpdate; gActorOverlayTable[ids[i]].profile = q; }
    if (sword == 1) { SET_EQUIP_VALUE(EQUIP_TYPE_SWORD, EQUIP_VALUE_SWORD_GILDED); BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_B) = ITEM_SWORD_GILDED; }
    BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_LEFT) = cleft; BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_RIGHT) = ITEM_FISH;
    gSaveContext.save.saveInfo.inventory.items[SLOT_BOW] = ITEM_BOW; AMMO(ITEM_BOW) = 30;
    Sim_Spawn(form, 0, 0, 0, 0);
    if (form == PLAYER_FORM_DEKU) BUTTON_ITEM_EQUIP(CUR_FORM, EQUIP_SLOT_B) = ITEM_DEKU_NUT;
    for (i = 0; i < 40; i++) Sim_Step(n);
}
static int Frozen(void) { return (gP->stateFlags1 & PLAYER_STATE1_10000000) != 0; }
/* From a saved moment (frame 0 = just done), press the bottle on frame k and say when the action starts. */
static void Sweep(const char* what, unsigned short hold, int max) {
    int k, i, first = -1; Pad p = { 0, 0, 0 }; p.btn = hold; Sim_Save(0);
    printf("%s\n  bottle pressed on frame -> action starts on frame:", what);
    for (k = 1; k <= max; k++) {
        int start = -1; Sim_Load(0);
        for (i = 1; i <= max + 12; i++) { p.btn = hold | (i >= k ? BTN_CRIGHT : 0); Sim_Step(p); if (Frozen()) { start = i; break; } }
        if (start < 0) printf(" %d->never", k); else printf(" %d->%d", k, start);
        if (start == k && first < 0) first = k;
    }
    printf("\n  first frame that works at once: %d\n", first); Sim_Load(0);
}
static int Until(Pad p, int id, int max) { int i, n = Count(id); for (i = 0; i < max; i++) { Sim_Step(p); if (Count(id) > n) return i; } return -1; }
int main(void) {
    int i, s; Pad p = { 0, 0, 0 };
    static const signed char dx[] = { 0, 60, 60, 60, 0, -60, -60, -60 }, dy[] = { 60, 60, 0, -60, -60, -60, 0, 60 };
    for (s = 0; s < 2; s++) {
        World(PLAYER_FORM_HUMAN, ITEM_BOW, s);
        for (i = 0; i < 10; i++) { p.btn = BTN_B * (i == 0); p.x = p.y = 0; Sim_Step(p); } for (i = 0; i < 40; i++) { p.btn = 0; Sim_Step(p); } /* draw the sword, stand still */
        for (i = 0; i < 9 && !Count(ACTOR_EN_M_THUNDER); i++) { p.x = dx[(i * 2) & 7]; p.y = dy[(i * 2) & 7]; p.btn = i >= 5 ? BTN_B : 0; Sim_Step(p); }
        printf("\nquick spin with the %s: wave created: %s, animation %d (spin 1-handed = %d)\n", s ? "Gilded Sword" : "Kokiri Sword", Count(ACTOR_EN_M_THUNDER) ? "yes" : "no", gP->meleeWeaponAnimation, PLAYER_MWA_SPIN_ATTACK_1H);
        if (Count(ACTOR_EN_M_THUNDER)) Sweep("frame 0 = wave created", 0, 24);
    }
    for (s = 0; s < 2; s++) { /* with and without Z held */
        unsigned short z = s ? BTN_Z : 0; World(PLAYER_FORM_HUMAN, ITEM_BOW, 0); p.x = p.y = 0;
        for (i = 0; i < 40; i++) { p.btn = z | BTN_CLEFT; Sim_Step(p); }
        printf("\nbow drawn %s: arrow in hand: %s, action %s\n", s ? "holding Z" : "without Z (first person)", gP->heldActor ? "yes" : "no", Action());
        p.btn = z; for (i = 0; i < 12 && gP->unk_D57 == 0; i++) Sim_Step(p);
        if (gP->unk_D57) { printf("  arrow leaves %d frame(s) after the button is let go, unk_D57 = %d\n", i - 1, gP->unk_D57); Sweep("frame 0 = arrow let go", z, 8); }
    }
    for (s = 0; s < 2; s++) {
        unsigned short z = s ? BTN_Z : 0; World(PLAYER_FORM_DEKU, ITEM_NONE, 0); p.x = p.y = 0;
        for (i = 0; i < 30; i++) { p.btn = z | BTN_B; Sim_Step(p); }
        printf("\nDeku bubble blown %s: bubble at the mouth: %s, action %s\n", s ? "holding Z" : "without Z", gP->heldActor ? "yes" : "no", Action());
        p.btn = z; for (i = 0; i < 12 && gP->unk_D57 == 0; i++) Sim_Step(p);
        if (gP->unk_D57) { printf("  bubble leaves %d frame(s) after the button is let go, unk_D57 = %d\n", i - 1, gP->unk_D57); Sweep("frame 0 = bubble let go", z, 12); }
    }
    return 0;
}
