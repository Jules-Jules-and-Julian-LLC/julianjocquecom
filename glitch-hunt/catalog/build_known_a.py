#!/usr/bin/env python3
"""Builds catalog/known-a.json and catalog/known-a.md (half A of the documented-glitch catalogue).

Run:  python3 catalog/build_known_a.py [--decomp /home/user/zeldaret/mm]
Every code_ref is checked against the decomp checkout (file exists, function is defined in it);
refs that fail are dropped and printed. Nothing here needs a ROM.

Provenance convention used in the `cause` field:
  "Community:"  = explanation as given by a community source (search-result text or randomizer tooltip).
  "Decomp:"     = this agent's reading/grep of zeldaret/mm; a pointer to where to look, not a proof.
  "Unexplained" = no cause found in any source reached.
"""
import json, os, re, sys

DECOMP = "/home/user/zeldaret/mm"
if "--decomp" in sys.argv:
    DECOMP = sys.argv[sys.argv.index("--decomp") + 1]
HERE = os.path.dirname(os.path.abspath(__file__))

# ---- source URLs (all found by web search; none could be fetched directly from this sandbox) ----
S = dict(
    ZSR="https://www.zeldaspeedruns.com/mm/",
    ISG="https://www.zeldaspeedruns.com/mm/tech/infinite-sword-glitch",
    HOVER="https://www.zeldaspeedruns.com/mm/tech/hovering",
    WS="https://www.zeldaspeedruns.com/mm/tech/weirdshot",
    AS="https://zeldaspeedruns.com/mm/tech/action-swap",
    TS="https://www.zeldaspeedruns.com/mm/tech/timestop",
    MOVE="https://www.zeldaspeedruns.com/mm/knowledge/movement-mechanics",
    TIPS="https://www.zeldaspeedruns.com/mm/knowledge/general-tips",
    MISC="https://www.zeldaspeedruns.com/mm/knowledge/misc-resources-and-tutorials",
    SRMP="https://www.zeldaspeedruns.com/mm/srm/srm-primer",
    SRMS="https://www.zeldaspeedruns.com/mm/srm/srm-setups",
    GROTTO="https://www.zeldaspeedruns.com/mm/srm/grotto-overlay-srm",
    OWL="https://www.zeldaspeedruns.com/mm/srm/owl-statue-srm",
    DG="https://zeldaspeedruns.com/mm/srm/deku-guard-srm",
    D0="https://www.zeldaspeedruns.com/mm/misc/0th-day",
    ALT="https://www.zeldaspeedruns.com/mm/lz/alternate-exit",
    LZ="https://www.zeldaspeedruns.com/mm/lz/lz-technical-details",
    MTN="https://web.zeldaspeedruns.com/mm/area/mountain",
    OCEAN="https://web.zeldaspeedruns.com/mm/area/ocean",
    SWAMP="https://web.zeldaspeedruns.com/mm/area/swamp",
    F_MM="https://zeldaspeedruns.fandom.com/wiki/Majora's_Mask",
    F_HOVER="https://zeldaspeedruns.fandom.com/wiki/Hovering_(MM)",
    F_MEGA="https://zeldaspeedruns.fandom.com/wiki/Mega_Flip",
    F_BH="https://zeldaspeedruns.fandom.com/wiki/Bomb_Hover",
    T_GL="https://tasvideos.org/9546S",
    T_LOW="https://tasvideos.org/5678S",
    T_GEG="https://tasvideos.org/7685S",
    T_GEGT="https://tasvideos.org/Forum/Topics/23547",
    T_3194="https://tasvideos.org/Forum/Topics/11405",
    T_6946="https://tasvideos.org/6946S",
    T_GAME="https://tasvideos.org/399G",
    T_THREAD="https://tasvideos.org/Forum/Topics/267",
    T_ACE="https://tasvideos.org/4351M",
    REV="https://tcrf.net/The_Legend_of_Zelda:_Majora's_Mask/Program_Revision_Differences",
    BUGS="https://tcrf.net/Bugs:The_Legend_of_Zelda:_Majora%27s_Mask",
    ZW="https://zeldawiki.wiki/wiki/Glitches_in_Majora%27s_Mask",
    ZF="https://zelda.fandom.com/wiki/Glitches_in_Majora's_Mask",
    ZX="https://www.zeldaxtreme.com/majoras-mask/glitches/",
    ZA="https://zelda-archive.fandom.com/wiki/The_Legend_of_Zelda:_Majora's_Mask_Glitches",
    ZC="https://www.jaytheham.com/zcw/Majora%27s_Mask_Any_Item_Epona",
    ZC_ANY="http://www.jaytheham.com/zcw/Majora's_Mask_Any_Item_Epona_-_Epona_Anywhere.html",
    ZC_SW="https://www.jaytheham.com/zcw/Majora's_Mask_Any_Item_Epona_-_Unforge_the_Sword.html",
    GF_EP="https://gamefaqs.gamespot.com/boards/877120-the-legend-of-zelda-majoras-mask-3d/71383760",
    MMR="https://github.com/ZoeyZolotova/mm-rando/blob/dev/MMR.Randomizer/Resources/REQ_GLITCH.txt",
    OOTMM="https://github.com/OoTMM/OoTMM/blob/master/packages/core/src/settings/tricks.ts",
    NOHOVER="https://www.speedrun.com/mm/guides/f9c7u",
    SDA="https://speeddemosarchive.com/ZeldaMajorasMask.html",
    K_MOON="https://kotaku.com/players-find-holy-grail-of-majoras-mask-speedrunning-1839861856",
    K_TEST="https://kotaku.com/majoras-mask-glitch-warps-players-into-developer-test-r-1840199065",
    K_SUB1H="https://kotaku.com/majoras-mask-speedrunners-get-world-record-under-an-hou-1837521070",
    NL_IDX="https://www.nintendolife.com/news/2014/01/speedrunner_alert_majoras_mask_glitch_allows_unexpected_warps",
    ZD10="https://www.zeldadungeon.net/?p=36940",
    DAY4="https://setsideb.com/?p=11515",
    YT_GORMAN="https://www.youtube.com/watch?v=krEp-s81CW0",
    GLW="https://glitches.fandom.com/wiki/The_Legend_of_Zelda:_Majora's_Mask",
    STRAT="https://strategywiki.org/wiki/The_Legend_of_Zelda:_Majora%27s_Mask/Glitches",
    ZDW_ISG="https://zeldadungeon.net/wiki/Infinite_Sword_Glitch",
    SDA_JP="https://forum.speeddemosarchive.com/post/separate_categories_for_english_and_japanese_majoras_mask_8.html",
    IDX="https://www.zeldaspeedruns.com/mm/warpglitches/index-warp",
    D0W="https://www.zeldaspeedruns.com/mm/warpglitches/0th-day-warp",
    MAYOR="https://www.zeldaspeedruns.com/mm/warpglitches/mayors-warps",
    EWW="https://www.zeldaspeedruns.com/mm/warpglitches/epona-wrong-warp",
    CWW="https://www.zeldaspeedruns.com/mm/warpglitches/cutscene-wrong-warp",
    OWW="https://www.zeldaspeedruns.com/mm/warpglitches/owl-wrong-warp",
    ZCLIP="https://www.zeldaspeedruns.com/mm/tech/zora-clipping",
    FLYZ="https://www.zeldaspeedruns.com/mm/tech/flying-zora-glitch",
    F_CLIP="https://zeldaspeedruns.fandom.com/wiki/Clipping_(MM)",
    GMISS="https://www.zsr.gg/mm3d/tech/goron-missile",
    RESET="https://www.resetera.com/threads/new-majoras-mask-glitch-allows-for-debug-menu-access-index-warp-text-overflow.134231/",
    ZC_HUB="http://jaytheham.com/zcw/Majora's_Mask_Glitches.html",
    ZC_MISC="https://www.jaytheham.com/zcw/Majora%27s_Mask_Miscellaneous_Glitches",
    ZC_ISG="https://www.jaytheham.com/zcw/Majora's_Mask_Miscellaneous_Glitches_-_Infinite_Sword_Glitch.html",
    ZC_AIR="http://jaytheham.com/zcw/Majora's_Mask_Miscellaneous_Glitches_-_Air_Surfing.html",
    ZC_DR="https://www.jaytheham.com/zcw/Majora's_Mask_Miscellaneous_Glitches_-_Day_Reset.html",
    ZC_DR2="http://www.jaytheham.com/zcw/Majora's_Mask_Miscellaneous_Glitches_-_Day_Reset_II.html",
    ZC_HH="http://www.jaytheham.com/zcw/Majora's_Mask_Miscellaneous_Glitches_-_High_Hanger.html",
    ZC_ALT="https://www.jaytheham.com/zcw/Majora's_Mask_Miscellaneous_Glitches_-_Alternate_Ranch.html",
    ZC_WW="https://www.jaytheham.com/zcw/Majora's_Mask_Miscellaneous_Glitches_-_Wrong_Warp.html",
    ZC_SOT="https://www.jaytheham.com/zcw/Majora%27s_Mask_Miscellaneous_Glitches_-_Song_of_Time_Storage.html",
    ZC_4D="https://www.jaytheham.com/zcw/Majora's_Mask_Miscellaneous_Glitches_-_The_4th_Day.html",
    ZC_STOP="https://www.jaytheham.com/zcw/Majora's_Mask_Miscellaneous_Glitches_-_Stop_Time.html",
    ZC_VER="https://www.jaytheham.com/zcw/Majora's_Mask_Glitches_-_Version_Guide.html",
    ZC_DEFY="http://jaytheham.com/zcw/Majora's_Mask_Any_Item_Epona_-_Defy_Tatl",
    ZC_HOUSE="https://www.jaytheham.com/zcw/Majora's_Mask_Any_Item_Epona_-_Housetrained_Horse.html",
    ZC_GROT="http://www.jaytheham.com/zcw/Majora's_Mask_Any_Item_Epona_-_Grotto_Epona.html",
    ZC_MHW="http://jaytheham.com/zcw/Majora's_Mask_Any_Item_Epona_-_Mayors_Horse_Warp.html",
    ZC_SKY="http://jaytheham.com/zcw/Majora's_Mask_Any_Item_Epona_-_Wrong_Sky.html",
    SW="https://scripterswar.com/zelda/mm",
    ANJU="https://gamefaqs.gamespot.com/n64/197770-the-legend-of-zelda-majoras-mask/faqs/10492",
    CGS="http://wilmabainbridge.com/centerforglitchstudies/majora1.html",
    GR26="https://www.gamesradar.com/games/the-legend-of-zelda/after-28-years-new-zelda-ocarina-of-time-glitch-completely-changes-2-major-boss-fights-and-speedrunners-are-scrambling-to-figure-out-the-implications/",
    NW26="https://nintendowire.com/news/2026/10/14/zelda-ocarina-of-time-speedrunner-discovers-new-glitch-that-may-change-speedrunning-after-28-years/",
    PB_RULES="https://pastebin.com/QTLsN52h",
    PB_CHG="https://pastebin.com/0E3db74y",
    GBBK="https://www.speedrun.com/post/jvg9v",
    YT_SHBK="https://www.youtube.com/watch?v=ek6fVVNcAG0",
    YT_STBK="https://www.youtube.com/watch?v=Nw8i5XeLbew",
    YT_CLIFF="https://www.youtube.com/watch?v=9EvSt-pUt5Q",
    YT_GROT="https://www.youtube.com/watch?v=YTLs5TnywpA",
    GF_BOARD="https://gamefaqs.gamespot.com/boards/197770-the-legend-of-zelda-majoras-mask/67212600",
    ZDF_SEQ="https://www.zeldadungeon.net/forum/threads/sequence-breaking.34374/",
    T_3194S="https://tasvideos.org/3194S",
    T_267="https://tasvideos.org/Forum/Topics/267?Highlight=383215&CurrentPage=65&PageSize=25&Sort=CreateTimestamp",
    SRC_100JP="https://www.speedrun.com/mm/guides/yax5s",
    SRC_ANY="https://www.speedrun.com/mm/guides/ftv5w",
    AVID="https://avidachievers.com/speedruns/majoras-mask-speedrun-guide/",
    IA_337="https://archive.org/details/ZeldaMajorasMask_337",
)

PL = "src/overlays/actors/ovl_player_actor/z_player.c"
A = "src/overlays/actors/ovl_%s/z_%s.c"


def act(d, fn):
    return (A % (d, d.lower())) + ":" + fn


def pl(*fns):
    return [PL + ":" + f for f in fns]


