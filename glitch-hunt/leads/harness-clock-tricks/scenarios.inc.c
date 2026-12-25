static const char* hm(u16 t) { static char b[4][8]; static int k; int m = (t * 1440) / 0x10000; char* p = b[k = (k + 1) & 3]; p[0] = '0' + m / 600; p[1] = '0' + (m / 60) % 10; p[2] = ':'; p[3] = '0' + (m % 60) / 10; p[4] = '0' + m % 10; p[5] = 0; return p; }
#define NOW hm(gSaveContext.save.time)
#define DAY gSaveContext.save.day
#define MSG play->msgCtx
static int sWalk; /* walk in a square so that he stays on the floor */
static void walk(u16 press, u16 hold) { static const s8 d[4][2] = { { 0, 60 }, { 60, 0 }, { 0, -60 }, { -60, 0 } }; int k = (sWalk++ / 40) & 3; frame(press, hold, d[k][0], d[k][1]); }
static const char* idx(void) { return watcher->daytimeIndex == THREEDAY_DAYTIME_NIGHT ? "waits for 6 AM" : "waits for 6 PM"; }

/* talk to the scarecrow with A, answer "yes" (second line) to "shall we dance", until the scene is left */
static int dance(void) {
    int f, wait = 0; u16 last = 0;
    for (f = 0; f < 3000; f++) {
        u8 s = Message_GetState(&MSG); u16 press = 0; s8 y = 0;
        if (play->transitionTrigger != TRANS_TRIGGER_OFF) return f;
        if (MSG.currentTextId != last && MSG.currentTextId) { last = MSG.currentTextId; host_printf("    text %X\n", last); }
        if (s == TEXT_STATE_EVENT || s == TEXT_STATE_DONE || s == TEXT_STATE_CHOICE) { ++wait; if (s == TEXT_STATE_CHOICE && MSG.choiceIndex == 0) y = -60; else if (wait > 8) { press = BTN_A; wait = 0; } }
        else if (s == TEXT_STATE_NONE && crow->actionFunc && link_->actionFunc == Player_Action_Idle && f > 6 && (f % 8) == 0 && !crow->unk190) press = BTN_A;
        frame(press, 0, 0, y);
    }
    return -1;
}
/* scene is being left with the "Dawn of" screen asked for: real start of Play_Init, real DayTelop, then the room again */
static void dawn_screen(void) {
    PlayState* p2 = host_calloc(sizeof(PlayState)); DayTelopState* t = host_calloc(sizeof(DayTelopState)); int n = 0;
    p2->state.running = 1; p2->state.gfxCtx = &sGfxCtx; Play_Init(&p2->state);
    host_printf("    next screen is 'Dawn of': %s (respawnFlag %d)\n", p2->state.init == DayTelop_Init ? "yes" : "NO", gSaveContext.respawnFlag);
    t->state.running = 1; t->state.gfxCtx = &sGfxCtx; DayTelop_Init(&t->state); while (t->state.running && n < 999) { DayTelop_Update(t, &t->state); n++; }
    host_printf("    'Dawn of' screen over after %d steps: day %d, %s\n", n, DAY, NOW);
    enter();
}
static void after_load(void) { host_printf("  back in the room: day %d, clock %s (raw %04X), watcher %s%s\n", DAY, NOW, gSaveContext.save.time, idx(), CHECK_EVENTINF(EVENTINF_17) ? ", dawn camera scene running" : ""); }
/* say no / close anything the scarecrow says, then walk about until the day number, a jump of the clock or a scene change shows up */
static void live(int maxf, int stopAfter) {
    int f, wait = 0, seen = 0; u16 t0 = gSaveContext.save.time; int d0 = DAY; const char* i0 = idx(); u16 title = 0;
    for (f = 0; f < maxf; f++) {
        u8 s = Message_GetState(&MSG); u16 press = 0; u16 prev = gSaveContext.save.time; int wasUp = watcher->actor.update != NULL;
        if (s == TEXT_STATE_EVENT || s == TEXT_STATE_DONE || s == TEXT_STATE_CHOICE) { if (++wait > 8) { press = BTN_A; wait = 0; } }
        if (press || s != TEXT_STATE_NONE) frame(press, 0, 0, 0); else walk(0, 0);
        if (MSG.currentTextId != title) { title = MSG.currentTextId; if (title >= 0x1BB2 && title <= 0x1BB6) host_printf("    +%5d frames, day %d %s: small caption '%s'\n", f, DAY, NOW, title <= 0x1BB3 ? "Dawn of ..." : "Night of ..."); }
        if (idx() != i0 && wasUp) { i0 = idx(); host_printf("    +%5d frames, day %d %s: watcher now %s\n", f, DAY, NOW, i0); }
        if (DAY != d0 || (u16)(gSaveContext.save.time - prev) > 200) { host_printf("    +%5d frames: clock went from day %d %s to day %d %s\n", f, d0, hm(prev), DAY, NOW); d0 = DAY; seen = 1; }
        if (play->transitionTrigger != TRANS_TRIGGER_OFF) { host_printf("    +%5d frames, day %d %s: scene change to entrance %04X%s\n", f, DAY, NOW, play->nextEntrance, play->nextEntrance == ENTRANCE(TERMINA_FIELD, 12) ? " = MOON CRASH" : CHECK_EVENTINF(EVENTINF_TRIGGER_DAYTELOP) ? " with the 'Dawn of' screen" : ""); return; }
        if (seen && stopAfter-- <= 0) return;
    }
    host_printf("    +%5d frames: nothing more. Day %d %s, watcher %s\n", f, DAY, NOW, idx());
}
/* night `day`, dance to dawn, stay until past 6 PM.  fix: 0 as is, 1 = control: flip the watcher's one variable as the normal dawn does, 2 = leave and come back at once */
static void dawn_story(int day, int cs, int fix) {
    int n; host_printf("NIGHT %d, 10 PM. Scene %s a dawn camera scene.%s\n", day, cs ? "WITH" : "WITHOUT", fix == 1 ? " CONTROL: after the dance the watcher is set to 'waits for 6 PM', as a normal dawn does." : fix == 2 ? " CONTROL: Link leaves and comes back once in the morning." : "");
    sDawnCs = cs; sWithCrow = 1; new_file(day, CLOCK_TIME(22, 0)); enter(); n = dance();
    host_printf("  danced %d frames: scene is left: %s, clock set to %s\n", n, n >= 0 ? "yes" : "no", NOW); if (n < 0) return;
    dawn_screen(); after_load();
    if (fix == 1) { watcher->daytimeIndex = THREEDAY_DAYTIME_DAY; host_printf("  (control) watcher %s\n", idx()); }
    if (fix == 2) { int i; for (i = 0; i < 600; i++) { u8 s = Message_GetState(&MSG); frame((s == TEXT_STATE_EVENT || s == TEXT_STATE_CHOICE || s == TEXT_STATE_DONE) && i % 9 == 0 ? BTN_A : 0, 0, 0, 0); } enter(); after_load(); }
    live(24000, 40);
}
/* natural dawn in the same room, nobody dances */
static void natural(int day, int cs) { host_printf("NIGHT %d, 5:50 AM, nobody dances. Scene %s a dawn camera scene.\n", day, cs ? "WITH" : "WITHOUT"); sDawnCs = cs; sWithCrow = 0; new_file(day, CLOCK_TIME(5, 50)); enter(); after_load(); live(1500, 40); }


