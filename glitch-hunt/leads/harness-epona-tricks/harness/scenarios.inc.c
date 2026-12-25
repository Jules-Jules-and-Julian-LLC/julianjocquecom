/* The runs. "hang" means: Link has left the saddle while the game still counts him as riding. */
typedef struct { const char* name; int item; int form; } It;
static const It kItems[] = { { "red potion", ITEM_POTION_RED }, { "milk", ITEM_MILK_BOTTLE }, { "Chateau Romani", ITEM_CHATEAU }, { "fairy", ITEM_FAIRY }, { "fish", ITEM_FISH }, { "spring water", ITEM_SPRING_WATER },
    { "empty bottle", ITEM_BOTTLE }, { "ocarina, B to cancel", ITEM_OCARINA_OF_TIME }, { "Bunny Hood", ITEM_MASK_BUNNY }, { "Goron Mask", ITEM_MASK_GORON }, { "pictograph box, B", ITEM_PICTOGRAPH_BOX },
    { "Lens of Truth", ITEM_LENS_OF_TRUTH }, { "Deku Nuts", ITEM_DEKU_NUT }, { "Deku Stick", ITEM_DEKU_STICK }, { "bomb", ITEM_BOMB }, { "hookshot", ITEM_HOOKSHOT }, { "Great Fairy's Sword", ITEM_SWORD_GREAT_FAIRY }, { "ice arrows", ITEM_ARROW_ICE } };
