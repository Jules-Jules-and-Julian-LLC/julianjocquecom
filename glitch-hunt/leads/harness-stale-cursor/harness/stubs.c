/* Hand-written stand-ins for the parts of the game that are NOT under test
 * (OS, allocator, audio queries, map, a few data symbols). Anything not listed here is an
 * auto-generated "return 0" stub (build/auto_stubs.c). None of this is game logic. */
#include "global.h"
#include "z64horse.h"
#include "sys_cfb.h"
#include "PR/gs2dex.h"
#include "harness.h"

extern void* malloc(unsigned int);
extern void* calloc(unsigned int, unsigned int);
extern void free(void*);
extern void* memset(void*, int, unsigned int);
extern void* memmove(void*, const void*, unsigned int);

Harness gH;

/* ---- data symbols owned by untested units ---- */
RegEditor* gRegEditor;
uintptr_t gSegments[NUM_SEGMENTS];
Mtx gIdentityMtx;
Vec3f gSfxDefaultPos;
void* gWorkBuffer;
OcarinaSongButtons gOcarinaSongButtons[OCARINA_SONG_MAX];
static u8 sScarecrowSong[0x200];
u8* gScarecrowSpawnSongPtr = sScarecrowSong;
s32 gHorseIsMounted;
s32 D_801BDAA0;
s32 gHorsePlayedEponasSong;
f32 gFramerateDivisorHalf = 0.5f;
GfxMasterList D_0E000000;
u64 gspS2DEX2_fifoTextStart[1];
u64 gspS2DEX2_fifoDataStart[1];
void TitleSetup_Init(GameState* gs) {}

/* ---- libc-like ---- */
void bzero(void* p, unsigned int n) { memset(p, 0, n); }
void bcopy(const void* s, void* d, unsigned int n) { memmove(d, s, n); }
f32 sqrtf(f32 x) { return __builtin_sqrtf(x); }

/* ---- allocators: real heap so AddressSanitizer guards every block ---- */
#define MAX_ALLOCS 256
static void* sAllocs[MAX_ALLOCS];
static int sNumAllocs;
static void* track(void* p) { if (sNumAllocs < MAX_ALLOCS) sAllocs[sNumAllocs++] = p; return p; }
void Harness_FreeAll(void) { while (sNumAllocs > 0) free(sAllocs[--sNumAllocs]); }
void* ZeldaArena_Malloc(size_t size) { return track(calloc(1, size ? size : 1)); }
void ZeldaArena_Free(void* p) {}
void* THA_AllocTailAlign16(TwoHeadArena* tha, size_t size) { return track(calloc(1, size ? size : 1)); }

/* ---- values the tested code asks the rest of the game for ---- */
/* deterministic stand-in for the game RNG (qrand.c is not compiled); state resets with every case */
static u32 sRand = 1;
u32 Rand_Next(void) { sRand = sRand * 1664525 + 1013904223; return sRand; } /* same LCG constants as the game */
f32 Rand_ZeroOne(void) { return (Rand_Next() >> 8) * (1.0f / 16777216.0f); }
f32 Rand_CenteredFloat(f32 scale) { return (Rand_ZeroOne() - 0.5f) * scale; }
f32 Math3D_Vec3fMagnitude(Vec3f* v) { return __builtin_sqrtf(v->x * v->x + v->y * v->y + v->z * v->z); }
OSTime osGetTime(void) { return gH.osTime; }
s32 Player_GetEnvironmentalHazard(PlayState* play) { return gH.envHazard; }
s16 CutsceneManager_GetCurrentCsId(void) { return -1; }
s16 Play_GetOriginalSceneId(s16 sceneId) { return sceneId; }
void* MapDisp_AllocDungeonMap(PlayState* play, void* heap) { return heap; }
static OcarinaStaff sStaff;
OcarinaStaff* AudioOcarina_GetPlaybackStaff(void) { return &sStaff; }
OcarinaStaff* AudioOcarina_GetPlayingStaff(void) { return &sStaff; }
void Audio_PlaySfx(u16 sfxId) { gH.sfxCount++; gH.lastSfx = sfxId; }
