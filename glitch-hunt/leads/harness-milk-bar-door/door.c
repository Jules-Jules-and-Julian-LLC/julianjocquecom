/* milk-bar-door driver: a MADE-UP town square with a Milk Bar door and four other wooden doors. Harness code, not game code.
 * Real code that runs: the wooden door (EnDoor_*), its schedules, the whole player update (A button, mask, shield, sword, door and exit code),
 * Actor_UpdateAll and Actor_SpawnTransitionActors, floor/wall checks, the cutscene manager, the clock (Environment_UpdateTime).
 * Made up: where the doors stand, the walls and floors, the camera, what the text says and how long it takes to appear. */
#include "global.h"
#include "sim.h"
#include "overlays/actors/ovl_En_Door/z_en_door.h"
extern int printf(const char*, ...); extern int strcmp(const char*, const char*); extern double strtod(const char*, char**);
extern double sin(double); extern double cos(double); extern double atan2(double, double); extern double sqrt(double);
extern ActorProfile En_Door_Profile; extern ActorOverlay gActorOverlayTable[]; extern s32 sDoorIsMilkBarMember;
extern int gTextShown, gAButton, gOvlLoads; extern void Glue_MsgTick(PlayState*);
extern void Environment_UpdateTime(PlayState*, EnvironmentContext*, PauseContext*, MessageContext*, GameOverContext*);
extern void Player_Action_Idle(Player*, PlayState*); extern void Player_Action_Talk(Player*, PlayState*); extern void Player_Action_18(Player*, PlayState*);
extern void Player_Action_19(Player*, PlayState*); extern void Player_Action_36(Player*, PlayState*); extern void Player_Action_13(Player*, PlayState*);
extern void Player_Action_14(Player*, PlayState*); extern void Player_Action_12(Player*, PlayState*); extern void Player_Action_TurnInPlace(Player*, PlayState*);
#define RAD(d) ((d) * 3.14159265358979 / 180.0)
#define BANG(d) ((s16)(s32)((d) * 65536.0 / 360.0))
#define DEG(b) (((int)(u16)(b)) * 360.0 / 65536.0)

enum { BAR, CHEST, UPPER, HONEY, MAYOR, ND };
typedef struct { const char* name; double x, y, z, deg; int sch; u16 ent; } Def;
static const Def D[ND] = {     /* MADE-UP places; schedule types and entrance numbers are the game's */
    { "Milk Bar", 0, 0, 0, 0, ENDOOR_SCH_TYPE_MILK_BAR, ENTRANCE(MILK_BAR, 0) },
    { "Treasure Chest Shop", 1500, 0, -1200, 0, ENDOOR_SCH_TYPE_TREASURE_CHEST_SHOP, ENTRANCE(TREASURE_CHEST_SHOP, 0) },
    { "Inn upper door", -1400, 300, -900, 90, ENDOOR_SCH_TYPE_INN_UPPER_ENTRANCE, ENTRANCE(STOCK_POT_INN, 1) },
    { "Honey & Darling", 700, 0, 1400, 180, ENDOOR_SCH_TYPE_HONEY_DARLING_SHOP, ENTRANCE(HONEY_AND_DARLINGS_SHOP, 0) },
    { "Mayor's Residence", 1700, 0, 300, 270, ENDOOR_SCH_TYPE_MAYORS_RESIDENCE_MAIN_ENTRANCE, ENTRANCE(MAYORS_RESIDENCE, 0) },
};
static int sOrder[ND] = { CHEST, UPPER, HONEY, MAYOR, BAR };   /* order in the scene's transition actor list */
static Mesh sMesh; static TransitionActorEntry sTrans[ND]; static CutsceneEntry sCs[2]; static u16 sExits[ND + 1];
static int sF, sBtn, sVerbose; static double sHour = 23.0; static int sSpeedOff = 0; static int sCRight = ITEM_BOW;