static void Mounted(int kind) { Start(kind, 1, 0, 0, 0); Wait(5); while (H->actor.speed != 0 || H->action != ENHORSE_ACTION_MOUNTED_IDLE) Frame(0, -20, 0) ; Wait(10); }
static void Items(void) {
    int i, n; printf("%-24s| %-40s| then the stick is held for 60 frames (3 s)\n", "item on C-left", "action, frames until he stands");
    for (i = 0; i < ARRAY_COUNT(kItems); i++) {
        float lx, lz, hx, hz; const char* first; int k; char b[60];
        Mounted(FLAT); BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_LEFT) = kItems[i].item; for (k = 0; k < 24; k++) gSaveContext.save.saveInfo.inventory.ammo[k] = 10; Wait(1);
        Frame(0, 0, BTN_CLEFT); Frame(0, 0, 0); Frame(0, 0, 0); first = act(); 
        if (kItems[i].item == ITEM_PICTOGRAPH_BOX) { Wait(10); Frame(0, 0, BTN_B); }
        n = (P->actionFunc == Player_Action_52) ? 0 : Unseat(0, 400) + 3; lx = P->actor.world.pos.x; lz = P->actor.world.pos.z; hx = H->actor.world.pos.x; hz = H->actor.world.pos.z;
        if (n) sprintf(b, "%s, %d", first, n); else sprintf(b, "stays in the saddle");
        for (k = 0; k < 60; k++) Frame(0, 127, 0);
        printf("%-24s| %-40s| Epona moved %4.0f, Link moved %4.0f, height %3.0f -> %s\n", kItems[i].name, b, sqrt((H->actor.world.pos.x - hx) * (H->actor.world.pos.x - hx) + (H->actor.world.pos.z - hz) * (H->actor.world.pos.z - hz)),
            sqrt((P->actor.world.pos.x - lx) * (P->actor.world.pos.x - lx) + (P->actor.world.pos.z - lz) * (P->actor.world.pos.z - lz)), P->actor.world.pos.y, act());
    }
}
/* hang, ride the points, press A */
static void Tele(const char* name, int kind, const float (*pt)[2], int np, int item) {
    int i, n, t = 0; printf("\n== %s\n", name); Mounted(kind); show("on Epona"); n = Unseat(item, 400); show("Link stands in the air"); for (i = 0; i < np; i++) t += Ride(pt[i][0], pt[i][1]);
    printf("      Epona was steered for %d frames (%.0f s)\n", t, t / 20.0f); PressA(name);
}
static void Teleports(void) {
    static const float d1[][2] = { { 0, 340 } }, d2[][2] = { { 0, 1100 } }, d3[][2] = { { 0, 5100 } }, wall[][2] = { { 1000, 300 }, { 1000, 1000 }, { 0, 1100 } }, tr[][2] = { { 1000, 400 }, { 1000, 1300 }, { 0, 1400 } }, rp[][2] = { { 1400, 300 }, { 1400, 2900 }, { 0, 3000 }, { 0, 1200 } };
    Tele("about 100 units, ocarina", FLAT, d1, 1, BTN_CDOWN); Tele("about 1,000 units, ocarina", FLAT, d2, 1, BTN_CDOWN); Tele("about 5,000 units, red potion", FLAT, d3, 1, BTN_CLEFT);
    Tele("behind a 400 high wall (Epona went round its end)", WALL, wall, 3, BTN_CDOWN); Tele("across a 400 wide, 1,200 deep trench", TRENCH, tr, 3, BTN_CDOWN); Tele("on a plateau 500 units higher", RAMP, rp, 4, BTN_CDOWN);
}
static void Controls(void) {
    int i, n; static const float d2[][2] = { { 0, 1100 } };
    printf("== control 1: the same presses after a normal ride (B holds the sword, so the game itself blocks C on horseback)\n"); sOwl = 0; Mounted(FLAT); printf("C-left status %d (255 = off)\n", gSaveContext.buttonStatus[EQUIP_SLOT_C_LEFT]);
    Frame(0, 0, BTN_CLEFT); Wait(100); show("after C-left (potion)"); Frame(0, 0, BTN_CDOWN); Wait(40); show("after C-down (ocarina)"); Ride(0, 1100); show("after riding"); sOwl = 1;
    printf("== control 2: a normal dismount instead of the item\n"); Mounted(FLAT); Frame(0, 0, BTN_A); Wait(90); show("off the horse"); for (i = 0; i < 100; i++) Frame(0, 127, 0); show("stick held 100 frames"); Frame(0, 0, 0); Frame(0, 0, BTN_A); Wait(60); show("A far from Epona");
    printf("== control 3: item trick, but the saddle link is cut by hand (horse->child, player->parent, riding flag)\n"); Mounted(FLAT); Unseat(BTN_CDOWN, 400); H->actor.child = NULL; P->actor.parent = NULL; P->stateFlags1 &= ~PLAYER_STATE1_800000; Wait(20); show("20 frames later"); for (i = 0; i < 60; i++) Frame(0, 127, 0); show("60 frames of stick"); Wait(10); Frame(0, 0, BTN_A); Wait(60); show("after A");
}
static void Exits(void) {
    static const float past[][2] = { { 0, 1500 } }, on[][2] = { { 0, 820 } };
    printf("exit strip: z 600 to 900 of the floor\n== control: riding normally\n"); Mounted(EXIT); gHorseIsMounted = 0; Ride(0, 1500); show("stopped by"); printf("   scene change %s, stored mounted state %d\n", Exited() ? "YES" : "no", gHorseIsMounted);
    printf("== Link hangs, Epona walks over the strip and past it, A\n"); Mounted(EXIT); gHorseIsMounted = 0; Unseat(BTN_CDOWN, 400); Ride(0, 1500); show("Epona past the strip"); printf("   scene change %s\n", Exited() ? "YES" : "no"); PressA("beyond the exit"); printf("   scene change %s, stored mounted state %d\n", Exited() ? "YES" : "no", gHorseIsMounted);
    printf("== Link hangs, Epona stops on the strip, A\n"); Mounted(EXIT); gHorseIsMounted = 0; Unseat(BTN_CDOWN, 400); Ride(0, 700); show("Epona on the strip"); printf("   scene change %s\n", Exited() ? "YES" : "no"); PressA("on the exit"); printf("   scene change %s, stored mounted state %d\n", Exited() ? "YES" : "no", gHorseIsMounted);
}
static int Hits(void) { int i, h = gSaveContext.save.saveInfo.playerData.health; sHit = 1; for (i = 0; i < 60; i++) { Frame(0, 0, 0); } sHit = 0; return h - gSaveContext.save.saveInfo.playerData.health; }
static void Damage(void) {
    int h; printf("an attack of 8 (half a heart) touches Link on every one of 60 frames\n");
    Start(FLAT, 0, 3000, 3000, 0); Wait(30); h = Hits(); printf("on foot            : lost %3d, now %s, hit flag %d\n", h, act(), !!(P->cylinder.base.acFlags & AC_HIT));
    Mounted(FLAT); h = Hits(); printf("riding normally    : lost %3d, now %s\n", h, act());
    Mounted(FLAT); Unseat(BTN_CDOWN, 400); h = Hits(); printf("hanging            : lost %3d, now %s\n", h, act()); Ride(0, 1100); h = Hits(); printf("hanging, Epona away: lost %3d, now %s\n", h, act()); PressA("after the hits");
}
static void Moving(void) {
    int i; printf("== item pressed while Epona trots, stick held all the time\n"); Mounted(FLAT); for (i = 0; i < 60; i++) Frame(0, 127, 0); show("moving"); Frame(0, 127, BTN_CDOWN); for (i = 0; i < 60 && P->actionFunc != Player_Action_Idle && P->actionFunc != Player_Action_13; i++) Frame(0, 127, (i % 10 == 9) ? BTN_B : 0); show("Link out of the saddle");
    for (i = 0; i < 100; i++) Frame(0, 127, 0); show("100 frames of stick later"); printf("== A while she runs, stick held\n"); Frame(0, 127, BTN_A); show("one frame after A"); for (i = 0; i < 40; i++) Frame(0, 127, 0); show("40 frames later"); Wait(80); show("stick let go"); while (H->actor.speed != 0) Frame(0, -40, 0); Wait(20); show("braked with the stick back");
    printf("== full dismount afterwards\n"); Frame(0, 0, BTN_A); Wait(90); show("after A"); { float z = P->actor.world.pos.z; for (i = 0; i < 40; i++) Frame(0, 127, 0); printf("   walks normally: %.0f units in 40 frames\n", P->actor.world.pos.z - z); }
    printf("== other buttons while hanging: B, Z, R, C-item, 40 frames each with the stick\n"); { static const int bt[] = { BTN_B, BTN_Z, BTN_R, BTN_CLEFT, BTN_CRIGHT }; int k; Mounted(FLAT); Unseat(BTN_CDOWN, 400); for (k = 0; k < 5; k++) { Frame(0, 127, bt[k]); for (i = 0; i < 120; i++) Frame(0, 60, 0); show(k == 0 ? "B" : k == 1 ? "Z" : k == 2 ? "R" : k == 3 ? "C potion" : "C mask"); } }
}
/* put Link and Epona at a chosen place and ask the game (3 frames so that every check has run) */
static int Offer(float d, int bearing, int facingErr, float dy) {
    s16 toEpona; H->actor.world.pos.x = 0; H->actor.world.pos.z = 0; P->actor.world.pos.x = Math_SinS(bearing) * d; P->actor.world.pos.z = Math_CosS(bearing) * d; P->actor.world.pos.y = dy;
    toEpona = bearing + 0x8000 + facingErr; P->actor.world.rot.y = P->actor.shape.rot.y = P->yaw = toEpona; H->playerDir = 0; { extern void EnHorse_UpdatePlayerDir(EnHorse*, PlayState*); EnHorse_UpdatePlayerDir(H, &gPlay); } return EnHorse_GetMountSide(H, &gPlay);
}
/* tap A every half second, as a player waiting for the prompt would; she cannot be mounted while she rears or tosses her head. 1 = seated */
static int sTaps;
static int TapA(int max) { int i, k; for (k = 1; k <= max; k++) { Frame(0, 0, BTN_A); for (i = 0; i < 9; i++) Frame(0, 0, 0); if (P->actor.parent != NULL) { sTaps = k; for (i = 0; i < 80; i++) Frame(0, 0, 0); return P->actionFunc == Player_Action_52; } } sTaps = 0; return 0; }
static void Reach(void) {
    int b, r; float d; char s[80]; sPark = 1; sParkX = 0; sParkZ = 0; sParkYaw = 0; Start(FLAT, 0, 400, 400, 0); Wait(30); while (H->action != ENHORSE_ACTION_IDLE || (H->animIndex != ENHORSE_ANIM_IDLE && H->animIndex != ENHORSE_ANIM_WHINNY)) Frame(0, 0, 0);
    { int k, ok = 0; for (k = 0; k < 2000; k++) { Frame(0, 0, 0); ok += (H->action == ENHORSE_ACTION_IDLE) && (H->animIndex == ENHORSE_ANIM_IDLE || H->animIndex == ENHORSE_ANIM_WHINNY); } printf("left alone she can be mounted on %d of 2000 frames (the rest: rearing or walking)\n", ok); }
    while (H->action != ENHORSE_ACTION_IDLE || (H->animIndex != ENHORSE_ANIM_IDLE && H->animIndex != ENHORSE_ANIM_WHINNY)) Frame(0, 0, 0);
    d = 0; for (r = 1; r < 200; r++) if (Offer(r * 0.5f, 0x4000, 0, 0)) d = r * 0.5f; printf("farthest from her flank, facing her: %.1f units between centres\n", d);
    printf("where he may stand (0 = her nose, 90 = her side, 180 = her tail): "); for (b = 0, r = 0; b <= 180; b++) { int ok = Offer(60, b * 65536 / 360, 0, 0) != 0; if (ok != r) { printf("%s%d", ok ? "from " : " to ", ok ? b : b - 1); r = ok; } } printf(" degrees, the same on the other side: "); for (b = 180, r = 0; b < 360; b++) { int ok = Offer(60, b * 65536 / 360, 0, 0) != 0; if (ok != r) { printf("%s%d", ok ? "from " : " to ", ok ? b : b - 1); r = ok; } } printf("\n");
    for (r = 0, b = 0; b < 180; b++) if (Offer(60, 0x4000, b * 65536 / 360, 0)) r = b; printf("he may look away from her by up to %d degrees\n", r);
    for (d = 0, r = 0; r < 100; r++) if (Offer(60, 0x4000, 0, r)) d = r; printf("height difference up to %.0f units\n", d);
    printf("side numbers: bearing 90 -> %d, bearing 270 -> %d\n", Offer(60, 0x4000, 0, 0), Offer(60, 0xC000, 0, 0)); sPark = 0;
}
/* the wall is between them: near face at z 0 (Link's side, z < 0), far face at z = thickness; both walk or ride up to it by themselves */
static int ThroughWall(int thick, int angleDeg, int log, float* linkZ, float* eponaZ) {
    int i, l; sThick = thick; sPark = 1; sParkX = 0; sParkZ = thick + 45; sParkYaw = angleDeg * 65536 / 360; Start(THIN, 0, 0, -120, 0); Wait(20);
    /* she cannot be parked nearer than her own wall distance (35); put her there */
    H->actor.world.pos.z = thick + 35.5f; H->actor.world.pos.x = 0; Wait(3);
    for (i = 0; i < 40; i++) Frame(0, 60, 0); Wait(6); *linkZ = P->actor.world.pos.z; *eponaZ = H->actor.world.pos.z; if (log) show("Link against the wall");
    i = TapA(8); if (log) show("after A"); return i;
}
static void Fence(void) {
    int t, best, a; float lz, hz; static const int ang[] = { 90, 80, 75, 70, 65, 61, 55, 45, 0, 100, 110, 119, 125, 180, 270 };
    printf("== wall 10 thick, 200 high, no way round (it spans the field)\n"); printf("mounted: %d\n", ThroughWall(10, 90, 1, &lz, &hz)); Frame(0, 0, BTN_A); Wait(90); show("A again: off the horse"); printf("   Link is %s the wall\n", P->actor.world.pos.z > 10 ? "BEHIND" : "still in front of");
    printf("== thickest wall, Link facing it squarely; her side angle to the wall\n"); for (a = 0; a < ARRAY_COUNT(ang); a++) { best = -1; for (t = 18; t <= 32; t++) if (ThroughWall(t, ang[a], 0, &lz, &hz)) best = t; printf("  Epona turned %3d degrees (90 = side-on): %s", ang[a], best < 0 ? "never\n" : ""); if (best >= 0) { ThroughWall(best, ang[a], 0, &lz, &hz); printf("up to %d units thick\n", best); } }
    ThroughWall(26, 90, 0, &lz, &hz); printf("closest by their own feet: Link's centre %.1f from his face\n", -lz); sPark = 0;
}
/* how close to a wall can she be parked side-on by riding? */
static void Park(void) {
    int a, i; float best = 999; for (a = 5; a < 90; a += 5) { s16 yaw; Mounted(WALL); Ride(-2000, 300); Ride(-1000, 420); for (i = 0; i < 160; i++) { yaw = (90 - a) * 65536 / 360 - H->actor.shape.rot.y; Frame((int)(-Math_SinS(yaw) * 45), (int)(Math_CosS(yaw) * 45), 0); } for (i = 0; i < 40; i++) { yaw = 0x4000 - H->actor.shape.rot.y; Frame((int)(-Math_SinS(yaw) * 45), (int)(Math_CosS(yaw) * 45), 0); } Wait(60);
        printf("  steered into the wall at %2d degrees, then along it: centre %.1f from the wall, she stands at %.0f degrees to it (90 = side-on)\n", a, 600 - H->actor.world.pos.z, 90 - fabsf((float)(s16)(H->actor.shape.rot.y - 0x4000)) * 360 / 65536 ); if (600 - H->actor.world.pos.z < best) best = 600 - H->actor.world.pos.z; }
    printf("closest: %.1f\n", best);
}
static void RanchTry(int side, int gap) {   /* Link walks straight at her flank from 200 away; pen face at "gap" from her centre, 10 thick, 60 high */
    s16 yaw = 0x2AAA + side * 0x4000; float x = -1420 + Math_SinS(yaw) * 200, z = -1285 + Math_CosS(yaw) * 200; int i;
    sThick = gap; Start(RANCH, 0, x, z, (s16)(yaw + 0x8000)); if (!side) show("Link arrives"); gSim.camYaw = (s16)(yaw + 0x8000); for (i = 0; i < 60; i++) Frame(0, 60, 0); Wait(5);
    printf("  fence face %2d from her middle: Link %.1f from her", gap, dist()); TapA(12); printf(" -> A -> %s, link to horse %d, song learned %d\n", act(), P->actor.parent != NULL, !!CHECK_QUEST_ITEM(QUEST_SONG_EPONA)); gSim.camYaw = 0;
}
static void Ranch(void) {
    int i; sScene = SCENE_F01; sBaseY = 257; sSong = 0; sOwl = 0;
    printf("== song not learned: Epona where the game puts her, inside a made-up square pen\n"); for (i = 40; i <= 66; i += 3) RanchTry(1, i);
    printf("   Epona's flags %08X: may not be ridden %d, may not jump %d\n", H->stateFlags, !!(H->stateFlags & ENHORSE_UNRIDEABLE), !!(H->stateFlags & ENHORSE_CANT_JUMP));
    printf("== no pen, with an exit in the field\n"); { s16 yaw = 0x2AAA + 0x4000; Start(RANCHEXIT, 0, -1420 + Math_SinS(yaw) * 200, -1285 + Math_CosS(yaw) * 200, (s16)(yaw + 0x8000)); gSim.camYaw = (s16)(yaw + 0x8000); for (i = 0; i < 60 && dist() > 60; i++) Frame(0, 60, 0); Wait(5); TapA(12); show("mounted"); gSim.camYaw = 0; Ride(-1000, 0); show("at the exit"); printf("   scene change %s, stored mounted state %d\n", Exited() ? "YES" : "no", gHorseIsMounted); }
}
static void Stored(void) {
    int i; static const struct { const char* n; int scene, layer; } sc[] = { { "Milk Road", SCENE_ROMANYMAE, 0 }, { "ranch house, indoors", SCENE_OMOYA, 0 }, { "Clock Town, south", SCENE_CLOCKTOWER, 0 }, { "Stock Pot Inn", SCENE_YADOYA, 0 } };
    printf("== balloon game (ranch, layer 1): Link starts on Epona without the song\n"); sScene = SCENE_F01; sBaseY = 260; sSong = 0; sOwl = 0; sLayer = 1; Start(RANCHEXIT, 0, -1106, -1185, 0); Wait(10); show("game starts"); printf("   Epona's flags %08X: may not jump %d\n", H->stateFlags, !!(H->stateFlags & ENHORSE_CANT_JUMP)); Ride(-1106, 0); show("ridden to the exit"); printf("   scene change %s, stored mounted state %d\n", Exited() ? "YES" : "no", gHorseIsMounted);
    sLayer = 0; sBaseY = 0; i = gHorseIsMounted;
    printf("== next scene, song still missing\n"); sScene = SCENE_ROMANYMAE; Start(FLAT, i, 0, 0, 0); Wait(30); show(H ? "Epona is there" : "no Epona"); printf("   stored mounted state %d\n", gHorseIsMounted); i = gHorseIsMounted;
    printf("== the balloon game's own marker stays set after leaving mid-game (z_en_ma4.c:729, cleared only at :763): Link on foot in the next scene\n"); { int k; for (k = 0; k < 2; k++) { Start(FLAT, 0, 0, 0, 0); if (k) SET_WEEKEVENTREG(WEEKEVENTREG_08_01); Wait(10); printf("   marker %d: C-left %s, C-down %s, B holds %s\n", k, gSaveContext.buttonStatus[EQUIP_SLOT_C_LEFT] == BTN_DISABLED ? "off" : "on", gSaveContext.buttonStatus[EQUIP_SLOT_C_DOWN] == BTN_DISABLED ? "off" : "on", BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_B) == ITEM_BOW ? "the bow" : "the sword"); } }
    printf("== song learned, then any scene\n"); sSong = 1; { int k; for (k = 0; k < 4; k++) { sScene = sc[k].scene; Start(FLAT, i, 0, 0, 0); Wait(30); printf("  %-22s: ", sc[k].n); show(H ? "" : "no Epona"); } }
    printf("== control: nothing stored\n"); { int k; for (k = 0; k < 4; k++) { sScene = sc[k].scene; Start(FLAT, 0, 0, 0, 0); Wait(30); printf("  %-22s: ", sc[k].n); show(H ? "Epona called to the area" : "no Epona"); } }
    printf("== a normal dismount clears it\n"); sScene = SCENE_ROMANYMAE; Start(FLAT, 1, 0, 0, 0); Wait(5); while (H->actor.speed != 0) Frame(0, -20, 0); Wait(20); Frame(0, 0, BTN_A); Wait(90); show("off"); printf("   stored mounted state %d\n", gHorseIsMounted);
}
/* can he be hurt, moved or bled dry in other ways while he hangs? exit floor and pit under him, and the scene without cutscene entries */
static void Extra(void) {
    printf("== scene without any camera scenes for items (all ids -1)\n"); sCsList = 0; Mounted(FLAT); printf("ocarina: standing after %d frames\n", Unseat(BTN_CDOWN, 400)); Ride(0, 1100); PressA("no scenes"); sCsList = 1;
    printf("== he hangs with one row of the exit floor under him: item used 40 units before the strip while trotting\n"); { int i, n = 0; Mounted(EXIT); gHorseIsMounted = 0; while (H->actor.world.pos.z < 560) Frame(0, 60, 0); Frame(0, 60, BTN_CDOWN); for (i = 0; i < 60 && P->actionFunc != Player_Action_Idle; i++) Frame(0, 0, (i % 10 == 9) ? BTN_B : 0); show("off the saddle"); for (i = 0; i < 120 && !Exited(); i++) Frame(0, 127, 0); show("stick held"); printf("   scene change %s\n", Exited() ? "YES" : "no"); }
    printf("== A held back: he hangs for 60 seconds\n"); Mounted(FLAT); Unseat(BTN_CDOWN, 400); Wait(1200); show("60 s later");
    printf("== as Goron (Goron Mask): A at a distance\n"); Mounted(FLAT); BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_LEFT) = ITEM_MASK_GORON; BUTTON_ITEM_EQUIP(PLAYER_FORM_GORON, EQUIP_SLOT_C_LEFT) = ITEM_MASK_GORON; Unseat(BTN_CLEFT, 400); Ride(0, 1100); show("before A"); Frame(0, 0, BTN_A); Wait(60); show("after A");
}
static void Plan(void) {      /* ../epona-tricks.plan.json as blind frame counts */
    int i; Mounted(FLAT); for (i = 0; i < 2; i++) Frame(0, 0, BTN_CDOWN); Wait(20); for (i = 0; i < 2; i++) Frame(0, 0, BTN_B); Wait(30); show("in the air"); for (i = 0; i < 110; i++) Frame(0, 127, 0); for (i = 0; i < 60; i++) Frame(0, -40, 0); show("before A"); Frame(0, 0, BTN_A); show("after A"); Wait(60); show("end");
}
int main(int argc, char** argv) {
    static char sOut[0x4000]; extern int setvbuf(void*, char*, int, unsigned int); extern void* stdout; const char* w = argc > 1 ? argv[1] : "help"; int all = !strcmp(w, "all");
    setvbuf(stdout, sOut, 1, sizeof(sOut));   /* libc's own buffer would come from the game's heap */
#define RUN(n, f) if (all || !strcmp(w, n)) { printf("\n######## %s\n", n); sOwl = 1; sSong = 1; sScene = SCENE_ROMANYMAE; sLayer = 0; sBaseY = 0; sPark = 0; sCsList = 1; f(); }
    RUN("items", Items) RUN("teleport", Teleports) RUN("control", Controls) RUN("exits", Exits) RUN("damage", Damage) RUN("moving", Moving) RUN("reach", Reach) RUN("fence", Fence) RUN("park", Park) RUN("ranch", Ranch) RUN("stored", Stored) RUN("extra", Extra) RUN("plan", Plan)
    if (!strcmp(w, "help")) printf("usage: tricks all | items | teleport | control | exits | damage | moving | reach | fence | park | ranch | stored | extra | plan\n");
    return 0;
}
