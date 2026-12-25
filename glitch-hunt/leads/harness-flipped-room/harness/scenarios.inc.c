#define DOORYAW ((s16)(gSide * 0x4000))
static int gMute;
/* One attempt at the door on the +x side. dist: from the door; side: body turned away from the door by this many degrees while the bow
 * is drawn; face: body angle to the door when the arrow leaves; up: aim. outBtn on frame b leaves the aim, A on frame a (0 = never). */
typedef struct { int aim, hit, doorF, turned, n; } R1;
static int gBlockMode, gBlockLead, gBlockRest; /* 1 pushed, 2 falling from gBlockH; starts gBlockLead frames before C-left is let go */
static int gBlockH;
static BgIkanaBlock* blk(void) { return (BgIkanaBlock*)find(ACTOR_BG_IKANA_BLOCK, 0); }
static void blockPlace(void) { /* by hand: the block stands on the open floor instead of in its pit */
    BgIkanaBlock* b = blk(); b->dyna.actor.world.pos.x = b->dyna.actor.home.pos.x = 0; b->dyna.actor.world.pos.z = b->dyna.actor.home.pos.z = 120; b->dyna.actor.world.pos.y = doorY();
}
static void blockGo(void) {
    BgIkanaBlock* b = blk(); int v = gVerbose, i; gVerbose = 0;
    if (gBlockMode == 1) for (i = 0; i < 30 && !(b->unk_17C & 2); i++) { b->dyna.yRotation = 0x4000; b->dyna.pushForce = 1.0f; step(pad(0, 0, BTN_CLEFT)); }
    if (gBlockMode == 2) { b->dyna.actor.world.pos.y = doorY() + gBlockH; b->unk_17C |= 4; step(pad(0, 0, BTN_CLEFT)); } /* the signal the room itself gives after a turn */
    for (i = 0; i < gBlockLead; i++) step(pad(0, 0, BTN_CLEFT));
    gVerbose = v;
}
static Pad toward(int yaw, int mag) { /* camera yaw is 0 in this rig: stick direction is world direction */
    return pad((int)(-mag * Math_SinS(yaw)), (int)(mag * Math_CosS(yaw)), 0);
}
static int gTurn, gEverHit; /* 1: after leaving the aim, stick toward the door until the door offers itself */
static R1 shot(int dist, int side, int face, int up, int outBtn, int b, int a, int len) {
    R1 r; int i, v = gVerbose;
    memset(&r, 0, sizeof(r)); r.hit = r.doorF = -1; r.turned = 0;
    start(gSide * (doorX() - dist), 0, DOORYAW + side * 65536 / 360, 0, 0);
    gVerbose = 0; if (gBlockMode) blockPlace(); r.aim = aimAt(up, (s16)(DOORYAW + face * 65536 / 360)); gVerbose = v;
    if (gBlockMode && r.aim >= 0) blockGo();
    F = 0; gHitF = 0; gBlockRest = 0;
    if (r.aim < 0) return r;
    for (i = 1; i <= len; i++) {
        Pad p = pad(0, 0, 0); if (gTurn && b && i > b && gP->doorType != PLAYER_DOORTYPE_SLIDING && r.doorF < 0) p = toward(DOORYAW, 60);
        step(pad(p.x, p.y, ((b && i == b) ? outBtn : 0) | ((a && i == a) ? BTN_A : 0)));
        if (r.hit < 0 && gHitF) r.hit = gHitF;
        if (r.doorF < 0 && gP->stateFlags1 & PLAYER_STATE1_20000000 && gP->csAction == 0) r.doorF = i;
        if (!gBlockRest && blk() && (blk()->unk_17C & 1)) gBlockRest = i;
        if (!r.turned && !strcmp(phase(), "shaking")) r.turned = i;
    }
    return r;
}
static void smoke(int d, int side, int face, int up, int b, int a) {
    R1 r; gVerbose = 2; r = shot(d, side, face, up, BTN_B, b, a, 90);
    if (0) printf("aim %d frames, hit %d, door %d, turning starts %d\n", r.aim, r.hit, r.doorF, r.turned);
}
static void story(int d, int rel, int a, int back) {
    R1 r; int i, n = 0; gVerbose = 1; printf("-- out: let go of C-left on frame 0, R on frame %d, A on frame %d\n", rel, a);
    r = shot(d, -90, 0, 76, BTN_R, rel, a, 160);
    printf("   hit frame %d, door frame %d, turning frame %d; saved flag %d; Link at (%.0f, %.0f, %.0f), room %d\n", r.hit, r.doorF, r.turned, flag(FLAG1), gP->actor.world.pos.x, gP->actor.world.pos.y, gP->actor.world.pos.z, gPlay.roomCtx.curRoom.num);
    if (!back) return;
    printf("-- back: stick toward the door, A as soon as the door offers it\n"); F = 0;
    for (i = 0; i < 300; i++) {
        Pad p = pad(0, 0, 0);
        if (n == 0 && gP->doorType == PLAYER_DOORTYPE_SLIDING) { p.btn = BTN_A; n = 1; printf("   A pressed\n"); }
        else if (n == 0) p = toward(DOORYAW + 0x8000, 50);
        step(p);
    }
    show(F);
}
/* first and last frame on which A on the door wins and the flag stays flipped; R leaves the aim on frame rel */
static void win(int rel, int* lo, int* hi, R1* base) {
    int a; *lo = *hi = 0; *base = shot(45, -90, 0, 76, BTN_R, rel, 0, 120);
    for (a = 1; a <= 110; a++) { R1 r = shot(45, -90, 0, 76, BTN_R, rel, a, a + 3); if (r.doorF == a && (r = shot(45, -90, 0, 76, BTN_R, rel, a, 90), flag(FLAG1)) && !r.turned) { if (!*lo) *lo = a; *hi = a; } }
}
static void windows(void) {
    int i, lo, hi, rest; R1 r; static int P[] = { 0, 10, 20 }, H[] = { 110, 200, 450 };
    printf("frame 0 = C-left let go, R on frame 2. A on the door wins on these frames (the saved flag stays flipped, the room never turns):\n");
    win(2, &lo, &hi, &r); printf("  block at rest:                              hit %d, turning starts %d, A from %d to %d\n", r.hit, r.turned, lo, hi);
    for (i = 0; i < 3; i++) { gBlockMode = 1; gBlockLead = P[i]; win(2, &lo, &hi, &r); shot(45, -90, 0, 76, BTN_R, 2, 0, 120); rest = gBlockRest; printf("  block pushed %2d frames before, rests on %3d:  hit %d, turning starts %d, A from %d to %d\n", P[i], rest, r.hit, r.turned, lo, hi); }
    for (i = 0; i < 3; i++) { gBlockMode = 2; gBlockLead = 0; gBlockH = H[i]; win(2, &lo, &hi, &r); shot(45, -90, 0, 76, BTN_R, 2, 0, 120); rest = gBlockRest; printf("  block falls %3d units, rests on %3d:         hit %d, turning starts %d, A from %d to %d\n", H[i], rest, r.hit, r.turned, lo, hi); }
    gBlockMode = 0;
}
static void aimTable(void) {
    int d, u, s; R1 r;
    printf("hit frame by distance from the door (rows) and aim above level (columns); body faces the door when the arrow leaves; '-' = missed the switch\n      "); for (u = 50; u <= 76; u += 2) printf("%4d", u); printf("\n");
    for (d = 25; d <= 49; d += 4) { printf("  %3d ", d); for (u = 50; u <= 76; u += 2) { r = shot(d, -90, 0, u, 0, 0, 0, 12); if (r.hit > 0) printf("%4d", r.hit); else printf("   -"); } printf("\n"); }
    printf("same, 45 units from the door, body turned away from the door by the angle in the row\n"); for (s = 0; s <= 66; s += 11) { printf("  %3d ", s); for (u = 50; u <= 76; u += 2) { r = shot(45, -90, -s, u, 0, 0, 0, 12); if (r.hit > 0) printf("%4d", r.hit); else printf("   -"); } printf("\n"); }
    printf("can the bow be drawn 45 units from the door, body turned away by: "); for (s = 0; s <= 100; s += 10) { r = shot(45, -s, -s, 70, 0, 0, 0, 2); printf(" %d:%s", s, r.aim < 0 ? "no" : "yes"); } printf("\n");
}
extern s16 CutsceneManager_GetCurrentCsId(void);
/* can the game lock up? vary how long the door camera takes, how long the room takes to load, and the length of the turning scene */
static void lockup(void) {
    int cam, ld, len; static int C[] = { 0, 1, 5, 10, 15, 20, 25, 30 }, L[] = { 0, 2, 8, 20, 30, 40, 60 };
    for (len = 0; len < 2; len++) {
        gCsLen = len ? 60 : -1; printf("turning scene length %d. Columns: frames the next room takes to load\n  door camera ", gCsLen); for (ld = 0; ld < 7; ld++) printf("%8d", L[ld]); printf("\n");
        for (cam = 0; cam < 8; cam++) {
            if (C[cam]) printf("   %2d frames  ", C[cam]); else printf("   real (35)  ");
            for (ld = 0; ld < 7; ld++) { R1 r; gDoorCam = C[cam]; gLoadDelay = L[ld]; r = shot(45, -90, 0, 76, BTN_R, 2, 4, 500);
                printf("%8s", r.doorF < 0 ? "nodoor" : gP->csAction != 0 && !strcmp(phase(), "room gone") ? "LOCKED" : gP->csAction != 0 ? "busy" : r.turned ? "turned" : "ok"); }
            printf("\n");
        }
    }
    gDoorCam = gLoadDelay = 0; gCsLen = -1;
}
/* the easy aim: back to the door, shoot the switch at the far end, turn round */
static void far1(int type, int side, int up) {
    int d, rel, a; R1 r; gType = type; gSide = side; gTurn = 1;
    printf("room type %d, door at x %d, far switch, aim %d degrees up; A frames that win, for R on frame 1, 2, 3, 4\n", type, side * doorX(), up);
    for (d = 25; d <= 49; d += 8) {
        r = shot(d, 180, 180, up, 0, 0, 0, 20); printf("  %2d units from the door, hit %2d: ", d, r.hit);
        for (rel = 1; rel <= 4; rel++) { int lo = 0, hi = 0; for (a = rel + 1; a < 30; a++) { r = shot(d, 180, 180, up, BTN_R, rel, a, 80); if (r.doorF == a && flag(FLAG1) && !r.turned) { if (!lo) lo = a; hi = a; } } if (lo) printf("  %d to %d", lo, hi); else printf("  none"); }
        printf("\n");
    }
    gType = 0; gSide = 1; gTurn = 0;
}
static void near1(void) { /* room 6: its only switch is above and in front of the door at -x */
    int d, t, u, a, rel; R1 r; gType = 1; gSide = -1; gTurn = 1;
    printf("room type 1, door at x %d, switch above it; winning A frames with R on frame 1 (rows: distance and body angle away from the door; best aim)\n", -doorX());
    for (d = 33; d <= 49; d += 8) for (t = 0; t <= 120; t += 20) {
        for (u = 76; u >= 60; u -= 2) { int lo = 0, hi = 0; r = shot(d, MAX(t, 90), t, u, 0, 0, 0, 20); if (r.hit < 0) continue;
            for (a = 2; a < 20; a++) { R1 q = shot(d, MAX(t, 90), t, u, BTN_R, 1, a, 80); if (q.doorF == a && flag(FLAG1) && !q.turned) { if (!lo) lo = a; hi = a; } }
            printf("  %2d units, body %3d, aim %d: hit %d, A %d to %d\n", d, t, u, r.hit, lo, hi); break; }
    }
    gType = 0; gSide = 1; gTurn = 0;
}
static void backIn(void) { /* get into the flipped room again through door gSide, quietly */
    int i, n = 0; shot(45, -90, 0, 76, BTN_R, 2, 4, 160);
    for (i = 0; i < 200; i++) { Pad p = pad(0, 0, 0); if (!n && gP->doorType == PLAYER_DOORTYPE_SLIDING) { p.btn = BTN_A; n = 1; } else if (!n) p = toward(DOORYAW + 0x8000, 50); step(p); }
}
static void doors(void) { int s; for (s = 1; s >= -1; s -= 2) { Actor* d = door(s); if (d) printf("   door at x %d: y %.0f z %.0f, rolled %d degrees, belongs to room %d\n", s * doorX(), d->world.pos.y, d->world.pos.z, (int)((u16)d->shape.rot.z * 360 / 65536), d->room); else printf("   door at x %d: not there\n", s * doorX()); } }
static void inside(void) {
    int i, c, n; static int C[] = { 110, 140, 170, 200, 260 }; BgIkanaBlock* b;
    printf("== the room Link comes back into (door height -170; all heights measured from the pivot of the room)\n");
    for (c = 0; c < 5; c++) { gCeil = C[c]; backIn(); printf("  made-up ceiling at %3d, so the turned room's floor is at %4d: Link ends at (%.0f, %.0f, %.0f), room %d\n", C[c], -C[c], gP->actor.world.pos.x, gP->actor.world.pos.y, gP->actor.world.pos.z, gPlay.roomCtx.curRoom.num); }
    gCeil = 170; backIn(); printf("== made-up ceiling 170\n"); doors(); b = blk(); printf("   block at (%.0f, %.0f, %.0f)\n", b->dyna.actor.world.pos.x, b->dyna.actor.world.pos.y, b->dyna.actor.world.pos.z);
    printf("== out again by the same door\n"); for (i = n = 0; i < 200; i++) { Pad p = pad(0, 0, 0); if (!n && gP->doorType == PLAYER_DOORTYPE_SLIDING) { p.btn = BTN_A; n = 1; } else if (!n) p = toward(DOORYAW, 50); step(p); }
    printf("   door opened: %s; Link at (%.0f, %.0f), room %d\n", n ? "yes" : "NO", gP->actor.world.pos.x, gP->actor.world.pos.y, gPlay.roomCtx.curRoom.num);
    backIn(); printf("== across the room to the other door\n"); for (i = n = 0; i < 200; i++) { Pad p = toward(-0x4000, 60); if (gP->doorType == PLAYER_DOORTYPE_SLIDING && !n) { p.btn = BTN_A; n = 1; } step(p); }
    printf("   door offered itself: %s; Link at (%.0f, %.0f), room %d\n", n ? "yes" : "NO", gP->actor.world.pos.x, gP->actor.world.pos.y, gPlay.roomCtx.curRoom.num);
    backIn(); printf("== walk to the middle and shoot the near switch, which now sits at y -45\n"); for (i = 0; i < 25; i++) step(toward(-0x4000, 60)); for (i = 0; i < 20; i++) step(pad(0, 0, 0));
    n = aimAt(14, 0x4000); F = 0; gHitF = 0; for (i = 0; i < 260; i++) step(pad(0, 0, 0));
    printf("   aim took %d frames, hit frame %d; saved flag %d, room %s, tilt %d; Link at (%.0f, %.0f, %.0f)\n", n, gHitF, flag(FLAG1), phase(), rot() ? (int)((u16)rot()->dyna.actor.shape.rot.x * 360 / 65536) : -1, gP->actor.world.pos.x, gP->actor.world.pos.y, gP->actor.world.pos.z); doors();
}
static void normal(void) { /* what everybody sees: shoot and wait */
    int i; R1 r; BgIkanaBlock* b; printf("== normal play: shoot, wait\n"); gVerbose = 1; r = shot(45, -90, 0, 76, 0, 0, 0, 170); gVerbose = 0;
    printf("   hit frame %d, turning scene starts %d\n", r.hit, r.turned); doors(); b = blk(); printf("   Link at (%.0f, %.0f, %.0f), block at (%.0f, %.0f, %.0f)\n", gP->actor.world.pos.x, gP->actor.world.pos.y, gP->actor.world.pos.z, b->dyna.actor.world.pos.x, b->dyna.actor.world.pos.y, b->dyna.actor.world.pos.z);
}
static void grid(int d, int side, int face, int up, int btn) {
    int a, b; R1 r = shot(d, side, face, up, 0, 0, 0, 12);
    printf("hit seen on frame %d after letting go; columns: A on frame, rows: button that leaves the aim on frame\n     ", r.hit); for (a = 1; a <= 9; a++) printf("%3d", a); printf("\n");
    for (b = 1; b <= 7; b++) { printf("  b%2d", b); for (a = 1; a <= 9; a++) { r = shot(d, side, face, up, btn, b, a, 14); printf("  %c", r.doorF >= 0 && flag(FLAG1) ? 'D' : r.doorF >= 0 ? 'd' : '.'); } printf("\n"); }
}
int main(int argc, char** argv) {
    static char out[1 << 16]; extern void setbuf(void*, char*); extern void* stdout; setbuf(stdout, out); /* the rig replaces malloc */
#define A(i) (argc > i ? atoi(argv[i]) : 0)
    if (argc > 1 && !strcmp(argv[1], "smoke")) smoke(A(2), A(3), A(4), A(5), A(6), A(7));
    if (argc > 1 && !strcmp(argv[1], "grid")) grid(A(2), A(3), A(4), A(5), A(6) ? A(6) : BTN_B);
    if (argc > 1 && !strcmp(argv[1], "story")) { gFix = A(4); gCeil = A(5) ? A(5) : 170; story(45, A(2), A(3), 1); }
    if (argc > 1 && !strcmp(argv[1], "far")) { far1(0, 1, 13); far1(1, 1, 15); near1(); }
    if (argc > 1 && !strcmp(argv[1], "windows")) windows();
    if (argc > 1 && !strcmp(argv[1], "aim")) aimTable();
    if (argc > 1 && !strcmp(argv[1], "inside")) inside();
    if (argc > 1 && !strcmp(argv[1], "normal")) normal();
    if (argc > 1 && !strcmp(argv[1], "lockup")) lockup();
    if (argc > 1 && !strcmp(argv[1], "slow")) { gDoorCam = A(2); gLoadDelay = A(3); gVerbose = 1; shot(45, -90, 0, 76, BTN_R, 2, 4, 200); }
    return 0;
}
