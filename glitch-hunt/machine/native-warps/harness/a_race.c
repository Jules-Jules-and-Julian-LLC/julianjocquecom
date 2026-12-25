/* Harness A3 "transition race": two things that both want to change the scene, a few frames apart.
 * Whole, unmodified game files are linked in: z_play.c (Play_UpdateMain, Play_UpdateTransition, the respawn helpers),
 * z_fbdemo_fade.c / z_fbdemo_circle.c (the fades, so the number of frames is the game's own), z_en_test4.c (6 AM and
 * midnight), z_parameter.c (moon-crash timer), z_player.c (telescope, Deku drowning), z_player_lib.c, z_lib.c,
 * z_bg_crace_movebg.c (Deku Shrine closing door), z_obj_roomtimer.c, z_common_data.c, z_scene_table.c.
 * Cut out of the source at build time: Environment_UpdateTime, sCategoryFreezeMasks, the entrance part of Play_Init.
 * Mine: this file's Actor_UpdateAll (one actor per run, in the game's category order and with the game's freeze
 * masks), the clock, and which event happens on which frame. Everything else is a stub that returns 0. */
#include "global.h"
#include "overlays/gamestates/ovl_daytelop/z_daytelop.h"
#include "overlays/gamestates/ovl_opening/z_opening.h"
#include "overlays/actors/ovl_En_Test4/z_en_test4.h"
#include "overlays/actors/ovl_Bg_Crace_Movebg/z_bg_crace_movebg.h"
#include "overlays/actors/ovl_Obj_Roomtimer/z_obj_roomtimer.h"
#include "counts.h"
int printf(const char*, ...); void* memset(void*, int, unsigned); void* memcpy(void*, const void*, unsigned); static int raceMain(int argc, char** argv); int atoi(const char*); char* getenv(const char*);
int strcmp(const char*, const char*);
void nw_stub_hit(const char* n) { (void)n; }

static u8 sEnvIsTimeStopped;
#include "env_time.inc"      /* the real Environment_UpdateTime (z_kankyo.c) */
#include "freeze_masks.inc"  /* the real sCategoryFreezeMasks (z_actor.c) */
#include "entrance_create.inc"
#include "entrance_from_spawn.inc"

/* ---- entrance part of the real Play_Init, as in a_playinit.c ---- */
static int nwEff, nwTelop;
static s32 nwAbsScene(int e) { nwEff = e; return 0; }
#undef SET_NEXT_GAMESTATE
#define SET_NEXT_GAMESTATE(st, newInit, newSize) (nwTelop = 1)
#define Entrance_GetSceneIdAbsolute(e) nwAbsScene(e)
#define Entrance_GetSpawnNum(e) 0
static void nwSpawnScene(PlayState* this, s32 a, s32 b) { (void)this; (void)a; (void)b; }
#define Play_SpawnScene nwSpawnScene
static void nwPlayInitEntrance(PlayState* this) {
    GraphicsContext* gfxCtx = NULL; s32 i; s32 scene; u8 sceneLayer; (void)gfxCtx; (void)i;
#include "play_init_a.inc"
#include "play_init_b.inc"
    (void)sceneLayer;
}
#undef Entrance_GetSceneIdAbsolute
#undef Entrance_GetSpawnNum
#undef Play_SpawnScene

/* ---- externs from the real files ---- */
extern s32 nwT4IsLoaded;                                  /* z_en_test4.c, made visible with objcopy */
extern void Play_UpdateMain(PlayState*);
extern void EnTest4_Init(Actor*, PlayState*);
extern void func_8083A98C(Actor*, PlayState*);           /* telescope update */
extern void func_8083BB4C(PlayState*, Player*);          /* water state, Deku drowning */
extern void BgCraceMovebg_ClosingDoor_Close(BgCraceMovebg*, PlayState*);
extern void func_80973D3C(ObjRoomtimer*, PlayState*);
extern void Interface_DrawTimers(PlayState*);
extern void Player_StartMode_Telescope(PlayState*, Player*);
#include "overlays/actors/ovl_En_Weather_Tag/z_en_weather_tag.h"
extern void EnWeatherTag_Update(Actor*, PlayState*);     /* moves the clock while the telescopes' help text (0x5E6) is open */