/* ---- Song of Double Time by day, in the room the dance ended in ---- */
static void double_time(int night, int cs, int fix) {
    int f, wait = 0, n; u16 t; int d; host_printf("DANCE ON NIGHT %d, then the Song of Double Time in the same room. Scene %s a dawn camera scene.%s\n", night, cs ? "WITH" : "WITHOUT", fix ? " CONTROL: watcher set right first." : "");
    sDawnCs = cs; sWithCrow = 1; new_file(night, CLOCK_TIME(22, 0)); enter(); n = dance(); if (n < 0) return; dawn_screen(); after_load();
    if (fix) watcher->daytimeIndex = THREEDAY_DAYTIME_DAY;
    crow->picto.actor.flags = 0; Actor_Kill(&crow->picto.actor); link_->stateFlags1 &= ~PLAYER_STATE1_20; for (f = 0; f < 200; f++) frame(0, 0, 0, 0); /* GLUE: skip his chat after the dance */
    host_printf("  %s: ocarina out\n", NOW); frame(BTN_CDOWN, 0, 0, 0); d = DAY; t = gSaveContext.save.time;
    for (f = 0; f < 1500; f++) {
        u8 s = Message_GetState(&MSG); u16 press = 0;
        if (MSG.msgMode == MSGMODE_OCARINA_PLAYING && ++wait > 10) { sStaff.state = OCARINA_SONG_DOUBLE_TIME; wait = 0; }  /* GLUE: the notes were played right */
        if (MSG.msgMode == MSGMODE_DISPLAY_SONG_PLAYED && ++wait > 30) { sStaff.state = 0; wait = 0; }                   /* GLUE: the replay of the song is over */
        if (MSG.msgMode == MSGMODE_TEXT_CLOSING && MSG.ocarinaSongEffectActive && ++wait > 10) { MSG.ocarinaSongEffectActive = false; wait = 0; }
        if (s == TEXT_STATE_DONE || s == TEXT_STATE_CHOICE || s == TEXT_STATE_EVENT) { if (++wait > 6) { press = BTN_A; wait = 0; sStaff.state = 0xFE; } }
        frame(press, 0, 0, 0);
        if (DAY != d || (u16)(gSaveContext.save.time - t) > 100) { host_printf("    +%4d frames: clock is day %d %s\n", f, DAY, NOW); }
        t = gSaveContext.save.time; d = DAY;
        { static u16 last; if (MSG.currentTextId != last) { last = MSG.currentTextId; if (last) host_printf("    +%4d frames: text %X\n", f, last); } }
        if (play->transitionTrigger != TRANS_TRIGGER_OFF) { host_printf("    +%4d frames: scene change to entrance %04X%s\n", f, play->nextEntrance, play->nextEntrance == ENTRANCE(TERMINA_FIELD, 12) ? " = MOON CRASH" : " (same place again)"); return; }
    }
    host_printf("    +%4d frames: day %d %s, watcher %s, Link %s\n", f, DAY, NOW, idx(), act());
}

