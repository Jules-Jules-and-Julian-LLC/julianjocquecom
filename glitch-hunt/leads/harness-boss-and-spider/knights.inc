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
static int sThrown, sBlocked;
/* Link walks up to guard A and throws nuts until one stuns him. Returns the number of frames taken, or -1. */
static int StunA(void) { int i, cool = 0; void* at = NULL; for (i = 0; i < 1500; i++) { int go = cool == 0 && DistTo(&A->actor) < 95 && FaceErr(&A->actor) < 0x800 && gP->invincibilityTimer == 0 && Attacking(A);
        if (go) { cool = 30; sThrown++; } else if (cool) cool--; Step(cool > 22 ? P(0, 0, cool > 27 ? BTN_CLEFT : 0) : Near(A, 70, 0)); if (A->actionFunc == EnKnight_Stunned) return i; } return -1; }
/* after the stun: press B on frame k (0 = never). Returns the frame the hit counted, 0 if none. */
static int SecondHit(int k, int btn) { int i, hp = (s8)A->actor.colChkInfo.health; for (i = 1; i <= 50; i++) { Step(k && i >= k && i < k + 3 ? P(0, 0, btn) : (k && i >= k) ? P(0, 0, 0) : Near(A, 42, 0)); if ((s8)A->actor.colChkInfo.health < hp) return i; } return 0; }
static void Show(const char* t, int runs, long* v) { printf("  %-58s B stares %5.1f s of 60, B attacks %5.1f, A attacks %5.1f, blows on Link from B %5.1f, from A %5.1f\n", t, v[0] / (20.0 * runs), v[1] / (double)runs, v[2] / (double)runs, v[3] / (double)runs, v[4] / (double)runs); }
static void Minute(int frames) { int i; memset(&sS, 0, sizeof(sS)); sPA = sPB = sHA = sHB = 1; for (i = 0; i < frames; i++) { Step(Near(A, 70, 0)); Watch(i); } }
static void Knights(int n) {
    int s, k, ok = 0, took = 0; long v[6][5]; static int reg[60], stuck[60], tried[60]; memset(v, 0, sizeof(v)); if (!n) n = 40;
    for (s = 0; s < n; s++) { int i, mode; KWorld(s, ITEM_DEKU_NUT, ITEM_BOW, 300); i = StunA(); if (i < 0) continue; ok++; took += i; Sim_Save(0);
        for (k = 1; k <= 34; k++) { int h; Sim_Load(0); h = SecondHit(k, BTN_B); if (!h) continue; for (i = 0; i < 100; i++) Step(Near(A, 70, 0)); tried[h]++; if (sTargetKnight == A) stuck[h]++; }
        for (mode = 0; mode < 4; mode++) { int h; Sim_Load(0); if (mode == 1) for (k = 13; k < 22; k++) { Sim_Load(0); h = SecondHit(k, BTN_B); if (h >= 17 && h <= 27) break; }
            if (mode == 1 && !(h >= 17 && h <= 27)) { printf("  seed %d: no hit in the window\n", s); }
            if (mode == 2) { for (k = 13; k < 22; k++) { Sim_Load(0); h = SecondHit(k, BTN_B); if (h >= 17 && h <= 27) break; } sTargetKnight = NULL; } /* same hit, but the forgotten note is wiped by hand */
            if (mode == 3) { Sim_Load(0); KWorld(s, ITEM_DEKU_NUT, ITEM_BOW, 300); for (i = 0; i < 100; i++) Step(Near(A, 70, 0)); }
            Minute(1200); v[mode][0] += sS.stare; v[mode][1] += sS.atkB; v[mode][2] += sS.atkA; v[mode][3] += sS.hitB; v[mode][4] += sS.hitA; } }
    printf("%d fights, guard A stunned by a real Deku Nut in %d (on average after %.1f s, %d nuts thrown in all)\n", n, ok, took / (20.0 * ok), sThrown);
    printf("\nframe (after the stun began) on which the sword hit counted -> other guard still stuck 5 s later:\n"); for (k = 0; k < 60; k++) if (tried[k]) printf("  frame %2d (%.2f s): %d of %d\n", k, k / 20.0, stuck[k], tried[k]);
    printf("\nthe next 60 seconds, Link stays near guard A and does not hit again:\n"); Show("no stun at all", ok, v[3]); Show("nut only (normal)", ok, v[0]); Show("nut, then sword in the window (the glitch)", ok, v[1]); Show("same, but the leftover note wiped by hand (control)", ok, v[2]);
}