/* ---- text boxes: just enough to stop the clock like the real ones (z_message.c is not linked). Telescope views open a help text by themselves:
 * 0x5E6 in the two telescopes, 0x2A00 in the Curiosity Shop peephole. It is assumed to stay open until B, which only the text data can confirm. ---- */
void Message_StartTextbox(PlayState* play, u16 textId, Actor* a) { (void)a; play->msgCtx.currentTextId = textId; play->msgCtx.msgLength = 1; play->msgCtx.msgMode = MSGMODE_TEXT_DISPLAYING; }
#include "close_textbox.inc" /* the real Message_CloseTextbox */
void Message_Update(PlayState* play) { MessageContext* m = &play->msgCtx;
    if (m->msgMode == MSGMODE_TEXT_CLOSING && (m->stateTimer == 0 || --m->stateTimer == 0)) { m->msgMode = MSGMODE_NONE; m->currentTextId = 0; m->msgLength = 0; } }

/* ---- small real-shaped replacements ---- */
#include "z64transition.h"
/* transition overlays are linked in directly: make the game's relocation arithmetic come out as zero */
TransitionOverlayStatus TransitionOverlay_Load(TransitionOverlay* o) {
    o->loadInfo.addr = o->vramStart ? (void*)((uintptr_t)o->vramStart - 0x80000000u) : NULL; return 0; }

static PlayState P; static Player L; static EnTest4 T4; static BgCraceMovebg Door; static ObjRoomtimer RT; static EnWeatherTag WT;
static void wtIdle(EnWeatherTag* t, PlayState* p) { (void)t; (void)p; }
static CutsceneEntry CsE; static RegEditor Regs; RegEditor* gRegEditor = &Regs; static PlayerAgeProperties Age;
static GraphicsContext Gfx_; static Gfx OvlBuf[4096]; static u8 LifeBuf[64];
static OSTime Clock;
OSTime osGetTime(void) { return Clock; }
s32 FrameAdvance_Update(FrameAdvanceContext* c, Input* i) { return true; }
s16 CutsceneManager_GetCurrentCsId(void) { return CS_ID_NONE; }
CutsceneEntry* CutsceneManager_GetCutsceneEntry(s16 id) { return &CsE; }
void Environment_Update(PlayState* play, EnvironmentContext* e, LightContext* l, PauseContext* p, MessageContext* m,
                        GameOverContext* g, GraphicsContext* gfx) { Environment_UpdateTime(play, e, p, m, g); }

enum { SEC_NONE, SEC_TELESCOPE, SEC_DROWN, SEC_SHRINEDOOR, SEC_ROOMTIMER, SEC_MAX };
static const char* const secName[] = { "nothing", "telescope B press", "Deku Link sinks", "Deku Shrine door shuts", "room timer runs out" };
enum { FIRST_DAWN, FIRST_MIDNIGHT, FIRST_TIMER, FIRST_MAX };
static const char* const firstName[] = { "6:00 AM", "midnight of day 3", "moon-crash timer 0:00" };

static struct { int sec, secFrame, secDone, t4Alive, runTimer; } S;
static int dead(Actor* a) { return a->update == NULL && a->params == 0x7777; }
void Actor_Kill(Actor* a) { a->update = NULL; a->params = 0x7777; }

void Actor_UpdateAll(PlayState* play, ActorContext* ac) {
    static int frame; int cat;
    frame = play->gameplayFrames;
    for (cat = 0; cat < ACTORCAT_MAX; cat++) {
        if (L.stateFlags1 & sCategoryFreezeMasks[cat]) continue;
        if (cat == ACTORCAT_SWITCH && S.t4Alive) {
            T4.actionFunc(&T4, play);
            if (dead(&T4.actor)) S.t4Alive = 0;
        } else if (cat == ACTORCAT_BG && S.sec == SEC_SHRINEDOOR) {
            if (Door.actionFunc) Door.actionFunc(&Door, play);
        } else if (cat == ACTORCAT_PLAYER) {
            if (S.sec == SEC_TELESCOPE) func_8083A98C(&L.actor, play);
            if (S.sec == SEC_DROWN && frame == S.secFrame) func_8083BB4C(play, &L);
        } else if (cat == ACTORCAT_PROP && S.sec == SEC_TELESCOPE) {
            WT.actionFunc = wtIdle; EnWeatherTag_Update(&WT.actor, play);
        } else if (cat == ACTORCAT_PROP && S.sec == SEC_ROOMTIMER && !dead(&RT.actor)) {
            func_80973D3C(&RT, play);
        }
        if (play->haltAllActors) break;
    }
}