/* ---- text boxes that open while Link is free ---- */
/* the bytes of these made-up boxes; where they end is rewritten below */
static u8* blob(int id) { return (u8*)(id == 0xF4 ? _message_0x00F4 : id == 0xF5 ? _message_0x00F5 : id == 0xF6 ? _message_0x00F6 : id == 0xF7 ? _message_0x00F7 : id == 0xF9 ? _message_0x00F9 : _message_0x00FA); }
typedef enum { END_BUTTON, END_FADE, END_FADE_SKIP } End; static const char* endName[] = { "waits for a button", "fades by itself after 60 frames, no skipping", "fades by itself after 60 frames, or a button" };
static void text_end(int id, int end) { u8* b = blob(id) + 11 + 2; b[0] = end == END_BUTTON ? 0xBF : end == END_FADE ? 0x1C : 0x1D; b[1] = 0; b[2] = end == END_BUTTON ? 0 : 60; b[3] = 0xBF; }
static void start_room(int day, u16 t) { sDawnCs = 0; sWithCrow = 0; sWalk = 0; new_file(day, t); enter(); while (sFrames & 1) sFrames++; { int f; for (f = 0; f < 30; f++) frame(0, 0, 0, 0); } }
/* open the box the way a player gets it. FA: the bottle really cools; F7: jinxed, B pressed; F9: Razor Sword on its last hit */
static int open_box(int id, void (*step)(u16, u16), u16 hold) {
    int f;
    if (id == 0xFA) { Inventory_UpdateBottleItem(play, ITEM_HOT_SPRING_WATER, EQUIP_SLOT_C_LEFT); }
    if (id == 0xF7) { gSaveContext.jinxTimer = 1200; }
    if (id == 0xF9) { EQ.buttonItems[0][0] = ITEM_SWORD_RAZOR; EQ.equipment = 0x12; gSaveContext.save.saveInfo.playerData.swordHealth = 1; }
    if (id == 0xF4 || id == 0xF5 || id == 0xF6) Message_StartTextbox(play, id, NULL); /* GLUE: opened by hand, no Takkuri or Like Like here */
    for (f = 0; f < 1400 && play->transitionTrigger == TRANS_TRIGGER_OFF; f++) {
        if (MSG.currentTextId == id && MSG.msgMode != MSGMODE_NONE) return f;
        if (id == 0xF7) frame(f == 5 ? BTN_B : 0, hold, 0, 0); else if (id == 0xF9) { frame(f > 5 && f % 40 == 6 ? BTN_B : 0, hold, 0, 0); if (link_->meleeWeaponState != 0) link_->meleeWeaponQuads[0].base.atFlags |= AT_HIT; /* GLUE: the blade is placed while drawing, which is not run; so we say it touched something */ } else step(0, hold);
    }
    return -1;
}
static float gone(Vec3f* a) { float d = 0; static Vec3f p; if (a == NULL) { p = link_->actor.world.pos; return 0; } d = sqrtf(SQ(link_->actor.world.pos.x - p.x) + SQ(link_->actor.world.pos.z - p.z)); p = link_->actor.world.pos; return d; }
/* open the box, walk for `n` frames, never press anything: what do the clock and a 45-second minigame timer do? */
static void still(int id, int end, int n) {
    int f, o, open = 0; u16 t; float w = 0; int tm; Vec3f v; start_room(1, CLOCK_TIME(10, 0)); text_end(id, end); Interface_StartTimer(TIMER_ID_MINIGAME_2, 180);
    if (id) o = open_box(id, walk, 0); else { o = 0; for (f = 0; f < 100; f++) walk(0, 0); } t = gSaveContext.save.time; tm = gSaveContext.timerCurTimes[TIMER_ID_MINIGAME_2]; gone(NULL);
    for (f = 0; f < n; f++) { walk(0, 0); if (play->msgCtx.msgMode != MSGMODE_NONE) open++; w += gone(&v); }
    if (id) host_printf("  box %02X, %-44s opened after %4d frames, up for %4d of %d;", id, endName[end], o, open, n); else host_printf("  no box (control), %66s;", "");
    host_printf(" Link ran %5.0f units; clock %s -> %s (+%d ticks); 180 s countdown lost %.2f s\n", w, hm(t), NOW, (u16)(gSaveContext.save.time - t), (tm - gSaveContext.timerCurTimes[TIMER_ID_MINIGAME_2]) / 100.0f);
}
static void start_control(void) { int f, p = 0; start_room(1, CLOCK_TIME(10, 0)); for (f = 0; f < 5; f++) { frame(f == 0 ? BTN_START : 0, 0, 0, 0); p |= sPauseAsked; } host_printf("control, no box: START %s the menu\n", p ? "opens" : "does not open"); }
/* one new press of each button with the box fully up: which close it, and what else does the press do? */
static void buttons(int id) {
    static const struct { u16 b; const char* n; } B[] = { { BTN_A, "A" }, { BTN_B, "B" }, { BTN_CUP, "C-up" }, { BTN_CDOWN, "C-down (ocarina)" }, { BTN_CLEFT, "C-left (bottle)" }, { BTN_CRIGHT, "C-right (Deku Stick)" }, { BTN_START, "START" }, { BTN_Z, "Z" }, { BTN_R, "R" }, { BTN_L, "L" }, { BTN_DUP, "D-pad up" } }; int i, f;
    host_printf("box %02X, waiting for a button. One new press each:\n", id);
    for (i = 0; i < ARRAY_COUNT(B); i++) { int closed = -1, paused = 0; u16 t; start_room(1, CLOCK_TIME(10, 0)); text_end(id, END_BUTTON); open_box(id, walk, 0); for (f = 0; f < 60; f++) frame(0, 0, 0, 0); t = gSaveContext.save.time;
        for (f = 0; f < 40; f++) { frame(f == 0 ? B[i].b : 0, f < 6 ? B[i].b : 0, 0, 0); paused |= sPauseAsked; if (closed < 0 && MSG.msgMode == MSGMODE_NONE) closed = f; if (MSG.currentTextId != id && MSG.msgMode != MSGMODE_NONE) break; }
        host_printf("  %-22s %s", B[i].n, closed >= 0 ? "CLOSES it" : MSG.currentTextId != id ? "replaced by another box" : "stays open"); if (closed >= 0) host_printf(" (gone after %d frames)", closed + 1);
        host_printf("; clock +%d; Link: %s, holding %d; menu %s\n", (u16)(gSaveContext.save.time - t), act(), link_->heldItemAction, paused ? "opened" : "no"); }
}
static void held(int id) {
    static const struct { u16 b; const char* n; } B[] = { { BTN_A, "A" }, { BTN_B, "B" }, { BTN_CUP, "C-up" }, { BTN_Z, "Z" }, { BTN_R, "R" } }; int i, f;
    host_printf("box %02X, waiting for a button. Button held since before the box, for 600 frames after it opened, then let go and pressed once more:\n", id);
    for (i = 0; i < ARRAY_COUNT(B); i++) { int up = 0, c = -1; if (id == 0xF7 && B[i].b == BTN_B) continue; /* B is what opens this one */ start_room(1, CLOCK_TIME(10, 0)); text_end(id, END_BUTTON); frame(B[i].b, B[i].b, 0, 0); open_box(id, walk, B[i].b);
        for (f = 0; f < 600; f++) { frame(0, B[i].b, 0, 0); up += MSG.msgMode != MSGMODE_NONE; } for (f = 0; f < 10; f++) frame(0, 0, 0, 0); for (f = 0; f < 20; f++) { frame(f == 0 ? B[i].b : 0, 0, 0, 0); if (c < 0 && MSG.msgMode == MSGMODE_NONE) c = f + 1; }
        host_printf("  %-5s held: box up %d of 600 frames; new press: %s\n", B[i].n, up, c > 0 ? "closes it" : "stays open"); }
}
/* a press while the text is still being written */
static void early(int id) { int k, f; host_printf("box %02X, A pressed once, k frames after the box appears (text \"Hi\"):", id);
    for (k = 1; k <= 16; k++) { int c = -1; start_room(1, CLOCK_TIME(10, 0)); text_end(id, END_BUTTON); open_box(id, walk, 0); for (f = 1; f < 60; f++) { frame(f == k ? BTN_A : 0, 0, 0, 0); if (c < 0 && MSG.msgMode == MSGMODE_NONE) c = f; } host_printf(" %d:%s", k, c > 0 ? "closed" : "open"); } host_printf("\n"); }
