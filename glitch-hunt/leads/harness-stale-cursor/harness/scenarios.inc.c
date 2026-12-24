/* Each scenario starts from the game's own new-file save. "PASS" = the real functions did what the write-up claims. */
static char sMsg[256];
static void press_first_idle(int sx, int sy, int btn) { frame(sx, sy, cbtn(btn)); finish_equip(); idle(2); }

static void s1_first_idle_frame(void) {
    int n, g = 0, hits = 0, hitN = 0;
    printf("\n== 1. Timing: the cursor code first runs on which KaleidoScope_Update call, and how wide is the window\n");
    reset(); INV[SLOT_BOTTLE_1] = ITEM_BOTTLE;
    frame(0, 0, BTN_START);
    while (!is_idle() && g++ < 60) frame(0, 0, 0);
    printf("  menu reaches MAIN/IDLE during call %d (%d game frames after the START frame)\n", sKaleidoCalls, g);
    for (n = 1; n <= 24; n++) {
        reset(); setup_bottle_and_park(ITEM_POTION_RED, PAUSE_ITEM, 0);
        bottle_write(CL, ITEM_BOTTLE);
        frame(0, 0, BTN_START); while (sKaleidoCalls < n - 1) frame(0, 0, 0);
        frame(0, 60, BTN_CDOWN); finish_equip(); idle(2);
        if (C(CD) == ITEM_BOTTLE && S(CD) == 0) { hits++; hitN = n; }
    }
    snprintf(sMsg, 256, "stick up + C works on exactly %d of 24 tested calls (call %d)", hits, hitN); check(hits == 1 && hitN == FIRST_IDLE_CALL, sMsg);
    /* stick held from earlier calls: does auto-repeat ever land on call 9? */
    hits = 0;
    for (n = 1; n <= 8; n++) {
        reset(); setup_bottle_and_park(ITEM_POTION_RED, PAUSE_ITEM, 0); bottle_write(CL, ITEM_BOTTLE);
        frame(0, 0, BTN_START); while (sKaleidoCalls < n - 1) frame(0, 0, 0);
        while (sKaleidoCalls < 8) frame(0, 60, 0);
        frame(0, 60, BTN_CDOWN); finish_equip(); idle(2);
        if (C(CD) != ITEM_NONE) hits++;
    }
    snprintf(sMsg, 256, "holding the stick up early (from call 1..8) never works (%d hits)", hits); check(hits == 0, sMsg);
    /* smallest stick value, and C pressed one call later while the stick is still held */
    { int v, minv = 0; for (v = 1; v <= 60 && !minv; v++) { reset(); setup_bottle_and_park(ITEM_POTION_RED, PAUSE_ITEM, 0); bottle_write(CL, ITEM_BOTTLE); open_menu(); press_first_idle(0, v, CD); if (C(CD) == ITEM_BOTTLE) minv = v; }
      printf("  smallest stick value that works: %d\n", minv); }
    reset(); setup_bottle_and_park(ITEM_POTION_RED, PAUSE_ITEM, 0); bottle_write(CL, ITEM_BOTTLE); open_menu(); frame(0, 60, 0); frame(0, 60, BTN_CDOWN); finish_equip(); idle(2);
    check(C(CD) == ITEM_NONE, "C one call after the stick push fails (slot was re-read)");
    /* waiting and scene loads */
    reset(); setup_bottle_and_park(ITEM_POTION_RED, PAUSE_ITEM, 0); bottle_write(CL, ITEM_BOTTLE); idle(1200); open_menu(); press_first_idle(0, 60, CD);
    check(C(CD) == ITEM_BOTTLE && S(CD) == 0, "stale value still there after 1200 unpaused frames (no time limit inside a scene)");
    reset(); setup_bottle_and_park(ITEM_POTION_RED, PAUSE_ITEM, 0); bottle_write(CL, ITEM_BOTTLE); KaleidoSetup_Init(sPlay); open_menu(); press_first_idle(0, 60, CD);
    check(C(CD) == ITEM_NONE, "a scene load (KaleidoSetup_Init) wipes it");
}

