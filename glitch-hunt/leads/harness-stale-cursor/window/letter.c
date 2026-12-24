/* Runs the game's REAL message scripts through the REAL script engine (z_msgevent.c), with the real Link:
 *   Postman at his counter  z_en_pm.c D_80AFB658      Madame Aroma at the Milk Bar  z_en_al.c D_80BDFDF8
 * The two script tables are extracted verbatim at build time. GLUE: the camera/animation callback just says "ready",
 * the text box always has A pressed, and Link presses C-left at every "show me an item" prompt. */
#define main window_main
#include "window.c"
#undef main
#include "z64msgevent.h"
extern MsgScript D_80AFB658[]; extern MsgScript D_80BDFDF8[];
void Message_CloseTextbox(PlayState* p) { p->msgCtx.msgMode = MSGMODE_TEXT_CLOSING; p->msgCtx.stateTimer = 2; sBox = 3; }
static s32 Ready(Actor* a, PlayState* p) { return true; }
static void talk(const char* title, MsgScript* script, int invLetter, int cItem, int cSlot) {
    Actor* npc; s32 pos = 0; int f, done = 0, gi = 0, asked = 0;
    setup(PLAYER_FORM_HUMAN); CutsceneManager_Init(play, sCs, 2);
    INV[SLOT_OCARINA] = ITEM_OCARINA_OF_TIME; if (invLetter) INV[SLOT_TRADE_KEY_MAMA] = ITEM_LETTER_MAMA;
    EQ.buttonItems[0][1] = cItem; EQ.cButtonSlots[0][1] = cSlot;
    npc = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_TRT, 0, 0, 0, 0, 0, 0, 0); ((EnTrt*)npc)->actionFunc = (void*)NoInit;
    for (f = 0; f < 4; f++) step(0, 0);
    link_->talkActor = npc; link_->actor.flags |= ACTOR_FLAG_TALK; Player_SetupTalk(play, link_); sBox = 0; sAdvance = 1;
    for (f = 0; f < 200 && !done; f++) {
        int prompt = (sBox == 1 && play->msgCtx.currentTextId == 0xFF) || sBox == 4;
        if (prompt) { sBox = 4; asked = 1; }
        if (link_->getItemId > 0 && sBox == 1) Message_CloseTextbox(play); /* the script has reached its item offer: close Link's own text box, as A would */
        step(0, 0); if (prompt) CONTROLLER1(&play->state)->press.button = BTN_CLEFT;
        if (link_->getItemId > 0 && npc->parent == &link_->actor) gi = link_->getItemId; /* Link has accepted it */
        done = MsgEvent_RunScript(npc, play, script, (MsgScriptCallback)Ready, &pos);
    }
    host_printf("%-58s asks for an item=%d | item given to Link=%s | slot 11=0x%02X C-left=0x%02X/slot%d | postman has the letter (86_01)=%d | Aroma: delivered (57_04, 57_08)=%d,%d | frames %d%s\n", title, asked,
                gi == GI_CHATEAU_BOTTLE ? "CHATEAU BOTTLE" : gi ? "other" : "none", INV[SLOT_TRADE_KEY_MAMA], EQ.buttonItems[0][1], EQ.cButtonSlots[0][1] == 0xFF ? -1 : EQ.cButtonSlots[0][1],
                CHECK_WEEKEVENTREG(WEEKEVENTREG_86_01) != 0, CHECK_WEEKEVENTREG(WEEKEVENTREG_57_04) != 0, CHECK_WEEKEVENTREG(WEEKEVENTREG_57_08) != 0, f, f >= 200 ? " (still in the 'wrong item' question, as expected for the control)" : "");
}
int main(void) {
    talk("Postman, real letter (slot 11, C-left)", D_80AFB658, 1, ITEM_LETTER_MAMA, SLOT_TRADE_KEY_MAMA);
    talk("Postman, phantom letter (C-left only, slot 0)", D_80AFB658, 0, ITEM_LETTER_MAMA, SLOT_OCARINA);
    talk("Madame Aroma, real letter", D_80BDFDF8, 1, ITEM_LETTER_MAMA, SLOT_TRADE_KEY_MAMA);
    talk("Madame Aroma, phantom letter (C-left only, slot 0)", D_80BDFDF8, 0, ITEM_LETTER_MAMA, SLOT_OCARINA);
    talk("Madame Aroma, Ocarina shown instead (control)", D_80BDFDF8, 0, ITEM_OCARINA_OF_TIME, SLOT_OCARINA);
    return 0;
}
