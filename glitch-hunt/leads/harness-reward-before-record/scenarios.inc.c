/* the scenarios; everything they call is in twice.c */
#define T_NONE { 0, 0, 0, 0 }
#define T_OCARINA { BTN_CDOWN, 4, 0, 0 }
static const char* yn(int b) { return b ? "SET" : "not set"; }
static void state(const char* what) {
    int i, b = 0; for (i = SLOT_BOTTLE_1; i <= SLOT_BOTTLE_6; i++) if (INV[i] != ITEM_NONE) b++;
    host_printf("  %-46s heart pieces %d/4, hearts %d, rupees %d, bottles %d | \"already given\" mark: %s\n", what, PIECES, HEARTS, gSaveContext.save.saveInfo.playerData.rupees + gSaveContext.rupeeAccumulator, b, yn(npc->id == ACTOR_EN_AL ? F5708 : F2640));
}
/* read every line to the end with A */
static void read_on(int maxf) {
    int f, wait = 0, still = 0;
    for (f = 0; f < maxf && still < 30; f++) { u8 s = Message_GetState(&play->msgCtx); u16 press = 0;
        if (s == TEXT_STATE_DONE || s == TEXT_STATE_EVENT || s == TEXT_STATE_CHOICE) { if (++wait > 4) { press = BTN_A; wait = 0; } }
        if (s == TEXT_STATE_NONE && link_->actionFunc == Player_Action_Idle) still++; else still = 0;
        frame(press, 0, 0); if (play->transitionTrigger != TRANS_TRIGGER_OFF) return; }
}
/* ---- Koume ---- */
static void koume_file(void) { new_file(); SET_WEEKEVENTREG(WEEKEVENTREG_SAVED_KOUME); SET_WEEKEVENTREG(WEEKEVENTREG_CLEARED_WOODFALL_TEMPLE); HS_SET_BOAT_ARCHERY_HIGH_SCORE(20); }
/* walk in by the door, talk at the desk, start the ride (real script), then the end of the ride (real record check, made-up score) */
static void koume_ride(int score) {
    int r; EnTruMt* k = host_calloc(sizeof(EnTruMt));
    enter(SCENE_MAP_SHOP, ENTRANCE(TOURIST_INFORMATION, 0), ACTOR_EN_DNH, &En_Dnh_Profile, 0);
    r = until_item_text(1500, 0);
    host_printf("  desk talk: ride started=%s (goes to entrance 0x%X), rupees now %d, 'record beaten' flag: %s\n", r == -1 ? "yes" : "NO", play->nextEntrance, gSaveContext.save.saveInfo.playerData.rupees + gSaveContext.rupeeAccumulator, yn(CHECK_EVENTINF(EVENTINF_37) != 0));
    SET_EVENTINF(EVENTINF_40); /* GLUE: the boat reached the end of its path (z_bg_ingate.c:205) */
    gSaveContext.minigameScore = score; gSaveContext.minigameHiddenScore = 0; func_80B76980(k, play);
    host_printf("  ride ends with %d points: record is now %d, 'record beaten' flag: %s\n", score, HS_GET_BOAT_ARCHERY_HIGH_SCORE(), yn(CHECK_EVENTINF(EVENTINF_37) != 0));
    enter(SCENE_MAP_SHOP, ENTRANCE(TOURIST_INFORMATION, 1), ACTOR_EN_DNH, &En_Dnh_Profile, 0);
}
static void koume_story(int trick, int rides, int show) {
    int n; Trick none = T_NONE, oca = T_OCARINA; koume_file();
    for (n = 1; n <= rides; n++) {
        int id, use = trick && (n < rides || rides == 1); Out o;
        host_printf("RIDE %d\n", n); koume_ride(20 + n);
        id = until_item_text(900, 0); host_printf("  the desk hands over item text 0x%X (%s)\n", id, id == 0x0C || (id >= 0xC5 && id <= 0xC7) ? "heart piece" : "rupees"); state("while the item text is up:");
        o = close_and(use ? oca : none, show && n <= 2);
        if (o == OUT_OCARINA) { host_printf("  -> the ocarina came out before Koume could speak\n"); play_song(OCARINA_SONG_SOARING, show ? show : 0); host_printf("  leaving to entrance 0x%X\n", play->nextEntrance); }
        else { host_printf("  -> Koume speaks\n"); read_on(900); }
        state("afterwards:");
    }
}
/* ---- Madame Aroma ---- */
static void aroma_room(void) {
    gSaveContext.save.day = 3; gSaveContext.save.time = CLOCK_TIME(20, 0); gSaveContext.save.isNight = 1;
    INV[SLOT_TRADE_KEY_MAMA] = ITEM_LETTER_MAMA; EQ.buttonItems[0][1] = ITEM_LETTER_MAMA; EQ.cButtonSlots[0][1] = SLOT_TRADE_KEY_MAMA; /* GLUE: the quest up to the letter was played */
    INV[SLOT_MASK_KAFEIS_MASK] = ITEM_MASK_KAFEIS_MASK; EQ.buttonItems[0][3] = ITEM_MASK_KAFEIS_MASK; EQ.cButtonSlots[0][3] = SLOT_MASK_KAFEIS_MASK;
    sLinkZ = 35; enter(SCENE_MILK_BAR, ENTRANCE(MILK_BAR, 0), ACTOR_EN_AL, &En_Al_Profile, -0x8000); /* she sits with her back to Link: she only listens from behind (z_en_al.c:1046) */ link_->prevMask = link_->currentMask = PLAYER_MASK_KAFEIS_MASK; /* GLUE: came in with the mask on */
}
static void aroma_story(int trick, int cycles, int show) {
    int n; Trick none = T_NONE, oca = T_OCARINA; new_file();
    for (n = 1; n <= cycles; n++) {
        int id; Out o; host_printf("CYCLE %d, day 3, 8 PM, Milk Bar\n", n); aroma_room();
        id = until_item_text(2500, 0); host_printf("  she takes the letter (letter still there: %s) and gives item text 0x%X (%s)\n", INV[SLOT_TRADE_KEY_MAMA] == ITEM_LETTER_MAMA ? "yes" : "no", id, id == 0x6F ? "Chateau Romani bottle" : "other"); state("while the item text is up:");
        o = close_and(trick && n < cycles ? oca : none, show && n == 1);
        if (o == OUT_OCARINA) host_printf("  -> the ocarina came out before she could speak\n"); else { host_printf("  -> she speaks\n"); read_on(1200); state("after her talk:"); play->msgCtx.ocarinaMode = 0; if (n < cycles) { Trick t = { BTN_CDOWN, 1, 0, 0 }; frame(BTN_CDOWN, 0, 0); frame(0, 0, 0); frame(0, 0, 0); } }
        if (n < cycles) { int f; play_song(OCARINA_SONG_TIME, 1); for (f = 0; f < 600 && play->transitionTrigger == TRANS_TRIGGER_OFF; f++) frame(0, 0, 0); host_printf("  Song of Time played: day is now %d, leaving to entrance 0x%X\n", gSaveContext.save.day, play->nextEntrance); state("after the real cycle reset:"); }
    }
}
/* ---- which press wins, frame by frame ---- */
static int sCaught, sFree;
static void sweep(int koume, int health, const char* title) {
    static const struct { const char* name; u16 btn; u16 hold; int item, slot; } in[] = {
        { "ocarina on C", BTN_CDOWN, 0, ITEM_OCARINA_OF_TIME, SLOT_OCARINA }, { "ocarina on C, R held", BTN_CDOWN, BTN_R, ITEM_OCARINA_OF_TIME, SLOT_OCARINA },
        { "empty bottle on C", BTN_CDOWN, 0, ITEM_BOTTLE, SLOT_BOTTLE_2 }, { "bunny hood on C", BTN_CDOWN, 0, ITEM_MASK_BUNNY, SLOT_MASK_BUNNY }, { "goron mask on C", BTN_CDOWN, 0, ITEM_MASK_GORON, SLOT_MASK_GORON },
        { "START", BTN_START, 0, ITEM_OCARINA_OF_TIME, SLOT_OCARINA }, { "START, R held", BTN_START, BTN_R, ITEM_OCARINA_OF_TIME, SLOT_OCARINA }, { "A", BTN_A, 0, ITEM_OCARINA_OF_TIME, SLOT_OCARINA }, { "B", BTN_B, 0, ITEM_OCARINA_OF_TIME, SLOT_OCARINA } };
    int i, k; host_printf("%s\n  %-24s", title, "press on frame"); for (k = 1; k <= 14; k++) host_printf(" +%-3d", k); host_printf("\n");
    for (i = 0; i < ARRAY_COUNT(in); i++) { host_printf("  %-24s", in[i].name);
        for (k = 1; k <= 14; k++) { Trick t; Out o; const char* r; t.btn = in[i].btn; t.k = k; t.hold = in[i].hold; t.stick = 0;
            if (koume) { koume_file(); SET_EVENTINF(EVENTINF_35); SET_EVENTINF(EVENTINF_37); } else new_file();
            gSaveContext.save.saveInfo.playerData.health = health; INV[in[i].slot] = in[i].item; EQ.buttonItems[0][2] = in[i].item; EQ.cButtonSlots[0][2] = in[i].slot;
            if (koume) enter(SCENE_MAP_SHOP, ENTRANCE(TOURIST_INFORMATION, 1), ACTOR_EN_DNH, &En_Dnh_Profile, 0); else aroma_room();
            if (until_item_text(2500, 0) <= 0) { host_printf(" ?"); continue; }
            o = close_and(t, 0); r = o == OUT_TALK ? "talk" : o == OUT_OCARINA ? "OCA " : o == OUT_PAUSE ? "MENU" : "none";
            if (o == OUT_OCARINA) { int f; for (f = 0; f < 200 && !(link_->actionFunc == Player_Action_Talk || link_->actionFunc == Player_Action_WaitForPutAway); f++) frame(f % 20 == 19 ? BTN_B : 0, 0, 0); if (f < 200) sCaught++; else sFree++; }
            host_printf(" %s", r); }
        host_printf("\n"); }
    host_printf("  ocarina put away again with B: the talk caught Link in %d of %d cases\n", sCaught, sCaught + sFree); sCaught = sFree = 0;
}
/* lock on to somebody else on frame +k and walk away with Z held (the other one is a stand-in placed right beside Link) */
static void lockon(void) {
    int k, f; sPasserFrom = 1; sPasserTo = 0; host_printf("Z held on somebody else from frame +k, then walking backwards for 120 frames\n");
    for (k = 1; k <= 8; k++) { int locked = 0, talk = -1; koume_file(); SET_EVENTINF(EVENTINF_35); SET_EVENTINF(EVENTINF_37);
        enter(SCENE_MAP_SHOP, ENTRANCE(TOURIST_INFORMATION, 1), ACTOR_EN_DNH, &En_Dnh_Profile, 0);
        if (until_item_text(900, 0) <= 0) continue;
        { Actor* o = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_TRT, 0, 0, 20, 0, 0, 0, 0); o->attentionRangeType = ATTENTION_RANGE_3; o->focus.pos = o->world.pos; }
        frame(BTN_A, 0, 0); for (f = 1; f < 120; f++) { if (f == k) { Actor* q = play->actorCtx.actorLists[ACTORCAT_NPC].first; play->actorCtx.attention.tatlHoverActor = q == npc ? q->next : q; } /* GLUE: Tatl hovers over the other one */ frame(f == k ? BTN_Z : 0, f >= k ? BTN_Z : 0, f > k + 2 ? -60 : 0); if (link_->focusActor != NULL && link_->focusActor != npc) locked = 1; if (talk < 0 && (link_->actionFunc == Player_Action_Talk || link_->actionFunc == Player_Action_WaitForPutAway) && link_->talkActor == npc) talk = f; }
        host_printf("  Z on +%d: locked on to the other one: %s, Koume's talk %s%d, Link is now %d units away, mark %s\n", k, locked ? "yes" : "no", talk < 0 ? "never came " : "came on +", talk < 0 ? 0 : talk, (int)npc->xzDistToPlayer, yn(F2640)); }
}
/* what a piece does on a file that already has 20 hearts */
static void hearts21(void) {
    int n; koume_file(); gSaveContext.save.saveInfo.playerData.healthCapacity = gSaveContext.save.saveInfo.playerData.health = 0x140; SET_EVENTINF(EVENTINF_35); SET_EVENTINF(EVENTINF_37);
    host_printf("file with 20 hearts and 0/4 pieces, four more pieces from Koume:\n");
    for (n = 0; n < 4; n++) { enter(SCENE_MAP_SHOP, ENTRANCE(TOURIST_INFORMATION, 1), ACTOR_EN_DNH, &En_Dnh_Profile, 0); until_item_text(900, 0); state("piece handed over:"); }
}
/* ---- the bank: real banker, real deposit check; typing the amount is skipped (GLUE) ---- */
#define FBANK (CHECK_WEEKEVENTREG(WEEKEVENTREG_RECEIVED_BANK_WALLET_UPGRADE) != 0)
static const char* wallet(void) { int w = CUR_UPG_VALUE(UPG_WALLET); return w == 0 ? "99" : w == 1 ? "200" : "500"; }
/* one deposit from 150 to 210 rupees. from..to = frames after the closing A press on which somebody stands closer to Link (from > to: never) */
extern char* getenv(const char*); static int sLocked, sBack, sTalkDist, sOtherDist; static int sZ, sSwap; /* sZ: Z-target the banker before talking. sSwap: the other person comes before the banker in the game's list of actors (as if the room listed him first) */
static void bank_deposit(int from, int to, int show) {
    int f, k, wait = 0, set = 0, began = 0; EnGinkoMan* g; Actor* o; sPasserFrom = from; sPasserTo = to; sPasserClock = -1000; sPasserTalked = 0; sLinkZ = 45;
    enter(SCENE_ICHIBA, ENTRANCE(WEST_CLOCK_TOWN, 0), ACTOR_EN_GINKO_MAN, &En_Ginko_Man_Profile, 0); g = (EnGinkoMan*)npc;
    o = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_TRT, 30, 0, sBack ? sBack - 60 : 45, 0, 0, 0, 0); o->textId = 0x851;
    if (sSwap) { Actor* a = play->actorCtx.actorLists[ACTORCAT_NPC].first; if (a != npc || npc->next != o || o->next != NULL) { host_printf("unexpected actor list\n"); return; } play->actorCtx.actorLists[ACTORCAT_NPC].first = o; o->prev = NULL; o->next = npc; npc->prev = o; npc->next = NULL; }
    for (f = 0; f < 900; f++) { u8 s = Message_GetState(&play->msgCtx); u16 press = 0, id = play->msgCtx.currentTextId;
        if (s != TEXT_STATE_NONE || link_->actionFunc == Player_Action_Talk || link_->actionFunc == Player_Action_WaitForPutAway) began = 1;
        if (sPasserTalked) return; /* the other person answered */
        if (sZ && !began) { if (f == 24) play->actorCtx.attention.tatlHoverActor = npc; /* GLUE: Tatl hovers over the banker */ { int far = !sBack || npc->xzDistToPlayer >= sBack; frame(f == 24 ? BTN_Z : (f > 44 && f % 8 == 0 && far) ? BTN_A : 0, f >= 24 ? BTN_Z : 0, f > 36 && !far ? -60 : 0); sTalkDist = npc->xzDistToPlayer; sOtherDist = o->xzDistToPlayer; } if (link_->focusActor == npc && npc->isLockedOn) sLocked++;
            if (getenv("TRACE") && f >= 22 && f < 60) host_printf("      f%d focus=%s banker locked=%d other locked=%d timer=%d offer=%s link=%s flags1=%X flags2=%X flags3=%X cs=%d\n", f, link_->focusActor == NULL ? "none" : link_->focusActor == npc ? "banker" : "other", npc->isLockedOn, o->isLockedOn, link_->zTargetActiveTimer, link_->talkActor == NULL ? "none" : link_->talkActor == npc ? "banker" : "other", act(), link_->stateFlags1, link_->stateFlags2, link_->stateFlags3, link_->csAction); continue; }
        if (!set && s == TEXT_STATE_EVENT) { set = 1; g->previousBankValue = 150; HS_SET_BANK_RUPEES(210); g->curTextId = 0x45A; Message_StartTextbox(play, 0x45A, npc); } /* GLUE: 60 rupees typed in */
        if (IS_ITEM_TEXT(id) && s == TEXT_STATE_DONE && link_->getItemId > GI_NONE) break;
        if (s == TEXT_STATE_DONE || s == TEXT_STATE_EVENT) { if (++wait > 4) { press = BTN_A; wait = 0; } } else if (s == TEXT_STATE_NONE && link_->actionFunc == Player_Action_Idle && f > 6 && f % 8 == 0) press = BTN_A;
        frame(press, 0, 0); if (set && s == TEXT_STATE_NONE && link_->actionFunc == Player_Action_Idle && f > 300) break; }
    if (show) host_printf("  the banker hands over item text 0x%X (%s), wallet now holds %s, 'wallet received' mark: %s\n", play->msgCtx.currentTextId, play->msgCtx.currentTextId == 8 ? "Adult's Wallet" : play->msgCtx.currentTextId == 9 ? "GIANT'S WALLET" : "no wallet", wallet(), yn(FBANK));
    for (k = 0; k < 90; k++) { const char* a0 = act(); int who; sPasserClock = k; who = link_->talkActor == NULL ? 0 : link_->talkActor == npc ? 1 : 2; frame(k == 0 ? BTN_A : 0, 0, k > 8 ? -60 : 0);
        if (show && k < 7) host_printf("    +%d  start: Link %-20s talk offered by %-10s end: Link %s\n", k, a0, who == 0 ? "nobody" : who == 1 ? "the banker" : "passer-by", act()); }
}
static void bank_story(int trick) {
    int n; new_file(); gSaveContext.save.saveInfo.playerData.rupees = 60;
    for (n = 1; n <= 3; n++) {
        host_printf("CYCLE %d: deposit that takes the account from 150 to 210\n", n); sZ = sSwap = trick == 2 && n < 3; bank_deposit(trick == 2 && n < 3 ? -100000 : trick && n < 3 ? 0 : 1, trick && n < 3 ? 1 << 30 : 0, 1);
        host_printf("  afterwards: Link %s, %d units away, wallet holds %s, 'wallet received' mark: %s, 'this cycle' mark (59_40): %s\n", act(), (int)npc->xzDistToPlayer, wallet(), yn(FBANK), yn(CHECK_WEEKEVENTREG(WEEKEVENTREG_59_40) != 0));
        if (n < 3) { int f; if (FBANK) enter(SCENE_ICHIBA, ENTRANCE(WEST_CLOCK_TOWN, 0), ACTOR_EN_GINKO_MAN, &En_Ginko_Man_Profile, 0); /* left the street and came back */ else read_on(3000); for (f = 0; f < 60; f++) frame(0, 0, 0); sPasserFrom = 1; sPasserTo = 0; frame(BTN_CDOWN, 0, 0); play_song(OCARINA_SONG_TIME, 0); for (f = 0; f < 300 && play->transitionTrigger == TRANS_TRIGGER_OFF; f++) frame(0, 0, 0);
            host_printf("  Song of Time (real cycle reset, leaving=%s): 'wallet received' mark: %s, 'this cycle' mark: %s\n", play->transitionTrigger != TRANS_TRIGGER_OFF ? "yes" : "no", yn(FBANK), yn(CHECK_WEEKEVENTREG(WEEKEVENTREG_59_40) != 0)); }
    }
}
static void bank_sweep(void) {
    int k; host_printf("somebody stands closer than the banker on one single frame only:\n");
    for (k = 0; k <= 5; k++) { new_file(); bank_deposit(k, k, 0); host_printf("  only on +%d: 'wallet received' mark %s, Link is %d units away\n", k, yn(FBANK), (int)npc->xzDistToPlayer); }
}
/* the other person stands nearer the whole time: who answers, and does the wallet mark get made? */
static void bank_who(void) {
    int z, w; host_printf("somebody stands nearer than the banker the whole time (30 units, the banker 45):\n");
    for (z = 0; z <= 1; z++) for (w = 0; w <= 1; w++) { new_file(); gSaveContext.save.saveInfo.playerData.rupees = 60; sZ = z; sSwap = w; sLocked = 0; bank_deposit(-100000, 1 << 30, 0);
        host_printf("  %-28s (lock-on held for %d frames) %-34s -> %s", z ? "Z-target the banker, press A" : "press A", sLocked, w ? "(other person first in the list)" : "(banker first in the list)", sPasserTalked ? "the other person answers\n" : "the banker answers");
        if (!sPasserTalked) host_printf("; wallet holds %s, 'wallet received' mark %s, Link walked %d units away\n", wallet(), yn(FBANK), (int)npc->xzDistToPlayer); }
    sZ = sSwap = 0;
}
/* Z-target the banker, step back with Z held, then press A. The other person stands about 67 units from Link and comes first in the list */
static void bank_far(void) {
    int d; host_printf("Z-target the banker at 45 units, step back with Z held, then press A:\n");
    for (d = 60; d <= 180; d += 20) { new_file(); gSaveContext.save.saveInfo.playerData.rupees = 60; sZ = sSwap = 1; sBack = d; sLocked = 0; sTalkDist = sOtherDist = 0; bank_deposit(-100000, 1 << 30, 0);
        host_printf("  stepping back to %3d: at the A press the banker is %3d away, the other person %3d -> ", d, sTalkDist, sOtherDist);
        if (sPasserTalked) host_printf("the other person answers\n"); else host_printf("%s; wallet holds %s, 'wallet received' mark %s, Link ends %d units away\n", CUR_UPG_VALUE(UPG_WALLET) ? "the banker answers" : "nobody answers", wallet(), yn(FBANK), (int)npc->xzDistToPlayer); }
    sZ = sSwap = sBack = 0;
}
/* tapping the ocarina button at a steady speed, starting before the text is closed; every possible phase */
static void taps(void) {
    static const char* speed[] = { "", "", "10", "6.7", "5", "4", "3.3" }; int per, ph, k; host_printf("Koume, full health. Tapping the ocarina button at a steady speed while A closes the text:\n");
    for (per = 2; per <= 6; per++) { int hit = 0; host_printf("  one tap every %d frames (%s per second):", per, speed[per]);
        for (ph = 0; ph < per; ph++) { Out o = OUT_OTHER; koume_file(); SET_EVENTINF(EVENTINF_35); SET_EVENTINF(EVENTINF_37); enter(SCENE_MAP_SHOP, ENTRANCE(TOURIST_INFORMATION, 1), ACTOR_EN_DNH, &En_Dnh_Profile, 0);
            if (until_item_text(900, 0) <= 0) continue;
            for (k = -8; k < 60 && o == OUT_OTHER; k++) { frame((k == 0 ? BTN_A : 0) | ((k + 600) % per == ph ? BTN_CDOWN : 0), 0, 0); if (link_->actionFunc == Player_Action_63) o = OUT_OCARINA; else if (k > 0 && (link_->actionFunc == Player_Action_Talk || link_->actionFunc == Player_Action_WaitForPutAway)) o = OUT_TALK; }
            hit += o == OUT_OCARINA; host_printf(" %s", o == OUT_OCARINA ? "OCARINA" : "talk"); }
        host_printf("   -> works in %d of %d\n", hit, per); }
}
int main(int argc, char** argv) {
    const char* m = argc > 1 ? argv[1] : "";
#define IS(x) (strcmp(m, x) == 0)
    if (argc > 2) sItemCam = 0;
    if (IS("koume-control")) koume_story(0, 2, 1);
    else if (IS("koume-trick")) koume_story(1, 3, argc > 3 ? 2 : 1);
    else if (IS("koume-loop")) koume_story(1, 9, 0);
    else if (IS("aroma-control")) aroma_story(0, 2, 1);
    else if (IS("aroma-trick")) aroma_story(1, 3, 1);
    else if (IS("sweep-koume")) { sweep(1, 0x30, "Koume, full health"); sweep(1, 0x20, "Koume, one heart missing"); }
    else if (IS("sweep-aroma")) sweep(0, 0x30, "Madame Aroma, full health");
    else if (IS("bank-control")) bank_story(0); else if (IS("bank-trick")) bank_story(1); else if (IS("bank-sweep")) bank_sweep(); else if (IS("bank-who")) bank_who(); else if (IS("bank-ztarget")) bank_story(2); else if (IS("bank-far")) bank_far(); else if (IS("taps")) taps();
    else if (IS("lockon")) lockon(); else if (IS("hearts21")) hearts21();
    else host_printf("usage: twice koume-control|koume-trick|koume-loop|aroma-control|aroma-trick|sweep-koume|sweep-aroma|taps|hearts21|lockon|bank-control|bank-trick|bank-sweep|bank-who|bank-ztarget|bank-far [no-item-camera]\n");
    return 0;
}