static void s2_known(void) {
    printf("\n== 2. The known trick, start to finish\n");
    reset(); setup_bottle_and_park(ITEM_POTION_RED, PAUSE_ITEM, 0);
    printf("  after parking: cursorPoint=%d cursorItem=%d\n", PC->cursorPoint[PAUSE_ITEM], PC->cursorItem[PAUSE_ITEM]);
    bottle_write(CL, ITEM_BOTTLE); printf("  after drinking: cursorPoint=%d cursorItem=0x%X (menu closed)\n", PC->cursorPoint[PAUSE_ITEM], PC->cursorItem[PAUSE_ITEM]);
    open_menu(); press_first_idle(0, 60, CD); close_menu(); show("re-pause, up + C-down");
    check(C(CD) == ITEM_BOTTLE && S(CD) == SLOT_OCARINA && INV[0] == ITEM_NONE, "C-down = empty bottle bound to slot 0; nothing written to slot 0 yet");
    bottle_write(CD, ITEM_FISH); show("catch a fish with C-down");
    check(INV[0] == ITEM_FISH && INV[18] == ITEM_BOTTLE, "slot 0 now holds the catch, the original bottle is untouched (1 bottle -> 2)");
}

static void s3_sweep(void) {
    static const int dx[] = { 0, 0, 0, -60, 60, -60, 60, -60, 60 }, dy[] = { 0, 60, -60, 0, 0, 60, 60, -60, -60 };
    static const char* dn[] = { "none", "up", "down", "left", "right", "up+left", "up+right", "down+left", "down+right" };
    int s, d, n = 0; unsigned mask = 0;
    printf("\n== 3. Sweep: every parked slot x 9 stick directions; cached item = EmptyBottle; own bottle in slot 18\n");
    for (d = 0; d < 9; d++) {
        printf("  %-10s ->", dn[d]);
        for (s = 0; s < 24; s++) {
            reset(); setup_bottle_and_park(ITEM_POTION_RED, PAUSE_ITEM, s); bottle_write(CL, ITEM_BOTTLE);
            open_menu(); press_first_idle(dx[d], dy[d], CD);
            if (C(CD) != ITEM_NONE && INV[S(CD)] != C(CD)) { printf(" %d>%d", s, S(CD)); mask |= 1u << S(CD); n++; }
        }
        printf("\n");
    }
    printf("  (a>b = parked on slot a, C button bound to slot b which does not hold that item)\n");
    snprintf(sMsg, 256, "%d hits; reachable empty slots mask = 0x%06X (only rows 0 and 3: slots 0-5 and 19-23)", n, mask); check(mask == 0xF8003F, sMsg);
}

static void s4_extra_bottle(void) {
    int s, ok = 1;
    printf("\n== 4. Ordinary extra bottles: park on empty slots 19-23, stick DOWN + C\n");
    for (s = 19; s <= 23; s++) { reset(); setup_bottle_and_park(ITEM_POTION_RED, PAUSE_ITEM, s); bottle_write(CL, ITEM_BOTTLE); open_menu(); press_first_idle(0, -60, CD); close_menu(); bottle_write(CD, ITEM_BUG); if (INV[s] != ITEM_BUG || INV[18] != ITEM_BOTTLE) ok = 0; }
    show("slot 23 after a bug catch"); check(ok, "each of slots 19-23 becomes a real, normal bottle slot");
}

