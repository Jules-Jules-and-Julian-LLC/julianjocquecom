static const char* Act(EnKnight* k) { void* f = k->actionFunc;
#define N(n) if (f == EnKnight_##n) return #n;
    N(Stunned) N(RecoilFromDamage) N(LookAtOther) N(FallOver) N(Die) N(Dead) N(Blocking) N(Wait) N(GetBackUp) N(Strafe) N(TurnToPlayer) N(ApproachPlayer) N(Retreat) N(March) N(HeavyAttack) N(LowSwing) N(BasicSwing) N(JumpAttack) N(TelegraphHeavyAttack) N(JumpBackwards) return "other"; }
static EnKnight *A, *B;
static void KWorld(int seed, int cleft, int cright, f32 dist) { int i; Mesh_Clear(&sM); Floor(6000, 0); Load(); Rand_Seed(seed * 7919 + 1);
    BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_LEFT) = cleft; BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_C_RIGHT) = cright; INV_CONTENT(ITEM_DEKU_NUT) = ITEM_DEKU_NUT; AMMO(ITEM_DEKU_NUT) = 20; INV_CONTENT(ITEM_BOW) = ITEM_BOW; AMMO(ITEM_BOW) = 30;
    SET_EVENTINF(EVENTINF_INTRO_CS_WATCHED_IGOS_DU_IKANA); sSpawnIndex = 0; sTargetKnight = NULL; gSim.damage = 0;
    Sim_Spawn(PLAYER_FORM_HUMAN, 1398 - dist, 0, 2850, 0x4000); Draw();
    Actor_Spawn(&gPlay.actorCtx, &gPlay, ACTOR_EN_KNIGHT, 1398, 0, 2850, 0, 0, 0, EN_KNIGHT_PARAM_IGOS_MAIN); A = sThinKnightInstance; B = sWideKnightInstance; Draw(); }
static int Attacking(EnKnight* k) { return k->swordColliderActive != 0; }
static void KnightTrace(int seed) { int i; const char *a = "", *b = ""; KWorld(seed, ITEM_DEKU_NUT, ITEM_BOW, 300);
    for (i = 0; i < 400; i++) { Step(i < 60 ? P(0, 0, 0) : Go(A->actor.world.pos.x, A->actor.world.pos.z, DistTo(&A->actor) > 90 ? 40 : 0, (i % 40 == 0) ? BTN_CLEFT : 0)); if (a != Act(A) || b != Act(B)) { a = Act(A); b = Act(B); printf("%d A=%s B=%s target=%s linkdist=%.0f hpA=%d %s dmg=%d\n", i, a, b, sTargetKnight == A ? "A" : sTargetKnight == B ? "B" : "-", DistTo(&A->actor), (s8)A->actor.colChkInfo.health, LinkAct(), gSim.damage); } } }

/* ---- stats over a stretch of the fight ---- */
typedef struct { int stare, atkA, atkB, hitA, hitB, first, last; } Stat;
static int sPA, sPB, sHA, sHB; static Stat sS;
static void Watch(int t) { int a = Attacking(A), b = Attacking(B), x; if (a && !sPA) sS.atkA++; if (b && !sPB) sS.atkB++; sPA = a; sPB = b;
    x = (A->swordCollider.base.atFlags & AT_HIT) != 0; if (x && !sHA) sS.hitA++; sHA = x; x = (B->swordCollider.base.atFlags & AT_HIT) != 0; if (x && !sHB) sS.hitB++; sHB = x;
    if (B->actionFunc == EnKnight_LookAtOther) { if (!sS.stare) sS.first = t; sS.stare++; sS.last = t; } }
static int FaceErr(Actor* a) { s16 d = Math_Atan2S_XY(a->world.pos.z - gP->actor.world.pos.z, a->world.pos.x - gP->actor.world.pos.x) - gP->actor.shape.rot.y; return ABS_ALT(d); }
static Pad Near(EnKnight* k, f32 want, int b) { f32 d = DistTo(&k->actor); return Go(k->actor.world.pos.x, k->actor.world.pos.z, d > want + 15 ? 60 : d > want ? 30 : FaceErr(&k->actor) > 0x600 ? 14 : 0, b); }
static int sThrown, sBoth;
/* Link walks up to guard A and throws nuts until one stuns him. Returns the number of frames taken, or -1. */
static int StunA(void) { int i, cool = 0; void* at = NULL; for (i = 0; i < 1500; i++) { int go = cool == 0 && DistTo(&A->actor) < 95 && FaceErr(&A->actor) < 0x800 && gP->invincibilityTimer == 0 && Attacking(A);
        if (go) { cool = 30; sThrown++; } else if (cool) cool--; Step(cool > 22 ? P(0, 0, cool > 27 ? BTN_CLEFT : 0) : Near(A, 70, 0)); if (A->actionFunc == EnKnight_Stunned) { sBoth = B->actionFunc == EnKnight_Stunned; return i; } } return -1; }