static void quad(double ax, double ay, double az, double bx, double by, double bz, double cx, double cy, double cz, double dx, double dy, double dz, int t) {
    double a[3] = { ax, ay, az }, b[3] = { bx, by, bz }, c[3] = { cx, cy, cz }, d[3] = { dx, dy, dz }; Mesh_Quad(&sMesh, a, b, c, d, t);
}
static void floorq(double x0, double x1, double z0, double z1, double y, int t) { quad(x0, y, z0, x0, y, z1, x1, y, z1, x1, y, z0, t); }
/* point in door i's own frame: r sideways, f in front (f < 0 is behind the door) */
static double px(int i, double r, double f) { return D[i].x + cos(RAD(D[i].deg)) * r + sin(RAD(D[i].deg)) * f; }
static double pz(int i, double r, double f) { return D[i].z - sin(RAD(D[i].deg)) * r + cos(RAD(D[i].deg)) * f; }
static void dq(int i, double r0, double r1, double f0, double f1, double y, int t) {   /* floor patch in the door's frame */
    quad(px(i, r0, f0), y, pz(i, r0, f0), px(i, r0, f1), y, pz(i, r0, f1), px(i, r1, f1), y, pz(i, r1, f1), px(i, r1, f0), y, pz(i, r1, f0), t);
}
static void Step(double sx, double sy, int btn) {   /* one 20 Hz game frame, Play_Main order (z_play.c:937-1060, 1486-1515) */
    Pad p; int i; p.x = (int)sx; p.y = (int)sy; p.btn = btn; sBtn = btn;
    Sim_Step(p); Glue_MsgTick(&gPlay);
    Environment_UpdateTime(&gPlay, &gPlay.envCtx, &gPlay.pauseCtx, &gPlay.msgCtx, &gPlay.gameOverCtx);
    for (i = 0; i < PLAYER_BODYPART_MAX; i++) { gP->bodyPartsPos[i] = gP->actor.world.pos; } gP->bodyPartsPos[PLAYER_BODYPART_HEAD].y += 38;
    gP->actor.focus.pos = gP->bodyPartsPos[PLAYER_BODYPART_HEAD];
    CutsceneManager_Update(); CutsceneManager_ClearWaiting(); sF++;
}
static int who(Actor* a) { return a == NULL ? -1 : sOrder[DOOR_GET_TRANSITION_ID(a)]; }
static const char* act(void) {
    void* f = (void*)gP->actionFunc;
    return f == Player_Action_Idle ? "stand" : f == Player_Action_Talk ? "TALK" : f == Player_Action_18 ? "SHIELD" : f == Player_Action_36 ? "DOOR"
         : (f == Player_Action_13 || f == Player_Action_14 || f == Player_Action_12) ? "run" : f == Player_Action_TurnInPlace ? "turn" : "other";
}
static const char* mask(void) { int m = gP->currentMask; return m == PLAYER_MASK_NONE ? "none" : m == PLAYER_MASK_ROMANI ? "Romani" : m == PLAYER_MASK_BUNNY ? "Bunny" : "other"; }
static const char* dest(void) { int i; if (gPlay.transitionTrigger == TRANS_TRIGGER_OFF) return "-"; for (i = 0; i < ND; i++) if (gPlay.nextEntrance == D[i].ent) return D[i].name; return "?"; }
static const char* offer(void) { int t = gP->doorType; return t == PLAYER_DOORTYPE_NONE ? "nothing" : t == PLAYER_DOORTYPE_TALKING ? "text" : t == PLAYER_DOORTYPE_HANDLE ? "open" : t == PLAYER_DOORTYPE_PROXIMITY ? "AUTO-OPEN" : "?"; }
static void Log(const char* tag) {
    int t = gSaveContext.save.time, w = who(gP->doorActor), o = gP->doorType != PLAYER_DOORTYPE_NONE;
    printf("  f%-4d %-9s%s%s%s%s%s Link(%7.1f,%6.1f,%7.1f) facing %3.0f %-6s mask %-6s | offer: %-9s %-19s| flag %d text %04X A-icon %-4s %02d:%02d goes to %s\n", sF, tag,
        sBtn & BTN_A ? "A" : ".", sBtn & BTN_CLEFT ? "C<" : sBtn & BTN_CDOWN ? "Cv" : sBtn & BTN_CRIGHT ? "C>" : "..", sBtn & BTN_R ? "R" : ".", sBtn & BTN_B ? "B" : ".", "",
        gP->actor.world.pos.x, gP->actor.world.pos.y, gP->actor.world.pos.z, DEG(gP->actor.shape.rot.y), act(), mask(), offer(), o ? D[w].name : "",
        sDoorIsMilkBarMember, gPlay.msgCtx.msgMode != MSGMODE_NONE ? gPlay.msgCtx.currentTextId : 0, gAButton == DO_ACTION_OPEN ? "OPEN" : "-", t * 24 / 65536, (t * 1440 / 65536) % 60, dest());
}
static void V(const char* tag) { if (sVerbose) Log(tag); }
static void Reset(void) {
    int i;
    Mesh_Clear(&sMesh); floorq(-3000, 3000, -3000, 3000, 0, 0);
    floorq(-150, 150, 650, 950, 400, 0);            /* a roof in front of the Milk Bar */
    floorq(1000, 1300, -1800, -1500, 400, 0);       /* a roof behind the Treasure Chest Shop's plane */
    for (i = 0; i < ND; i++) {
        double y = D[i].y; int e = i + 1; sMesh.s[e].data[0] = e << 8; sExits[i] = D[i].ent;
        if (y > 0) dq(i, -150, 150, -2, 150, y, 0);                       /* balcony in front of a high door */
        dq(i, -60, 60, -70, -4, y + 1, e);                                /* the exit floor behind the door */
        quad(px(i, -150, -2), y, pz(i, -150, -2), px(i, 150, -2), y, pz(i, 150, -2), px(i, 150, -2), y + 150, pz(i, 150, -2), px(i, -150, -2), y + 150, pz(i, -150, -2), 0); /* wall, facing the front */
    }
    sMesh.ns = ND + 1; Mesh_Finish(&sMesh); Sim_LoadScene(&sMesh);
    sDoorIsMilkBarMember = false; gTextShown = 0; gAButton = 0; sF = 0;
    gActorOverlayTable[ACTOR_EN_DOOR].profile = &En_Door_Profile;
    gSaveContext.save.day = 1; gSaveContext.save.time = (u16)(s32)(sHour * 65536.0 / 24.0); gSaveContext.save.isNight = true; gSaveContext.save.timeSpeedOffset = sSpeedOff; R_TIME_SPEED = 3;
    memset(gSaveContext.save.saveInfo.inventory.items, ITEM_NONE, sizeof(gSaveContext.save.saveInfo.inventory.items));   /* no Room Key */
    BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_LEFT) = ITEM_MASK_ROMANI; BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_DOWN) = ITEM_MASK_BUNNY; BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_RIGHT) = sCRight;
    if (sCRight < 0x18) { INV_CONTENT(sCRight) = sCRight; AMMO(sCRight) = 20; }
    CUR_UPG_VALUE(UPG_QUIVER);
    for (i = 0; i < ND; i++) {
        const Def* d = &D[sOrder[i]]; TransitionActorEntry* t = &sTrans[i];
        t->sides[0].room = t->sides[1].room = 0; t->sides[0].bgCamIndex = t->sides[1].bgCamIndex = -1; t->id = ACTOR_EN_DOOR;
        t->pos.x = d->x; t->pos.y = d->y; t->pos.z = d->z; t->rotY = ((int)d->deg << 7) | 0x7F; t->params = ENDOOR_PARAMS_SCHEDULE(d->sch);
    }
    gPlay.transitionActors.list = sTrans; gPlay.transitionActors.count = ND; gPlay.setupExitList = sExits;
    for (i = 0; i < 1; i++) { sCs[i].priority = 500; sCs[i].length = -1; sCs[i].csCamId = CS_CAM_ID_NONE; sCs[i].scriptIndex = CS_SCRIPT_ID_NONE; sCs[i].additionalCsId = CS_ID_NONE; }
    CutsceneManager_Init(&gPlay, sCs, 1);
    gSim.camYaw = BANG(180);           /* camera behind Link as he faces the Milk Bar */
    Sim_Spawn(PLAYER_FORM_HUMAN, 0, 0, 35, BANG(180));
    gP->currentMask = PLAYER_MASK_ROMANI; gSaveContext.save.equippedMask = PLAYER_MASK_ROMANI;
    Actor_SpawnTransitionActors(&gPlay, &gPlay.actorCtx);
    for (i = 0; i < 20; i++) Step(0, 0, 0);
}
static void Wait(int n) { while (n-- > 0) Step(0, 0, 0); }
static void Stick(double mag, double worldDeg, int btn) { double r = RAD(worldDeg - DEG(gSim.camYaw)); Step(-sin(r) * mag, cos(r) * mag, btn); }
static void Face(double deg) { int i; for (i = 0; i < 40; i++) { s16 e = BANG(deg) - gP->actor.shape.rot.y; if (e < 400 && e > -400) break; Stick(22, deg, 0); } Wait(3); }
static void Warp(double x, double y, double z, double deg) {   /* used where the log says "placed": writes Link's position */
    Vec3f v; v.x = x; v.y = y; v.z = z; gP->actor.world.pos = gP->actor.home.pos = gP->actor.prevPos = v; gP->actor.shape.rot.y = gP->actor.world.rot.y = gP->yaw = BANG(deg); gP->unk_D68 = y; Wait(14);
}
/* the trick, controller only: A and a mask's C button on the same frame at the Milk Bar, then A to close. 1 = flag set and Link free */
static int TextDone(void) { return gPlay.msgCtx.msgMode == MSGMODE_TEXT_DONE; }
static void CloseText(int extra) { int i; for (i = 0; i < 60 && !TextDone(); i++) Step(0, 0, extra); Step(0, 0, extra | BTN_A); }
static int Trick(void) { Step(0, 0, BTN_A | BTN_CDOWN); V("A+C"); CloseText(0); V("close"); { int i; for (i = 0; i < 16; i++) { Step(0, 0, 0); if (i < 5) V("after"); } } return sDoorIsMilkBarMember && gPlay.transitionTrigger == TRANS_TRIGGER_OFF && gP->actionFunc == Player_Action_Idle; }
static const char* Outcome(int frames) {
    int i; for (i = 0; i < frames; i++) { if (gPlay.transitionTrigger != TRANS_TRIGGER_OFF) return "pulled into the bar"; Step(0, 0, 0); }
    return gP->actionFunc == Player_Action_18 ? "still behind the shield" : "FREE outside";
}
/* press A once, report what the game does */
static void PressA(const char* label) {
    Vec3f q = gP->actor.world.pos; int i, k = -1; double dx, dz, lo = q.y; int t0 = gTextShown = 0; int dir;
    printf("  %-58s Link at (%5.0f,%4.0f,%6.0f) facing %3.0f, offered: %s %s, A icon %s\n", label, q.x, q.y, q.z, DEG(gP->actor.shape.rot.y), offer(),
        gP->doorType != PLAYER_DOORTYPE_NONE ? D[who(gP->doorActor)].name : "", gAButton == DO_ACTION_OPEN ? "\"Open\"" : "blank");
    Step(0, 0, BTN_A); dx = gP->actor.world.pos.x - q.x; dz = gP->actor.world.pos.z - q.z; dir = gP->doorDirection;
    printf("      frame 1: moved %.0f units, y change %.1f, action %s%s", sqrt(dx * dx + dz * dz), gP->actor.world.pos.y - q.y, act(), gTextShown ? "" : "\n");
    if (gTextShown) printf(", text %04X\n", gTextShown);
    for (i = 1; i < 120; i++) { if (gPlay.transitionTrigger != TRANS_TRIGGER_OFF) { k = i; break; } if (gTextShown) break; Step(0, 0, 0); if (gP->actor.world.pos.y < lo) lo = gP->actor.world.pos.y; if (sVerbose && i < 90 && i % 6 == 0) Log("walk"); if (gP->actionFunc == Player_Action_Idle && i > 4) break; }
    printf("      -> %s%s%s", k > 0 ? "EXIT TAKEN: " : gTextShown ? "text only, no entry" : "no exit", k > 0 ? dest() : "", "");
    if (k > 0) printf(" (on frame %d)\n", k); else printf("; after %d frames Link at (%.0f,%.0f,%.0f), lowest y %.0f, %s\n", i, gP->actor.world.pos.x, gP->actor.world.pos.y, gP->actor.world.pos.z, lo, act());
}
static void setOrder(int a, int b, int c, int d, int e) { sOrder[0] = a; sOrder[1] = b; sOrder[2] = c; sOrder[3] = d; sOrder[4] = e; }