static void arrow_case(int right, int src, int item, int expectSlot, int across, const char* t) {
    /* right=1: arrive with the cursor on the RIGHT arrow (press R then Z); right=0: LEFT arrow (press Z then R) */
    goto_slot(PAUSE_ITEM, src); idle(2);
    frame(0, 0, right ? BTN_R : BTN_Z); wait_idle(); idle(1);
    if (across) { close_menu(); Inventory_DeleteItem(item, src); /* real: what the NPC does */ open_menu(); idle(3); }
    frame(0, 0, right ? BTN_Z : BTN_R);
    { int g = 0; /* the NEXT call is the one on which switchPageTimer reaches 64 and the cursor code runs again */
      while (PC->switchPageTimer < 56 && g++ < 40) frame(0, 0, 0); }
    printf("    page=%d arrow=%s cached=%s switchPageTimer=%d\n", PC->pageIndex, PC->cursorSpecialPos == PAUSE_CURSOR_PAGE_LEFT ? "LEFT" : PC->cursorSpecialPos == PAUSE_CURSOR_PAGE_RIGHT ? "RIGHT" : "none", nm(PC->cursorItem[PAUSE_ITEM] & 0xFF), PC->switchPageTimer);
    press_first_idle(right ? -60 : 60, 60, CR); show(t);
    check(C(CR) == item && S(CR) == expectSlot, "stale item landed with the arrow+diagonal push");
}
static void s5_arrow(void) {
    printf("\n== 5. Arrow route (same pause): hover X, leave the page and come back, push inward+up with C on the first idle frame\n");
    reset(); INV[0] = ITEM_OCARINA_OF_TIME; INV[18] = ITEM_ZORA_EGG; open_and_settle(); arrow_case(0, 18, ITEM_ZORA_EGG, 0, 0, "egg, LEFT arrow, Ocarina owned");
    reset(); INV[5] = ITEM_DEED_LAND; INV[18] = ITEM_ZORA_EGG; open_and_settle(); arrow_case(1, 18, ITEM_ZORA_EGG, 5, 0, "egg, RIGHT arrow, deed owned");
    printf("  -- across pauses: menu closed on the neighbouring page, NPC takes the item, menu reopened\n");
    reset(); INV[0] = ITEM_OCARINA_OF_TIME; INV[17] = ITEM_LETTER_TO_KAFEI; open_and_settle(); arrow_case(0, 17, ITEM_LETTER_TO_KAFEI, 0, 1, "Letter to Kafei given away, LEFT arrow");
    check(INV[17] == ITEM_NONE, "slot 17 is empty, yet the letter is on C-right");
    reset(); INV[0] = ITEM_OCARINA_OF_TIME; INV[11] = ITEM_ROOM_KEY; open_and_settle(); arrow_case(0, 11, ITEM_ROOM_KEY, 0, 1, "Room Key given away, LEFT arrow");
    reset(); INV[0] = ITEM_OCARINA_OF_TIME; INV[11] = ITEM_LETTER_MAMA; open_and_settle(); arrow_case(0, 11, ITEM_LETTER_MAMA, 0, 1, "Letter to Mama given away, LEFT arrow");
    reset(); INV[0] = ITEM_OCARINA_OF_TIME; INV[17] = ITEM_PENDANT_OF_MEMORIES; open_and_settle(); arrow_case(0, 17, ITEM_PENDANT_OF_MEMORIES, 0, 1, "Pendant given away, LEFT arrow");
}

static void s6_trade(void) {
    static const int it[] = { ITEM_MOONS_TEAR, ITEM_DEED_LAND, ITEM_DEED_SWAMP, ITEM_DEED_MOUNTAIN, ITEM_DEED_OCEAN }; int i;
    printf("\n== 6. Trade slot 5: hover it, close, give it away (real Inventory_DeleteItem / Item_Give), re-pause, up + C\n");
    for (i = 0; i < 5; i++) {
        reset(); INV[5] = it[i]; open_and_settle(); goto_slot(PAUSE_ITEM, 5); idle(2); close_menu();
        Inventory_DeleteItem(it[i], SLOT_TRADE_DEED); open_menu(); press_first_idle(0, 60, CL); close_menu();
        check(C(CL) == it[i] && INV[5] == ITEM_NONE, nm(it[i]));
    }
    reset(); INV[5] = ITEM_DEED_LAND; open_and_settle(); goto_slot(PAUSE_ITEM, 5); equip_here(CL); idle(2); close_menu();
    Item_Give(sPlay, ITEM_DEED_SWAMP); show("scrub swaps Land Deed for Swamp Deed");
    open_menu(); press_first_idle(0, 60, CD); close_menu(); show("re-pause, up + C-down");
    check(C(CD) == ITEM_DEED_LAND && INV[5] == ITEM_DEED_SWAMP, "old deed back on C while slot 5 holds the new deed");
    open_and_settle(); equip_here(CR); close_menu(); show("then equip the new deed normally on C-right");
}