typedef struct { int first, day, csScene, ocarina, sec, scene, off, inverted; } Case;
typedef struct { int fired, ent, eff, day, time, resp, next, telopFlag, telop, frames, trig, designedEff; } Res;

static int designed(unsigned e) {
    unsigned s = (e & 0xFFFF) >> 9, sp = (e >> 4) & 0x1F, l = e & 0xF;
    return e <= 0xFFFF && s < NW_NUM_SCENES && nwSpawnCount[s] >= 0 && sp < (unsigned)nwSpawnCount[s] && l < nwLayerCount[s][sp];
}

/* frame on which the first event fires when nothing else happens, and the full run */
static void run(const Case* c, int secFrame, Res* r) {
    int f; static Input none;
    static int settling;
    if (c->first == FIRST_TIMER && !settling) { /* the timer code keeps static state: let every run start from the same one */
        Case w; Res t; memset(&w, 0, sizeof w); w.first = FIRST_TIMER; w.day = 1; w.scene = SCENE_00KEIKOKU; settling = 1; run(&w, -1, &t); settling = 0; }
    memset(&P, 0, sizeof P); memset(&L, 0, sizeof L); memset(&T4, 0, sizeof T4); memset(&Door, 0, sizeof Door); memset(&RT, 0, sizeof RT);
    memset(&gSaveContext, 0, sizeof gSaveContext); memset(&Regs, 0, sizeof Regs); memset(&S, 0, sizeof S); memset(r, 0, sizeof *r);
    r->trig = -1; Clock = 0; sEnvIsTimeStopped = 0;
    P.state.running = 1; P.state.framerateDivisor = 3; P.state.gfxCtx = &Gfx_; P.sceneId = c->scene;
    P.cameraPtrs[0] = &P.mainCamera; P.actorCtx.actorLists[ACTORCAT_PLAYER].first = &L.actor;
    P.interfaceCtx.parameterSegment = LifeBuf; P.view.fovy = 20.0f;
    L.ageProperties = &Age; Age.unk_2C = 20.0f; L.transformation = PLAYER_FORM_DEKU; L.actor.depthInWater = 30.0f;
    L.csAction = PLAYER_CSACTION_NONE; L.actor.world.pos.y = 100.0f;
    P.roomCtx.prevRoom.num = -1;
    if (c->sec == SEC_TELESCOPE) Player_StartMode_Telescope(&P, &L);
    R_TIME_SPEED = 3;
    gSaveContext.save.timeSpeedOffset = c->inverted ? -2 : 0;
    gSaveContext.nextCutsceneIndex = 0xFFEF; gSaveContext.save.day = c->day; gSaveContext.gameMode = GAMEMODE_NORMAL;
    gSaveContext.save.saveInfo.playerData.health = 0x30;
    gSaveContext.save.saveInfo.inventory.items[SLOT_OCARINA] = c->ocarina ? ITEM_OCARINA_OF_TIME : ITEM_NONE;
    gSaveContext.save.entrance = c->scene == SCENE_00KEIKOKU ? ENTRANCE(TERMINA_FIELD, 10) : c->scene == SCENE_20SICHITAI ? ENTRANCE(SOUTHERN_SWAMP_POISONED, 10) :
        c->scene == SCENE_30GYOSON ? ENTRANCE(GREAT_BAY_COAST, 11) : c->scene == SCENE_31MISAKI ? ENTRANCE(ZORA_CAPE, 6) : c->scene == SCENE_TORIDE ? ENTRANCE(PIRATES_FORTRESS_EXTERIOR, 0) :
        c->scene == SCENE_AYASHIISHOP ? ENTRANCE(CURIOSITY_SHOP, 3) : c->scene == SCENE_DANPEI ? ENTRANCE(DEKU_SHRINE, 0) : ENTRANCE(SOUTH_CLOCK_TOWN, 0);
    gSaveContext.respawn[RESPAWN_MODE_DOWN].entrance = gSaveContext.save.entrance & ~0x1F0;
    gSaveContext.respawn[RESPAWN_MODE_TOP].entrance = gSaveContext.save.entrance & ~0x1F0;
    gSaveContext.save.time = c->first == FIRST_DAWN ? CLOCK_TIME(6, 0) - 60 : c->first == FIRST_MIDNIGHT ? (u16)(CLOCK_TIME(0, 0) - 60) : CLOCK_TIME(3, 0);
    if (c->sec == SEC_TELESCOPE && c->first != FIRST_TIMER) gSaveContext.save.time -= 120; /* B is ignored for the first 20 frames of a view */
    T4.actor.csId = c->csScene ? 1 : CS_ID_NONE; CsE.additionalCsId = 2;
    nwT4IsLoaded = 0; EnTest4_Init(&T4.actor, &P); S.t4Alive = !dead(&T4.actor);
    P.state.running = 1;
    S.sec = c->sec; S.secFrame = secFrame;
    if (c->first == FIRST_TIMER) { /* one second left on the real timer */
        gSaveContext.timerStates[TIMER_ID_MOON_CRASH] = TIMER_STATE_COUNTING; gSaveContext.timerDirections[TIMER_ID_MOON_CRASH] = TIMER_COUNT_DOWN;
        gSaveContext.timerTimeLimits[TIMER_ID_MOON_CRASH] = SECONDS_TO_TIMER(c->sec == SEC_TELESCOPE ? 3 : 1); gSaveContext.timerCurTimes[TIMER_ID_MOON_CRASH] = SECONDS_TO_TIMER(c->sec == SEC_TELESCOPE ? 3 : 1);
    }
    gSaveContext.timerDirections[TIMER_ID_MINIGAME_2] = TIMER_COUNT_UP;
    RT.actor.params = 0; Door.actionFunc = BgCraceMovebg_ClosingDoor_Close; Door.doorHeight = secFrame > 0 ? secFrame : 1;
    for (f = 1; f < 400; f++) {
        Input in = none;
        if (c->sec == SEC_TELESCOPE && f == secFrame) in.press.button = in.cur.button = BTN_B;
        P.state.input[0] = in;
        Clock += OS_USEC_TO_CYCLES(50000);
        if (c->sec == SEC_ROOMTIMER) gSaveContext.timerStates[TIMER_ID_MINIGAME_2] = (f >= secFrame) ? TIMER_STATE_OFF : TIMER_STATE_COUNTING;
        Play_UpdateMain(&P);
        if (r->trig < 0 && P.transitionTrigger != TRANS_TRIGGER_OFF) r->trig = f;
        if (!P.state.running) break;
        if (c->first == FIRST_TIMER) {
            Gfx_.overlay.p = OvlBuf; Gfx_.overlay.d = OvlBuf + ARRAY_COUNT(OvlBuf);
            Interface_DrawTimers(&P);
            if (r->trig < 0 && P.transitionTrigger != TRANS_TRIGGER_OFF) r->trig = f + 1;
        }
    }
    r->frames = f; r->fired = !P.state.running;
    r->ent = gSaveContext.save.entrance; r->day = gSaveContext.save.day; r->time = gSaveContext.save.time; r->resp = gSaveContext.respawnFlag;
    r->next = gSaveContext.nextCutsceneIndex; r->telopFlag = CHECK_EVENTINF(EVENTINF_TRIGGER_DAYTELOP) != 0;
    if (r->fired) { nwEff = -1; nwTelop = 0; nwPlayInitEntrance(&P); r->telop = nwTelop; r->eff = nwEff; r->designedEff = nwEff >= 0 && designed(nwEff); }
}

