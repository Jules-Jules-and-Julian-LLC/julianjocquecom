/* milk-bar-door driver: a MADE-UP town square with a Milk Bar door and four other wooden doors. Harness code, not game code.
 * Real code that runs: the wooden door (EnDoor_*), its schedules, the whole player update (A button, mask, shield, sword, door and exit code),
 * Actor_UpdateAll and Actor_SpawnTransitionActors, floor/wall checks, the cutscene manager, the clock (Environment_UpdateTime).
 * Made up: where the doors stand, the walls and floors, the camera, what the text says and how long it takes to appear. */
#include "global.h"
#include "sim.h"
#include "overlays/actors/ovl_En_Door/z_en_door.h"
#include "libu64/loadfragment.h"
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

enum { BAR, CHEST, UPPER, HONEY, MAYOR, INN, SHOOT, ND };
typedef struct { const char* name; double x, y, z, deg; int sch; u16 ent; } Def;
static const Def D[ND] = {     /* MADE-UP places; schedule types and entrance numbers are the game's */
    { "Milk Bar", 0, 0, 0, 0, ENDOOR_SCH_TYPE_MILK_BAR, ENTRANCE(MILK_BAR, 0) },
    { "Treasure Chest Shop", 1500, 0, -1200, 0, ENDOOR_SCH_TYPE_TREASURE_CHEST_SHOP, ENTRANCE(TREASURE_CHEST_SHOP, 0) },
    { "Inn upper door", -1400, 300, -900, 90, ENDOOR_SCH_TYPE_INN_UPPER_ENTRANCE, ENTRANCE(STOCK_POT_INN, 1) },
    { "Honey & Darling", 700, 0, 1400, 180, ENDOOR_SCH_TYPE_HONEY_DARLING_SHOP, ENTRANCE(HONEY_AND_DARLINGS_SHOP, 0) },
    { "Mayor's Residence", 1700, 0, 300, 270, ENDOOR_SCH_TYPE_MAYORS_RESIDENCE_MAIN_ENTRANCE, ENTRANCE(MAYORS_RESIDENCE, 0) },
    { "Inn front door", -1400, 0, -300, 90, ENDOOR_SCH_TYPE_INN_MAIN_ENTRANCE, ENTRANCE(STOCK_POT_INN, 0) },
    { "Shooting Gallery", -500, 0, 1400, 180, ENDOOR_SCH_TYPE_TOWN_SHOOTING_GALLERY, ENTRANCE(TOWN_SHOOTING_GALLERY, 0) },
};
static const int kOrder[ND] = { SHOOT, HONEY, MAYOR, CHEST, INN, UPPER, BAR };   /* order in the scene's transition actor list: made up */
static int sOrder[ND] = { SHOOT, HONEY, MAYOR, CHEST, INN, UPPER, BAR };
static Mesh sMesh; static TransitionActorEntry sTrans[ND]; static CutsceneEntry sCs[2]; static u16 sExits[ND + 1];
static int sF, sBtn, sVerbose; static double sHour = 23.0; static int sSpeedOff = 0; static int sCRight = ITEM_BOW, sForm = PLAYER_FORM_HUMAN;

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
    floorq(-1950, -1750, -1000, -800, 260, 0);      /* roofs behind the Inn upper door's plane, 40 and 80 below its floor */
    floorq(-2300, -2100, -1000, -800, 220, 0);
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
    Sim_Spawn(sForm, 0, 0, 35, BANG(180));
    if (sForm == PLAYER_FORM_HUMAN) { gP->currentMask = PLAYER_MASK_ROMANI; gSaveContext.save.equippedMask = PLAYER_MASK_ROMANI; }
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
/* a door last in the list (it wins when several fit); the others keep their order */
static void Last(int d) { int i, n = 0; for (i = 0; i < ND; i++) if (kOrder[i] != d) sOrder[n++] = kOrder[i]; sOrder[n] = d; }
static double Front(int i) { return (gP->actor.world.pos.x - D[i].x) * sin(RAD(D[i].deg)) + (gP->actor.world.pos.z - D[i].z) * cos(RAD(D[i].deg)); }
/* press A once, report what the game does */
static void PressA(const char* label) {
    Vec3f q = gP->actor.world.pos; int i, k = -1, idle = 0, w = who(gP->doorActor), o = gP->doorType != PLAYER_DOORTYPE_NONE; double dx, dz, f1;
    printf("  %s\n      Link at (%.0f, %.0f, %.0f) facing %.0f. Offered: %s %s. A icon: %s. Queued: %s\n", label, q.x, q.y, q.z, DEG(gP->actor.shape.rot.y), offer(), o ? D[w].name : "", gAButton == DO_ACTION_OPEN ? "Open" : "blank", CutsceneManager_IsNext(CS_ID_GLOBAL_DOOR) ? "door" : CutsceneManager_IsNext(CS_ID_GLOBAL_TALK) ? "talk" : "none");
    gTextShown = 0; Step(0, 0, BTN_A); dx = gP->actor.world.pos.x - q.x; dz = gP->actor.world.pos.z - q.z; f1 = o ? Front(w) : 0;
    printf("      frame 1: moved %.0f sideways, %.1f up; %s", sqrt(dx * dx + dz * dz), gP->actor.world.pos.y - q.y, act()); if (o && gP->actionFunc == Player_Action_36) printf(", now %.0f %s the door", f1 < 0 ? -f1 : f1, f1 < 0 ? "behind" : "in front of");
    for (i = 1; i < 400; i++) { if (gPlay.transitionTrigger != TRANS_TRIGGER_OFF) { k = i; break; } if (gTextShown) break; Step(0, 0, 0); if (sVerbose && i % 12 == 0) Log("walk"); idle = gP->actionFunc == Player_Action_Idle ? idle + 1 : 0; if (idle > 40) break; }
    if (k > 0) printf("\n      -> EXIT TAKEN to %s on frame %d\n", dest(), k);
    else if (gTextShown) printf("\n      -> only a text (%04X), Link stays outside\n", gTextShown);
    else if (o && dx * dx + dz * dz > 1) printf("\n      -> no exit; Link ends at (%.0f, %.0f, %.0f), %.0f %s the door's plane, %s\n", gP->actor.world.pos.x, gP->actor.world.pos.y, gP->actor.world.pos.z, Front(w) < 0 ? -Front(w) : Front(w), Front(w) < 0 ? "behind" : "in front of", act());
    else printf("\n      -> nothing happens\n");
}