static void s7_fairy(void) {
    printf("\n== 7. Fairy: revive empties the bottle without touching the cached cursor item\n");
    reset(); INV[18] = ITEM_FAIRY; open_and_settle(); goto_slot(PAUSE_ITEM, 18); equip_here(CL); idle(2); close_menu();
    Inventory_ConsumeFairy(sPlay); show("fairy used by the revive (real Inventory_ConsumeFairy)");
    open_menu(); press_first_idle(0, -60, CL); close_menu(); show("re-pause, down + C-left");
    check(C(CL) == ITEM_FAIRY && S(CL) == 18 && INV[18] == ITEM_BOTTLE, "a fairy that no longer exists is on C-left");
    printf("  revive again: Inventory_ConsumeFairy returns %d\n", Inventory_ConsumeFairy(sPlay)); show("after the second revive attempt");
    reset(); INV[18] = ITEM_FAIRY; INV[19] = ITEM_FAIRY; open_and_settle(); goto_slot(PAUSE_ITEM, 19); idle(1); equip_here(CL); idle(2); close_menu();
    C_SLOT_EQUIP(0, CL) = 1; printf("  (fairy on C-left bound to stale slot 1)\n"); printf("  ConsumeFairy=%d\n", Inventory_ConsumeFairy(sPlay)); show("revive with a mis-bound fairy button");
    check(INV[1] == ITEM_BOTTLE && INV[18] == ITEM_FAIRY && INV[19] == ITEM_FAIRY, "revive writes the empty bottle to the stale slot and both real fairies survive");
}

static void s8_sot(void) {
    int i;
    printf("\n== 8. Song of Time (real Sram_SaveEndOfCycle) with bottle contents in the top row\n");
    reset(); for (i = 0; i < 5; i++) INV[i] = ITEM_CHATEAU + (i == 0 ? 0 : -i); INV[5] = ITEM_FAIRY; INV[18] = ITEM_CHATEAU; INV[19] = ITEM_ZORA_EGG;
    BUTTON_ITEM_EQUIP(0, CL) = INV[0]; C_SLOT_EQUIP(0, CL) = 0; BUTTON_ITEM_EQUIP(0, CD) = ITEM_FAIRY; C_SLOT_EQUIP(0, CD) = 5; BUTTON_ITEM_EQUIP(0, CR) = ITEM_CHATEAU; C_SLOT_EQUIP(0, CR) = 18;
    show("before"); Sram_SaveEndOfCycle(sPlay); show("after the Song of Time");
    check(INV[0] == ITEM_CHATEAU && INV[1] == ITEM_SEAHORSE && INV[2] == ITEM_MUSHROOM && INV[3] == ITEM_GOLD_DUST && INV[4] == ITEM_ZORA_EGG, "contents in slots 0-4 all survive the reset");
    check(INV[18] == ITEM_BOTTLE && INV[19] == ITEM_BOTTLE && INV[5] == ITEM_NONE, "contents in slots 18-19 are emptied and slot 5 is deleted");
}

static void s9_masks(void) {
    static const int sl[] = { 24, 25, 26, 27, 28, 29, 42, 43, 44, 45, 46, 47, 30, 36 }; int i; extern u8 gItemSlots[];
    printf("\n== 9. Mask page: hover mask, close, mask is taken (slot emptied), re-pause, push off the edge row + C\n");
    for (i = 0; i < 14; i++) {
        int s = sl[i], it; for (it = ITEM_MASK_DEKU; it <= ITEM_MASK_GIANT; it++) if (gItemSlots[it] == s) break;
        reset(); INV[s] = it; open_and_settle(); goto_slot(PAUSE_MASK, s % 24); idle(2); close_menu();
        INV[s] = ITEM_NONE; Inventory_UnequipItem(it); open_menu(); press_first_idle(0, s < 36 ? 60 : -60, CL); close_menu();
        printf("  mask item 0x%02X slot %d row %d -> C-left=%s slot=%d\n", it, s, (s - 24) / 6, nm(C(CL)), S(CL) == 255 ? -1 : S(CL));
        if (i < 12) { snprintf(sMsg, 256, "taken mask 0x%02X is back on C", it); check(C(CL) == it && S(CL) == s, sMsg); } else check(C(CL) != it, "middle-row mask: straight push does not work");
    }
}