R_ISG = pl("func_8082FA5C", "func_8082DC38", "func_808401F4")
R_DMG = pl("func_80834600", "func_80833B18")
R_INV = pl("func_80833998")
R_BOM = [act("En_Bom", "EnBom_Explode"), act("En_Bom", "EnBom_Update")]
R_BG = ["src/code/z_actor.c:Actor_UpdateBgCheckInfo"] + pl("Player_ProcessSceneCollision")
R_VOID = pl("Player_HandleExitsAndVoids", "func_80834600") + ["src/code/z_play.c:func_80169EFC", "src/code/z_play.c:func_80169FDC"]
R_HORSE = ["src/code/z_horse.c:Horse_SpawnOverworld", "src/code/z_horse.c:Horse_Spawn"] + pl("Player_Action_52", "Player_Action_53") + [act("En_Horse", "EnHorse_Update")]
R_SRM = ["src/code/z_actor.c:Actor_Delete", "src/code/z_actor.c:Actor_Kill", "src/code/z_actor.c:Actor_OfferCarry"] + pl("Player_DetachHeldActor")
R_OWL = ["src/overlays/kaleido_scope/ovl_kaleido_scope/z_kaleido_map.c:KaleidoScope_UpdateWorldMapCursor",
         "src/overlays/kaleido_scope/ovl_kaleido_scope/z_kaleido_scope_NES.c:KaleidoScope_Update",
         "src/code/z_sram_NES.c:Sram_ActivateOwl", act("En_Test7", "EnTest7_WarpCsWarp")]
R_HOOK = [act("Arms_Hook", "ArmsHook_Shoot")] + pl("Player_InitHookshotIA", "Player_UpdateCamAndSeqModes")
R_DAY = [act("En_Test4", "EnTest4_HandleDayNightSwap"), "src/code/z_actor.c:Actor_KillAllOnHalfDayChange"]
R_JUMP = pl("func_808373F8", "func_8083827C", "Player_Action_25")
R_GORON = pl("Player_Action_96")
R_ZORA = pl("Player_Action_56", "Player_Action_28")
R_DEKU = pl("Player_Action_94", "Player_Action_93")
R_ITEM = pl("Player_ItemToItemAction", "Player_ProcessItemButtons", "Player_UseItem", "Player_UpperAction_ChangeHeldItem")
R_DOOR = pl("Player_ActionHandler_1", "Player_Door_Sliding", "Player_Door_Knob")

ALL = "all N64-engine releases (JP 1.0/1.1, US, EU 1.0/1.1, GC, VC); not re-checked per build"
ENG = "US/EU (and GC/VC builds of them); not JP"
JP = "JP 1.0/1.1 only"
RANDO = "N64 US (documented as a randomizer logic trick; vanilla behaviour)"

E = []


def e(name, aliases, versions, do, effect, cause, refs, year, src, cat):
    E.append(dict(name=name, aliases=aliases, versions=versions, do=do, effect=effect, cause=cause,
                  code_refs=refs, year=year, sources=[S[k] for k in src], category=cat))


M, C, H = "movement-collision", "skips-sequence-breaks", "epona-horses"

# ------------------------------------------------------------------ ISG and hover family
e("Infinite Sword Glitch", ["ISG"], ALL,
  "Crouch-stab (shield + B) and interrupt the stab by interacting with something (grab a bomb/object, talk, read a sign, get hit by an explosion on the right frame).",
  "The sword's attack hitbox stays active after the swing; walking into things hits them. Ends on a new sword swing, crouch, some damage, or leaving the area.",
  "Community: the sword hitbox 'remains in its attacking state after the attack has finished'. Decomp: meleeWeaponState is set in func_8082FA5C and only cleared by func_8082DC38, which is called from specific action transitions; an action change forced by an interaction skips that call, and Player_UpdateCommon keeps arming the melee quads while the state is non-zero.",
  R_ISG + pl("Player_UpdateCommon"), None, ["ISG", "BUGS", "ZDW_ISG", "ZX"], M)
e("Power crouch stab (inherited damage)", ["power crouch stab"], "documented for OoT; MM status not confirmed in sources reached",
  "Do a strong attack (jump slash etc.), then crouch-stab; an ISG started from it keeps that power.",
  "Crouch stab / ISG deals the damage of the previous attack.",
  "Community: crouch stab does not set its own damage, so the previous attack's value is reused. Decomp: not checked for MM.",
  pl("func_8082FA5C"), None, ["ZDW_ISG"], M)
e("Bomb hover", ["hovering", "ISG hover", "long bomb hover", "extremely long bomb hover"], ALL,
  "With ISG active, backflip and hold shield so an explosion is blocked in mid-air; repeat with another bomb each hop.",
  "Each shielded mid-air hit freezes Link's height and gives a fresh backflip, gaining height or crossing any gap.",
  "Community: 'shielded damage in midair makes Link stick in place'; ISG is required so Link can act between hits. Decomp: shield-hit branch of the player damage handler (func_80834600 -> func_80833B18) gives the recoil without a falling state.",
  R_ISG + R_DMG + R_BOM, None, ["HOVER", "F_HOVER", "F_BH", "ZX", "MMR"], M)
e("Bombchu hover", ["chu hover"], ALL,
  "Same as bomb hover, but drop a Bombchu and backflip onto its explosion; chus explode on a fixed timer so hovers can be chained fast.",
  "Hover without waiting for bomb fuses.", "Same mechanism as Bomb hover.",
  R_DMG + [act("En_Bom_Chu", "EnBomChu_Update")], None, ["HOVER", "F_HOVER"], M)
e("Blast Mask hover", ["blast mask-only hover"], ALL,
  "With ISG, backflip and trigger the Blast Mask (B) while shielding; needs the mask cooldown between hops.",
  "Hover with no ammo.", "Same mechanism as Bomb hover; explosion spawned by the Blast Mask item action.",
  R_DMG + pl("Player_ProcessItemButtons"), None, ["HOVER", "MMR"], M)
e("Hover unstick with Ocarina", [], ALL,
  "While stuck in a hover, pull out the Ocarina.", "Link unsticks and falls but ISG is kept.",
  "Unexplained in sources reached.", pl("func_80838A20"), None, ["F_HOVER"], M)
e("Recoil flip", [], ALL,
  "Backflip (or sidehop) and shield an explosion or enemy hit in mid-air.",
  "Link flies backward at full knockback speed until landing; crosses large gaps and, with the right angle, passes through thin actors (ice, doors).",
  "Community (TAS notes): 'blocking damage mid-jump or backflip gives full superslide speed until you land'. Decomp: shield knockback speed assigned in func_80833B18 is not decayed while airborne.",
  R_DMG, None, ["T_3194", "MMR", "NOHOVER"], M)
e("Recoil flip through ice / doors", ["STT boss key skip (recoil flip)", "ice recoil clip"], RANDO,
  "Recoil flip directly against an ice block (Termina Field, Twin Islands, Snowhead Temple) or a boss door, using only a shield or Zora Mask.",
  "Link passes through the obstacle.",
  "Community: listed as a trick only. Decomp: speed per frame exceeds the actor's collider/dyna thickness (tunnelling); not verified.",
  R_DMG + R_BG + [act("Obj_Ice_Poly", "ObjIcePoly_Update")], None, ["MMR"], M)
e("Recoil flip off enemies", [], RANDO, "Shield an enemy's attack during a backflip instead of an explosion.",
  "Recoil flip with no explosives; very precise.", "Same as Recoil flip.", R_DMG, None, ["MMR"], M)
e("Mega flip", ["megaflip"], ALL,
  "Roll into an explosion so that the hit lands on one of the roll's invulnerable frames, then backflip.",
  "The backflip keeps superslide speed; can be done out of a hover to hover much farther per bomb.",
  "Community: damage arriving on specific roll frames ('frog frames') preserves knockback speed for the next move. Decomp: knockback set in func_80833B18 while the roll's invincibilityTimer suppresses the damage reaction.",
  R_DMG + R_INV, None, ["F_MEGA", "TIPS", "T_GL"], M)
e("Mega sidehop", ["megasidehop"], ALL, "As Mega flip but sidehop instead of backflip.",
  "Sideways launch at superslide speed.", "Same as Mega flip.", R_DMG + R_INV, None, ["T_GL", "TIPS"], M)
e("Frog frames (roll i-frame speed preservation)", ["HESS/weirdshot/megaflip frames"], ALL,
  "Get hit on one of two specific frames of Link's roll.",
  "Speed from the hit is preserved instead of producing a normal damage stagger; entry point for HESS, megaflip and weirdshot.",
  "Community: frame data on the General Tips page. Decomp: see Mega flip.", R_DMG + R_INV, None, ["TIPS"], M)
e("Superslide", ["bomb superslide"], ALL,
  "Hold shield toward a grabbable object with a bomb behind Link; roll/grab so the explosion is blocked while the grab starts.",
  "Link slides at knockback speed indefinitely along the ground, even through cutscenes; fastest ground movement.",
  "Community: 'blocking damage while grabbing an object keeps you sliding'; MMR: 'preserve recoil momentum after taking damage during roll invulnerability frames'. Decomp: speedXZ from func_80833B18 is never decelerated because the grab/carry action does not run the normal friction code.",
  R_DMG + pl("Player_ActionHandler_2"), None, ["MOVE", "T_THREAD", "MMR"], M)
e("Extended superslide", ["ESS"], ALL, "During a superslide hold the stick in the narrow 'ESS' position.",
  "Slide can be steered; slower than a regular superslide.", "Community: stick magnitude below the walk threshold turns Link without resetting speed.",
  pl("Player_GetMovementSpeedAndYaw"), None, ["MOVE", "T_GL"], M)
e("Hyper extended superslide", ["HESS"], ALL,
  "Roll into an explosion/enemy on a frog frame while holding the ESS stick position and target.",
  "Superslide speed with ESS steering, no grabbable object needed. Used e.g. with a ChuChu to clip behind the Observatory fence and for Lullaby skip.",
  "Community: combination of superslide speed and ESS turning.", R_DMG + R_INV, None, ["TIPS", "T_LOW", "T_GEGT", "MMR"], M)
e("Weird extended superslide", ["WESS"], ALL, "Variant of ESS listed with Superslide/HESS in the banned-technique lists.",
  "Steerable slide; exact inputs not retrieved.", "Unexplained in sources reached.", R_DMG, None, ["T_GL", "ZSR"], M)
e("A-slide", [], ALL, "Slide variant started with A after recoil; leads into weirdshot and other tech.",
  "Maintains recoil speed.", "Unexplained in sources reached.", R_DMG, None, ["T_GL", "T_LOW"], M)
e("Z-slide", [], ALL, "After gaining speed (e.g. Blast Mask during a roll's invincibility), press Z every other frame.",
  "The slide keeps the speed it started with; turning costs speed.",
  "Community (TAS low% notes): Z-target toggling each other frame prevents deceleration.",
  R_DMG + pl("Player_UpdateZTargeting"), None, ["T_LOW"], M)
e("Superswim", [], "listed in MM glitchless banned list; details not retrieved",
  "Listed alongside A-slide/Z-slide as a banned speed technique.", "High swim speed.", "Unexplained in sources reached.",
  R_ZORA, None, ["T_GL", "F_MM"], M)
e("Long jump (bomb long jump)", ["harder long jumps", "Zora/FD Blast Mask long jump"], ALL,
  "Drop a bomb behind Link and jump off a ledge as it explodes.",
  "Explosion recoil is added to the jump, covering a long distance.",
  "Community: recoil speed carried into the jump. Decomp: jump start (func_808373F8) uses current speedXZ.",
  R_DMG + R_JUMP, None, ["MMR", "NOHOVER", "OOTMM"], M)
e("Gainer", [], ALL, "Backflip away from a wall/ledge, then re-target the wall one frame later.",
  "Link's facing flips so the backflip travels onto/over the ledge; used to climb the Clock Tower ledge as Deku and in GBT iceless.",
  "Community: retargeting snaps Link's yaw mid-backflip while velocity direction is kept.",
  pl("Player_UpdateZTargeting") + R_JUMP, None, ["MMR", "T_GL", "T_6946"], M)
e("Ocarina dive", [], ALL, "Swing the sword over a ledge and pull out the Ocarina.",
  "Link drops straight down past collision he would normally land on / through water surface; used for Day 3 grave clip.",
  "Unexplained in sources reached.", pl("func_80838A20", "Player_Action_63"), None, ["MMR", "F_MM"], M)
e("Item dive", [], ALL, "While hovering over water, use the Ocarina or a cutscene item.",
  "Link sinks/dives without Zora Mask.", "Unexplained in sources reached.", pl("func_80838A20"), None, ["MMR"], M)
e("Damage boost", ["damage buffering"], ALL, "Take damage in mid-air from any source.",
  "Small extra distance/height; e.g. into Business Scrub flowers.", "Decomp: knockback in func_80833B18.",
  R_DMG, None, ["MMR", "F_MM"], M)
e("Business Scrub flower theft", [], RANDO, "Damage boost into a Deku flower occupied by a Business Scrub.",
  "Link uses the flower without buying/trading.", "Unexplained in sources reached.", R_DMG + R_DEKU, None, ["MMR"], M)