/* ---------------- experiments ---------------- */
static void Demo(int trick) {
    int i; printf("\n== %s: controller input only from start to end\n", trick ? "GLITCH" : "CONTROL (no talk; the mask is taken off with C, the flag stays clear)");
    Reset(); sVerbose = 1; V("start");
    if (trick) printf("  trick worked: %d\n", Trick()); else { Step(0, 0, BTN_CLEFT); V("C"); Wait(12); }
    for (i = 0; i < 90; i++) { Stick(60, 70, 0); if (i % 30 == 29) V("walk"); }
    Wait(8); Face(270); V("turned"); sVerbose = 0; PressA("far from every door, on the ground, turned towards the side the Inn is on, A pressed:");
}
/* the easy way: ordinary talk with R held, one second behind the shield, stick towards the open, press the Deku Stick's C button (or B), let go of R right after */
static void DemoShield(int stick) {
    int i, b = stick ? BTN_CRIGHT : BTN_B; printf("\n== GLITCH, shield version with the %s: controller input only from start to end (the mask stays on until Link has turned away)\n", stick ? "Deku Stick on C-right" : "sword on B");
    sCRight = stick ? ITEM_DEKU_STICK : ITEM_BOW; Reset(); sVerbose = 1; V("start"); Step(0, 0, BTN_A); V("talk"); CloseText(BTN_R); V("close"); for (i = 0; i < 20; i++) Step(0, 0, BTN_R); V("shield");
    if (stick) { Stick(60, 0, BTN_R | b); V("press C"); Stick(60, 0, BTN_R); Stick(60, 0, 0); V("R up"); } else { Stick(60, 0, b); V("R up, B"); }
    for (i = 0; i < 8; i++) { Stick(60, 0, 0); if (i % 3 == 2) V("run"); } Stick(60, 0, BTN_CLEFT); V("mask C"); Wait(12); V("free");
    for (i = 0; i < 60; i++) Stick(60, 70, 0); Wait(8); Face(270); V("turned"); sVerbose = 0; PressA("far from every door, on the ground, A pressed:"); sCRight = ITEM_BOW;
}
static void Pull(void) {
    int i; printf("\n== MASK BACK ON: with the flag set the Milk Bar door pulls Link in from anywhere in front of it as soon as he faces it (no button pressed)\n");
    Reset(); sVerbose = 0; Trick(); for (i = 0; i < 90; i++) Stick(60, 70, 0); Wait(8); Face(90); Step(0, 0, BTN_CLEFT); Wait(10); sVerbose = 1; V("mask on");
    for (i = 0; i < 60 && gPlay.transitionTrigger == TRANS_TRIGGER_OFF; i++) Stick(22, 180, 0); V("turned"); sVerbose = 0;
}
/* how exact the shield escape must be: R let go at frame 30 after the closing A, press k frames later (minus = earlier) */
static int Esc(int btn, int k, int s, double deg) {
    int f; Reset(); Step(0, 0, BTN_A); CloseText(BTN_R);
    for (f = 1; f < 100; f++) { int b = (f < 30 ? BTN_R : 0) | (f == 30 + k ? btn : 0); if (gPlay.transitionTrigger != TRANS_TRIGGER_OFF) return 0; if (f >= 30 + s && f < 55) Stick(60, deg, b); else Step(0, 0, b); }
    return sDoorIsMilkBarMember;
}
static void Window(void) {
    static const struct { const char* n; int it, b; } I[] = { { "B: sword", 0, BTN_B }, { "C: Deku Stick", ITEM_DEKU_STICK, BTN_CRIGHT }, { "C: Great Fairy's Sword", ITEM_SWORD_GREAT_FAIRY, BTN_CRIGHT }, { "C: Hero's Bow", ITEM_BOW, BTN_CRIGHT }, { "C: Hookshot", ITEM_HOOKSHOT, BTN_CRIGHT },
        { "C: Bomb", ITEM_BOMB, BTN_CRIGHT }, { "C: Deku Nut", ITEM_DEKU_NUT, BTN_CRIGHT }, { "C: Ocarina", ITEM_OCARINA_OF_TIME, BTN_CRIGHT }, { "C: Pictograph Box", ITEM_PICTOGRAPH_BOX, BTN_CRIGHT }, { "C: empty bottle", ITEM_BOTTLE, BTN_CRIGHT }, { "nothing pressed", 0, 0 } };
    int i, k, s, d; printf("\n== HOW EXACT THE SHIELD ESCAPE MUST BE. R let go at one frame, item pressed k frames later (minus = earlier), stick away from the door. #=free .=pulled in\n  %-26s k: ", "");
    for (k = -6; k <= 6; k++) printf("%3d", k); printf("\n");
    for (i = 0; i < 11; i++) { sCRight = I[i].it ? I[i].it : ITEM_BOW; printf("  %-29s ", I[i].n); for (k = -6; k <= 6; k++) printf("  %c", Esc(I[i].b, k, 0, 0) ? '#' : '.'); printf("\n"); } sCRight = ITEM_BOW;
    printf("  sword, by direction and by when the stick is pushed (s frames after R is let go; minus = already held before)\n");
    for (d = 0; d <= 180; d += 45) for (k = -1; k <= 1; k++) { printf("    stick %3d deg from straight away, B at %+d, s=-8..6: ", d, k); for (s = -8; s <= 6; s++) printf("%c", Esc(BTN_B, k, s, d) ? '#' : '.'); printf("\n"); }
}
/* does it depend on where Link stands? 5 x 4 spots x 5 facings in front of the door (placed by the harness), each way out from each */
static void Spots(void) {
    static const int X[5] = { -18, -9, 0, 9, 18 }, Z[4] = { 22, 30, 40, 48 }, O[5] = { -60, -30, 0, 30, 60 }; int i, j, o, k, n = 0, ac = 0, normal = 0, st[8] = { 0 }, sw[8] = { 0 };
    printf("\n== FROM OTHER SPOTS: 100 standing places and facings in front of the Milk Bar door\n");
    for (i = 0; i < 5; i++) for (j = 0; j < 4; j++) for (o = 0; o < 5; o++) {
#define SPOT() (Reset(), Warp(X[i], 0, Z[j], 180 + O[o]))
        SPOT(); if (gP->doorType != PLAYER_DOORTYPE_TALKING || gP->doorActor->textId != 0x1821) continue; n++;
        ac += Trick(); SPOT(); Step(0, 0, BTN_A); CloseText(0); { int f; for (f = 0; f < 60 && gPlay.transitionTrigger == TRANS_TRIGGER_OFF; f++) Step(0, 0, 0); normal += gPlay.transitionTrigger != TRANS_TRIGGER_OFF; }
        for (k = -5; k <= 2; k++) { int v; for (v = 0; v < 2; v++) { int f, b = v ? BTN_B : BTN_CRIGHT; sCRight = ITEM_DEKU_STICK; SPOT(); Step(0, 0, BTN_A); CloseText(BTN_R);
            for (f = 1; f < 100 && gPlay.transitionTrigger == TRANS_TRIGGER_OFF; f++) { int c = (f < 30 ? BTN_R : 0) | (f == 30 + k ? b : 0); if (f >= 25 && f < 55) Stick(60, 0, c); else Step(0, 0, c); }
            if (gPlay.transitionTrigger == TRANS_TRIGGER_OFF && sDoorIsMilkBarMember) (v ? sw : st)[k + 5]++; } } sCRight = ITEM_BOW;
    }
    printf("  door offers the member text from %d of 100. Normal talk: pulled in %d of %d. A + mask on the same frame: free %d of %d\n", n, normal, n, ac, n);
    printf("  shield, C Deku Stick / B sword pressed k frames after R is let go (stick held away from 5 frames before):\n"); for (k = -5; k <= 2; k++) printf("    k=%+d: Deku Stick free %3d of %d, sword free %3d of %d\n", k, st[k + 5], n, sw[k + 5], n);
}
static void Timing(void) {
    static const struct { const char* n; int b; } B[] = { { "Romani's Mask (takes it off)", BTN_CLEFT }, { "Bunny Hood (swaps it on)", BTN_CDOWN } }; int k, d;
    static const struct { const char* n; int it; } I[] = { { "Mask of Scents", ITEM_MASK_SCENTS }, { "Stone Mask", ITEM_MASK_STONE }, { "Hero's Bow", ITEM_BOW }, { "Ocarina", ITEM_OCARINA_OF_TIME }, { "Deku Mask", ITEM_MASK_DEKU }, { "Goron Mask", ITEM_MASK_GORON }, { "Deku Stick", ITEM_DEKU_STICK } };
    printf("\n== TIMING of the A + mask press. Offset = frame of the C press minus frame of the A press (1 frame = 1/20 s). Text closed with A, no R.\n");
    for (k = 0; k < 2; k++) for (d = -3; d <= 3; d++) {
        int f, a = 5, txt; Reset();
        for (f = 0; f < 12; f++) Step(0, 0, (f == a ? BTN_A : 0) | (f == a + d ? B[k].b : 0));
        txt = gTextShown; CloseText(0);
        printf("  %-29s C %+d: text %04X, flag %d, mask now %-6s -> %s\n", B[k].n, d, txt, sDoorIsMilkBarMember, mask(), Outcome(40));
    }
    printf("  same frame, other things on C-right:\n");
    for (k = 0; k < 7; k++) { int txt; sCRight = I[k].it; Reset(); Step(0, 0, BTN_A | BTN_CRIGHT); Wait(12); txt = gTextShown;
        printf("  %-29s C +0: text %04X, flag %d, action %-6s", I[k].n, txt, sDoorIsMilkBarMember, act()); if (txt) { CloseText(0); printf(" -> %s", Outcome(40)); } printf("\n"); } sCRight = ITEM_BOW;
}
static void Moving(void) {
    int s; printf("\n== The same press while walking up to the door (stick held at the door until the press)\n");
    for (s = 0; s < 3; s++) { double z0 = 90 + 7 * s; int i, ok = 0, sp; Reset(); Warp(0, 0, z0, 180);
        for (i = 0; i < 60; i++) { if (gP->doorType == PLAYER_DOORTYPE_TALKING && gP->doorActor->textId == 0x1821) { ok = 1; break; } Stick(40, 180, 0); }
        Stick(40, 180, BTN_A | BTN_CDOWN); sp = gTextShown; CloseText(0); printf("  start %.0f away: door in reach %d, text %04X, flag %d -> %s\n", z0, ok, sp, sDoorIsMilkBarMember, Outcome(40)); }
}
static void Closing(void) {
    int r, d; printf("\n== CLOSING after a normal talk (mask still on, flag set). Offset = frames after the A press that closes the text\n");
    Reset(); Step(0, 0, BTN_A); CloseText(0); printf("  no R, nothing pressed: %s\n", Outcome(40));
    for (r = 0; r < 2; r++) for (d = 0; d <= 7; d++) {
        int f, R = r ? BTN_R : 0; const char* m; const char* o; Reset(); Step(0, 0, BTN_A); CloseText(R);
        for (f = 1; f <= 30; f++) Step(0, 0, R | (f == d ? BTN_CLEFT : 0));
        m = mask(); o = Outcome(0 + 60);   /* R is let go here */
        printf("  %s C (mask) at +%d: mask %-6s then%s: %s\n", r ? "R held," : "no R,  ", d, m, r ? " R let go" : "", o);
    }
    { int e, last = -1; for (e = 0; e < 8; e++) { int f; Reset(); Step(0, 0, BTN_A); CloseText(0); for (f = 1; f <= 20; f++) Step(0, 0, f >= e ? BTN_R : 0); if (gPlay.transitionTrigger == TRANS_TRIGGER_OFF && gP->actionFunc == Player_Action_18) last = e; }
      printf("  R pressed only after the closing A: the latest frame that still stops the door is +%d\n", last); }
}
static void Five(void) {
    static const double H[] = { 4.75, 4.9, 4.97 }; int k; printf("\n== SHIELD UNTIL 05:00 (mask stays on). Talk normally with R held from the text on, let go of R after 05:00\n");
    for (k = 0; k < 3; k++) { int f; const char* o; sHour = H[k]; Reset(); Step(0, 0, BTN_A); CloseText(BTN_R);
        for (f = 0; f < 4000 && gSaveContext.save.time < CLOCK_TIME(5, 0); f++) Step(0, 0, BTN_R);
        Step(0, 0, BTN_R); Step(0, 0, BTN_R);
        o = Outcome(40); printf("  talk at %02d:%02.0f, R held %4d frames (%.1f s), let go: %s, mask %s, flag %d\n", (int)H[k], (H[k] - (int)H[k]) * 60, f, f / 20.0, o, mask(), sDoorIsMilkBarMember); }
    sHour = 4.9; Reset(); Step(0, 0, BTN_A); CloseText(BTN_R); { int f; for (f = 0; f < 40; f++) Step(0, 0, BTN_R); } printf("  control: let go of R before 05:00: %s\n", Outcome(40)); sHour = 23;
}
/* tries every simple way out after a normal talk (mask on, flag set): hold H1 from the text until frame t, change to H2 with the stick
 * at W, press P k frames later, hold H2 and the stick for 20 frames in all, then let go of everything for 40 frames */