static void s10_bslot(void) {
    int f;
    printf("\n== 10. What slot is behind the B button in a new file\n");
    reset(); for (f = 0; f < 4; f++) printf("  form index %d: B item=0x%02X B slot=0x%02X\n", f, BUTTON_ITEM_EQUIP(f, 0), C_SLOT_EQUIP(f, 0));
    INV[18] = ITEM_GOLD_DUST; bottle_write(EQUIP_SLOT_B, ITEM_BOTTLE); show("NPC empties \"the held button\" while B is the held button");
    check(INV[0] == ITEM_BOTTLE && INV[18] == ITEM_GOLD_DUST && BUTTON_ITEM_EQUIP(0, 0) == ITEM_BOTTLE, "human Link: bottle lands in the Ocarina slot AND on B; the sold bottle stays full");
}

static void s11_same_button(void) {
    printf("\n== 11. Contents, not just empty bottles: which cached ids work, and which button\n");
    { static const int v[] = { ITEM_BOTTLE, ITEM_MILK_HALF, ITEM_FAIRY, ITEM_FISH, ITEM_BUG, ITEM_SPRING_WATER, ITEM_HOT_SPRING_WATER, ITEM_ZORA_EGG, ITEM_DEKU_PRINCESS, ITEM_SEAHORSE, ITEM_MUSHROOM, ITEM_POE, ITEM_BIG_POE }; int i, ok = 1;
      for (i = 0; i < 13; i++) { reset(); setup_bottle_and_park(ITEM_BOTTLE, PAUSE_ITEM, 0); bottle_write(CL, v[i]); open_menu(); press_first_idle(0, 60, CD); if (C(CD) != v[i] || S(CD) != 0) { ok = 0; printf("  id 0x%02X failed\n", v[i]); } }
      check(ok, "all 13 ids a bottle write can leave behind can be put on C with slot 0"); }
    reset(); setup_bottle_and_park(ITEM_BOTTLE, PAUSE_ITEM, 0); bottle_write(CL, ITEM_ZORA_EGG); open_menu(); press_first_idle(0, 60, CD); close_menu(); show("caught an egg, then stale-equipped it on C-down");
    bottle_write(CD, ITEM_BOTTLE); show("empty C-down into the tank");
    check(INV[18] == ITEM_ZORA_EGG && INV[0] == ITEM_BOTTLE, "one egg delivered, the egg is still in slot 18, and slot 0 has become an empty bottle");
    reset(); setup_bottle_and_park(ITEM_POTION_RED, PAUSE_ITEM, 0); bottle_write(CL, ITEM_BOTTLE); open_menu(); press_first_idle(0, 60, CL); close_menu(); show("re-equipped onto the SAME C button");
    check(C(CL) == ITEM_BOTTLE && S(CL) == 0, "works on the bottle's own C button too");
}