e("Jump slash through one-sided geometry", [], RANDO,
  "Jump slash into the back face of single-sided collision (South Clock Town chest, Doggy Racetrack roof chest).",
  "Link passes through and lands on the far side.", "Community: walls with one-sided polygons do not collide from behind.",
  R_BG, None, ["MMR", "OOTMM"], M)
e("Seam walking", ["Termina stump with no items", "Mountain Village early seamwalk", "Ikana Castle seamwalk"], ALL,
  "Walk slowly along the seam between two steep polygons.", "Link climbs slopes that should be unclimbable.",
  "Community: at a seam the floor raycast alternates between polygons so slide never starts.",
  R_BG, None, ["MMR", "F_MM"], M)
e("Momentary anti-gravity", [], RANDO, "Slide into the corner of a roof.", "Link briefly floats/rises.",
  "Unexplained in sources reached.", R_BG, None, ["MMR"], M)
e("Hookshot clip", ["hookshot clipping"], ALL, "Hookshot a torch (or similar target) that sits right next to a wall.",
  "Link is pulled through the wall out of bounds.",
  "Decomp: ArmsHook_Shoot/PullPlayer moves the player toward the hook point without a full wall check; not verified.",
  [act("Arms_Hook", "ArmsHook_Shoot"), act("Arms_Hook", "ArmsHook_PullPlayer")], None, ["MMR", "F_MM"], M)
e("Weirdshot", ["weird shot"], ALL,
  "Roll into an explosion and pull the Hookshot during the resulting camera distortion.",
  "The first-person camera is displaced so the Hookshot can latch targets that are out of reach or sight. Found in OoT by DANS611, in MM by ROCMOX.",
  "Community: different timings shift the camera to different positions. Decomp: first-person aim uses camera/focus data left over from the damage state; not verified.",
  R_HOOK + R_DMG, None, ["WS", "MMR", "TIPS"], M)
e("Weirdshot upward camera frame", [], JP + " (the frame crashes US/EU)",
  "Weirdshot with the specific timing that moves the camera above Link.", "Hookshot from high above Link; on English versions the same frame crashes.",
  "Unexplained in sources reached.", R_HOOK, None, ["WS"], M)
e("Weirdshot off a Powder Keg explosion", [], RANDO, "Weirdshot using a Powder Keg blast.", "Weirdshot without bombs; can crash.",
  "Unexplained.", R_HOOK + [act("En_Bom", "EnBom_Explode")], None, ["MMR"], M)
e("Remote Hookshot", ["hookshot target storage"], ALL,
  "Pull the Hookshot while holding an empty bottle, then drink milk.",
  "A hookshot target is 'stored'; Link is later pulled to it remotely.",
  "Community: listed as a trick; Decomp: bottle and hookshot upper-body actions share state (Player_Action_67 drink).",
  R_HOOK + pl("Player_Action_67"), None, ["MMR", "ZSR"], M)
e("Zora clips", ["fin clip", "jump attack clip", "ledge clip", "Zora clipping"], ALL,
  "As Zora, attack/jump-attack or grab a ledge into a sharp corner or thin wall.",
  "Zora Link slips through the wall or into a ledge.",
  "Community: Zora attack animations move the model root; collision is resolved from the displaced position.",
  R_BG + [act("En_Boom", "EnBoom_Update")], None, ["ZX", "MMR", "F_MM"], M)
e("Zora high ledge grab", [], ALL, "Transform from human to Zora in water next to a high ledge.",
  "Zora's body starts well above swim height, so ledges out of reach can be grabbed.",
  "Community (General Tips): top of Zora Link's body starts above its normal swim position on transformation.",
  pl("Player_Action_86") + R_ZORA, None, ["TIPS", "F_MM"], M)
e("Flying Zora glitch", ["flying zora"], "N64 (versions not stated)", "Listed technique; inputs not retrieved.", "Zora Link moves through the air.",
  "Unexplained in sources reached.", R_ZORA, None, ["F_MM"], M)
e("Shallow Zora", [], "N64 (versions not stated)", "Listed technique; inputs not retrieved.", "Zora swim state in shallow water/land.",
  "Unexplained in sources reached.", R_ZORA, None, ["F_MM"], M)
e("Zora boomerangs through walls", [], RANDO, "Hug a wall at an angle and throw the fins.", "Fins pass through the wall and hit switches/items behind it.",
  "Decomp: fins spawn at hand position which is past the wall poly.", [act("En_Boom", "EnBoom_Update")], None, ["MMR"], M)
e("Zora dolphin dive onto ledges", ["STT Eyegore bridge dolphin dive"], RANDO, "Swim fast into a bridge support at a precise angle.",
  "Zora leaps out of water onto the bridge.", "Unexplained.", R_ZORA, None, ["MMR"], M)
e("Zora swim start: JP vs English", [], "JP vs US/EU difference",
  "Start a fast swim.", "JP: Link swims in one direction for about the first second. English: horizontal direction can change in that period but not pitch.",
  "Version difference in the Zora swim action.", R_ZORA, None, ["T_GEGT"], M)
e("Zora barrier while sinking", [], "US/EU only", "Use the electric barrier (R) while sinking.", "Works on English; JP only allows it while swimming.",
  "Version difference.", R_ZORA, None, ["T_GEGT"], M)
e("Goron bomb jump", ["bomb jump fences as Goron"], ALL, "Drop a bomb/Powder Keg, Goron pound, and get hit mid-air (uncurl in the air).",
  "Goron gains height and clears fences.", "Decomp: damage knockback applied during the pound's airborne phase.",
  R_DMG, None, ["MMR", "OOTMM", "F_MM"], M)
e("Goron megapound", ["WFT megapound", "Goron Mega Pound"], ALL,
  "During Deku void-out invulnerability, switch to Goron and get hit by an explosion while pounding.",
  "Very high launch (reaches Woodfall Temple 2F).", "Community: explosion during i-frames keeps speed (same family as megaflip).",
  R_DMG + R_INV, None, ["MMR", "T_GL"], M)
e("Goron missile", [], "listed in glitchless banned list; details not retrieved", "Banned Goron launch technique.", "Goron travels as a projectile.",
  "Unexplained in sources reached.", R_GORON, None, ["T_GL"], M)
e("Goron spike roll ramp launches", ["difficult Goron spike rolls", "Lullaby skip (spikes)"], ALL,
  "Spike-roll up a steep slope or along gap edges.", "Goron launches through the air; used to cross gaps and reach high areas.",
  "Community: 'rolling and spike rolling are designed to launch by going up steep slopes like a ramp' (speeds 15.6 / 18).",
  R_GORON, None, ["MOVE", "MMR"], M)
e("Goron pound onto ledges", [], RANDO, "Goron pound next to a low roof/ledge (Swamp Tourist Centre roof, Lulu's room, SCT straw roof).",
  "The pound's rise lands Goron on the ledge.", "Decomp: pound gives upward velocity without ledge-grab check.", pl("Player_ActionHandler_12"), None, ["MMR", "OOTMM"], M)
e("Goron roll item grabs", [], RANDO, "Roll past freestanding rupees/items.", "Items out of normal reach are collected by the larger roll hitbox.",
  "Decomp: item pickup range uses the Goron roll cylinder.", R_GORON + ["src/code/z_en_item00.c:EnItem00_Update"], None, ["MMR"], M)
e("Goron damage boost", [], "N64 (versions not stated)", "Take damage as Goron while rolling/airborne.", "Extra distance.", "See Damage boost.",
  R_DMG + R_GORON, None, ["F_MM"], M)
e("Goron roll over Swamp Shooting Gallery fence", [], JP + " (fixed in US)", "Roll at the low fence as Goron.",
  "Goron goes over the fence into the scenery behind.", "Community (TCRF): the fence collision is too low; raised in US.",
  R_GORON, None, ["REV"], M)
e("Goron grotto void respawn", ["void warping (grotto)"], ALL, "Void out as Goron inside a grotto.",
  "Goron respawns using the coordinates of the previous area, ending up outside the grotto out of bounds or in another unloaded grotto.",
  "Community: respawn position is taken from the last area's stored coordinates. Decomp: respawn data written by Play/Player void handlers.",
  R_VOID, None, ["ALT", "F_MM"], M)
e("Deku recoil", [], RANDO, "As Deku, shield an explosion at a ledge.", "Deku slides off the ledge at high speed.", "Same as Recoil flip.",
  R_DMG, None, ["MMR"], M)
e("Deku spin speed carry", ["spin after sidehop boost"], ALL, "Start a Deku spin right out of a backwalk or the frame after landing a sidehop/backflip.",
  "The spin keeps current speed for one frame and its early-frame speed cap exceeds backwalk speed.",
  "Community (TAS notes): spin initiation maintains current speed for 1 frame; first 3 frames have a higher cap.",
  R_DEKU, None, ["T_GEGT", "T_6946"], M)
e("Deku untargeted sidehop steering", [], ALL, "Release Z during a Deku sidehop.", "Deku can change angle mid-air to reach ledges and skip flowers.",
  "Unexplained.", R_JUMP, None, ["T_6946"], M)
e("Deku void invulnerability", [], ALL, "Void out as Deku (deep water) and act during the respawn's invulnerable frames.",
  "Link passes hazards/enemies (Big Octo) or sets up megapound.", "Decomp: invincibility timer set on respawn.",
  R_INV + R_VOID, None, ["MMR"], M)
e("Deku drowning / Underwater Deku Mask", [], "N64 (versions not stated)", "Listed techniques; inputs not retrieved.",
  "Deku form persists under water.", "Unexplained in sources reached.", R_VOID, None, ["F_MM"], M)
e("Icicle clip", ["SHT boss key skip"], RANDO, "Backwalk into an icicle next to a wall or door.", "Link is pushed through the wall/boss door.",
  "Decomp: icicle collider pushes the player (OC) past the wall check.", [act("Bg_Icicle", "BgIcicle_Update")] + R_BG, None, ["MMR"], M)
e("Sun block clip", ["STT sun block clip", "Beneath the Well sun block clip"], RANDO,
  "Clip past the sun block with bombs (and Zora Mask) at the STT/ISTT compass chest or the end of Beneath the Well.",
  "Skips needing Mirror Shield/Light Arrows.", "Unexplained.", [act("Obj_Lightblock", "ObjLightblock_Wait")] + R_BG, None, ["MMR"], M)
e("Melt sun blocks / hit sun switches with water", ["spring water switch activation", "flip Stone Tower without Light Arrows", "Secret Shrine without Light Arrows"], ALL,
  "Pour or drop bottled water (from height) onto a sun block, sun switch or the Stone Tower emblem.",
  "The block disappears / the switch triggers as if hit by light.",
  "Decomp: the water drop's collider type is accepted by the light-sensitive actors' AC checks; not verified.",
  [act("Obj_Lightblock", "ObjLightblock_Wait"), act("Obj_Lightswitch", "ObjLightswitch_Update")], None, ["MMR", "T_GL"], M)
e("Day 1/2/3 grave clips", ["grave clip"], RANDO,
  "Day 1: sidehop into the Ikana grave at an angle. Day 2: get on top and read the grave from above, or unload it. Day 3: ocarina dive from above.",
  "Enter the grave holes without the Captain's Hat sequence.", "Unexplained.", [act("Obj_Hakaisi", "ObjHakaisi_Update")] + R_BG, None, ["MMR"], M)
e("Termina Field boulder clip at day/night transition", [], RANDO, "Stand at a boulder-covered grotto during a day/night transition.",
  "Link gets into the grotto under the boulder.", "Decomp: actors are killed/respawned on half-day change, leaving a frame with no boulder collision.",
  R_DAY, None, ["MMR"], M)
e("Leever hover", [], RANDO, "Shield Leever attacks in mid-air with ISG.", "Hover into Great Bay Coast early with only a shield.", "See Bomb hover.",
  R_DMG + [act("En_Neo_Reeba", "EnNeoReeba_Update")], None, ["MMR"], M)
e("Like Like elevator", [], RANDO, "Let a Like Like near a ledge swallow and spit Link out.", "Link is shot onto the ledge (Great Bay Coast cow grotto).",
  "Decomp: release position/velocity set by the enemy.", [act("En_Rr", "EnRr_Update")] + pl("Player_GrabPlayer"), None, ["OOTMM"], M)
e("Twisted backflip", ["Zora Hall doors as human"], RANDO, "Backflip with a turned angle past NPCs blocking a door.", "Link lands behind the guards.",
  "Unexplained.", R_JUMP, None, ["MMR"], M)
e("Shield drop", [], "N64 (versions not stated)", "Listed technique; inputs not retrieved.", "Unknown.", "Unexplained in sources reached.",
  [], None, ["F_MM"], M)