/* ---------------- experiments ---------------- */
static void Demo(int trick) {
    int i; printf("\n== %s: controller input only, Link walks away and presses A at the same spot\n", trick ? "GLITCH" : "CONTROL (no talk; the mask is taken off with C, flag stays clear)");
    Reset(); sVerbose = 1; V("start");
    if (trick) printf("  trick worked: %d\n", Trick()); else { Step(0, 0, BTN_CLEFT); V("C"); Wait(12); }
    for (i = 0; i < 90; i++) { Stick(60, 70, 0); if (i % 30 == 29) V("walk"); }
    Wait(8); Face(270); V("turned"); sVerbose = 0; PressA("far from every door, on the ground:");
}
static void Timing(void) {
    static const struct { const char* n; int b; } B[] = { { "Romani's Mask (takes it off)", BTN_CLEFT }, { "Bunny Hood (swaps it on)", BTN_CDOWN } }; int k, d;
    printf("\n== TIMING of the A + mask press. Offset = frame of the C press minus frame of the A press (1 frame = 1/20 s). Text closed with A, no R.\n");
    for (k = 0; k < 2; k++) for (d = -3; d <= 3; d++) {
        int f, a = 5, txt; Reset();
        for (f = 0; f < 12; f++) Step(0, 0, (f == a ? BTN_A : 0) | (f == a + d ? B[k].b : 0));
        txt = gTextShown; CloseText(0);
        printf("  %-29s C %+d: text %04X, flag %d, mask now %-6s -> %s\n", B[k].n, d, txt, sDoorIsMilkBarMember, mask(), Outcome(40));
    }
    printf("  same frame, other items on C-right:\n");
    { static const struct { const char* n; int it; } I[] = { { "Hero's Bow", ITEM_BOW }, { "Ocarina", ITEM_OCARINA_OF_TIME }, { "Deku Mask", ITEM_MASK_DEKU }, { "Goron Mask", ITEM_MASK_GORON }, { "Deku Stick", ITEM_DEKU_STICK }, { "Mask of Scents", ITEM_MASK_SCENTS } };
      for (k = 0; k < 6; k++) { int txt; sCRight = I[k].it; Reset(); Step(0, 0, BTN_A | BTN_CRIGHT); Wait(12); txt = gTextShown;
        printf("  %-29s C +0: text %04X, flag %d, mask now %s, action %s\n", I[k].n, txt, sDoorIsMilkBarMember, mask(), act()); } sCRight = ITEM_BOW; }
}
static void Moving(void) {
    int s; printf("\n== The same press while walking up to the door (stick held at the door until the press)\n");
    for (s = 0; s < 3; s++) { double z0 = 90 + 7 * s; int i, ok = 0; Reset(); Warp(0, 0, z0, 180);
        for (i = 0; i < 60; i++) { if (gP->doorType == PLAYER_DOORTYPE_TALKING && gP->doorActor->textId == 0x1821) { ok = 1; break; } Stick(40, 180, 0); }
        Stick(40, 180, BTN_A | BTN_CDOWN); { int sp = gTextShown; CloseText(0); printf("  start %.0f away: offered %d, text %04X, flag %d -> %s\n", z0, ok, sp, sDoorIsMilkBarMember, Outcome(40)); } }
}
static void Closing(void) {
    int r, d; printf("\n== CLOSING after a normal talk (mask still on, flag set). Offset = frames after the A press that closes the text\n");
    Reset(); Step(0, 0, BTN_A); CloseText(0); printf("  no R, nothing pressed: %s\n", Outcome(40));
    for (r = 0; r < 2; r++) for (d = 0; d <= 7; d++) {
        int f, R = r ? BTN_R : 0; Reset(); Step(0, 0, BTN_A); CloseText(R);
        for (f = 1; f <= 30; f++) Step(0, 0, R | (f == d ? BTN_CLEFT : 0));
        { const char* m = mask(); const char* o = Outcome(1); if (r && gP->actionFunc == Player_Action_18) { Wait(1); o = Outcome(40); }
          printf("  %s C (mask) at +%d: mask %-6s, 30 frames later%s: %s\n", r ? "R held," : "no R,  ", d, m, r ? " R let go" : "", o); }
    }
    { int e, last = -1; for (e = 0; e < 8; e++) { int f; Reset(); Step(0, 0, BTN_A); CloseText(0); for (f = 1; f <= 20; f++) Step(0, 0, f >= e ? BTN_R : 0); if (gPlay.transitionTrigger == TRANS_TRIGGER_OFF && gP->actionFunc == Player_Action_18) last = e; }
      printf("  R pressed only after the closing A: latest frame that still stops the door is +%d\n", last); }
}
static void Five(void) {
    static const double H[] = { 4.75, 4.9, 4.97 }; int k; printf("\n== SHIELD UNTIL 05:00 (mask stays on). Talk normally with R held from the text on, let go of R after 05:00\n");
    for (k = 0; k < 3; k++) { int f; const char* o; sHour = H[k]; Reset(); Step(0, 0, BTN_A); CloseText(BTN_R);
        for (f = 0; f < 4000 && gSaveContext.save.time < CLOCK_TIME(5, 0); f++) Step(0, 0, BTN_R);
        Step(0, 0, BTN_R); Step(0, 0, BTN_R); if (k == 0) Log("05:00");
        o = Outcome(40); printf("  talk at %02d:%02.0f, R held %4d frames (%.1f s), let go: %s, mask %s, flag %d\n", (int)H[k], (H[k] - (int)H[k]) * 60, f, f / 20.0, o, mask(), sDoorIsMilkBarMember); if (k == 0) Log("free"); }
    sHour = 4.9; Reset(); Step(0, 0, BTN_A); CloseText(BTN_R); { int f; for (f = 0; f < 40; f++) Step(0, 0, BTN_R); } printf("  control: let go of R before 05:00: %s\n", Outcome(40)); sHour = 23;
}
static void Sword(void) {
    int b, r; printf("\n== SHIELD, THEN DRAW THE SWORD AND RUN (mask on). R held; B at +b after closing; R let go and stick pulled away from the door at +r. #=free, .=pulled in\n      r-b: ");
    for (r = -2; r <= 14; r++) printf("%3d", r); printf("\n");
    for (b = 10; b <= 16; b += 2) { printf("  b=%2d     ", b); for (r = b - 2; r <= b + 14; r++) { int f; Reset(); Step(0, 0, BTN_A); CloseText(BTN_R);
        for (f = 1; f < 60; f++) { int btn = (f < r ? BTN_R : 0) | (f == b ? BTN_B : 0); if (f >= r && gPlay.transitionTrigger == TRANS_TRIGGER_OFF) Stick(60, 0, btn); else Step(0, 0, btn); }
        printf("  %c", gPlay.transitionTrigger == TRANS_TRIGGER_OFF && sDoorIsMilkBarMember ? '#' : '.'); } printf("\n"); }
}
static void Order(void) {
    printf("\n== WHICH DOOR WINS when two fit (Link faces 180, in front of both the Milk Bar and the Inn's upper door turned to the same side; 11:00, both open)\n");
    printf("  (needs an own layout, see 'order' below)\n");
}
static int kOrderA;
static void OrderRun(void) {
    int k; printf("\n== WHICH DOOR WINS when two fit: 11:00 in the morning is not possible with the trick, so both candidates are used from BEHIND their planes at night (Milk Bar and Treasure Chest Shop, facing 0)\n");
    for (k = 0; k < 2; k++) { if (k == 0) setOrder(CHEST, UPPER, HONEY, MAYOR, BAR); else setOrder(BAR, UPPER, HONEY, MAYOR, CHEST);
        Reset(); if (!Trick()) printf("  (with the Treasure Chest Shop listed after the Milk Bar: flag %d, offered now: %s %s)\n", sDoorIsMilkBarMember, offer(), gP->doorType ? D[who(gP->doorActor)].name : "");
        Warp(300, 0, -2000, 0); PressA(k == 0 ? "list order: Chest Shop first, Milk Bar last" : "list order: Milk Bar first, Chest Shop last"); }
    setOrder(CHEST, UPPER, HONEY, MAYOR, BAR);
}
static void Behind(void) {
    printf("\n== CLOSED DOOR (23:00) FROM THE FRONT AND FROM BEHIND ITS PLANE. Link is placed by the harness; the flag comes from the real trick\n");
    Reset(); Trick(); Warp(900, 0, -600, 180); PressA("Treasure Chest Shop, 600 in front, 600 to the side");
    Reset(); Trick(); Warp(900, 0, -1700, 0); PressA("Treasure Chest Shop, 500 behind its plane, 600 to the side");
    Reset(); Trick(); Warp(900, 0, -1700, 60); PressA("same, but facing 60 degrees off");
    Reset(); Trick(); Warp(900, 0, -1700, 75); PressA("same, but facing 75 degrees off (limit is 67.5)");
    Reset(); Step(0, 0, BTN_CLEFT); Warp(900, 0, -1700, 0); PressA("CONTROL, flag clear: same spot behind");
}
static void Height(void) {
    printf("\n== HEIGHT DIFFERENCES\n");
    Reset(); Trick(); Warp(0, 400, 800, 270); PressA("roof at 400, Inn upper door (at 300) from its front");
    Reset(); Trick(); Warp(1150, 400, -1650, 0); PressA("roof at 400, closed Chest Shop (at 0) from behind");
    Reset(); Trick(); Warp(-1800, 0, -900, 90); sVerbose = 1; PressA("ground at 0, Inn upper door (at 300) from behind"); sVerbose = 0;
    Reset(); Trick(); Warp(-600, 0, -900, 270); PressA("ground at 0, Inn upper door (at 300) from its front");
    Reset(); Step(0, 0, BTN_CLEFT); Warp(-600, 0, -900, 270); PressA("CONTROL, flag clear: same spot");
}
static void Reload(void) {
    ActorOverlay* o = &gActorOverlayTable[ACTOR_EN_DOOR]; ActorOverlay keep; static ActorEntry pe; int n0; void* first;
    printf("\n== NEW SCENE: the game's own Actor_LoadOverlay / Actor_InitContext, with a counting stand-in for the file loader\n");
    Reset(); Trick(); keep = *o; printf("  flag after the trick: %d\n", sDoorIsMilkBarMember);
    o->vramStart = (void*)0x80866800; o->vramEnd = (void*)0x80867BE0; o->loadedRamAddr = NULL; o->allocType = ALLOCTYPE_PERMANENT; gOvlLoads = 0;
    Actor_LoadOverlay(&gPlay.actorCtx, ACTOR_EN_DOOR); first = o->loadedRamAddr; sDoorIsMilkBarMember = 1; Actor_LoadOverlay(&gPlay.actorCtx, ACTOR_EN_DOOR); Actor_LoadOverlay(&gPlay.actorCtx, ACTOR_EN_DOOR);
    printf("  same scene, 3 spawns: file loaded %d time(s), flag %d\n", gOvlLoads, sDoorIsMilkBarMember); n0 = gOvlLoads;
    pe.id = ACTOR_PLAYER; pe.pos.z = 35; pe.params = PLAYER_PARAMS(0xFF, PLAYER_START_MODE_D); gSaveContext.save.playerForm = PLAYER_FORM_HUMAN;
    Actor_InitContext(&gPlay, &gPlay.actorCtx, &pe); printf("  after Actor_InitContext (every scene start): remembered address %s\n", o->loadedRamAddr == NULL ? "cleared" : "KEPT");
    Actor_LoadOverlay(&gPlay.actorCtx, ACTOR_EN_DOOR); printf("  first door of the new scene: file loaded %d more time(s), flag %d\n", gOvlLoads - n0, sDoorIsMilkBarMember); *o = keep;
}
int main(int argc, char** argv) {
    int all = argc < 2 || !strcmp(argv[1], "all"); const char* a = all ? "" : argv[1];
    if (all || !strcmp(a, "demo")) { Demo(0); Demo(1); }
    if (all || !strcmp(a, "timing")) { Timing(); Moving(); }
    if (all || !strcmp(a, "closing")) Closing();
    if (all || !strcmp(a, "five")) Five();
    if (all || !strcmp(a, "sword")) Sword();
    if (all || !strcmp(a, "order")) OrderRun();
    if (all || !strcmp(a, "behind")) Behind();
    if (all || !strcmp(a, "height")) Height();
    if (all || !strcmp(a, "reload")) Reload();
    return 0;
}