static int bits(unsigned v) { int n = 0; while (v) { n += v & 1; v >>= 1; } return n; }
static const struct { const char* n; int b; } HB[4] = { { "nothing", 0 }, { "R", BTN_R }, { "Z", BTN_Z }, { "R+Z", BTN_R | BTN_Z } };
static const struct { const char* n; int b; } PB[8] = { { "-", 0 }, { "A", BTN_A }, { "B", BTN_B }, { "C-up", BTN_CUP }, { "C of the mask", BTN_CLEFT }, { "C of Bunny Hood", BTN_CDOWN }, { "C Bow", BTN_CRIGHT }, { "C Deku Stick", BTN_CRIGHT } };
static const struct { const char* n; double m, d; } WB[3] = { { "still", 0, 0 }, { "away from door", 60, 0 }, { "sideways", 60, 90 } };
static const int KB[4] = { 0, 1, 3, 6 };
static int TryOut(int h2, int w, int p, int k) {
    int f; for (f = 0; f < 60; f++) { int b = f < 20 ? HB[h2].b : 0; if (f == KB[k]) b |= PB[p].b; if (f < 20) Stick(WB[w].m, WB[w].d, b); else Step(0, 0, b); if (gPlay.transitionTrigger != TRANS_TRIGGER_OFF) return 0; }
    return sDoorIsMilkBarMember && gP->actionFunc != Player_Action_18;
}
#define TMAX 30
static void Search(void) {
    int h1, h2, w, p, k, t, n = 0, i, j, runs = 0; struct { unsigned v; signed char h1, h2, w, p, k; } r[4 * 4 * 3 * 8 * 4], x;
    printf("\n== SEARCH for a way out after a normal talk (mask on). Hold H1 from the text on; at frame t after the closing A change to H2 (+stick), press P k frames later;\n   all let go 20 frames after t. Columns: # = free at the end, for t = 1..%d\n", TMAX);
    for (h1 = 0; h1 < 4; h1++) for (p = 0; p < 8; p++) {
        sCRight = p == 7 ? ITEM_DEKU_STICK : ITEM_BOW; Reset(); Step(0, 0, BTN_A); CloseText(HB[h1].b); Sim_Save(1);
        { int base = n; for (h2 = 0; h2 < 4; h2++) for (w = 0; w < 3; w++) for (k = 0; k < (p ? 4 : 1); k++) { r[n].v = 0; r[n].h1 = h1; r[n].h2 = h2; r[n].w = w; r[n].p = p; r[n].k = k; n++; }
          for (t = 1; t <= TMAX; t++) { int m;   /* slot 1 = frame t-1 */
            for (m = base; m < n; m++) { Sim_Load(1); if (gPlay.transitionTrigger != TRANS_TRIGGER_OFF) break; runs++; if (TryOut(r[m].h2, r[m].w, r[m].p, r[m].k)) r[m].v |= 1u << (t - 1); }
            Sim_Load(1); Step(0, 0, HB[h1].b); Sim_Save(1); } }
    }
    sCRight = ITEM_BOW;
    for (i = 1; i < n; i++) { x = r[i]; for (j = i - 1; j >= 0 && bits(r[j].v) < bits(x.v); j--) r[j + 1] = r[j]; r[j + 1] = x; }
    printf("   %d input sequences tried\n", runs);
    for (h1 = 0; h1 < 4; h1++) { int c = 0; for (i = 0; i < n; i++) c += r[i].h1 == h1 && r[i].v; printf("   H1 = %-8s: %d of the %d recipes ever work\n", HB[h1].n, c, n / 4); }
    for (i = 0; i < n && i < 60 && r[i].v; i++) { char s[TMAX + 1]; for (t = 0; t < TMAX; t++) s[t] = r[i].v >> t & 1 ? '#' : '.'; s[TMAX] = 0;
        printf("  %s %2d  H1 %-7s H2 %-7s stick %-14s P %-15s k=%d\n", s, bits(r[i].v), HB[r[i].h1].n, HB[r[i].h2].n, WB[r[i].w].n, PB[r[i].p].n, KB[r[i].k]); }
}
static void OrderRun(void) {
    printf("\n== WHICH DOOR WINS when two fit. Same spot, same facing, only the order of the scene's list changes. Link is placed by the harness; the flag comes from the real trick\n");
    Last(UPPER); Reset(); Trick(); Warp(800, 0, 600, 225); PressA("list ends with the Inn upper door:");
    Last(CHEST); Reset(); Trick(); Warp(800, 0, 600, 225); PressA("list ends with the Treasure Chest Shop:");
    { const char* o; Reset(); Step(0, 0, BTN_A); CloseText(0); o = Outcome(60); printf("  normal talk at the Milk Bar while a later door in the list also fits: %s\n", o); }
    Last(BAR);
}
static void Behind(void) {
    printf("\n== CLOSED DOOR (23:00) FROM THE FRONT AND FROM BEHIND ITS PLANE. Link is placed by the harness; the flag comes from the real trick.\n   Walk through the door: MADE-UP 60 units (the real length is in the ROM).\n"); Last(CHEST);
    Reset(); Trick(); Warp(900, 0, -600, 180); PressA("Treasure Chest Shop, 600 in front of it, 600 to the side:");
    Reset(); Trick(); Warp(900, 0, -1700, 0); PressA("Treasure Chest Shop, 500 behind its plane, 600 to the side:");
    Reset(); Trick(); Warp(900, 0, -1700, 60); PressA("same, facing 60 degrees off:");
    gSim.doorWalk = 0; Reset(); Trick(); Warp(900, 0, -1700, 0); PressA("same as the second, but with a walk of 0 units (only to show the rule: whoever stands on the floor behind the door takes the exit):"); gSim.doorWalk = 60;
    Reset(); Step(0, 0, BTN_CLEFT); Warp(900, 0, -1700, 0); PressA("CONTROL, flag clear, same spot behind:"); Last(BAR);
}
static void Height(void) {
    printf("\n== HEIGHT DIFFERENCES (doors: Inn upper at 300, the others at 0). Link is placed by the harness; the flag comes from the real trick. Made-up walk of 60\n"); Last(UPPER);
    Reset(); Trick(); Warp(-600, 0, -900, 270); PressA("ground at 0, Inn upper door from its front:");
    Reset(); Trick(); Warp(0, 400, 800, 270); PressA("roof at 400, Inn upper door from its front:");
    Reset(); Trick(); Warp(-1650, 0, -900, 90); PressA("ground at 0, Inn upper door from behind:");
    Reset(); Trick(); Warp(-1850, 260, -900, 90); PressA("standing 40 lower than the door's floor, from behind:");
    Reset(); Trick(); Warp(-2200, 220, -900, 90); PressA("standing 80 lower than the door's floor, from behind:");
    Reset(); Step(0, 0, BTN_CLEFT); Warp(-600, 0, -900, 270); PressA("CONTROL, flag clear, ground in front of the Inn upper door:"); Last(CHEST);
    Reset(); Trick(); Warp(1150, 400, -1650, 0); PressA("roof at 400, closed Treasure Chest Shop from behind:"); Last(BAR);
}
static void Forms(void) {
    static const char* N[] = { "Fierce Deity", "Goron", "Zora", "Deku", "human" }; int f; printf("\n== OTHER FORMS at 23:00. First at the Milk Bar door; then with the flag written by the harness, on the ground far in front of the Inn upper door\n"); Last(UPPER);
    for (f = 1; f < 5; f++) { int t, a; sForm = f;   /* Fierce Deity left out: he cannot be worn in town */ Reset(); if (f == PLAYER_FORM_HUMAN) { gP->currentMask = PLAYER_MASK_NONE; Wait(3); } gTextShown = 0; Step(0, 0, BTN_A); Wait(3); t = gTextShown; a = sDoorIsMilkBarMember;
        Reset(); gP->currentMask = PLAYER_MASK_NONE; sDoorIsMilkBarMember = true; Warp(-600, 0, -900, 270); Step(0, 0, BTN_A); printf("  %-13s Milk Bar text %04X, flag %d | far door: %s\n", N[f], t, a, gPlay.transitionTrigger != TRANS_TRIGGER_OFF ? "EXIT TAKEN" : act()); }
    sForm = PLAYER_FORM_HUMAN; Last(BAR);
}
static void Hours(void) {
    int i, v, day; printf("\n== WHAT EACH DOOR ANSWERS, day by day from 06:00 to 06:00 (real schedule code, Link right in front of the door, flag clear, checked every 10 minutes)\n   'open' = the door opens, 1812/180F/.. = only this text. No Room Key unless said\n");
    for (i = 0; i < ND; i++) for (v = 0; v < 2; v++) {
        if (v && i != BAR && i != INN) continue;
        Reset(); if (i == BAR) gP->currentMask = v ? PLAYER_MASK_NONE : PLAYER_MASK_ROMANI; if (i == INN && v) INV_CONTENT(ITEM_ROOM_KEY) = ITEM_ROOM_KEY;
        Warp(px(i, 0, 35), D[i].y, pz(i, 0, 35), D[i].deg + 180);
        for (day = 1; day <= 3; day++) { int m, last = -1; printf("  %-20s%-13s day %d: ", D[i].name, i == BAR ? (v ? "mask off" : "Romani's Mask") : i == INN && v ? "Room Key" : "", day);
            for (m = 0; m <= 144; m++) { int s, mm = (360 + m * 10) % 1440; if (m < 144) { gSaveContext.save.day = day; gSaveContext.save.time = (u16)((mm * 65536) / 1440 + 1); Step(0, 0, 0); s = gP->doorType == PLAYER_DOORTYPE_TALKING ? gP->doorActor->textId : gP->doorType == PLAYER_DOORTYPE_HANDLE ? 1 : 0; } else s = -2;
                if (s != last) { if (m) printf("-%02d:%02d ", mm / 60, mm % 60); if (m < 144) { if (s > 1) printf("| %04X ", s); else printf("| %s ", s ? "open" : "none"); printf("%02d:%02d", mm / 60, mm % 60); } last = s; } }
            printf("\n"); }
    }
}
static void Reload(void) {
    /* a tiny MADE-UP overlay file (16 bytes code, 16 bytes data, 16 bytes zero-initialised) in place of the door's; loader and actor code are the game's */
    static struct { u32 text[4], data[4]; OverlayRelocationSection rel; u32 off; } file; extern u8 gArenaFill; ActorOverlay* o = &gActorOverlayTable[ACTOR_EN_DOOR]; ActorOverlay keep; static ActorEntry pe; int n0; s32* flag;
    printf("\n== NEW SCENE: the game's own Actor_LoadOverlay, Overlay_Load and Actor_InitContext on a made-up overlay file with a flag in its zero-initialised part\n");
    Reset(); keep = *o; file.rel.textSize = 16; file.rel.dataSize = 16; file.rel.rodataSize = 0; file.rel.bssSize = 16; file.rel.numRelocations = 0; file.off = sizeof(file.rel) + 4;
    o->file.vromStart = (uintptr_t)&file; o->file.vromEnd = (uintptr_t)(&file + 1); o->vramStart = (void*)0x80866800; o->vramEnd = (void*)(0x80866800 + sizeof(file) + 16); o->loadedRamAddr = NULL; o->allocType = ALLOCTYPE_PERMANENT; gOvlLoads = 0;
    gArenaFill = 0x55;   /* new memory is full of junk, as on the console */
    Actor_LoadOverlay(&gPlay.actorCtx, ACTOR_EN_DOOR); flag = (s32*)((u8*)o->loadedRamAddr + sizeof(file)); printf("  first door: file read %d time(s), flag %d\n", gOvlLoads, *flag);
    *flag = 1; Actor_LoadOverlay(&gPlay.actorCtx, ACTOR_EN_DOOR); Actor_LoadOverlay(&gPlay.actorCtx, ACTOR_EN_DOOR); printf("  flag set, two more doors in the same scene: file read %d time(s), flag %d\n", gOvlLoads, *flag); n0 = gOvlLoads; gArenaFill = 0;
    pe.id = ACTOR_PLAYER; pe.pos.z = 35; pe.params = PLAYER_PARAMS(0xFF, PLAYER_START_MODE_D); gSaveContext.save.playerForm = PLAYER_FORM_HUMAN;
    Actor_InitContext(&gPlay, &gPlay.actorCtx, &pe); printf("  Actor_InitContext (runs at every scene start): remembered address %s\n", o->loadedRamAddr == NULL ? "cleared" : "KEPT"); gArenaFill = 0x55;
    Actor_LoadOverlay(&gPlay.actorCtx, ACTOR_EN_DOOR); flag = (s32*)((u8*)o->loadedRamAddr + sizeof(file)); printf("  first door of the new scene: file read %d more time(s), flag %d\n", gOvlLoads - n0, *flag); gArenaFill = 0; *o = keep;
}
int main(int argc, char** argv) {
    int all = argc < 2 || !strcmp(argv[1], "all"); const char* a = all ? "" : argv[1];
    gSim.doorWalk = 60;
    if (all || !strcmp(a, "demo")) { Demo(0); Demo(1); DemoShield(1); DemoShield(0); Pull(); }
    if (all || !strcmp(a, "timing")) { Timing(); Moving(); }
    if (all || !strcmp(a, "closing")) Closing();
    if (all || !strcmp(a, "five")) Five();
    if (all || !strcmp(a, "search")) Search();
    if (all || !strcmp(a, "window")) Window();
    if (all || !strcmp(a, "spots")) Spots();
    if (all || !strcmp(a, "order")) OrderRun();
    if (all || !strcmp(a, "behind")) Behind();
    if (all || !strcmp(a, "height")) Height();
    if (all || !strcmp(a, "forms")) Forms();
    if (all || !strcmp(a, "hours")) Hours();
    if (all || !strcmp(a, "reload")) Reload();
    return 0;
}