e("Forward backflip", [], "N64 and MM3D", "Listed as returning from the original game on the MM3D glitch page; inputs not retrieved.",
  "Backflip animation while moving forward.", "Unexplained.", R_JUMP, None, ["ZF"], M)
e("Restricted items", [], RANDO, "Equip and use an item on the frame of a ledge popup (climb-up).", "Items that are disabled indoors/in the area can be used.",
  "Decomp: item-restriction flags are not applied on that frame of the climb action.", R_ITEM, None, ["MMR"], M)
e("Action swap", ["quickdraw"], ALL,
  "While holding an item and crouching, pull out another item and immediately interact with an actor. As Deku/Goron/Zora with a blank B, pressing B triggers the item that shares the action's ID.",
  "Link uses a different item/action than the button shows; basis of several setups (timestop, ISG without sword).",
  "Community (TAS notes): 'the game uses the ID number of the B-button action to pick whichever item shares that number'.",
  R_ITEM, None, ["AS", "T_LOW", "MMR"], M)
e("Time stop", ["timestop"], ALL,
  "With a bottle item in hand, hold R to shield while targeting and press the bottle's button on the next frame (or interrupt a bottle use/death).",
  "Camera sticks beside Link, the clock stops and cutscene triggers do not fire; movement becomes camera-relative. Used for Mikau cutscene skip.",
  "Community: interrupting the bottle action leaves the 'in cutscene item' state set.", pl("Player_Action_67", "Player_Action_69", "Player_Action_70"), None, ["TS", "MMR", "OCEAN"], C)
e("Powder Keg storage", [], RANDO, "Throw the trial Powder Keg to the Hungry Goron, then Soar away.", "Link keeps a Powder Keg outside the trial.",
  "Unexplained.", [act("En_Bom", "EnBom_Update")], None, ["MMR"], M)
e("Open upside-down chests", [], RANDO, "Hover to chests belonging to the other orientation of Stone Tower Temple.", "ISTT chests opened from STT and vice versa.",
  "Decomp: chest interaction has no orientation check.", [act("En_Box", "EnBox_WaitOpen")], None, ["MMR"], M)
e("Ignore fire rings", [], RANDO, "Approach a fire-ringed chest from an angle/height that avoids the flames.", "Chest opened without clearing the room.",
  "Unexplained.", [act("En_Box", "EnBox_WaitOpen")], None, ["MMR"], M)
e("Elegy statue riding", ["climb Stone Tower with one transformation"], ALL, "Play Elegy of Emptiness while standing on a moving block.",
  "Link/the statue rides the block, so fewer forms are needed to climb Stone Tower.", "Decomp: statue spawns at Link's position on the dyna actor.",
  [act("En_Torch2", "EnTorch2_UpdateIdle")], None, ["MMR", "OOTMM"], C)
e("Become Them (Goron roll fence collision)", [], "N64 (old FAQ)", "Time a Goron roll against a fence and an enemy.", "Unusual collision result.",
  "Unexplained.", R_GORON, None, ["ZA"], M)
e("Super Speed Link", [], "N64 (old FAQ)", "Listed; can be done once per three-day cycle; inputs not retrieved.", "Very high speed.", "Unexplained.",
  [], None, ["ZA"], M)
e("Zora ledge grab in Stock Pot Inn", [], JP + " (fixed in US)", "Grab a ledge as Zora inside the inn.", "Reaches an unintended spot.",
  "Community (TCRF): collision changed in US.", R_BG, None, ["REV"], M)
e("Inn balcony jumps", ["inn balcony with cucco"], RANDO, "Jump to the Stock Pot Inn balcony as Zora, or glide there with a hide-and-seek Cucco.",
  "Enter the inn's upper door without the room key route.", "Intended physics; sequence break.", R_JUMP, None, ["MMR"], C)
e("ISG hot spring water ice melt", ["Powder Keg challenge with hot spring water"], RANDO, "With ISG active, use Hot Spring Water on the ice at Medigoron's cave.",
  "Ice melted from a distance human Link normally cannot.", "Unexplained.", R_ISG, None, ["MMR"], M)

# ------------------------------------------------------------------ skips and sequence breaks
e("Bomber guard skip", [], ALL, "Backflip over the Bomber guarding the hideout entrance.", "Enter the hideout without the code.",
  "Decomp: guard only blocks by talk trigger/collider height.", [act("En_Bombers2", "EnBombers2_AwaitTalk")], None, ["MMR"], C)
e("Backflip over the East Clock Town Bomber", [], RANDO, "Backwalk at an angle next to the kid so the Speak prompt disappears, then backflip over him.",
  "Passes the kid without the notebook sequence.", "Decomp: talk prompt depends on facing angle.", pl("Player_ActionHandler_Talk"), None, ["OOTMM"], C)
e("Clock Tower gainer as Deku", ["Bombers' Notebook skip"], ALL, "Gainer in front of the Clock Tower entrance as Deku.",
  "Climbs up to the door, skipping the Bombers' Notebook sidequest.", "See Gainer.", R_JUMP, None, ["T_6946", "T_GEG"], C)
e("Lost Woods flower and Tatl text skip", [], ALL, "Backwalk precisely around the text trigger and do a very precise spin-jump to pop up on the ledge.",
  "Skips Tatl's textbox and the Deku flower at the end of the opening woods.", "Trigger volume has a gap.", R_DEKU, None, ["T_6946"], C)
e("Deku Palace guard skip", ["backflip over Deku guards"], ALL, "Backflip from on top of the fence over the entrance guards as human.",
  "Enter the palace without talking to the guards.", "Decomp: guards detect by range/height.", [act("En_Guard_Nuts", "EnGuardNuts_Update")], None, ["MMR", "OOTMM", "SWAMP"], C)
e("Deku Palace bean skip", [], ALL, "Backflip onto the door frame/gate on the left side, then jump to the fence.",
  "Reach the Sonata area without planting beans.", "Geometry oversight.", R_JUMP, None, ["MMR", "OOTMM"], C)
e("Deku Guard SRM", ["Deku Palace SRM"], "version-dependent (see source)", "SRM setup in Deku Palace using the patrol guards.",
  "Memory write via stale reference; part of the test-room / wrong-warp routes.", "See Stale Reference Manipulation.",
  R_SRM + [act("En_Look_Nuts", "EnLookNuts_SendPlayerToSpawn")], None, ["DG", "K_TEST"], C)
e("Big Octo skip", [], ALL, "Left: precise jump plus Deku void i-frames. Right: Goron roll from above.", "Pass the Big Octo without killing it.",
  "Decomp: enemy collider gap / i-frames.", [act("En_Bigokuta", "EnBigokuta_Update")] + R_INV, None, ["MMR", "T_GL"], C)
e("Woodfall Temple 2F skip", ["WFT recoil jump"], RANDO, "Hookshot the torch in the main room, or recoil jump with a bomb and a Bombchu.",
  "Reach the second floor early.", "Sequence break.", R_HOOK, None, ["MMR"], C)
e("Woodfall bow skip", [], RANDO, "Carry a lit Deku Stick to the torches that open the pre-boss doors.", "Skips the Hero's Bow.", "Intended fire interaction.",
  [], None, ["MMR"], C)
e("Woodfall boss key skip", [], RANDO, "Skip the boss key (method not detailed in the list; hover/clip to the boss door loading zone).", "Fight Odolwa without the key.",
  "Unexplained.", [act("Door_Shutter", "DoorShutter_Update")], None, ["MMR", "SDA"], C)
e("Woodfall megaflip to the bow", [], ALL, "Two hovers and a megaflip across the gap to the bow room.", "Early bow.", "See Mega flip.", R_DMG, None, ["SDA"], C)
e("Snowball skip", [], RANDO, "Backflip past the large snowballs on the Path to Mountain Village.", "No explosives/fire needed.", "Collider gap.",
  [act("Obj_Snowball", "ObjSnowball_Update")], None, ["MMR"], C)
e("Lullaby skip", ["Goron Lullaby skip"], ALL, "Get past the invisible Biggoron's wind with Goron spikes or a HESS.",
  "Enter Snowhead Temple without the Goron Lullaby.", "Decomp: the wind only pushes within the giant's actor range/state.",
  [act("En_Dai", "EnDai_Update")] + R_GORON, None, ["MMR", "SDA"], C)
e("Rock sirloin superslide", [], ALL, "Superslide while carrying the rock sirloin.", "Skips carrying it slowly over the icy slopes.", "See Superslide.",
  R_DMG, None, ["MTN"], C)
e("Path to Snowhead without magic / with nothing", [], RANDO, "Roll along the sides of the gaps, or mash jump slashes on the gap edges.", "Cross without Goron magic.",
  "Geometry.", R_JUMP, None, ["MMR"], C)
e("Snowhead pillar skip", ["SHT pillarless"], RANDO, "Destroy the snowballs and jump down instead of raising the pillar.", "Skips raising the central pillar.",
  "Sequence break.", [act("Obj_Snowball", "ObjSnowball_Update")], None, ["MMR", "OOTMM"], C)
e("Snowhead fireless (flame storage)", [], RANDO, "Thaw ice with arrows shot through torches, raise the pillar with 'flame storage', roll into ice at the compass switch.",
  "Snowhead Temple without Fire Arrows.", "Unexplained.", [], None, ["MMR"], C)
e("Mikau cutscene skip", [], ALL, "Use timestop and a superslide while pushing Mikau to shore.", "Skips his cutscene.",
  "Community: timestop prevents the cutscene trigger.", [act("En_Zog", "EnZog_Update")], None, ["OCEAN"], C)
e("Zora Mask cutscene shortcut", [], ALL, "Right after getting the Zora Mask, transform to Deku then to Zora.", "The first-time Zora transformation cutscene can be skipped.",
  "Community (General Tips).", pl("Player_Action_86"), None, ["TIPS"], C)
e("Pirates' Fortress sewers as Deku", [], RANDO, "Void into a water stream as Deku to clip into the sewers from behind.", "Enter the sewers without Zora.",
  "Decomp: void respawn position.", R_VOID, None, ["MMR"], C)
e("Great Bay Temple boss key skip", [], RANDO, "Clip out of bounds as Zora and swim to the unloaded boss door, or hover there.", "Fight Gyorg without the key.",
  "Decomp: the door actor is not loaded from OOB, so only the loading plane remains.", [act("Door_Shutter", "DoorShutter_Update")] + R_BG, None, ["MMR"], C)
e("Great Bay Temple cutscene diving", [], RANDO, "Freeze and unfreeze the water blocking the green pump room; sink during the cutscene.",
  "Human Link reaches deep parts of the temple without Zora Mask.", "Decomp: player keeps sinking while the cutscene suspends the swim state.",
  [], None, ["MMR", "OOTMM"], C)
e("Great Bay Temple iceless / fireless / hookless exit", [], RANDO, "Long jump + gainer to reverse the flow; precise jumps; leave via the turtle's geometry.",
  "Temple completed without Ice Arrows, Fire Arrows or Hookshot exit.", "Sequence breaks.", R_JUMP, None, ["MMR"], C)
e("Ikana Canyon iceless", [], ALL, "Hookshot the first stump from a precise riverside position.", "Climb to Ikana without Ice Arrows.", "Range oversight.",
  R_HOOK, None, ["MMR", "OOTMM"], C)
e("Ikana Castle falling ceiling skip", [], RANDO, "Get on top of the falling ceiling with a sidehop + jump slash and ride it up.", "Reach the switch early.",
  "Dyna platform ride.", [], None, ["MMR"], C)
e("Flip Stone Tower without Elegy", [], RANDO, "Shoot a Light Arrow at the emblem and roll over the switch nearly simultaneously.", "No statues needed.",
  "Timing window on the switch.", [act("Obj_Lightswitch", "ObjLightswitch_Update")], None, ["MMR"], C)
e("Stone Tower Temple boss key skip", [], RANDO, "Recoil flip through the boss door or hover to the Twinmold loading zone.", "Fight Twinmold without the key.",
  "See Recoil flip through ice / doors.", R_DMG + [act("Door_Shutter", "DoorShutter_Update")], None, ["MMR"], C)
e("ISTT early boss key / early Eyegore", [], RANDO, "Drop from the Dexihand (Deku or sidehop + jump slash); hookshot or recoil flip to the central bridge.",
  "Skips part of Inverted Stone Tower Temple.", "Sequence break.", R_JUMP, None, ["MMR", "OOTMM"], C)
e("Stone Tower updrafts without Deku Mask", [], RANDO, "Use recoil flips or Goron to cross the updraft rooms.", "No Deku Mask needed.", "Sequence break.",
  R_DMG, None, ["MMR", "OOTMM"], C)
e("Deliver Deku Princess without Deku Mask", [], RANDO, "Hover over the Deku King's chamber and drop the princess from above.", "Completes the delivery as human.",
  "Decomp: delivery is a proximity check on the bottle release.", [act("En_Dnp", "EnDnp_Update")], None, ["MMR"], C)