/* after the stun: press B on frame k (0 = never). Returns the frame the hit counted, 0 if none. */
static int SecondHit(int k, int btn) { int i, hp = (s8)A->actor.colChkInfo.health; for (i = 1; i <= 50; i++) { Step(k && i >= k && i < k + 3 ? P(0, 0, btn) : (k && i >= k) ? P(0, 0, 0) : Near(A, 42, 0)); if ((s8)A->actor.colChkInfo.health < hp) return i; } return 0; }
static void Show(const char* t, int runs, double* v) { printf("  %-52s B stares %5.1f s of 60 | swings: B %4.1f, A %4.1f | Link loses %4.1f hearts\n", t, v[0] / (20.0 * runs), v[1] / runs, v[2] / runs, v[3] / (16.0 * runs)); }
static void Minute(int frames, double* v) { int i, d; memset(&sS, 0, sizeof(sS)); sPA = sPB = sHA = sHB = 1; d = gSim.damage; for (i = 0; i < frames; i++) { Step(Near(A, 70, 0)); Watch(i); } v[0] += sS.stare; v[1] += sS.atkB; v[2] += sS.atkA; v[3] += gSim.damage - d; }
/* finds the button frame that lands the slash in the middle of the window; leaves the fight just after that hit */
static int Glitch(void) { int k, h; for (k = 12; k < 26; k++) { Sim_Load(0); h = SecondHit(k, BTN_B); if (h >= 17 && h <= 27 && sTargetKnight == A && A->actionFunc != EnKnight_Stunned) return k; } return 0; }
/* quick spin: turn the stick once round, then B */
static int SpinHit(int k) { static const signed char dx[] = { 0, 60, 60, 60, 0, -60, -60, -60 }, dy[] = { 60, 60, 0, -60, -60, -60, 0, 60 }; int i, n, h = 0; int ha = (s8)A->actor.colChkInfo.health, hb = (s8)B->actor.colChkInfo.health, da = 0, db = 0;
    for (i = 1; i <= 50; i++) { n = i - k; Step(n >= 0 && n < 9 ? P(dx[(n * 2) & 7], dy[(n * 2) & 7], n >= 5 ? BTN_B : 0) : P(0, 0, 0)); if (!da && (s8)A->actor.colChkInfo.health < ha) da = i; if (!db && (s8)B->actor.colChkInfo.health < hb) db = i; } return da * 100 + db; }
