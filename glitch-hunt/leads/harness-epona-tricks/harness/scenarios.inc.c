int main(int argc, char** argv) {
    const char* w = argc > 1 ? argv[1] : "help"; int a2 = argc > 2 ? atoi(argv[2]) : 0, i, n;
    if (!strcmp(w, "probe")) {
        Start(FLAT, 1, 0, 0, 0); show("start"); sLog = 1; Wait(6); sLog = 0; Wait(20); show("settled"); printf("B item %d C left status %d\n", BUTTON_ITEM_EQUIP(0, 0), gSaveContext.buttonStatus[EQUIP_SLOT_C_LEFT]);
        n = Unseat(sItemBtn[a2], 400); printf("item -> standing after %d frames\n", n); show("after item");
        n = Ride(0, 1200); printf("rode %d frames\n", n); PressA("probe");
    }
    return 0;
}