e("Sakon's Hideout cutscene skip", [], ALL, "Enter in a way that skips Sakon's own entry cutscene (per SDA run comments).",
  "Skips the long cutscene and his reaction.", "Unexplained.", [act("En_Suttari", "EnSuttari_Update")], None, ["SDA"], C)
e("Observatory fence clip with ChuChu HESS", [], ALL, "HESS off a nearby ChuChu to clip behind the Observatory fence.", "Skips the Bombers' route to the Observatory / Moon's Tear.",
  "See HESS.", R_DMG + R_BG, None, ["T_GEGT"], C)
e("Index warp", ["Indextic warp", "hidden owl warp"], ALL,
  "Activate (hit) the hidden owl statue so the Soaring map opens with an out-of-range cursor, then select other owls.",
  "Soar to owl statues that were never activated; any% uses it to reach all four regions.",
  "Community: the hidden owl gives the map cursor an index that is not validated against activated statues. Decomp: owl warp cursor handling in the pause-map code.",
  R_OWL, 2014, ["NL_IDX", "MMR", "T_GEG"], C)
e("Stale Reference Manipulation", ["SRM"], ALL,
  "Get the game to unload an actor that a loaded actor (usually Link's held actor) still points to, e.g. superslide with a pot/bush or pick something up across a night transition; then manipulate the heap so other data sits at the stale address.",
  "Link's carry code writes the stale actor's position/rotation into whatever now occupies that memory; used to edit save data, entrance values and code.",
  "Community: 'overwrite data on the actor heap with the position and angle data of an unloaded actor' that is still attached to a loaded one. Decomp: Actor_Delete frees the instance without clearing Player.heldActor/parent-child links.",
  R_SRM + pl("Player_UpdateCommon"), 2019, ["SRMP", "SRMS", "K_MOON"], C)
e("SRM via night transition pickup", [], ALL, "Pick up an actor during or just after a day/night transition (credited to ProbablyButter).",
  "Held stale reference without a superslide.", "Decomp: half-day change kills actors while the grab is in progress.", R_SRM + R_DAY, None, ["SRMP"], C)
e("Owl statue SRM (moon warp)", ["moon warp"], ENG + " (needs owl saves)",
  "Use SRM to overwrite the variable recording the last owl statue saved at, then save and reload.",
  "The file loads at an arbitrary entrance, including the Moon / Majora's Lair, because the index can run past the owl entrance table.",
  "Community: owl-save entrance is looked up from a table by the saved owl index with no bounds check.",
  R_SRM + ["src/code/z_sram_NES.c:Sram_OpenSave"], 2019, ["OWL", "K_MOON"], C)
e("Grotto overlay SRM (wrong warp anywhere)", [], ALL,
  "SRM a grotto's stored entrance data so the next load uses a chosen entrance index (65536 possible); do not touch another loading zone if chaining.",
  "Warp to nearly any scene including the Moon, without ACE.",
  "Community: the reload entrance index is set when entering a loading zone and then zeroed, so the edited value is used once.",
  R_SRM + R_VOID, 2020, ["GROTTO"], C)
e("Debug/test room warp", [], JP + " (English versions crash)", "SRM setup in Deku Palace with Zora Mask and bombs.",
  "Warps to an unused developer test map.", "Community: wrong-warp entrance whose scene only loads cleanly on JP.", R_SRM, 2019, ["K_TEST"], C)
e("ACE credits warp", ["game end glitch", "arbitrary code execution"], "JP 1.0 used in TAS; version-dependent",
  "Use SRM to redirect execution into controller-influenced memory (TAS uses extra controller ports).",
  "Arbitrary code runs; the run warps straight to the credits.", "Community: stale pointer overwritten so a function pointer targets player-controlled data.",
  R_SRM, None, ["T_ACE", "T_GEG", "K_MOON"], C)
e("0th Day", ["Mayor's warp", "day 0"], ENG + " (needs owl saves)", "Trigger the glitch and reload from an owl save; at the hidden owl it gives the 'Mayor's Warp'.",
  "Time is 5:59 AM on Day 0; can restore earlier item/mask states and reload the previous entrance.",
  "Community: day counter ends at 0 through an owl-save/Song of Time interaction. Decomp: day handling in Sram_SaveEndOfCycle / Sram_IncrementDay.",
  ["src/code/z_sram_NES.c:Sram_SaveEndOfCycle", "src/code/z_sram_NES.c:Sram_IncrementDay"], None, ["D0", "T_GEGT"], C)
e("4th Day", ["Day 4"], ALL, "Timing-heavy setup around the final-hours transition.", "Link plays during the 'fourth day' (the post-ending celebration day state).",
  "Unexplained in sources reached.", [act("En_Test4", "EnTest4_HandleEvents")], None, ["ZD10", "DAY4"], C)
e("Alternate exit", ["fairy fountain / grotto exit"], ALL, "Leave a Fairy Fountain or grotto after changing which scene the game thinks it came from.",
  "Exit to a different location; once mislabelled a wrong warp. Grottos either take the return entrance from the current scene or from a global list.",
  "Community: exit lookup uses stored return data, not the scene actually entered from.", R_VOID, None, ["ALT"], C)
e("DynaPoly overflow / scene exit list index", [], "N64 crashes on overflow; other releases do not", "Overflow the dynamic collision polygon buffers or use an exit-list index outside the scene's list.",
  "Wrong exits or a crash.", "Community (LZ technical details): exit taken from the scene exit list by index from the floor polygon; DynaPoly buffers have fixed size.",
  ["src/code/z_bgcheck.c:DynaPoly_UpdateBgActorTransforms"], None, ["LZ"], C)
e("Song storage", [], ALL, "Listed ZSR technique: keep a played song's effect pending and release it elsewhere.", "Song effects/cutscenes trigger out of place.",
  "Unexplained in sources reached.", ["src/code/z_message.c:Message_Update"], None, ["MISC", "T_GL"], C)
e("Enter Sakon's Hideout early", [], "N64 (old FAQ)", "Old FAQ method; not retrieved.", "Inside the hideout without the Kafei sequence.", "Unexplained.",
  [], None, ["ZF"], C)

# ------------------------------------------------------------------ Epona and horses
e("Any Item Epona (owl save on Epona)", ["use any item on Epona", "owl statue Epona save"], "US only (EU does not save Epona; JP has no owl saves)",
  "Ride Epona to an owl statue, save there, and reload.",
  "Link loads mounted and can use every item (not just the bow) on horseback, including the Ocarina.",
  "Community (ZeldaChaos/TCRF): the save 'remembers you were on Epona'; owl saves added for US introduced it; EU fixed by not saving Epona. Decomp: mounted spawn handled in Horse_Spawn/Player init without restoring the riding item restrictions.",
  R_HORSE + pl("Player_Init"), None, ["ZC", "REV", "ZF"], H)
e("Epona Anywhere", [], "US only", "With Any Item Epona active, play the Song of Soaring (or otherwise warp).",
  "Epona appears with Link wherever he warps.", "Community: game still flags Link as mounted, so a horse is spawned on arrival.",
  R_HORSE, None, ["ZC_ANY"], H)
e("Epona Ikana Canyon crash", [], "US only", "Epona Anywhere warp to Ikana Canyon before Twinmold is defeated in the cycle.", "Game crashes.",
  "Unexplained (ZeldaChaos notes the condition).", R_HORSE, None, ["ZC_ANY"], H)
e("Unforge the Sword (via Any Item Epona)", [], "US only", "Sub-trick of Any Item Epona.", "Sword upgrade state is reverted.", "Unexplained in sources reached.",
  R_HORSE, None, ["ZC_SW"], H)
e("Epona in Clock Town (day transition)", ["ride Epona in Clock Town"], "N64 US and VC per wiki",
  "Park Epona by the Clock Town entrance boundary and mount her at 5:58 AM so the mount animation is unfinished when the day-transition fires.",
  "Link arrives in Clock Town on horseback; Epona vanishes after leaving the area.",
  "Community: day transition relocates the mounted player through the town entrance. Decomp: day-change reload in En_Test4 while the mount action is running.",
  R_HORSE + R_DAY, None, ["GF_EP", "ZX", "ZF", "GLW"], H)
e("Teleport Epona (two files)", [], "N64 US and VC per wiki", "Use Song of Soaring and Epona's Song across two save files as described on the wiki.",
  "Link ends up riding Epona at Zora Cape.", "Community: horse position data carried between files. Decomp: gSaveContext horseData reset path.",
  ["src/code/z_horse.c:Horse_ResetHorseData", "src/code/z_horse.c:Horse_SpawnOverworld"], None, ["ZF", "ZW"], H)
e("Epona past steep hills at Zora Cape", [], "N64 US and VC per wiki", "Ride Epona off the cliff near Zora Hall (no horse boundary there).",
  "Epona reaches the area below.", "Community: missing horse-blocking collision at that cliff.", [act("En_Horse", "EnHorse_UpdateBgCheckInfo")], None, ["ZF"], H)
e("Epona in Goron Shrine freeze", [], "N64 US and VC per wiki", "Bring Epona into the Goron Elder's son's room.", "Epona disappears and the game freezes.",
  "Unexplained.", R_HORSE, None, ["ZF"], H)
e("Day transition Epona teleport", [], ALL, "Be on/near Epona when a day transition reloads the area.", "Epona is moved with Link (banned in glitchless).",
  "See Epona in Clock Town.", R_HORSE + R_DAY, None, ["T_GL"], H)
e("Remote control Epona", [], ALL, "Banned glitchless technique: control Epona while not mounted.", "Epona moves under player input from a distance.",
  "Unexplained in sources reached.", [act("En_Horse", "EnHorse_Update")], None, ["T_GL"], H)
e("Epona hovering", [], ALL, "Banned glitchless technique.", "Epona gains height/crosses gaps.", "Unexplained in sources reached.",
  [act("En_Horse", "EnHorse_UpdateBgCheckInfo")], None, ["T_GL"], H)
e("Epona push", [], RANDO, "Stand against Epona during her idle animation and pause-buffer to amplify the collision push.", "Link is pushed through/over obstacles.",
  "Community: actor-actor push (OC) accumulates per unpaused frame.", [act("En_Horse", "EnHorse_Update")], None, ["MMR"], H)
e("Gorman track fence jump", [], "N64", "Jump Epona over the Gorman Track fence at a specific spot (video title).", "Leave/enter the track over the fence.",
  "Unexplained.", ["src/code/z_horse.c:Horse_GetJumpingFencePathIndex"], None, ["YT_GORMAN"], H)
e("Any Item Epona into the Gorman race", [], "US only", "Set up Any Item Epona before challenging the Gorman Brothers.", "Items usable during the race.",
  "See Any Item Epona.", R_HORSE + [act("En_In", "EnIn_Update")], None, ["ZF"], H)
e("EU fix: Epona not saved at owl statues", [], "EU 1.0/1.1", "Save at an owl while riding.", "Epona is absent on reload; the two US Epona save bugs do not occur.",
  "Community (TCRF).", R_HORSE, None, ["REV"], H)


# ------------------------------------------------------------------ second pass: corrections from further searches and decomp reading
def upd(name, add_src=(), add_refs=(), add_alias=(), **kw):
    x = next(x for x in E if x["name"] == name)
    x.update(kw)
    x["sources"] += [S[k] for k in add_src if S[k] not in x["sources"]]
    x["code_refs"] = list(x["code_refs"]) + [r for r in add_refs if r not in x["code_refs"]]
    x["aliases"] = list(x["aliases"]) + list(add_alias)


Z_SRAM, Z_PLAY, Z_HORSE, Z_MSG = "src/code/z_sram_NES.c", "src/code/z_play.c", "src/code/z_horse.c", "src/code/z_message.c"
KSC = "src/overlays/kaleido_scope/ovl_kaleido_scope/z_kaleido_scope_NES.c"

upd("Infinite Sword Glitch", add_src=["ZC_ISG"], add_refs=pl("Player_Action_29", "func_8083FD80"),
    cause="Community: the sword hitbox 'remains in its attacking state after the attack has finished'. Decomp (read): Player.meleeWeaponState is set by func_8082FA5C and cleared only by func_8082DC38 (called on specific action changes) or at the end of the swing in Player_Action_29; the crouch stab (func_8083FD80) is not an action of its own, so an interaction that replaces the action mid-stab leaves the state non-zero and the sword quads stay armed.")
upd("Power crouch stab (inherited damage)", versions="OoT only: patched in MM per decomp (some MM rule lists still name it as allowed)",
    cause="Decomp (read): func_8083FD80 calls func_8083375C(PLAYER_MWA_STAB_1H) with the comment that this 'sets the meleeWeaponQuads' damage properties correctly, patching Power Crouch Stab'.",
    add_refs=pl("func_8083FD80", "func_8083375C"), add_src=["PB_RULES"])
