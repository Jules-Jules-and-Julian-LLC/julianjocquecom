static const char* W[2] = { "KOTAKE, repeat mushroom", "CURIOSITY SHOP, gold dust" };
int main(int argc, char** argv) {
    Cfg c, d; Res r; int w, i, seeds = (int)host_arg(argc, argv, "seeds", SEEDS); char b[96];
    static const char* A[8] = { "do nothing", "C button of the emptied fish bottle", "START, move the sold bottle to the empty C button", "START, put beans on the held button", "walk away", "", "START, move, then catch the fish", "B" };
    int mode = (int)host_arg(argc, argv, "mode", 0);
    if (mode == 0) { /* one run, told frame by frame */
        c = base((int)host_arg(argc, argv, "who", 1), (int)host_arg(argc, argv, "thing", 1)); c.verbose = (int)host_arg(argc, argv, "v", 1); c.act = (int)host_arg(argc, argv, "act", 0); c.delay = (int)host_arg(argc, argv, "delay", 0); c.seed = (int)host_arg(argc, argv, "seed", 1); c.close = (int)host_arg(argc, argv, "close", c.close);
        c.boxLen = host_arg(argc, argv, "box", c.boxLen); c.hand = host_arg(argc, argv, "hand", c.hand); host_run(run, &c, &r, sizeof(r)); return 0; }
    if (mode == 1) for (w = 1; w >= 0; w--) { /* how long is Link free */
        host_printf("== %s: how long is Link free before the payment? (%d random seeds each; text boxes of 25 frames, A pressed 5 frames later)\n", W[w], seeds);
        c = base(w, 0); many("control: no animal", c, 20);
        for (i = 1; i <= 2; i++) { c = base(w, i); if (i == 2) c.close = 0; snprintf_(b, i == 1 ? "fish, best spot" : "bugs, best spot"); many(b, c, seeds); }
        if (w) { c = base(1, 1); c.relX = -45; c.relZ = -28; c.relDir = -0x4000; many("control: fish poured out of reach (far end, sideways)", c, 50); c = base(1, 1); c.relX = 1; c.relZ = -33; c.relDir = 0; many("fish, poured with Link's back to the counter", c, seeds); c.relZ = -22; many("fish, same but one step out", c, seeds); c.relZ = -30; c.relDir = -0x8000; c.close = 1; many("fish, poured facing the counter, then step back up", c, seeds); }
        else { c = base(0, 1); c.close = 0; many("fish, without stepping up to it", c, seeds); }
    }
    if (mode == 2) for (w = 1; w >= 0; w--) { /* talk speed and hand distance */
        host_printf("== %s: fish, by speed of the talk (%d seeds each)\n", W[w], seeds);
        for (i = 10; i <= 70; i += 10) { c = base(w, 1); c.boxLen = i; c.seed = 1; bzero(&r, sizeof(r)); d = c; host_run(run, &d, &r, sizeof(r)); snprintf2_(b, i, r.talk); many(b, c, seeds); }
        host_printf("== %s: bugs, by speed of the talk\n", W[w]);
        for (i = 5; i <= 25; i += 10) { c = base(w, 2); c.close = 0; c.boxLen = i; c.react = i == 5 ? 1 : 5; bzero(&r, sizeof(r)); d = c; host_run(run, &d, &r, sizeof(r)); snprintf2_(b, i, r.talk); many(b, c, seeds); }
        host_printf("== %s: fish, by how far in front of Link it drops (the pose is made up)\n", W[w]);
        for (i = 10; i <= 40; i += 10) { c = base(w, 1); c.hand = i; snprintf3_(b, i + 5); many(b, c, seeds); }
    }
    if (mode == 3) for (w = 1; w >= 0; w--) { /* what Link does with the time: first press 1 second into the gap */
        host_printf("== %s: fish out, Link acts 20 frames (1 s) into the gap (%d seeds each)\n", W[w], seeds);
        for (i = 0; i < 8; i++) if (i != 5) { c = base(w, 1); c.act = i; c.delay = 20; many(A[i], c, seeds); }
        host_printf("   the same buttons without a fish, 20 frames after the gap would have begun\n");
        for (i = 1; i < 4; i++) { c = base(w, 0); c.act = i; c.delay = 20; many(A[i], c, 20); }
    }
    if (mode == 4) { c = base(1, 0); c.verbose = 1; c.act = 2; host_printf("== c035-0 as written: Curiosity Shop, no animal, START on the one free frame, sold bottle moved to the empty C-down\n"); host_run(leftover, &c, &r, sizeof(r)); }
    if (mode == 5) for (w = 1; w >= 0; w--) { host_printf("== %s, no animal: one press on frame +1 .. +12 after the last A press\n", W[w]);
        sweepAt("START, move the bottle to an empty C button", w, 2, 0); sweepAt("the same, holding R", w, 2, BTN_R); sweepAt("C button of an empty bottle", w, 1, 0); sweepAt("the same, holding R", w, 1, BTN_R);
        for (i = 2; i <= 4; i++) { mashAt("mash the C button of an empty bottle", w, i, 0); mashAt("the same, holding R", w, i, BTN_R); } }
    return 0;
}