static void area(void) { int f; u16 t; start_room(1, CLOCK_TIME(10, 0)); text_end(0xFA, END_BUTTON); open_box(0xFA, walk, 0); t = gSaveContext.save.time; for (f = 0; f < 100; f++) walk(0, 0); host_printf("changing area: 100 frames before: clock +%d;", (u16)(gSaveContext.save.time - t)); enter(); t = gSaveContext.save.time; for (f = 0; f < 100; f++) walk(0, 0); host_printf(" 100 frames after: clock +%d, box %s\n", (u16)(gSaveContext.save.time - t), MSG.msgMode ? "open" : "gone"); }
/* last night, 5:5x AM: does the box hold off the moon? */
static void last_night(int box) { int f; start_room(3, CLOCK_TIME(4, 0)); text_end(0xFA, END_BUTTON); if (open_box(0xFA, walk, 0) < 0) host_printf("no box?! "); if (!box) { frame(BTN_A, 0, 0, 0); frame(0, 0, 0, 0); frame(BTN_A, 0, 0, 0); for (f = 0; f < 20; f++) frame(f == 15 ? BTN_A : 0, 0, 0, 0); }
    host_printf("final night, %s: from %s,", box ? "box open" : "box closed with A at once (control)", NOW); for (f = 0; f < 12000 && play->transitionTrigger == TRANS_TRIGGER_OFF; f++) walk(0, 0); host_printf(" after %d frames (%d s): day %d %s, %s\n", f, f / 20, DAY, NOW, play->transitionTrigger != TRANS_TRIGGER_OFF ? "MOON CRASH" : "still playing"); }
