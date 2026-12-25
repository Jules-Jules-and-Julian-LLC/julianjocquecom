static void smoke(void) {
    int i;
    gVerbose = 1;
    start(328, 0, 0x4000, 0, 0); show(0);
    { int n = aimUp(76); printf("aim took %d frames, pitch %d\n", n, gP->actor.focus.rot.x * 360 / 65536); }
    F = 0; gHitF = 0;
    step(pad(0, 0, 0)); for (i = 0; i < 100; i++) step(pad(0, 0, 0));
}
int main(int argc, char** argv) {
    if (argc > 1 && !strcmp(argv[1], "smoke")) smoke();
    return 0;
}
