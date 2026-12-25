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

int main(int argc, char** argv) {
    const char* m = argc > 1 ? argv[1] : "";
#define IS(x) (strcmp(m, x) == 0)
    if (IS("dawn")) { int d, c; for (c = 0; c < 2; c++) for (d = 1; d <= 3; d++) dawn_story(d, c, 0); }
    else if (IS("dawn-control")) { dawn_story(1, 0, 1); dawn_story(2, 0, 1); dawn_story(2, 0, 2); natural(1, 0); natural(1, 1); natural(3, 0); }
    else host_printf("usage\n");
    return 0;
}