upd("Bomb hover",
    cause="Community: 'shielded damage in midair makes Link stick in place'. Decomp (read): the shield-hit branch of func_80834600 (AC_BOUNCED on shieldQuad/shieldCylinder) switches to the shield-recoil action Player_Action_19 and sets speedXZ = -18 without checking that Link is on the ground, so the fall is replaced by a ground recoil state in mid-air.",
    add_refs=pl("Player_Action_19"))
upd("Recoil flip",
    cause="Community (TAS notes): 'blocking damage mid-jump or backflip gives full superslide speed until you land'. Decomp (read): shield-hit branch of func_80834600 sets speedXZ = -18.0 and yaw = facing unless stateFlags1 has one of four hanging/climbing bits; nothing decays it in the air.")
upd("Zora clips", add_src=["ZCLIP", "F_CLIP"], add_alias=["Zora ledge clip", "hang clip"],
    do="Jump-attack clip: jumpslash (or fin-clip input) as Zora and press/hold B in mid-air. Fin clip: walk into a corner, hold B for the fins, hold Z, press A. Ledge clip: walk or dry-roll off a ledge in a corner and retarget while holding A on the first frame of the ledge grab.",
    effect="Zora Link teleports a short distance forward / through the corner, clipping obstacles and going out of bounds.")
upd("Flying Zora glitch", add_src=["FLYZ", "ZC_AIR"], add_alias=["Air Surfing"],
    do="Shoreline method: swim toward land at the right distance and angle. Dolphin-dive method: release A and hold back before the next dive. ZeldaChaos 'Air Surfing': use a Like Like at Zora Cape with the Zora Mask. Then keep tapping A.",
    effect="Zora Link swims in the air above the water; holding A descends. (The ZSR page text may describe MM3D; ZeldaChaos documents the N64 version.)")
upd("Shallow Zora", add_src=["ZC_DR", "ZC_MISC"], versions="N64 (ZeldaChaos; see its version guide)",
    do="In Southern Swamp by the dock, mash B while tapping the C button holding the Zora Mask.",
    effect="B icon goes blank and Zora behaves as if swimming in shallow water; base for All Item Zora and Day Reset.")
upd("Goron missile", add_src=["GMISS", "D0"], versions="N64: English versions only (needs 0th Day); may crash. MM3D has its own Pictobox method.",
    do="Goron pound while 'holding' a first-person item. On N64 this state is reached through 0th Day: save at the hidden owl, reload into the Mayor's Residence, store the Song of Time text box (Owl Save Storage 'Return A' is the fastest route), then trigger it.",
    effect="Massive horizontal and vertical speed. Used for grotto / fairy fountain alternate exits, Lullaby skip, the Stone Tower climb and skipping every boss key.",
    cause="Community: Goron should never have a first-person item in hand; pound velocity is computed in that inconsistent state. Decomp: not traced.")
upd("Goron damage boost", add_src=["T_GL", "ZX"],
    do="Goron pound and take damage (bomb) during it.", effect="Clears larger obstacles; used to get into the Clock Tower early and to reach Ikana Canyon without Epona.")
upd("Index warp", add_src=["IDX"], add_refs=[KSC + ":KaleidoScope_Update", Z_MSG + ":Message_Update"],
    do="Activate only the hidden owl statue. Put the pause-map cursor on the region whose index matches the wanted owl, unpause, play Song of Soaring and confirm without moving the cursor.",
    effect="Soar to owl statues never activated (cursor values 0-9 map to the ten owls; Stone Tower's value sends you to the start of the current dungeon; value 10 softlocks). Found by Indextic.",
    cause="Decomp (read): Message_Update lets Soaring open the map if owlActivationFlags != 0 (the hidden owl's bit counts). KaleidoScope_Update's PAUSE_STATE_OWL_WARP_2 does not reset cursorPoint[PAUSE_WORLD_MAP], which still holds the region index from the normal map, and on confirm writes sCursorPointsToOcarinaModes[cursorPoint] without checking that owl is activated (the 10-entry table is read out of bounds for index 10).")
upd("Owl statue SRM (moon warp)", add_refs=[Z_SRAM + ":Sram_OpenSave"],
    cause="Community: the owl entrance table is indexed with 16 possible values but has 10 entries, so 6 indices read past it; Mayor's Office (0x0000) with offset 6 lands on Majora's Lair (0x0200). Decomp (read): Sram_OpenSave does save.entrance = sOwlWarpEntrances[save.owlWarpId] with no bounds check.")
upd("0th Day", add_src=["D0W", "T_LOW"], add_alias=["0th Day warp"],
    do="Save at the hidden owl statue and set the glitch up while falling into the void (Song of Time storage), then reload.",
    effect="Time is 5:59 AM on Day 0. The Milk Road boulder is gone; C-button dimmed states are not refreshed if forms are switched quickly, so restricted items work; an earlier item state is copied back after 41 frames.")
upd("Song storage", add_src=["ZC_SOT"], add_alias=["Song of Time storage", "Owl Save Storage"],
    do="ISG + Bombchu hover over a void in East Clock Town, play the Song of Time while falling before the fade; after respawn any A-button text brings up the stored song prompt.",
    effect="Choosing Yes saves and resets cycle events without going back in time. Song of Double Time can be stored; Soaring can be stored but does not warp. Ends when the Ocarina is taken out.",
    cause="Community: the song's text box/ocarina mode stays pending through the void respawn. Decomp: msgCtx.ocarinaMode handling in Message_Update; not traced.")
upd("4th Day", add_src=["ZC_4D"])
upd("Time stop", add_src=["ZC_STOP"], add_alias=["Stop Time"])
upd("Great Bay Temple boss key skip", add_src=["GBBK", "PB_CHG", "SW"],
    do="Zora ledge ('hang') clip out of bounds, then a Zora-form recoil to the boss-room loading zone; or hover there.")
upd("Icicle clip", add_src=["YT_SHBK", "SW", "SDA"], add_alias=["Snowhead hover to boss door"],
    do="Face the boss door as Goron (or backwalk as human) next to the icicle so it pushes Link through; older routes hover to the door with 5 or 9 explosives.")
upd("Woodfall boss key skip", add_src=["SW", "SRC_ANY"], add_alias=["Hookshot to Boss Door"],
    do="Hover across (or Hookshot) to the boss door loading zone.")
upd("Stone Tower Temple boss key skip", add_src=["YT_STBK", "SW"], add_alias=["Boss Key Skip via Chest", "BK Skip Eyegore"])
upd("Any Item Epona (owl save on Epona)", add_refs=[Z_HORSE + ":Horse_ResetHorseData", "src/code/z_actor.c:Player_MountHorse"] + pl("Player_HandleExitsAndVoids"),
    cause="Community (ZeldaChaos/TCRF): the game 'remembers you were on Epona'; owl saves added for US introduced it; EU fixed by not saving Epona. Decomp (read): gHorseIsMounted is a global outside the save data, set in Player_HandleExitsAndVoids when leaving a scene while riding and cleared on dismount (Player_Action_53) but not on file load; Horse_SpawnOverworld then spawns En_Horse under Link and calls Player_MountHorse directly, bypassing the normal mount action (Player_ActionHandler_3). Why item restrictions are skipped was not traced.")
upd("Epona Anywhere",
    cause="Decomp (read): in Horse_SpawnOverworld the gHorseIsMounted branch spawns Epona at Link's position after only Horse_IsValidSceneLayer (always true for layer 0); the Horse_IsValidSpawn scene whitelist (11 outdoor scenes) is only applied to the other branches.")
upd("Epona in Clock Town (day transition)", add_refs=[act("En_Test4", "EnTest4_HandleEvents")],
    cause="Decomp (read): on the day-change reload EnTest4_HandleEvents sets gHorseIsMounted = true if Link has the riding state flag (days 1-2), and the reload then goes through the mounted branch of Horse_SpawnOverworld with no scene whitelist.")
upd("Epona past steep hills at Zora Cape", add_src=["YT_CLIFF", "ZC_MISC"], add_alias=["riding Epona off a cliff"])
upd("Epona Ikana Canyon crash", cause="Community (ZeldaChaos): tied to the Garos in Ikana Canyon; fine once Twinmold is defeated in the cycle.")

e("Epona wrong warp", [], "US (owl save needed); destinations differ per version",
  "Owl-save on Epona, reload, and play the Song of Soaring while still mounted so Epona loads in an area she is not meant to be in; then leave the area.",
  "The area's exit data is overwritten, so leaving warps to an unrelated scene or crashes. Dying returns to where the wrong warp started. Great Bay Temple, Ikana Canyon and Stock Pot Inn crash when entered on Epona.",
  "Community: 'the exit data for the current area gets overwritten with incorrect values' when Epona loads there. Decomp: not traced (candidate: En_Horse init writing through scene-specific path/exit tables).",
  R_HORSE + [act("En_Horse", "EnHorse_Init")], None, ["EWW", "ZC_WW"], H)
e("Housetrained Horse", [], "US (ZeldaChaos)", "Any Item Epona, ride to Romani Ranch about 3:00 AM night 1, pause-buffer to 3:49 as the aliens enter the barn, play Song of Double Time.",
  "Link appears in the 'alternate ranch' without Epona; afterwards he appears on Epona in every area entered, including interiors.",
  "Decomp: gHorseIsMounted left true through the alien cutscene reload (En_Invadepoh clears it only on the success path).",
  R_HORSE + [act("En_Invadepoh", "EnInvadepoh_InvasionHandler_SuccessCutscene")], None, ["ZC_HOUSE"], H)
e("Grotto Epona", [], "US (ZeldaChaos)", "After beating Goht, Epona Anywhere to Snowhead, uncover the grotto on the Goron jumps path and enter.",
  "Link is on Epona inside a grotto.", "See Epona Anywhere.", R_HORSE, None, ["ZC_GROT", "YT_GROT"], H)
e("Defy Tatl (ride Epona as any form)", [], "US (ZeldaChaos)", "Any Item Epona with a transformation mask on C; press it, then move Epona a short distance.",
  "Deku/Goron/Zora Link appears on or above Epona.", "Mask use is not blocked in the restored mounted state.", R_HORSE, None, ["ZC_DEFY"], H)
e("Mayor's Horse Warp", [], "US (ZeldaChaos)", "Any Item Epona variant combined with the Mayor's warp.", "Link appears inside the Mayor's Residence on Epona.",
  "See Any Item Epona and Mayor's warps.", R_HORSE, None, ["ZC_MHW"], H)
e("Epona void exploration", ["Void Exploration"], "US (ZeldaChaos)", "Any Item Epona sub-trick.", "Ride Epona around in a void (unloaded area).", "Unexplained.",
  R_HORSE, None, ["ZC_DEFY"], H)
e("Wrong Sky (Epona)", [], "US (ZeldaChaos)", "Any Item Epona sub-trick; steps not retrieved.", "Wrong skybox after warping with Epona.", "Unexplained.",
  R_HORSE, None, ["ZC_SKY"], H)
e("Elegy of Emptiness on Epona freeze", [], "N64 (board report)", "Play the Elegy of Emptiness while riding Epona (needs Any Item Epona).", "The game may freeze.",
  "Unexplained.", R_HORSE + [act("En_Torch2", "EnTorch2_Init")], None, ["GF_BOARD"], H)
e("Giant's Mask on Epona", [], "N64 (old glitch page)", "Use the Giant's Mask while on Epona (Any Item Epona).", "Link is stuck in the transformation while still controlling Epona.",
  "Unexplained.", R_HORSE, None, ["CGS"], H)
e("Milk Road boulder gone on 0th Day", [], ENG, "Enter 0th Day and go to Milk Road.", "The boulder blocking the ranch is absent, giving early Romani Ranch / Epona access.",
  "Community (TAS low% notes): day-0 state removes the boulder. Decomp: boulder and worker spawn depend on the day value.",
  [act("Obj_Hugebombiwa", "ObjHugebombiwa_Init")], None, ["T_LOW", "D0"], H)
e("Ikana cliff without Epona or Garo's Mask", ["skip Epona"], ALL, "Scale the Ikana cliff with hovers or a Goron damage boost instead of jumping the Road to Ikana fences on Epona.",
  "Epona and the Garo's Mask are skipped.", "Sequence break using Bomb hover / Goron damage boost.", R_DMG, None, ["IA_337", "ZX", "SDA"], H)
e("Bottle damage overwrite (2026)", ["powder keg damage from spring water"], "N64 cartridge and Switch Online (reported for OoT and MM)",
  "Do a magic spin attack and use a bottled item (spring water, or drop a fairy) at the moment the lingering attack hitbox would vanish.",
  "The lingering hitbox's damage value is overwritten; in MM it becomes 'powder keg damage', breaking the boulders to the Goron Racetrack and Romani Ranch without a Powder Keg. Found by ZFG, October 2026.",
  "Community (ZFG via press): 'has to do with memory loading and unloading'; setups are situational. Decomp: not traced (candidates: melee quad damage fields in func_8083375C and bottle actions).",
  pl("func_8083375C", "Player_Action_67") + [act("Obj_Hugebombiwa", "ObjHugebombiwa_Update")], 2026, ["GR26", "NW26"], C)
