/* Harness B-cross: things that pass from one save file to another, through the game's own code.
 * Real code linked whole: z_sram_NES.c (func_801457CC = the file-select scan, Sram_InitSave, Sram_OpenSave, owl/song-of-time saves),
 * z_common_data.c, z_inventory.c, z_parameter.c (Interface_Update, Rupees_ChangeBy, Item_Give), z_opening.c (title set-up), z_en_js.c (moon children);
 * FileSelect_LoadGame is cut out of z_file_choose_NES.c at build time.
 * Mine: the flash chip, the text box and get-item answers, and the order of events. Not run: the title demo's Play_Init, the drawing, kaleido. */
#define main nw_b_sram_main
#define Inventory_DeleteItem nwrestated_Inventory_DeleteItem
#include "b_sram.c"
#undef Inventory_DeleteItem
#undef main
#define MOONCHILD_LIMB_MAX 1 /* asset constant; same stand-in value as tools/build_tu.py uses for z_en_js.c */
#include "overlays/actors/ovl_En_Js/z_en_js.h"
#include "overlays/gamestates/ovl_opening/z_opening.h"
extern void nwreal_Interface_Update(PlayState*);
extern void TitleSetup_Init(GameState*); extern void TitleSetup_Main(GameState*);
extern s32 func_80968E38(s32); extern s32 func_809692A8(s32); extern s32 EnJs_GetRemainingMasks(void); extern void EnJs_TakeMask(s32, s32);
extern void EnJs_Init(Actor*, PlayState*); extern void func_8096A6F4(EnJs*, PlayState*); extern void EnJs_Destroy(Actor*, PlayState*);

static RegEditor Regs; RegEditor* gRegEditor = &Regs; /* the debug register table, all zero */
/* ---- small answers the actor needs ---- */
static int talkNow, killed; static int texts[64], nTexts; static int gotItem = -1; static u8 linkBuf[sizeof(Player) + 64] __attribute__((aligned(16)));
s32 Actor_TalkOfferAccepted(Actor* a, GameState* g) { if (talkNow) { talkNow = 0; return 1; } return 0; }
s32 Actor_OfferTalk(Actor* a, PlayState* p, f32 r) { return 0; }
s32 Actor_OfferTalkExchange(Actor* a, PlayState* p, f32 xz, f32 y, PlayerItemAction ia) { talkNow = 1; return 1; }
static void say(PlayState* p, int id) { if (nTexts < 64) texts[nTexts++] = id; p->msgCtx.currentTextId = id; }
void Message_StartTextbox(PlayState* p, u16 id, Actor* a) { say(p, id); }
void Message_ContinueTextbox(PlayState* p, u16 id) { say(p, id); }
void Message_CloseTextbox(PlayState* p) { }
bool Message_ShouldAdvance(PlayState* p) { return 1; }
u8 Message_GetState(MessageContext* m) { return m->currentTextId == 0x21FC || m->currentTextId == 0x21FE || m->currentTextId == 0x2203 ? TEXT_STATE_CHOICE : TEXT_STATE_EVENT; }
s32 Actor_HasParent(Actor* a, PlayState* p) { return a->parent != NULL; }
s32 Actor_OfferGetItem(Actor* a, PlayState* p, GetItemId gi, f32 xz, f32 y) { gotItem = gi; a->parent = (Actor*)linkBuf; return 1; }
void Actor_Kill(Actor* a) { killed = 1; }
s32 SkelAnime_Update(SkelAnime* s) { return 1; }