static int Shoot2(int k, int btn) { int i, hp = (s8)A->actor.colChkInfo.health; for (i = 1; i <= 60; i++) { Step(P(0, 0, i < k ? (BTN_Z | btn) : BTN_Z)); if ((s8)A->actor.colChkInfo.health < hp) return i; } return 0; }
static void Knights(int n) {
    int s, k, i, ok = 0, took = 0, both = 0, bn = 0, bs = 0, sp = 0, sps = 0, nuts = 0, gl = 0, stuck[60] = { 0 }, tried[60] = { 0 }, bk[60] = { 0 }, bt[60] = { 0 }; double v[4][4] = { { 0 } }, vs[4] = { 0 };
    int wake = 0, waken = 0, bAtk = 0, duelF = 0, hitsB = 0, blkB = 0, nB = 0, fallB = 0, hitsN = 0, swN = 0, swB = 0, cur = 0, curn = 0, far[2] = { 0 }; if (!n) n = 60;
    for (s = 0; s < n; s++) { KWorld(s, ITEM_DEKU_NUT, ITEM_BOW, 300); sThrown = 0; i = StunA(); nuts += sThrown; if (i < 0) continue; Sim_Save(0);
        if (sBoth) { both++; for (k = 13; k < 22; k++) { int h; Sim_Load(0); h = SecondHit(k, BTN_B); if (h >= 17 && h <= 27) { bn++; for (i = 0; i < 100; i++) Step(Near(A, 70, 0)); if (sTargetKnight != NULL) bs++; break; } }
            for (k = 6; k < 20; k++) { int h; Sim_Load(0); h = SpinHit(k); if (h / 100 >= 15 && h / 100 <= 28 && h % 100 >= 15 && h % 100 <= 28) { EnKnight* t; sp++; for (i = 0; i < 100; i++) Step(Near(A, 70, 0)); t = sTargetKnight; if (t != NULL && (t == A ? B : A)->actionFunc == EnKnight_LookAtOther) sps++; break; } } continue; }
        ok++; took += i;
        for (k = 1; k <= 34; k++) { int h; Sim_Load(0); h = SecondHit(k, BTN_B); if (!h) continue; for (i = 0; i < 100; i++) Step(Near(A, 70, 0)); tried[h]++; bt[k]++; if (sTargetKnight == A) { stuck[h]++; bk[k]++; } }
        Sim_Load(0); Minute(1200, v[0]);
        KWorld(s, ITEM_DEKU_NUT, ITEM_BOW, 300); for (i = 0; i < 100; i++) Step(Near(A, 70, 0)); Minute(1200, v[3]); Sim_Load(0);
        if (!Glitch()) { continue; } gl++; Sim_Save(1); Minute(1200, v[1]); Sim_Load(1); sTargetKnight = NULL; Minute(1200, v[2]);
        /* ten minutes */ Sim_Load(1); for (i = 0; i < 12000; i++) Step(Near(A, 70, 0)); far[0]++; if (sTargetKnight == A && B->actionFunc == EnKnight_LookAtOther) far[1]++;
        /* curtain scene: the game freezes both guards for about 240 frames */ Sim_Load(1); sIgosInstance->inCurtainCutscene = true; for (i = 0; i < 240; i++) Step(P(0, 0, 0)); sIgosInstance->inCurtainCutscene = false; for (i = 0; i < 100; i++) Step(Near(A, 70, 0)); curn++; if (sTargetKnight == A && B->actionFunc == EnKnight_LookAtOther) cur++;
        /* duel: slash A whenever near, until he falls; does B ever swing? */
        { int t = 0, fell = 0; Sim_Load(1); memset(&sS, 0, sizeof(sS)); sPA = sPB = sHA = sHB = 1; for (i = 0; i < 4000; i++) { Step(Near(A, 42, (i % 14) < 2 ? BTN_B : 0)); Watch(i); if (!fell && A->actionFunc == EnKnight_FallOver) { fell = i; bAtk += sS.atkB; duelF += i; } if (fell && B->actionFunc != EnKnight_LookAtOther) { wake += i - fell; waken++; break; } } }
        /* beat the staring guard: does he ever raise his shield? */
        { int hp, w = 0; Sim_Load(1); for (i = 0; i < 100; i++) Step(Near(B, 42, 0)); hp = (s8)B->actor.colChkInfo.health; for (i = 0; i < 1200; i++) { Step(Near(B, 42, (i % 14) < 2 ? BTN_B : 0)); if (B->actionFunc == EnKnight_Blocking) blkB++; if ((s8)B->actor.colChkInfo.health <= 0) { fallB += i; nB++; break; } } }
        { Sim_Load(1); sTargetKnight = NULL; for (i = 0; i < 100; i++) Step(Near(B, 42, 0)); for (i = 0; i < 1200; i++) { Step(Near(B, 42, (i % 14) < 2 ? BTN_B : 0)); if (B->actionFunc == EnKnight_Blocking) hitsN++; if ((s8)B->actor.colChkInfo.health <= 0) { swN += i; swB++; break; } } }
    }
    printf("%d fights. A real Deku Nut stunned guard A alone in %d and both guards in %d (%.1f nuts per stun, first stun after %.1f s on average)\n", n, ok, both, nuts / (double)(ok + both), took / (20.0 * ok));
    printf("\nboth stunned, one sword hit on A in the window: somebody stuck 5 s later in %d of %d\nboth stunned, one quick spin that hits both in the window: one guard stuck in %d of %d\n", bs, bn, sps, sp);
    printf("\nframe on which the sword hit counts, after the stun -> B still stuck 5 s later:\n "); for (k = 0; k < 60; k++) if (tried[k]) printf(" %d:%d/%d", k, stuck[k], tried[k]);
    printf("\nframe on which B is pressed, after the stun -> B still stuck 5 s later:\n "); for (k = 0; k < 60; k++) if (bt[k]) printf(" %d:%d/%d", k, bk[k], bt[k]);
    printf("\n\nthe next 60 seconds, Link stays near guard A and does not hit again (%d fights):\n", gl); Show("no stun at all", ok, v[3]); Show("nut only (normal)", ok, v[0]); Show("nut, then sword in the window (the glitch)", gl, v[1]); Show("same, leftover note wiped by hand (control)", gl, v[2]);
    printf("\nafter ten minutes still staring: %d of %d\nstill staring after a curtain-burning pause of 240 frames: %d of %d\n", far[1], far[0], cur, curn);
    if (waken) printf("duel with A until he falls: %.1f s, B swung %.2f times; B woke up %.0f frames after A fell (%d duels)\n", duelF / (20.0 * waken), bAtk / (double)waken, wake / (double)waken, waken);
    printf("slashing the staring B: fell in %d of %d, after %.1f s, %d frames with his shield up; slashing a normal B: fell in %d, after %.1f s, %d frames with his shield up\n", nB, gl, nB ? fallB / (20.0 * nB) : 0, blkB, swB, swB ? swN / (20.0 * swB) : 0, hitsN);
}
/* second hit with an arrow: nut first (C-left), then Z held, bow button (C-right) pressed on frame k and held for m frames */
static void Arrows(void) { static const struct { int item; const char* n; } T[] = { { ITEM_BOW, "plain arrow" }, { ITEM_BOW_FIRE, "Fire Arrow" }, { ITEM_BOW_ICE, "Ice Arrow" }, { ITEM_BOW_LIGHT, "Light Arrow" } }; int t, k, m, s;
    printf("nut, then bow on frame k held m frames. Per hit frame after the stun: stuck / shots\n");
    for (t = 0; t < 4; t++) { int st[70] = { 0 }, tr[70] = { 0 }, best[12] = { 0 }, fights = 0, any = 0; for (s = 0; s < 60; s++) { int i, got = 0; KWorld(s, ITEM_DEKU_NUT, T[t].item, 300); if (StunA() < 0 || sBoth) continue; fights++; Sim_Save(0);
            for (k = 1; k <= 12; k++) for (m = 12; m <= 20; m += 2) { int h = 0, hp = (s8)A->actor.colChkInfo.health; Sim_Load(0); for (i = 1; i <= 50; i++) { Step(P(0, 0, i < k ? 0 : (BTN_Z | (i < k + m ? BTN_CRIGHT : 0)))); if (!h && (s8)A->actor.colChkInfo.health < hp) h = i; } if (!h) continue; for (i = 0; i < 80; i++) Step(Near(A, 70, 0)); tr[h]++; if (sTargetKnight == A && B->actionFunc == EnKnight_LookAtOther) { st[h]++; got = 1; } } any += got; }
        printf("  %s (%d fights, possible in %d):", T[t].n, fights, any); for (k = 0; k < 70; k++) if (tr[k]) printf(" %d:%d/%d", k, st[k], tr[k]); printf("\n"); } }
