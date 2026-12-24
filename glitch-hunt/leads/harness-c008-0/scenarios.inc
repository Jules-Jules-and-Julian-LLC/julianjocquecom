/* scenarios, one per command line word */
static int sN = 4, sType, sHoldAt = -1, sHoldLen; static u32 sHold1, sHold2;

/* 1. throttle: N extra translucent commands for frames 20..59 */
static void Sc_Throttle(PlayState* play, int f) { gFill = (f >= 20 && f < 60) ? sN : 0; }

/* 2. K bursts of one kind on the same frame, then optionally the player goes into a state that freezes actors */
static void Sc_Burst(PlayState* play, int f) {
    int i;
    if (f == 20) for (i = 0; i < sN; i++) Actor_Spawn(&play->actorCtx, play, ACTOR_EN_CLEAR_TAG, i * 60.0f, 0.0f, 0.0f, 0, 0, 0, sType);
    gPl->stateFlags1 = (f >= sHoldAt && f < sHoldAt + sHoldLen) ? sHold1 : 0;
    gPl->stateFlags2 = (f >= sHoldAt && f < sHoldAt + sHoldLen) ? sHold2 : 0;
}
/* 3. K real bombs whose fuses end on the same frame */
static void Sc_Bombs(PlayState* play, int f) {
    int i;
    if (f == 5) for (i = 0; i < sN; i++) {
        EnBom* b = (EnBom*)Actor_Spawn(&play->actorCtx, play, ACTOR_EN_BOM, i * 60.0f, 0.0f, 0.0f, (sType == 1 && i == 0), 0, 0, BOMB_TYPE_BODY);
        if (b == NULL) { printf("bomb spawn failed\n"); exit(1); }
        b->timer = 15;
    }
    gPl->stateFlags1 = (f >= sHoldAt && f < sHoldAt + sHoldLen) ? sHold1 : 0;
    gPl->stateFlags2 = (f >= sHoldAt && f < sHoldAt + sHoldLen) ? sHold2 : 0;
}
/* 4. what a player can do: drop sN bombs sGap updates apart (normal 70-update fuse), stand among them and use the
 *    Blast Mask at update sMask. The mask's bomb is spawned exactly as z_player.c:3866-3873 does (type bomb, timer 0);
 *    the other bombs are set off by the REAL collision code (AC hit in EnBom_Update), not by this harness. */
static int sHana, sStart = 5, sGap = 12, sMask = 50, sSpread = 40, sKeg; static EnBom* sB[8]; static int sBoomAt[8], sNumB;
static void Drop(PlayState* play, f32 x, f32 z, int type, int now) {
    EnBom* b = (EnBom*)Actor_Spawn(&play->actorCtx, play, ACTOR_EN_BOM, x, now ? 40.0f : 0.0f, z, type, 0, 0, BOMB_TYPE_BODY);
    if (b == NULL) { printf("bomb spawn failed\n"); exit(1); }
    if (now) b->timer = 0;
    sBoomAt[sNumB] = -1; sB[sNumB++] = b;
}
static void Sc_Chain(PlayState* play, int f) {
    int i;
    for (i = 0; i < sNumB; i++) if (sBoomAt[i] < 0 && sB[i]->actor.params == BOMB_TYPE_EXPLOSION) sBoomAt[i] = f - 1;
    for (i = 0; i < sN; i++) if (f == sStart + i * sGap) Drop(play, sSpread * Math_CosS(i * 0x5555), sSpread * Math_SinS(i * 0x5555), i < sKeg, 0);
    if (sMask > 0 && f == sMask) Drop(play, 0, 0, 0, 1);
    if (gSnow && f == 0) { play->envCtx.precipitation[PRECIP_SNOW_CUR] = play->envCtx.precipitation[PRECIP_SNOW_MAX] = 128; /* z_kankyo.c:789-791 */
        Actor_Spawn(&play->actorCtx, play, ACTOR_OBJECT_KANKYO, 0, 0, 0, 0, 0, 0, 3); }
    if (sHana && f == 2) { Actor* a = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_HANABI, 0, 800.0f, 0, 0, 0, 0, 0); a->home.rot.x = 0x12C; }
    gPl->stateFlags1 = (f >= sHoldAt && f < sHoldAt + sHoldLen) ? sHold1 : 0;
    gPl->stateFlags2 = (f >= sHoldAt && f < sHoldAt + sHoldLen) ? sHold2 : 0;
}
/* 4b. a steady stream: from update sStart drop a normal bomb whenever the game would allow it (fewer than 3 actors in the
 *     EXPLOSIVES list, z_player.c:4556-4562) and sGap updates have passed, sN bombs in all, sSpread units from the centre. */