/* ---- game steps ---- */
static void startPlay(void) { memset(linkBuf, 0, sizeof(linkBuf)); play->actorCtx.actorLists[ACTORCAT_PLAYER].first = (Actor*)linkBuf; play->state.framerateDivisor = 3; }
static int frames(int n) { int f; for (f = 0; f < n && gSaveContext.rupeeAccumulator != 0; f++) nwreal_Interface_Update(play); return f; }
static TitleSetupState title;
static void backToTitle(void) { memset(&title, 0, sizeof(title)); TitleSetup_Init(&title.state); TitleSetup_Main(&title.state); }
#define RUPEES gSaveContext.save.saveInfo.playerData.rupees
enum { NEW_FILE, SOT_SAVE, OWL_SAVE, FIRST_CYCLE_SAVE };
static const char* kinds[] = { "a new file made now", "a file with a Song of Time save", "a file with its own owl save", "a first-cycle file (saved on entering Clock Town)" };
static int nRuns;
/* Owner gains `gain` rupees, `wait` frames pass, owl save; back to file select (reset or not); target is opened. */
static void rupeeStory(int owner, int kind, int ownRupees, int gain, int wait, int wallet, int targetRupees, int targetWallet, int reset, int repeat) {
    int target = 1 - owner, left, r, f; nRuns++;
    memset(nwFlash, 0, sizeof(nwFlash)); opPowerCycle(); opFileSelectInit(); opNewFile(owner);
    if (kind != NEW_FILE) {
        opNewFile(target); opFileSelectInit(); opLoad(target); startPlay(); Inventory_ChangeUpgrade(UPG_WALLET, targetWallet); RUPEES = targetRupees; opFirstCycleSave();
        if (kind != FIRST_CYCLE_SAVE) opSongOfTime();
        if (kind == OWL_SAVE) { gSaveContext.save.day = 1; RUPEES = targetRupees; opOwlSave(4); }
    }
    opPowerCycle(); opFileSelectInit(); opLoad(owner); startPlay(); opFirstCycleSave(); Inventory_ChangeUpgrade(UPG_WALLET, wallet); RUPEES = ownRupees;
    Rupees_ChangeBy(gain); for (f = 0; f < wait; f++) nwreal_Interface_Update(play);
    left = gSaveContext.rupeeAccumulator; r = RUPEES;
    opOwlSave(4);
    printf("RUPEES file %d: %d rupees, gets %+d, owl save %d frames later (it holds %d, still to count %+d). %s. Then %s in slot %d:", owner + 1, ownRupees, gain, wait, r, left, reset ? "Console reset" : "Back to the title, no reset", kinds[kind], target + 1);
    for (r = 0; r < repeat; r++) {
        if (reset) opPowerCycle(); else backToTitle();
        opFileSelectInit(); if (kind == NEW_FILE && r == 0) opNewFile(target);
        opLoad(target); startPlay(); left = gSaveContext.rupeeAccumulator; f = RUPEES;
        printf(" loads with %d rupees and %+d to count", f, left); f = frames(5000); printf(" -> %d rupees after %d frames;", (int)RUPEES, f);
    }
    printf("\n");
}
static void expRupees(void) {
    int k, reset; static const int kindsToRun[] = { NEW_FILE, SOT_SAVE, OWL_SAVE, FIRST_CYCLE_SAVE };
    for (reset = 0; reset < 2; reset++) for (k = 0; k < 4; k++) {
        rupeeStory(1, kindsToRun[k], 0, 200, 60, 1, kindsToRun[k] == SOT_SAVE ? 0 : 20, kindsToRun[k] == NEW_FILE ? 0 : 1, reset, 2);
        rupeeStory(0, kindsToRun[k], 0, 200, 60, 1, kindsToRun[k] == SOT_SAVE ? 0 : 20, kindsToRun[k] == NEW_FILE ? 0 : 1, reset, 2);
    }
    rupeeStory(1, NEW_FILE, 0, 500, 100, 2, 0, 0, 0, 1); rupeeStory(1, SOT_SAVE, 0, 500, 100, 2, 0, 2, 1, 3);
    rupeeStory(1, NEW_FILE, 180, 200, 60, 1, 0, 0, 0, 1); /* the owner's wallet fills up: the counter is thrown away */
    rupeeStory(1, NEW_FILE, 200, -200, 5, 1, 0, 0, 0, 1); rupeeStory(1, SOT_SAVE, 200, -200, 5, 1, 0, 1, 0, 1); rupeeStory(1, FIRST_CYCLE_SAVE, 200, -200, 5, 1, 90, 1, 0, 1);
    rupeeStory(1, FIRST_CYCLE_SAVE, 200, -40, 5, 1, 90, 1, 0, 1); rupeeStory(1, OWL_SAVE, 200, -200, 5, 1, 90, 1, 0, 1);
    /* money loop: open file 1, let it count, bank it (z_en_ginko_man.c:384-386 restated), Song of Time, reset */
    { int i; memset(nwFlash, 0, sizeof(nwFlash)); opPowerCycle(); opFileSelectInit(); opNewFile(0); opNewFile(1); opFileSelectInit(); opLoad(0); opFirstCycleSave(); Inventory_ChangeUpgrade(UPG_WALLET, 1); opSongOfTime();
      opPowerCycle(); opFileSelectInit(); opLoad(1); startPlay(); opFirstCycleSave(); Inventory_ChangeUpgrade(UPG_WALLET, 2); Rupees_ChangeBy(500); for (i = 0; i < 100; i++) nwreal_Interface_Update(play); opOwlSave(4);
      printf("LOOP file 2 owl save holds %+d uncounted; bank of file 1 after each round (load, count, deposit all, Song of Time, reset):", gSaveContext.rupeeAccumulator);
      for (i = 0; i < 5; i++) { opPowerCycle(); opFileSelectInit(); opLoad(0); startPlay(); frames(5000); HS_SET_BANK_RUPEES(HS_GET_BANK_RUPEES() + RUPEES); RUPEES = 0; opSongOfTime(); printf(" %d", (int)HS_GET_BANK_RUPEES()); }
      opPowerCycle(); opFileSelectInit(); opLoad(1); startPlay(); printf("; file 2 itself then loads with %d rupees and %+d to count", (int)RUPEES, gSaveContext.rupeeAccumulator);
      opPowerCycle(); opFileSelectInit(); opLoad(0); printf("; after file 2 was opened, file 1 gets %+d\n", gSaveContext.rupeeAccumulator); nRuns += 7; }
}