static void NutTrace(int seed) { int i, cool = 0; KWorld(seed, ITEM_DEKU_NUT, ITEM_BOW, 300); for (i = 0; i < 300; i++) { Actor* n; int go = cool == 0 && DistTo(&A->actor) < 95 && FaceErr(&A->actor) < 0x800; if (go) cool = 30; else if (cool) cool--; Step(cool > 22 ? P(0, 0, cool > 27 ? BTN_CLEFT : 0) : Near(A, 70, 0));
    if ((n = Find(ACTOR_EN_ARROW)) != NULL) { EnArrow* e = (EnArrow*)n; Sphere16* w = &A->bodyCollider.elements[0].dim.worldSphere; printf("%d nut at %.0f %.0f %.0f v %.0f quad %.0f,%.0f,%.0f at %x flags %x | A %s d %.0f face %x body %d %d %d r%d | Link %.0f %.0f\n", i, n->world.pos.x, n->world.pos.y, n->world.pos.z, n->speed, e->collider.dim.quad[0].x, e->collider.dim.quad[0].y, e->collider.dim.quad[0].z, e->collider.base.atFlags, e->collider.elem.atDmgInfo.dmgFlags, Act(A), DistTo(&A->actor), FaceErr(&A->actor), w->center.x, w->center.y, w->center.z, w->radius, gP->actor.world.pos.x, gP->actor.world.pos.z); } } }