static void Sc_Stream(PlayState* play, int f) {
    static int last = -1000, n;
    if (gSnow && f == 0) { play->envCtx.precipitation[PRECIP_SNOW_CUR] = play->envCtx.precipitation[PRECIP_SNOW_MAX] = 128; Actor_Spawn(&play->actorCtx, play, ACTOR_OBJECT_KANKYO, 0, 0, 0, 0, 0, 0, 3); }
    if (sHana && f == 2) { Actor* a = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_HANABI, 0, 800.0f, 0, 0, 0, 0, 0); a->home.rot.x = 0x384; }
    if (f >= sStart && n < sN && f - last >= sGap && play->actorCtx.actorLists[ACTORCAT_EXPLOSIVES].length < 3) {
        sNumB = 0; Drop(play, sSpread * Math_CosS(n * 0x5555), sSpread * Math_SinS(n * 0x5555), 0, 0); sNumB = 0; last = f; n++;
    }
}
/* 5. the six powder-keg blasts, 6 updates apart, of Goht's death cutscene (z_boss_hakugin.c:2585-2593). Goht itself is not drawn. */
static void Sc_Goht(PlayState* play, int f) {
    static const s16 at[6][2] = { { 0, 180 }, { -90, 80 }, { 90, 80 }, { 80, -100 }, { -80, -100 }, { 0, 0 } }; /* rough body-part spots */
    int i = (f - 10) / 6;
    if (gSnow && f == 0) { play->envCtx.precipitation[PRECIP_SNOW_CUR] = play->envCtx.precipitation[PRECIP_SNOW_MAX] = 128; Actor_Spawn(&play->actorCtx, play, ACTOR_OBJECT_KANKYO, 0, 0, 0, 0, 0, 0, 3); }
    if (f >= 10 && (f - 10) % 6 == 0 && i < 6) Drop(play, at[i][0], at[i][1], 1, 1);
}
static void Sc_Fireworks(PlayState* play, int f) {
    if (f == 2) { int i; for (i = 0; i < sN; i++) { Actor* a = Actor_Spawn(&play->actorCtx, play, ACTOR_EN_HANABI, 0, 800.0f, 0, 0, 0, 0, 0); a->home.rot.x = sType; } }
}
static void Run(int frames, int verbose) {
    int i, drops = 0, maxX = 0, maxO = 0, firstDrop = -1, lastDrop = -1; double msDrop = 0, msOk = 0, msAll = 0, nominal = 0; int nOk = 0, j; static double ok[1000];
    for (i = 0; i < frames; i++) {
        u32 sw = gSwaps, ts = gTasksStarted; FrameLog l = Step();
        if (l.xlu > maxX) maxX = l.xlu; if (l.opa > maxO) maxO = l.opa;
        if (l.dropped) { drops++; msDrop += l.ms; if (firstDrop < 0) firstDrop = i; lastDrop = i; } else if (i > 6) { msOk += l.ms; nOk++; if (nOk <= 1000) ok[nOk - 1] = l.ms; }
        if (i > 6) msAll += l.ms;
        if (verbose) printf("update %3d  xlu %4d%s  bursts %2d  soft sprites %3d  took %5.1f ms  %s\n", i, l.xlu, l.xlu > 0x800 ? "!" : " ", CountTags(), CountSs(), l.ms, l.dropped ? "NOT SUBMITTED" : "submitted");
    }
    printf("updates %d  max xlu %d of 2048  max opaque pool %d of 13184  not submitted %d", frames, maxX, maxO, drops);
    if (drops) printf(" (updates %d..%d)  mean %.1f ms each", firstDrop, lastDrop, msDrop / drops);
    if (nOk) printf("  submitted: mean %.1f ms each", msOk / nOk);
    { int n = nOk > 1000 ? 1000 : nOk; /* normal update time = median of the submitted updates */
      for (i = 1; i < n; i++) { double t = ok[i]; for (j = i; j > 0 && ok[j - 1] > t; j--) ok[j] = ok[j - 1]; ok[j] = t; }
      nominal = n ? ok[n / 2] : 0; }
    printf("  time gained %.0f ms", nominal * (frames - 7) - msAll); /* against every update taking the normal time */
    printf("  longest still picture %.0f ms  RCP tasks %u  RCP timeouts %d\n", gLongestHold / 46875.0, gTasksStarted, gTimeouts);
}
int main(int argc, char** argv) {
    const char* m = argc > 1 ? argv[1] : "throttle"; int floor = 0, water = 0, frames = 80, v = 0, i;
    for (i = 2; i < argc; i++) {
        char* a = argv[i]; char* e = a; while (*e && *e != '=') e++; if (*e) *e++ = 0;
        if (!strcmp(a, "n")) sN = atoi(e); else if (!strcmp(a, "type")) sType = atoi(e); else if (!strcmp(a, "floor")) floor = atoi(e);
        else if (!strcmp(a, "water")) water = atoi(e); else if (!strcmp(a, "frames")) frames = atoi(e); else if (!strcmp(a, "v")) v = atoi(e);
        else if (!strcmp(a, "cpu")) gCpuMs = atof(e); else if (!strcmp(a, "rdp")) gRdpMs = atof(e); else if (!strcmp(a, "fill")) gFill = atoi(e);
        else if (!strcmp(a, "start")) sStart = atoi(e); else if (!strcmp(a, "hanabi")) sHana = atoi(e); else if (!strcmp(a, "snow")) gSnow = atoi(e); else if (!strcmp(a, "rain")) gRain = atoi(e); else if (!strcmp(a, "gap")) sGap = atoi(e); else if (!strcmp(a, "mask")) sMask = atoi(e); else if (!strcmp(a, "spread")) sSpread = atoi(e); else if (!strcmp(a, "keg")) sKeg = atoi(e);
        else if (!strcmp(a, "holdat")) sHoldAt = atoi(e); else if (!strcmp(a, "holdlen")) sHoldLen = atoi(e);
        else if (!strcmp(a, "hold")) { if (!strcmp(e, "ocarina")) sHold2 = PLAYER_STATE2_USING_OCARINA; else if (!strcmp(e, "mask")) sHold1 = PLAYER_STATE1_2;
             else if (!strcmp(e, "talk")) sHold1 = PLAYER_STATE1_TALKING; else if (!strcmp(e, "cs")) sHold1 = PLAYER_STATE1_20000000; }
        else { printf("unknown option %s\n", a); return 1; }
    }
    if (!strcmp(m, "throttle")) gScenario = Sc_Throttle; else if (!strcmp(m, "burst")) gScenario = Sc_Burst;
    else if (!strcmp(m, "bombs")) gScenario = Sc_Bombs; else if (!strcmp(m, "chain")) gScenario = Sc_Chain; else if (!strcmp(m, "stream")) gScenario = Sc_Stream; else if (!strcmp(m, "goht")) gScenario = Sc_Goht; else if (!strcmp(m, "fireworks")) gScenario = Sc_Fireworks; else { printf("unknown scenario\n"); return 1; }
    Boot(floor, water);
    Run(frames, v);
    if (sNumB) { printf("explosions started on updates:"); for (i = 0; i < sNumB; i++) printf(" %d", sBoomAt[i]); printf("\n"); }
    if (v > 1) { printf("stand-ins that were called:"); for (i = 0; i < sNumStub; i++) printf(" %s(%d)", sStubName[i], sStubCount[i]); printf("\n"); }
    return 0;
}