/* ---- the moon ---- */
static EnJs js;
static void majoraChild(void) {
    int f, given = 0; nTexts = 0; gotItem = -1; killed = 0; memset(&js, 0, sizeof(js)); js.csIdIndex = -1; js.actor.params = 0; js.actionFunc = func_8096A6F4;
    printf("given %d, still to give %d; Majora child, human Link:", (int)func_80968E38(0), (int)EnJs_GetRemainingMasks());
    talkNow = 1;
    for (f = 0; f < 60 && !(nTexts && (texts[nTexts - 1] == 0x2201 || texts[nTexts - 1] == 0x220A)); f++) {
        js.actionFunc(&js, play);
        if (gotItem >= 0 && !given) { given = 1; Item_Give(play, ITEM_MASK_FIERCE_DEITY); } /* what the player's get-item code calls */
    }
    printf(" text"); for (f = 0; f < nTexts; f++) printf(" %04X", texts[f]);
    if (gotItem >= 0) printf(" -> get-item 0x%X = %s, in the inventory: %s", gotItem, gotItem == GI_MASK_FIERCE_DEITY ? "Fierce Deity's Mask" : "?", INV_CONTENT(ITEM_MASK_FIERCE_DEITY) == ITEM_MASK_FIERCE_DEITY ? "yes" : "no");
    else printf(" -> no mask");
    printf("; children already paid:"); for (f = 1; f <= 8; f++) if (func_809692A8(f)) printf(" %d", f); printf("\n"); nRuns++;
}
static void giveMasks(int upTo) { int c, k, n, i = 0; for (c = 1; c <= 8; c++) for (n = c <= 4 ? c : c - 4, k = 0; k < n; k++, i++) if (i < upTo) EnJs_TakeMask(PLAYER_IA_MASK_MIN + i, c); }
static void moonStory(int given, int kind, int how) { /* how: 0 = die, choose No, straight to the title; 1 = console reset; 2 = no reset, but the second file plays the Song of Time; 3 = no reset, the second file dies and continues */
    static const char* hows[] = { "title without reset", "console reset", "title without reset, then file B plays the Song of Time", "title without reset, file B owl-saves and is loaded again" }; int i;
    memset(nwFlash, 0, sizeof(nwFlash)); opPowerCycle(); opFileSelectInit(); opNewFile(0); opNewFile(1);
    opFileSelectInit(); opLoad(1); opFirstCycleSave(); opSongOfTime(); if (kind == OWL_SAVE) { gSaveContext.save.day = 3; opOwlSave(4); }
    opPowerCycle(); opFileSelectInit(); opLoad(0); startPlay(); opFirstCycleSave(); for (i = ITEM_MASK_DEKU; i <= ITEM_MASK_GIANT; i++) if (i != ITEM_MASK_FIERCE_DEITY) INV_CONTENT(i) = i; opSongOfTime();
    giveMasks(given); if (how == 0 && kind == SOT_SAVE) { printf("MOON file A after giving %d masks: ", given); majoraChild(); }
    if (how == 1) opPowerCycle(); else backToTitle();      /* z_kaleido_scope_NES.c:3421-3423: "No" goes straight to TitleSetup_Init */
    opFileSelectInit(); opLoad(1); startPlay();
    if (how == 2) { opSongOfTime(); startPlay(); }
    if (how == 3) { gSaveContext.save.day = 3; opOwlSave(4); backToTitle(); opFileSelectInit(); opLoad(1); startPlay(); }
    gSaveContext.save.playerForm = PLAYER_FORM_HUMAN;
    printf("MOON %d masks given in file A, %s, file B (%s, owns 0 masks): ", given, hows[how], kind == OWL_SAVE ? "owl save on day 3" : "Song of Time save"); majoraChild();
    if (gotItem >= 0 && how == 0) { opSongOfTime(); printf("MOON   file B then plays the Song of Time: Fierce Deity's Mask still owned %s, 'take it back' flag (week event 84/0x20) %s, given count %d;", INV_CONTENT(ITEM_MASK_FIERCE_DEITY) == ITEM_MASK_FIERCE_DEITY ? "yes" : "no", CHECK_WEEKEVENTREG(WEEKEVENTREG_84_20) ? "set" : "clear", (int)func_80968E38(0));
        opPowerCycle(); opFileSelectInit(); opLoad(1); printf(" after reset and load: owned %s\n", INV_CONTENT(ITEM_MASK_FIERCE_DEITY) == ITEM_MASK_FIERCE_DEITY ? "yes" : "no"); }
}
/* file B finishes the game with the mask: the real ending save (Sram_SaveSpecialNewDay), reset, load */
static void expEnding(void) {
    moonStory(20, OWL_SAVE, 0); /* leaves file B loaded after a song of time; redo up to the mask and end the game instead */
    memset(nwFlash, 0, sizeof(nwFlash)); opPowerCycle(); opFileSelectInit(); opNewFile(0); opNewFile(1); opFileSelectInit(); opLoad(1); opFirstCycleSave(); opSongOfTime(); gSaveContext.save.day = 3; opOwlSave(4);
    opFileSelectInit(); opLoad(0); startPlay(); opFirstCycleSave(); opSongOfTime(); giveMasks(20); backToTitle(); opFileSelectInit(); opLoad(1); startPlay();
    printf("MOON file B again: "); majoraChild(); Sram_SaveSpecialNewDay(play); opPowerCycle(); opFileSelectInit(); opLoad(1);
    printf("MOON   file B finishes the game (ending save), reset, load: Fierce Deity's Mask owned %s, masks given %d\n", INV_CONTENT(ITEM_MASK_FIERCE_DEITY) == ITEM_MASK_FIERCE_DEITY ? "yes" : "no", (int)func_80968E38(0));
}
/* what every other flash-carried field holds in file 1 after file 2's owl save */
static void expOtherFields(int reset) {
    int k, i; static SaveContext owl;
    memset(nwFlash, 0, sizeof(nwFlash)); opPowerCycle(); opFileSelectInit(); opNewFile(0); opNewFile(1); opFileSelectInit(); opLoad(0); opFirstCycleSave(); opSongOfTime();
    opPowerCycle(); opFileSelectInit(); opLoad(1); startPlay(); opFirstCycleSave();
    for (k = 0; k < (int)ARRAY_COUNT(sFields); k++) if (sFields[k].off >= (int)sizeof(Save) && sFields[k].off != offsetof(SaveContext, cycleSceneFlags)) for (i = 0; i < sFields[k].size; i++) ((u8*)&gSaveContext)[sFields[k].off + i] = 1 + nwRand() % 255;
    opOwlSave(4); memcpy(&owl, &gSaveContext, sizeof(owl));
    if (reset) opPowerCycle(); else backToTitle();
    opFileSelectInit(); opLoad(0);
    printf("LEAK file 2 owl save -> file 1 (Song of Time save), %s:", reset ? "console reset" : "title without reset (the title demo itself is not run here)");
    for (k = 0; k < (int)ARRAY_COUNT(sFields); k++) if (sFields[k].off >= (int)sizeof(Save) && sFields[k].off != offsetof(SaveContext, cycleSceneFlags) && !memcmp((u8*)&owl + sFields[k].off, (u8*)&gSaveContext + sFields[k].off, sFields[k].size)) printf(" %s(0x%X,%d)", sFields[k].n, sFields[k].off, sFields[k].size);
    printf("\n"); nRuns++;
}
/* how long after the money the save may come: 200 and 500 rupees, empty wallet, save after 0..500 frames */
static void expWindow(void) {
    static const int gains[] = { 50, 100, 200, 500 }; int g, w; 
    for (g = 0; g < 4; g++) { printf("WINDOW gain %d, empty wallet:", gains[g]); for (w = 0; w <= 500; w += 20) { int i;
        memset(nwFlash, 0, sizeof(nwFlash)); opPowerCycle(); opFileSelectInit(); opNewFile(1); opFileSelectInit(); opLoad(1); startPlay(); opFirstCycleSave(); Inventory_ChangeUpgrade(UPG_WALLET, 2); RUPEES = 0;
        Rupees_ChangeBy(gains[g]); for (i = 0; i < w; i++) nwreal_Interface_Update(play);
        opOwlSave(4); opPowerCycle(); opFileSelectInit(); opNewFile(0); opLoad(0); startPlay(); frames(5000); nRuns++;
        printf(" %d:%d", w, (int)RUPEES); if (RUPEES == 0) break; } printf("  (frames waited:rupees the new file 1 gets)\n"); }
}
int main(void) {
    play = calloc(1, sizeof(*play)); fs = calloc(1, sizeof(*fs)); nwFsTha = &fs->state.tha;
    expRupees();
    { int h, g; static const int gs[] = { 20, 19, 10, 1 }; for (h = 0; h < 4; h++) { moonStory(20, SOT_SAVE, h); moonStory(20, OWL_SAVE, h); } for (g = 1; g < 4; g++) moonStory(gs[g], SOT_SAVE, 0); }
    expEnding(); expOtherFields(1); expOtherFields(0); expWindow();
    printf("SUMMARY cross-file runs=%d\n", nRuns);
    return 0;
}
