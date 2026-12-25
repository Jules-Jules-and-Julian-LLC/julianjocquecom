/* Lead c126-0: the postman's special delivery on the last night. Real code: z_kankyo.c (the clock and Environment_UpdatePostmanEvents),
 * z_en_pm.c (his stages and his five schedules), z_schedule.c. MADE UP: no picture, no walking, no text; "give him the letter" sets the flag his
 * text script sets (z_en_pm.c:176); saving is a copy of the save block; "reset" clears the clock file's start time, as the console does at
 * power-on and after RESET (src/boot/idle.c:89 clears all such memory). */
#include "src/overlays/actors/ovl_En_Pm/z_en_pm.c"
extern int printf(const char*, ...); extern int strcmp(const char*, const char*);
extern void* memset(void*, int, unsigned int); extern void* memcpy(void*, const void*, unsigned int);
extern void Environment_UpdateTime(PlayState*, EnvironmentContext*, PauseContext*, MessageContext*, GameOverContext*);
extern void Environment_UpdatePostmanEvents(PlayState*); extern void Environment_JumpForwardInTime(void);
static RegEditor sRegs; RegEditor* gRegEditor = &sRegs;
s16 CutsceneManager_GetCurrentCsId(void) { return CS_ID_NONE; }
static PlayState gP; static EnPm gPm;
static int mins(int t) { return (int)((t & 0xFFFF) * 1440.0f / 65536.0f); }
static void clk(int t) { int m = mins(t); printf("%02d:%02d", m / 60, m % 60); }
static int stage(void) { return func_80AF7B40(); }
static const char* const sStage[] = { "in the post office, waiting", "carrying the letter to Madame Aroma", "delivered, on his way out of the bar", "in East Clock Town, will give his hat", "gone for good" };
/* which place his own schedule puts him in at this moment (same clock shift as func_80AFA4D0, z_en_pm.c:1827-1862) */
static const char* where(void) {
    static const struct { int s; const char* n; } pl[] = { { SCENE_POSTHOUSE, "post office" }, { SCENE_ICHIBA, "West Clock Town" }, { SCENE_CLOCKTOWER, "South Clock Town" }, { SCENE_TOWN, "East Clock Town" }, { SCENE_MILK_BAR, "Milk Bar" } };
    static ScheduleScript* sch[] = { D_80AFAD80, D_80AFB30C, D_80AFB3C0, D_80AFB3FC, D_80AFB41C };
    int i, st = stage(); u16 keep = CURRENT_TIME; ScheduleOutput o; const char* r = "nowhere";
    if (st != 0) gSaveContext.save.time = CURRENT_TIME - D_801F4E78;
    for (i = 0; i < 5; i++) { gP.sceneId = pl[i].s; if (Schedule_RunScript(&gP, sch[st], &o)) { r = pl[i].n; break; } }
    gSaveContext.save.time = keep; return r;
}
static void begin(int h, int m, int present) {
    memset(&gSaveContext, 0, sizeof(gSaveContext)); memset(&gP, 0, sizeof(gP)); memset(&gPm, 0, sizeof(gPm)); D_801F4E78 = 0; R_TIME_SPEED = 3;
    gSaveContext.save.day = 3; gSaveContext.save.time = CLOCK_TIME(h, m); gSaveContext.gameMode = GAMEMODE_NORMAL;
    gPm.unk_38C = stage(); SET_WEEKEVENTREG(WEEKEVENTREG_86_01); func_80AF7BAC(&gPm);      /* the postman notes the time (z_en_pm.c:410) */
}
static void frame(int withPm) { Environment_UpdateTime(&gP, &gP.envCtx, &gP.pauseCtx, &gP.msgCtx, &gP.gameOverCtx); Environment_UpdatePostmanEvents(&gP); if (withPm) func_80AF7BAC(&gPm); }
/* run until the hat can be had, print each change; returns frames */
static int run(int max, int loud) {
    int f, st = stage(), s2; const char *w = where(), *w2;
    if (loud) { printf("    "); clk(CURRENT_TIME); printf("  frame %5d  %-38s at: %s\n", 0, sStage[st], w); }
    for (f = 1; f <= max; f++) {
        frame(0); s2 = stage(); w2 = where(); if (mins(CURRENT_TIME) >= 360 && mins(CURRENT_TIME) < 720) return -1;    /* 6:00, the moon has fallen */
        if (loud && (s2 != st || strcmp(w2, w))) { printf("    "); clk(CURRENT_TIME); printf("  frame %5d  %-38s at: %s\n", f, sStage[s2], w2); }
        st = s2; w = w2; if (st >= 3) { int t = CURRENT_TIME; frame(0); s2 = stage(); gSaveContext.save.time = t; return s2 == 3 ? f : -1; }   /* one more frame: the offer must still stand */
    }
    return -1;
}
static void report(int f, int from) { if (f < 0) printf("  RESULT: no hat (it is 5:00 or later).\n\n"); else { printf("  RESULT: hat ready at "); clk(CURRENT_TIME); printf(", %d game minutes and %d.%d s after the letter/reload.\n\n", (mins(CURRENT_TIME) - mins(from) + 1440) % 1440, f / 20, (f % 20) / 2); } }
static void saveReset(int clears) { static Save keep; keep = gSaveContext.save; memset(&gSaveContext, 0, sizeof(gSaveContext)); gSaveContext.save = keep; gSaveContext.gameMode = GAMEMODE_NORMAL; if (clears) D_801F4E78 = 0; Environment_JumpForwardInTime(); Environment_UpdatePostmanEvents(&gP); }
int main(void) {
    int t, i, last;
    printf("CONTROL: letter at 18:10, no save\n"); begin(18, 10, 1); t = CURRENT_TIME; report(run(40000, 1), t);
    printf("CONTROL: letter at 18:10, 5 minutes later an owl save, back to the title by itself, load (nothing is cleared)\n"); begin(18, 10, 1); t = CURRENT_TIME; for (i = 0; i < 76; i++) frame(0); saveReset(0); report(run(40000, 1), t);
    printf("LEAD: letter at 18:10, 5 minutes later owl save and RESET, load\n"); begin(18, 10, 1); for (i = 0; i < 76; i++) frame(0); saveReset(1); t = CURRENT_TIME; report(run(40000, 1), t);
    printf("THE WRONG MOMENT: letter at 23:50, reset at 00:05\n"); begin(23, 50, 1); while (mins(CURRENT_TIME) != 5) frame(0); saveReset(1); t = CURRENT_TIME; report(run(40000, 1), t);
    printf("WITH THE HIDEOUT IN THE SAME NIGHT: letter at 18:10, clock jumps from 19:30 to 00:00 when the Sun's Mask is won, no save\n");
    begin(18, 10, 1); while (mins(CURRENT_TIME) != 19 * 60 + 30) frame(0); Environment_SetTimeJump(TIME_TO_MINUTES_ALT_F(fabsf((s16)-CURRENT_TIME))); Environment_JumpForwardInTime(); Environment_UpdatePostmanEvents(&gP); t = CURRENT_TIME; report(run(40000, 1), t);
    for (i = 0; i < 2; i++) { last = -1; for (t = 0; t < 300; t++) { int f; begin(t / 60, t % 60, 1); if (i) saveReset(1); f = run(40000, 0); if (f >= 0) last = t; } printf("LATEST LETTER THAT STILL GIVES THE HAT, %s: %d:%02d\n", i ? "with save and reset at once" : "no save", last / 60, last % 60); }
    printf("SLOWED CLOCK (Inverted Song of Time), letter at 18:10: "); begin(18, 10, 1); gSaveContext.save.timeSpeedOffset = -2; i = run(90000, 0); printf("no save %d.%d s, ", i / 20, (i % 20) / 2); begin(18, 10, 1); gSaveContext.save.timeSpeedOffset = -2; saveReset(1); gSaveContext.save.timeSpeedOffset = -2; i = run(90000, 0); printf("with save and reset %d.%d s\n", i / 20, (i % 20) / 2);
    return 0;
}