e("Index warp text overflow (debug menu)", [], "reported on JP 1.1; differs per version", "Index warp with cursor values that load a glitchy, very long destination name.",
  "The text overruns the text box buffer and overwrites following memory, including the flag that opens the debug/inventory menu.",
  "Community: the cursor index fetches a location name; out-of-range indices give thousands of bytes that overflow the buffer. Decomp: owl-warp name lookup in z_message.c.",
  [Z_MSG + ":Message_Update", KSC + ":KaleidoScope_Update"], 2019, ["RESET", "IDX", "K_SUB1H"], C)
e("Cutscene wrong warp", [], ALL, "Enter a loading zone as a cutscene starts (owl statue save, Romani Ranch alien abduction, a dungeon's blue warp, the Clock Tower opening).",
  "The cutscene's offset is added to the exit's entrance value, loading a different entrance.",
  "Community: 'each cutscene has an offset which is added to the exit value'. Decomp (read): Play_Init loads Entrance(save.entrance + sceneLayer) where sceneLayer = (cutsceneIndex & 0xF) + 1; Play_UpdateTransition does the same with nextCutsceneIndex.",
  [Z_PLAY + ":Play_Init", Z_PLAY + ":Play_UpdateTransition"], None, ["CWW"], C)
e("Owl wrong warp", [], ENG, "Enter a loading zone or void out while saving at an owl statue.",
  "A cutscene-0 wrong warp: entrance index + 1 and scene setup 1 of the destination (actors missing or moved); cutscenes in the destination do not play.",
  "See Cutscene wrong warp.", [Z_PLAY + ":Play_Init", act("Obj_Warpstone", "ObjWarpstone_Update")], None, ["OWW"], C)
e("Mayor's warps", ["Mayor's warp"], ALL, "Take an exit whose stored data is zero/uninitialised, e.g. alternate-exit to a global grotto never entered, or owl-save storage at the hidden owl.",
  "Link is sent to the Mayor's Residence (entrance index 0x0000); some cases softlock.",
  "Community: entrance 0x0000 is the Mayor's Residence, so zeroed entrance data lands there.", R_VOID, None, ["MAYOR", "D0W"], C)
e("Day Reset", ["Day Reset I", "Day Reset II"], "N64 (ZeldaChaos; see its version guide)",
  "I: Shallow Zora setup in Southern Swamp. II: Bombchu hover in the Clock Tower and play the Song of Double Time.",
  "Arrive at the dawn of the previous day.", "Unexplained in sources reached. Decomp: day arithmetic in Sram_IncrementDay / En_Test4.",
  [Z_SRAM + ":Sram_IncrementDay", act("En_Test4", "EnTest4_HandleEvents")], None, ["ZC_DR", "ZC_DR2", "ZX"], C)
e("Alternate Ranch", [], "N64 (ZeldaChaos)", "At Romani Ranch about 3:00 AM night 1 let the aliens enter the barn, pause-buffer to 3:49, play Song of Double Time and accept.",
  "Dawn of the second day arrives at the ranch but time does not pass and the Milk Bar music plays.",
  "Unexplained. Decomp: alien invasion state machine.", [act("En_Invadepoh", "EnInvadepoh_InvasionHandler_SuccessCutscene")], None, ["ZC_ALT"], C)
e("Clock Town guard skip as Deku", ["Skip Guard as Deku Scrub"], "N64 (glitch database)", "Listed in the ScriptersWar database with a video; steps not retrieved.",
  "Deku Link leaves Clock Town in the first cycle.", "Unexplained.", [act("En_Stop_heishi", "EnStopheishi_Update")], None, ["SW"], C)
e("Happy Mask Salesman cutscene skip", ["Intro HMS skip", "Skip Salesman CS"], ALL, "Listed in routes and the glitch database; steps not retrieved.",
  "Skips the Salesman cutscene in the Clock Tower.", "Unexplained.", [act("En_Osn", "EnOsn_Update")], None, ["SW", "SRC_ANY"], C)
e("Curiosity Shop / backroom early", ["Curiosity Shop Early", "Enter Backroom Early"], "N64 (glitch database)", "Listed; steps not retrieved.",
  "Enter the Curiosity Shop or its back room outside their schedule.", "Unexplained.", R_DOOR, None, ["SW"], C)
e("Hover to Clock", [], "N64 (glitch database)", "Hover up the Clock Tower in South Clock Town.", "Reach the clock/tower door before midnight of the final day.",
  "See Bomb hover.", R_DMG, None, ["SW", "ZX"], C)
e("Deku Shrine via clip / skip fire gate", ["Deku Shrine via Clip", "Skip Fire Gate", "Skip Guards Hover"], "N64 (glitch database)", "Listed; steps not retrieved.",
  "Enter the Deku Shrine by clipping; skip its fire gate; hover over the palace guards.", "Unexplained.", R_BG, None, ["SW"], C)
e("Enter Ikana grave without Captain's Hat", ["Enter Grave without Mask"], "N64 (glitch database)", "See Day 1/2/3 grave clips.", "Grave entered without the mask.",
  "See grave clips.", [act("Obj_Hakaisi", "ObjHakaisi_Update")], None, ["SW", "MMR"], C)
e("Great Bay Temple: skip boss green pump / warp to boss from entrance", ["Skip Boss Green Pump", "Warp to Boss from Entrance", "ultra sequence break"], "N64",
  "Listed in the glitch database; the TAS forum calls the 'ultra sequence break' a skip of nearly the whole temple.", "Reach Gyorg without the pump puzzle.",
  "Unexplained.", R_BG, None, ["SW", "T_267"], C)
e("Gyorg intro cutscene skip", ["Skip Gyorg Intro CS"], "N64 (glitch database)", "Listed; steps not retrieved.", "Skips Gyorg's intro.", "Unexplained.",
  [act("Boss_03", "Boss03_Update")], None, ["SW"], C)
e("Song of Double Time cutscene skips", ["GBT intro skip", "Mikau walk skip", "turtle awakening skip"], ALL,
  "Play the Song of Double Time right before the loading zone / trigger (TAS).", "Skips the Great Bay Temple intro, the Mikau walk and the turtle awakening cutscenes.",
  "Community (TAS notes): the time-skip reload replaces the pending cutscene.", [Z_PLAY + ":Play_Init"], 2011, ["T_3194S", "T_3194"], C)
e("Termina Field gate hover to Great Bay", [], ALL, "HESS then hover past the fence in Termina Field.", "Great Bay reached without Epona.", "See Bomb hover.",
  R_DMG, 2011, ["T_3194S"], C)
e("Stone Tower climb skips", ["Stone Tower with Hookshot only"], ALL, "Hookshot/precise jumps (and in the glitchless TAS a shortcut to near the top) instead of the block puzzles.",
  "Skips several Elegy of Emptiness uses.", "Sequence break.", R_HOOK, None, ["T_GL", "ZDF_SEQ"], C)
e("Majora's Incarnation instant fall", [], ALL, "Rare interaction at the start of the Incarnation fight.", "Incarnation falls down almost immediately without player action.",
  "Unexplained (described as extremely rare in TAS notes).", [act("Boss_07", "Boss07_Incarnation_Update")], None, ["T_GL", "T_3194S"], C)
e("Quick boss and miniboss kills", ["Quick Goht", "Quick Gyorg", "Quick Twinmold", "Quick Eyegore", "Quick Garo Master", "Quick Gekko", "Quick Wart Kill", "Quick Majora"], "N64 (glitch database)",
  "Listed with videos; steps not retrieved.", "Fast kills, mostly ISG/damage stacking.", "Mostly ISG.", R_ISG, None, ["SW", "MMR"], C)
e("Great Fairy mask and Cremia cutscene skips", [], ALL, "Listed in the 100% JP route.", "Skips those cutscenes.", "Unexplained.", [], None, ["SRC_100JP"], C)
e("Sakon's Hideout freezes", ["Hideout Freeze", "Hookshot Freeze", "Ocarina Freeze"], "N64 (old FAQs)", "Take out the Hookshot during the hideout events / use the Ocarina around the Kafei cutscene.",
  "The game locks up.", "Unexplained.", [act("En_Suttari", "EnSuttari_Update")], None, ["ANJU", "ZC_MISC", "CGS"], C)
e("Ground jump", [], "listed as banned in a JP glitchless ruleset", "OoT-style ground jump; MM inputs not retrieved.", "Jump from the ground without a ledge.",
  "Unexplained in sources reached.", R_JUMP, None, ["PB_RULES"], M)
e("Spider clip", [], "N64", "Clip into a hole in the Oceanside Spider House.", "Out of bounds inside the house.", "Unexplained.", R_BG, None, ["ZCLIP"], M)
e("Pixelshot", [], "N64 (guide)", "Hookshot a target through a one-pixel gap in a dungeon.", "Skips a room section.", "Hookshot ray passes between collision polygons.",
  [act("Arms_Hook", "ArmsHook_Shoot")], None, ["AVID"], M)
e("Air Walker / Stuck Camera / 1st Person Deku / High Hanger", [], "N64 (ZeldaChaos list)", "Listed with one-line descriptions: walk on air; camera refuses to move; first-person view while running as Deku; hang at height.",
  "As named.", "Unexplained in sources reached.", pl("Player_UpdateCamAndSeqModes"), None, ["ZC_MISC", "ZC_HH"], M)
e("Crooked cartridge", [], "N64 hardware", "Tilt the cartridge in the console while the game runs (hardware trick, not a software glitch).",
  "Walk through solid objects; corrupts game data.", "Bus errors from poor cartridge contact.", [], None, ["ZC_HUB"], M)

# third pass: reconciled with half B (known-b.json) where the two halves overlap
S["BBTN"] = "https://www.zeldaspeedruns.com/mm/misc/b-button-item-glitches"
S["GF_FD"] = "https://gamefaqs.gamespot.com/boards/197770-the-legend-of-zelda-majoras-mask/50983315"
upd("Power crouch stab (inherited damage)", add_src=["REV"], add_alias=["crouch stab glitch (JP)"],
    versions="JP N64 only; fixed in US per TCRF (the US decomp carries the fix); some MM rule lists still name it as allowed")
upd("Superswim", add_src=["MOVE"], versions="N64 (all, per movement page); allowed or banned depending on the ruleset",
    do="Zora speed kept in water by re-pressing on a rhythm, like a Z-slide but not frame-perfect because water changes the timing.",
    effect="High sustained swim speed.", cause="Community: same deceleration bypass as Z-slide. Decomp: not traced.")
upd("Any Item Epona (owl save on Epona)", add_src=["GF_FD"],
    effect="Link loads mounted and can use every item (not just the bow) on horseback, including the Ocarina and masks (basis of Fierce Deity outside boss rooms, see half B). A forum report says only about one reload in ten resumes on Epona.")
e("Epona storage (blank B)", ["Epona Storage"], "N64 (ZSR b-button page)", "Keep the on-horse button state after leaving Epona.",
  "B stays blank for the current form, enabling the B-button item glitches catalogued in half B.",
  "Community: horse/minigame B state restored from a saved copy that no longer matches. Decomp: not traced.",
  pl("Player_Action_53", "Player_UpdateInterface"), None, ["BBTN"], H)
upd("Majora's Incarnation instant fall", add_refs=[act("Boss_07", "Boss07_Incarnation_Update")])

# fourth pass: causes confirmed by reading the decomp (US build) after the first draft
ROLL = ("Decomp (read): Player_Action_26 (roll) sets invincibilityTimer = -10 on animation frame 8. While the timer is negative, a body hit is routed "
        "into the shield-bounce branch of func_80834600, which skips the recoil action (that needs timer >= 0) but still sets speedXZ = -18 and yaw = facing, "
        "so the current action continues with full knockback speed and no damage.")
upd("Mega flip", cause="Community: hit on specific roll frames ('frog frames') preserves knockback speed for the next move. " + ROLL, add_refs=pl("Player_Action_26", "func_808339B4"))
upd("Mega sidehop", cause=ROLL, add_refs=pl("Player_Action_26", "func_808339B4"))
upd("Frog frames (roll i-frame speed preservation)", cause="Community: frame data on the General Tips page. " + ROLL, add_refs=pl("Player_Action_26", "func_808339B4"))
upd("Hyper extended superslide", cause="Community: superslide speed plus ESS turning. " + ROLL, add_refs=pl("Player_Action_26", "func_808339B4"))
upd("Superslide", cause="Community: 'blocking damage while grabbing an object keeps you sliding'; MMR: 'preserve recoil momentum after taking damage during roll invulnerability frames'. "
    + ROLL + " Why the grab keeps the speed from decaying was not traced.", add_refs=pl("Player_Action_26", "func_808339B4"))