static void s12_keep_alive(void) {
    int i, n = 0;
    printf("\n== 12. One bottle write gives one go: the cache is refreshed as soon as the menu is idle again\n");
    reset(); setup_bottle_and_park(ITEM_POTION_RED, PAUSE_ITEM, 0); bottle_write(CL, ITEM_BOTTLE); open_menu(); frame(0, 60, BTN_CDOWN); finish_equip();
    check(PC->cursorItem[PAUSE_ITEM] != ITEM_BOTTLE, "after the equip the stale bottle id is gone from the cache");
    frame(0, 0, BTN_START); while (IS_PAUSED(PC)) frame(0, 0, 0);
    open_menu(); press_first_idle(0, 60, CR); check(C(CR) == ITEM_NONE, "so repeating up + C in the next pause gives nothing (a new bottle write is needed)");
    reset(); setup_bottle_and_park(ITEM_POTION_RED, PAUSE_ITEM, 0); bottle_write(CL, ITEM_BOTTLE); open_menu(); frame(0, 60, 0); for (i = 0; i < 30; i++) { frame(0, 60, 0); if (PC->cursorItem[PAUSE_ITEM] == ITEM_BOTTLE) n++; }
    snprintf(sMsg, 256, "stick held up without C: stale id gone on all 30 later frames (present on %d)", n); check(n == 0, sMsg);
    /* one phantom fairy on C + real fairies: how many revives in total */
    reset(); INV[18] = ITEM_FAIRY; INV[19] = ITEM_FAIRY; open_and_settle(); goto_slot(PAUSE_ITEM, 18); equip_here(CL); idle(2); close_menu();
    for (i = 0, n = 0; i < 5; i++) {
        if (!Inventory_ConsumeFairy(sPlay)) break; n++;
        open_menu(); frame(0, -60, BTN_CLEFT); finish_equip(); frame(0, 0, BTN_START); while (IS_PAUSED(PC)) frame(0, 0, 0);
    }
    snprintf(sMsg, 256, "re-equipping the phantom fairy after each revive: %d revives from 2 fairies", n); check(n == 3, sMsg);
}

static void s13_hot_water(void) {
    int i;
    printf("\n== 13. Hot spring water: the cool-down rewrites the slot but not the cached cursor item\n");
    reset(); INV[18] = ITEM_BOTTLE; open_and_settle(); goto_slot(PAUSE_ITEM, 18); equip_here(CL); idle(2); close_menu(); bottle_write(CL, ITEM_HOT_SPRING_WATER);
    for (i = 0; i < 20 * 90 && INV[18] == ITEM_HOT_SPRING_WATER; i++) frame(0, 0, 0);
    printf("  slot 18 cooled after %d frames; cached=%s\n", i, nm(PC->cursorItem[PAUSE_ITEM] & 0xFF)); show("cooled");
    open_menu(); press_first_idle(0, -60, CL); close_menu(); show("re-pause, down + C-left"); check(C(CL) == ITEM_HOT_SPRING_WATER && INV[18] == ITEM_SPRING_WATER, "hot water back on C although the slot holds cold water");
    idle(20 * 120); show("two more minutes later"); check(C(CL) == ITEM_HOT_SPRING_WATER, "and it never cools (no timer is running for it)");
}

static void s14_fill_over(void) {
    printf("\n== 14. Item_Give (shop / NPC refill) with a stale-bound bottle\n");
    reset(); setup_bottle_and_park(ITEM_POTION_RED, PAUSE_ITEM, 0); bottle_write(CL, ITEM_BOTTLE); open_menu(); press_first_idle(0, 60, CD); close_menu(); bottle_write(CD, ITEM_BOTTLE); show("slot 0 = empty bottle");
    printf("  Inventory_HasEmptyBottle=%d\n", Inventory_HasEmptyBottle()); INV[18] = ITEM_FISH; printf("  only slot 0 empty: Inventory_HasEmptyBottle=%d, HasItemInBottle(fish)=%d\n", Inventory_HasEmptyBottle(), Inventory_HasItemInBottle(ITEM_FISH));
    INV[18] = ITEM_BOTTLE; Item_Give(sPlay, ITEM_POTION_RED); show("buy a red potion"); check(INV[18] == ITEM_POTION_RED && INV[0] == ITEM_BOTTLE, "NPC refills only ever go to slots 18-23");
    Item_Give(sPlay, ITEM_OCARINA_OF_TIME); show("then receive the real Ocarina"); check(INV[0] == ITEM_OCARINA_OF_TIME, "the real Ocarina simply overwrites the bottle");
}