static const struct { int sec, scene; } secs[] = {
    { SEC_NONE, SCENE_00KEIKOKU }, { SEC_TELESCOPE, SCENE_00KEIKOKU }, { SEC_TELESCOPE, SCENE_AYASHIISHOP }, { SEC_TELESCOPE, SCENE_TORIDE },
    { SEC_DROWN, SCENE_20SICHITAI }, { SEC_DROWN, SCENE_30GYOSON }, { SEC_DROWN, SCENE_31MISAKI }, { SEC_DROWN, SCENE_TORIDE },
    { SEC_SHRINEDOOR, SCENE_DANPEI }, { SEC_ROOMTIMER, SCENE_CLOCKTOWER } };

/* ---- clocks and the owl save: hot spring water (real Interface_StartBottleTimer / Interface_UpdateBottleTimers) and the
 * rooftop moon timer.  "Owl save + reset + load" = copy the 0x3CA0 saved bytes, zero the save context and the console clock
 * (osInitialize starts it at 0), put the bytes back; FileSelect_LoadGame then switches every timerStates[] entry off. ---- */
extern void Interface_StartBottleTimer(s16 seconds, s16 timerId);
extern void Interface_UpdateBottleTimers(PlayState*);
extern void Interface_StartTimer(s16 timerId, s16 seconds);
static int histories;
static u8 owlBytes[0x3CA0];
static void freshPlay(void) {
    memset(&P, 0, sizeof P); memset(&L, 0, sizeof L); L.csAction = PLAYER_CSACTION_NONE; P.state.running = 1; P.state.framerateDivisor = 3; P.state.gfxCtx = &Gfx_;
    P.actorCtx.actorLists[ACTORCAT_PLAYER].first = &L.actor; P.interfaceCtx.parameterSegment = LifeBuf; P.csCtx.state = CS_STATE_IDLE;
}
static void tick(int frames) { while (frames-- > 0) { Clock += OS_USEC_TO_CYCLES(50000); Interface_UpdateBottleTimers(&P); if (gSaveContext.bottleTimerStates[0] == BOTTLE_TIMER_STATE_OFF) break; } }
static int waterLife(int scoopAt, int saveAfter, int loadAt) { /* seconds; loadAt < 0: never saved. returns seconds of hot water after the load (or after the save moment) */
    int f; histories++;
    memset(&gSaveContext, 0, sizeof gSaveContext); memset(&Regs, 0, sizeof Regs); freshPlay();
    Clock = OS_USEC_TO_CYCLES((u64)scoopAt * 1000000);
    gSaveContext.save.saveInfo.inventory.items[SLOT_BOTTLE_1] = ITEM_HOT_SPRING_WATER;
    Interface_UpdateBottleTimers(&P); Interface_StartBottleTimer(60, 0);
    tick(saveAfter * 20);
    if (loadAt >= 0) {
        memcpy(owlBytes, &gSaveContext, sizeof owlBytes); memset(&gSaveContext, 0, sizeof gSaveContext); memcpy(&gSaveContext, owlBytes, sizeof owlBytes);
        Clock = OS_USEC_TO_CYCLES((u64)loadAt * 1000000); freshPlay();
    }
    for (f = 0; f < 20 * 200; f++) { tick(1); if (gSaveContext.bottleTimerStates[0] == BOTTLE_TIMER_STATE_OFF) break; }
    return f / 20;
}
static void expClocks(void) {
    int a, d, l;
    printf("CLOCK hot spring water, never saved: scooped at 100 s, looked at after 30 s: %d s left\n", waterLife(100, 30, -1));
    for (a = 60; a <= 600; a += 180) for (d = 10; d <= 50; d += 20) for (l = 20; l <= 620; l += 50)
        printf("CLOCK water scooped %d s after power-on, owl save %d s later, file loaded %d s after the next power-on: hot for %d s more (never saved: %d)\n", a, d, l, waterLife(a, d, l), 60 - d);
    /* rooftop timer */
    memset(&gSaveContext, 0, sizeof gSaveContext); freshPlay(); Clock = OS_USEC_TO_CYCLES(1000000);
    Interface_StartTimer(TIMER_ID_MOON_CRASH, 300);
    printf("CLOCK rooftop timer started: state %d at SaveContext+0x%X; owl save copies only the first 0x3CA0 bytes, so it is not saved, and FileSelect_LoadGame sets every timer state to 0\n",
           gSaveContext.timerStates[TIMER_ID_MOON_CRASH], (int)((u8*)&gSaveContext.timerStates[TIMER_ID_MOON_CRASH] - (u8*)&gSaveContext));
}