upd("Deku recoil", cause="Decomp (read): in the shield-hit branch of func_80834600 the recoil action is skipped for Goron and Deku (Player_IsGoronOrDeku) but speedXZ = -18 is still set, so Deku keeps moving in his current action at knockback speed.")
VOIDI = ("Decomp (read): the void-respawn action Player_Action_1 calls func_808339B4(this, -40) when the fade-in ends, giving 40 frames of the same negative "
         "invincibility timer the roll uses (hits give speedXZ = -18 with no damage or action change).")
upd("Deku void invulnerability", cause=VOIDI, add_refs=pl("Player_Action_1", "func_808339B4"))
upd("Goron megapound", cause="Community: explosion during i-frames keeps speed (same family as megaflip). " + VOIDI, add_refs=pl("Player_Action_1", "func_808339B4"))
upd("Stale Reference Manipulation",
    cause="Community: 'overwrite data on the actor heap with the position and angle data of an unloaded actor' that is still attached to a loaded one. Decomp (read): Actor_Delete clears Player.focusActor and three attention pointers, then frees the instance with ZeldaArena_Free; it does not clear Player.heldActor, interactRangeActor or actor parent/child links.")
upd("SRM via night transition pickup", add_refs=["src/code/z_player_lib.c:func_80123590"],
    cause="Decomp (read): Actor_KillAllOnHalfDayChange deletes actors not flagged for the new half-day and first calls func_80123590, which clears Player.heldActor only if PLAYER_STATE1_CARRYING_ACTOR is already set and heldActor is that actor. Inference: a pickup still in progress is not covered, leaving the stale pointer.")
HALF = ("Decomp (read): Actor_InitHalfDaysBit computes halfDaysBit = HALFDAYBIT_DAY0_DAWN >> (CURRENT_DAY * 2 + night); scene actor entries carry a halfDaysBits mask and are "
        "spawned or deleted by comparing against it (Actor_SpawnSetupActors, Actor_KillAllOnHalfDayChange).")
upd("Milk Road boulder gone on 0th Day", add_refs=["src/code/z_actor.c:Actor_InitHalfDaysBit", "src/code/z_actor.c:Actor_SpawnSetupActors"],
    cause="Community (TAS low% notes): day-0 state removes the boulder. " + HALF + " On day 0 only the day-0 bits are set, so entries limited to days 1-3 never spawn. The boulder's own entry mask was not inspected (needs the ROM's scene data).")
upd("Termina Field boulder clip at day/night transition", add_refs=["src/code/z_actor.c:Actor_InitHalfDaysBit", "src/code/z_actor.c:Actor_SpawnSetupActors"],
    cause=HALF + " Inference: the boulder is deleted and respawned across the transition, leaving the grotto reachable for a moment.")

# fifth pass: last round of searches
S["SSLIDE"] = "https://www.zeldaspeedruns.com/mm/tech/superslide"
S["ESSP"] = "https://www.zeldaspeedruns.com/mm/tech/ess-and-hess"
S["ODIVE"] = "https://www.zsr.gg/mm/tech/ocarina-dive"
S["ZD_DAWN"] = "https://www.zeldadungeon.net/zelda-runners-dawn-of-a-new-run/"
S["GF_RIDE"] = "https://gamefaqs.gamespot.com/boards/197770-the-legend-of-zelda-majoras-mask/49983801"
S["GF_SS"] = "https://gamefaqs.gamespot.com/n64/197770-the-legend-of-zelda-majoras-mask/answers/405776-how-do-you-do-the-superslide-glitch"
upd("Superslide", add_src=["SSLIDE", "GF_SS"],
    do="Place a bomb and stand just far enough away that A does not say Grab; hold Z and R, and press A to roll forward shortly before the bomb explodes. Keep R held.",
    effect="Link slides at speed 18 (equal to Goron spike roll and HESS) with no steering until R is released; releasing R can convert to an ESS. Grabbing the bomb or rolling too early stores a ground jump instead.")
upd("Extended superslide", add_src=["ESSP"],
    do="From a superslide hold the control stick in the ESS position, let go of R, and press Z/L once Link starts turning to lock the camera.",
    effect="Steerable slide capped at speed 10 (a superslide or HESS is 18).")
upd("Weird extended superslide", add_src=["ZD_DAWN"],
    effect="A Zelda Dungeon article glosses WESS as the superslide variant that slides through water; exact MM inputs were not retrieved.")
upd("Ground jump", add_src=["SSLIDE", "GF_SS"],
    do="A failed superslide (grabbing the bomb or rolling too early) 'stores a ground jump'; the next jump input then launches Link from flat ground.",
    versions="N64 (ZSR superslide page note; banned in a JP glitchless ruleset)")
upd("Ocarina dive", add_src=["ODIVE"],
    do="Ledge method (all versions except JP 1.0): face the ledge, do a horizontal slash from its edge and press the Ocarina button near the end of the slash. Hover method: out of a hover hold a direction and mash the Ocarina button (a separate method works on JP 1.0 only).",
    effect="Link pulls out the Ocarina while falling. Used for Captain's Hat early (grave entry) and Song Storage. Found by EmuraloZ.",
    cause="Unexplained in sources reached. Decomp: item use is normally refused while airborne; not traced.")
upd("Mega flip", add_src=["T_3194"], effect="The backflip keeps superslide speed; can be done out of a hover ('mega hover') to hover much farther per bomb. Credited to Petrie911 in TAS notes.")
upd("Bomb hover", add_src=["ZX"],
    effect="Each shielded mid-air hit freezes Link's height and gives a fresh backflip, gaining height or crossing any gap. Typical uses: Great Bay Coast without Epona, Pirates' Fortress interior without Hookshot.")
upd("Defy Tatl (ride Epona as any form)", add_src=["GF_RIDE", "ZF"],
    effect="Goron and Zora Link start floating above Epona (fixed by changing area); Deku starts normal and sinks into her after an area change. Pressing B as Goron and using the Giant's Mask are reported to freeze the game.")

for x in E:
    t = x["do"] + " " + x["effect"]
    if "not retrieved" in t or t.startswith("Listed") or "Banned glitchless technique" in t:
        x["confidence"] = "name-only"
    elif set(x["sources"]) <= {S["MMR"], S["OOTMM"]}:
        x["confidence"] = "fetched-list"
    else:
        x["confidence"] = "search-confirmed"

SOURCE_NOTES = [
    ("ZeldaSpeedRuns MM wiki (tech, srm, warpglitches, lz, misc, area, knowledge pages)", "https://www.zeldaspeedruns.com/mm/", "NOT reachable (DNS refused); used via search summaries. Mirror names seen: web.zeldaspeedruns.com, zsr.gg"),
    ("TASVideos: game page, submissions 3194S/5678S/6946S/7685S/9546S, forum topic 267", "https://tasvideos.org/399G", "NOT reachable (DNS refused); search summaries only"),
    ("Zelda Wiki: Glitches in Majora's Mask", "https://zeldawiki.wiki/wiki/Glitches_in_Majora%27s_Mask", "NOT reachable (DNS refused); search summaries only"),
    ("Zelda Wiki (Fandom mirror)", "https://zelda.fandom.com/wiki/Glitches_in_Majora's_Mask", "not tried directly; search summaries only"),
    ("ZeldaSpeedRuns Fandom wiki (older technique pages)", "https://zeldaspeedruns.fandom.com/wiki/Majora's_Mask", "not tried directly; search summaries only"),
    ("ZeldaChaos wiki (Any Item Epona family, Miscellaneous Glitches, version guide)", "http://jaytheham.com/zcw/Majora's_Mask_Glitches.html", "not tried directly; search summaries only"),
    ("ScriptersWar MM Glitch Database (200+ entries with videos, by RacingChu)", "https://scripterswar.com/zelda/mm", "not tried directly; only a partial entry list came back from search - worth a full read"),
    ("The Cutting Room Floor: revision differences and bugs pages", "https://tcrf.net/The_Legend_of_Zelda:_Majora's_Mask/Program_Revision_Differences", "not tried directly; search summaries only"),
    ("MM Randomizer glitched logic (132 named tricks with tooltips)", "https://github.com/ZoeyZolotova/mm-rando/blob/dev/MMR.Randomizer/Resources/REQ_GLITCH.txt", "REACHED: cloned from GitHub and read in full"),
    ("OoTMM combo randomizer trick list (about 80 MM tricks)", "https://github.com/OoTMM/OoTMM/blob/master/packages/core/src/settings/tricks.ts", "REACHED: cloned from GitHub and read in full"),
    ("Speedrun.com MM guides and forum", "https://www.speedrun.com/mm", "not tried directly; search summaries only"),
    ("Speed Demos Archive run comments", "https://speeddemosarchive.com/ZeldaMajorasMask.html", "not tried directly; search summaries only"),
    ("ZeldaXtreme glitch guide", "https://www.zeldaxtreme.com/majoras-mask/glitches/", "not tried directly; search summaries only"),
    ("Anju's Glitch FAQ (GameFAQs / Neoseeker), Center for Glitch Studies, zelda-archive wiki", "https://gamefaqs.gamespot.com/n64/197770-the-legend-of-zelda-majoras-mask/faqs/10492", "not tried directly; search summaries only"),
    ("Press coverage of SRM, moon warp, test room, index warp, 2026 bottle damage glitch", "https://kotaku.com/players-find-holy-grail-of-majoras-mask-speedrunning-1839861856", "not tried directly; search summaries only"),
]

# ------------------------------------------------------------------ validation + output
def fn_defined(path, fn):
    p = os.path.join(DECOMP, path)
    if not os.path.isfile(p):
        return False
    txt = open(p, errors="replace").read()
    return re.search(r"^[A-Za-z_][A-Za-z0-9_ \*]*\b%s\s*\(" % re.escape(fn), txt, re.M) is not None


dropped = []
if os.path.isdir(DECOMP):
    for x in E:
        keep = []
        for r in x["code_refs"]:
            path, fn = r.split(":")
            (keep if fn_defined(path, fn) else dropped).append(r)
        x["code_refs"] = sorted(set(keep), key=keep.index)
else:
    print("decomp not found; code_refs not validated")

names = [x["name"] for x in E]
assert len(names) == len(set(names)), "duplicate names"
json.dump(E, open(os.path.join(HERE, "known-a.json"), "w"), indent=1, ensure_ascii=False)

cats = {}
for x in E:
    cats.setdefault(x["category"], []).append(x)
with open(os.path.join(HERE, "known-a.md"), "w") as f:
    f.write("# Known Majora's Mask glitches, half A (movement/collision, skips, Epona)\n\n")
    f.write("Generated by `build_known_a.py`; edit that file, not this one. %d entries. "
            "See README.md for how it was built and what is unverified.\n\n" % len(E))
    for c, xs in cats.items():
        f.write("## %s (%d)\n\n" % (c, len(xs)))
        for x in xs:
            f.write("### %s\n" % x["name"])
            if x["aliases"]:
                f.write("- Aliases: %s\n" % ", ".join(x["aliases"]))
            f.write("- Versions: %s\n- Do: %s\n- Effect: %s\n- Cause: %s\n" % (x["versions"], x["do"], x["effect"], x["cause"]))
            if x["code_refs"]:
                f.write("- Code: %s\n" % "; ".join("`%s`" % r for r in x["code_refs"]))
            if x["year"]:
                f.write("- Year: %s\n" % x["year"])
            f.write("- Confidence: %s\n- Sources: %s\n\n" % (x["confidence"], " ".join(x["sources"])))
    f.write("## Main community sources\n\n")
    for title, url, note in SOURCE_NOTES:
        f.write("- %s: %s (%s)\n" % (title, url, note))
    f.write("\nDirect fetches were tried for zeldaspeedruns.com, tasvideos.org and zeldawiki.wiki; all three were refused by the "
            "sandbox network, and no further hosts were tried. Everything not marked REACHED comes from web-search result summaries.\n")
    f.write("\n## Known gaps\n\n"
            "- Entries with confidence `name-only` have a name and a source but no retrieved steps.\n"
            "- ScriptersWar's database lists 200+ glitches; only about 30 names came back through search.\n"
            "- Version fields are the community's general statement; nothing was tested on any build (no ROM available).\n"
            "- Items, masks, bottles, B-button, save and pause-menu glitches are half B's remit (known-b.json); a few overlap here.\n")

print("entries:", len(E), {c: len(v) for c, v in cats.items()})
print("with code_refs:", sum(1 for x in E if x["code_refs"]), " with year:", sum(1 for x in E if x["year"]))
print("unexplained cause:", sum(1 for x in E if x["cause"].startswith("Unexplained")))
print("dropped refs (%d):" % len(dropped), sorted(set(dropped)))