static void s15_trade_sot(void) {
    static const int id[] = { ITEM_MOONS_TEAR, ITEM_DEED_LAND, ITEM_DEED_SWAMP, ITEM_DEED_MOUNTAIN, ITEM_DEED_OCEAN, ITEM_ROOM_KEY, ITEM_LETTER_MAMA, ITEM_LETTER_TO_KAFEI, ITEM_PENDANT_OF_MEMORIES };
    static const int own[] = { 5, 5, 5, 5, 5, 11, 11, 17, 17 };
    int i, a = 0, b = 0;
    printf("\n== 15. Song of Time (real Sram_SaveEndOfCycle) with a trade item left on a C button\n");
    for (i = 0; i < 9; i++) {
        /* control: the item is really owned */
        reset(); INV[0] = ITEM_OCARINA_OF_TIME; INV[own[i]] = id[i]; BUTTON_ITEM_EQUIP(0, CL) = id[i]; C_SLOT_EQUIP(0, CL) = own[i]; Sram_SaveEndOfCycle(sPlay);
        printf("  owned %-14s -> slot %2d=%s C-left=%s", nm(id[i]), own[i], nm(INV[own[i]]), nm(C(CL))); if (C(CL) == ITEM_NONE) a++;
        /* phantom: the NPC has taken it, the stale cursor put the id back on C (slot byte 5 for slot-5 items, 0 for the arrow route) */
        reset(); INV[0] = ITEM_OCARINA_OF_TIME; BUTTON_ITEM_EQUIP(0, CL) = id[i]; C_SLOT_EQUIP(0, CL) = own[i] == 5 ? 5 : 0; Sram_SaveEndOfCycle(sPlay);
        printf(" | phantom -> C-left=%s/slot%d\n", nm(C(CL)), S(CL)); if (C(CL) == id[i]) b++;
    }
    snprintf(sMsg, 256, "owned trade items are taken off C at the Song of Time: %d of 9", a); check(a == 9, sMsg);
    snprintf(sMsg, 256, "phantom trade items are wiped from C too, so they only last for the current cycle: %d of 9 survive", b); check(b == 0, sMsg);
}

static void s16_moon(void) {
    static const int m[] = { 0x3E, 0x38, 0x47, 0x45, 0x40, 0x43, 0x41, 0x3B, 0x44, 0x49 }, sl[] = { 24, 25, 26, 27, 28, 42, 43, 44, 45, 46 };
    int i, normal = 0, stale = 0;
    printf("\n== 16. Moon children: a mask already given is still in the inventory, only marked in masksGivenOnMoon\n");
    for (i = 0; i < 10; i++) {
        int bit = m[i] - 0x36, k;
        for (k = 0; k < 2; k++) {
            reset(); INV[sl[i]] = m[i]; open_and_settle(); goto_slot(PAUSE_MASK, sl[i] - 24); equip_here(CL); idle(2); close_menu();
            gSaveContext.masksGivenOnMoon[bit / 8] |= 1 << (bit % 8); /* the global half of EnJs_TakeMask (z_en_js.c:378) */
            Inventory_UnequipItem(m[i]);                              /* real, what the child does next (z_en_js.c:555) */
            open_menu();
            if (k == 0) { idle(4); frame(0, 0, BTN_CLEFT); wait_idle(); normal += (C(CL) == m[i]); }
            else { press_first_idle(0, sl[i] < 30 ? 60 : -60, CL); stale += (C(CL) == m[i]); }
            close_menu();
        }
    }
    snprintf(sMsg, 256, "normal equip of a given mask is refused: %d of 10 allowed", normal); check(normal == 0, sMsg);
    snprintf(sMsg, 256, "edge push + C on the first idle frame puts the given mask back on C: %d of 10", stale); check(stale == 10, sMsg);
}

static void run_all(void) {
    s1_first_idle_frame(); s2_known(); s3_sweep(); s4_extra_bottle(); s5_arrow(); s6_trade(); s7_fairy(); s8_sot(); s9_masks(); s10_bslot(); s11_same_button(); s12_keep_alive(); s13_hot_water(); s14_fill_over(); s15_trade_sot(); s16_moon();
}