/* ---- dying: real GameOver_Update (z_game_over.c), real Play_UpdateMain / Play_UpdateTransition / func_80169F78.  Does it ever ask
 * "continue?" or go to the title?  Mine: the one line of z_player.c:10685-10686 that moves the state on when Link has hit the ground. ---- */
extern void Play_Init(GameState*); extern void TitleSetup_Init(GameState*);
static void expDeath(void) {
    static const struct { const char* n; int scene, entrance; } w[] = { { "the moon", SCENE_SOUGEN, ENTRANCE(THE_MOON, 0) }, { "Majora's Lair", SCENE_LAST_BS, ENTRANCE(MAJORAS_LAIR, 0) },
        { "the Deku trial", SCENE_LAST_DEKU, ENTRANCE(MOON_DEKU_TRIAL, 0) }, { "South Clock Town", SCENE_CLOCKTOWER, ENTRANCE(SOUTH_CLOCK_TOWN, 0) } };
    int i, f, special;
    for (i = 0; i < ARRAY_COUNT(w); i++) for (special = 0; special < 2; special++) {
        int maxPause = 0, given = 0, k; histories++;
        memset(&gSaveContext, 0, sizeof gSaveContext); memset(&Regs, 0, sizeof Regs); memset(&S, 0, sizeof S); freshPlay(); nwT4IsLoaded = 0;
        P.cameraPtrs[0] = &P.mainCamera; P.view.fovy = 20.0f; P.roomCtx.prevRoom.num = -1; L.ageProperties = &Age; P.sceneId = w[i].scene;
        gSaveContext.nextCutsceneIndex = 0xFFEF; gSaveContext.save.day = 3; gSaveContext.gameMode = GAMEMODE_NORMAL; gSaveContext.save.entrance = w[i].entrance; gSaveContext.save.time = CLOCK_TIME(3, 0);
        gSaveContext.respawn[RESPAWN_MODE_TOP].entrance = gSaveContext.respawn[RESPAWN_MODE_DOWN].entrance = w[i].entrance;
        gSaveContext.respawnFlag = special ? -7 : 0;
        gSaveContext.masksGivenOnMoon[0] = gSaveContext.masksGivenOnMoon[1] = 0xFF; gSaveContext.masksGivenOnMoon[2] = 0x0F;
        P.gameOverCtx.state = GAMEOVER_DEATH_START;
        for (f = 1; f < 2000 && P.state.running; f++) {
            Clock += OS_USEC_TO_CYCLES(50000); Play_UpdateMain(&P);
            if (P.gameOverCtx.state == GAMEOVER_DEATH_WAIT_GROUND) P.gameOverCtx.state = GAMEOVER_DEATH_FADE_OUT;
            if (P.pauseCtx.state > maxPause) maxPause = P.pauseCtx.state;
        }
        for (k = 0; k < 24; k++) if (gSaveContext.masksGivenOnMoon[k / 8] & (1 << (k % 8))) given++;
        printf("DEATH in %s: scene ends after %d frames, next game state %s, entrance %04X, respawnFlag %d, health %d, highest pause-menu state seen %d (the question is state %d), masks given still %d\n", w[i].n, f - 1,
               P.state.running ? "none" : (void*)P.state.init == (void*)Play_Init ? "Play_Init (same place again)" : (void*)P.state.init == (void*)TitleSetup_Init ? "TITLE" : "other", (unsigned)(u16)gSaveContext.save.entrance, gSaveContext.respawnFlag, gSaveContext.save.saveInfo.playerData.health, maxPause, PAUSE_STATE_GAMEOVER_CONTINUE_PROMPT, given);
    }
}