/* jinx: 45 s minigame timer, B pressed again whenever the box has closed, box waits for a button or fades */
static void jinx(int end) { int f, n = 0, up = 0, was = 0; start_room(1, CLOCK_TIME(10, 0)); text_end(0xF7, end); Interface_StartTimer(TIMER_ID_MINIGAME_2, 45); for (f = 0; f < 60; f++) walk(0, 0); gSaveContext.jinxTimer = 1200;
    { int t0 = gSaveContext.timerCurTimes[TIMER_ID_MINIGAME_2]; u16 c = gSaveContext.save.time; for (f = 0; f < 1200; f++) { int o = MSG.msgMode != MSGMODE_NONE; walk(!o && f % 2 ? BTN_B : 0, 0); o = MSG.msgMode != MSGMODE_NONE; if (o && !was) n++; was = o; up += o; }
    host_printf("  jinx box %-46s B when it is gone: opened %2d times, up %d of 1200 frames; 45 s countdown lost %.2f s in 60 s; day clock +%d (normal 3600); jinx left %d\n", endName[end], n, up, (t0 - gSaveContext.timerCurTimes[TIMER_ID_MINIGAME_2]) / 100.0f, (u16)(gSaveContext.save.time - c), gSaveContext.jinxTimer); } }

int main(int argc, char** argv) {
    const char* m = argc > 1 ? argv[1] : ""; int d, c, i;
#define IS(x) (strcmp(m, x) == 0)
    if (IS("dawn")) { for (c = 0; c < 2; c++) for (d = 1; d <= 3; d++) dawn_story(d, c, 0); }
    else if (IS("dawn-control")) { dawn_story(1, 0, 1); dawn_story(2, 0, 1); dawn_story(2, 0, 2); natural(1, 0); natural(1, 1); natural(3, 0); }
    else if (IS("double-time")) { double_time(1, 0, 0); double_time(2, 0, 0); double_time(2, 0, 1); double_time(2, 1, 0); }
    else if (IS("box")) { static const int id[] = { 0xFA, 0xF9, 0xF7, 0xF6, 0xF4 }; still(0, 0, 1200); for (i = 0; i < 5; i++) for (c = 0; c < 3; c++) still(id[i], c, 1200); area(); last_night(1); last_night(0); }
    else if (IS("buttons")) { start_control(); buttons(0xFA); buttons(0xF7); held(0xFA); held(0xF7); early(0xFA); }
    else if (IS("jinx")) { for (c = 0; c < 3; c++) jinx(c); }
    else { host_printf("usage: clock dawn|dawn-control|double-time|box|buttons|jinx\n"); return 0; }
    host_stub_report();
    return 0;
}