int main(int argc, char** argv) {
    if (argc > 1 && !strcmp(argv[1], "-d")) { expDeath(); printf("SUMMARY death_histories=%d\n", histories); return 0; }
    if (argc > 1 && !strcmp(argv[1], "-c")) { expClocks(); printf("SUMMARY clock_histories=%d\n", histories); return 0; }
    return raceMain(argc, argv);
}

static int raceMain(int argc, char** argv) {
    int first, day, cs, oc, s, off, inv, n = 0; Res r, base; Case c;
    int verbose = argc > 1 && !strcmp(argv[1], "-v");
    for (first = 0; first < FIRST_MAX; first++) for (day = 1; day <= 4; day++) for (cs = 0; cs < 2; cs++) for (oc = 0; oc < 2; oc++) for (inv = 0; inv < 2; inv++)
        for (s = 0; s < (int)ARRAY_COUNT(secs); s++) {
            int lo = 999, hi = -999, prevEnt = -2, prevEff = 0, prevDay = 0, prevResp = 0, prevTelop = 0, prevT = 0, o0 = 0;
            if (first == FIRST_TIMER && secs[s].sec == SEC_TELESCOPE) continue; /* that timer only runs on the rooftop, which has no telescope */
            c.first = first; c.day = day; c.csScene = cs; c.ocarina = oc; c.inverted = inv; c.sec = SEC_NONE; c.scene = secs[s].scene; c.off = 0;
            /* same scene, first event alone: when does its transition start and where does it lead? */
            run(&c, -1, &base); n++;
            if (secs[s].sec == SEC_NONE) {
                if (base.trig >= 0) printf("BASE %s day%d cs%d oc%d inv%d: starts frame %d, scene leaves on frame %d -> entrance %04X, Play_Init uses %04X (%s) day %d time %04X respawnFlag %d daytelop %d\n", firstName[first], day, cs, oc, inv,
                    base.trig, base.frames, base.ent, base.eff & 0xFFFF, base.designedEff ? "designed" : base.eff < 0 ? "(day card)" : "UNDESIGNED", base.day, base.time, base.resp, base.telop);
                continue;
            }
            c.sec = secs[s].sec;
            { int t0; Case c0 = c; Res b2; c0.sec = secs[s].sec; run(&c0, 5000, &b2); n++; t0 = b2.trig; /* telescope flag can change the first event */
              if (t0 < 0) t0 = 40;
              for (off = -12; off <= 45; off++) {
                int same;
                if (t0 + off < 1) continue;
                c.off = off; run(&c, t0 + off, &r); n++;
                if (verbose) printf("  %s d%d cs%d oc%d inv%d | %s sc%02X off %d: fired %d ent %04X eff %04X day %d resp %d next %04X telop %d/%d frames %d\n", firstName[first], day, cs, oc, inv, secName[c.sec], c.scene, off, r.fired, r.ent, r.eff & 0xFFFF, r.day, r.resp, r.next, r.telopFlag, r.telop, r.frames);
                same = r.ent == prevEnt && r.eff == prevEff && r.day == prevDay && r.resp == prevResp && r.telop == prevTelop && r.telopFlag == prevT;
                if (!same) {
                    if (prevEnt != -2) printf("PAIR %s day%d cs%d oc%d inv%d + %s in scene %02X, offsets %d..%d: entrance %04X -> %04X %s day %d respawnFlag %d dayTelopFlag %d dayTelop %d\n", firstName[first], day, cs, oc, inv, secName[c.sec], c.scene, o0, off - 1, prevEnt, prevEff & 0xFFFF,
                        prevEff >= 0 && designed(prevEff) ? "designed" : prevEff < 0 ? "(day card)" : "UNDESIGNED", prevDay, prevResp, prevT, prevTelop);
                    o0 = off; prevEnt = r.ent; prevEff = r.eff; prevDay = r.day; prevResp = r.resp; prevTelop = r.telop; prevT = r.telopFlag;
                }
              }
              printf("PAIR %s day%d cs%d oc%d inv%d + %s in scene %02X, offsets %d..%d: entrance %04X -> %04X %s day %d respawnFlag %d dayTelopFlag %d dayTelop %d\n", firstName[first], day, cs, oc, inv, secName[c.sec], c.scene, o0, 45, prevEnt, prevEff & 0xFFFF,
                        prevEff >= 0 && designed(prevEff) ? "designed" : prevEff < 0 ? "(day card)" : "UNDESIGNED", prevDay, prevResp, prevT, prevTelop);
            }
        }
    printf("SUMMARY simulated_histories=%d\n", n);
    return 0;
}
