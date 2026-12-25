/* m64wavaudio.c: an audio plugin for the emulator core that plays nothing and keeps everything.
   The core hands over the samples the console's audio chip has just played; they are copied out of RDRAM (it is only read,
   so the run stays the same) and noted with the number of the video frame they came in. sound.py puts them on the film's timeline. */
#include <stdint.h>
#include <stdlib.h>
#include "m64p_types.h"
#include "m64p_plugin.h"
#define EXP __attribute__((visibility("default")))

typedef struct { uint32_t frame, pairs, rate; } Chunk;            /* so many left/right pairs, at this many a second */
static AUDIO_INFO ai;
static uint32_t now, rate; static int on;
static int16_t *pcm; static size_t used, room;                    /* in numbers, two to a pair */
static Chunk *chunks; static size_t n_chunks, room_chunks;

EXP m64p_error PluginStartup(m64p_dynlib_handle core, void *ctx, void (*debug)(void *, int, const char *)) { (void)core; (void)ctx; (void)debug; return M64ERR_SUCCESS; }
EXP m64p_error PluginShutdown(void) { return M64ERR_SUCCESS; }
EXP m64p_error PluginGetVersion(m64p_plugin_type *type, int *version, int *api, const char **name, int *caps) {
    if (type) *type = M64PLUGIN_AUDIO;
    if (version) *version = 0x010000;
    if (api) *api = 0x020000;
    if (name) *name = "keep the samples";
    if (caps) *caps = 0;
    return M64ERR_SUCCESS;
}

EXP void HsSoundStart(void) { on = 1; now = 0; used = n_chunks = 0; }
EXP void HsSoundFrame(uint32_t frame) { now = frame; }
EXP size_t HsSoundChunks(const Chunk **c, const int16_t **p) { *c = chunks; *p = pcm; return n_chunks; }

static void set_rate(void) { rate = 48681812u / (*ai.AI_DACRATE_REG + 1); }
EXP void AiDacrateChanged(int system) { (void)system; set_rate(); }
EXP void AiLenChanged(void) {
    uint32_t bytes = *ai.AI_LEN_REG & 0x3FFF8, from = *ai.AI_DRAM_ADDR_REG & 0x7FFFF8;
    if (!rate) set_rate();                                        /* a savestate does not announce its rate */
    if (!on || !bytes || from + bytes > 0x800000) return;
    if (used + bytes / 2 > room) pcm = realloc(pcm, (room = (used + bytes) * 2) * sizeof *pcm);
    if (n_chunks == room_chunks) chunks = realloc(chunks, (room_chunks = room_chunks * 2 + 1024) * sizeof *chunks);
    for (uint32_t i = 0; i < bytes; i += 4) {
        uint32_t w = *(const uint32_t *)(ai.RDRAM + from + i);
        pcm[used++] = (int16_t)(w >> 16); pcm[used++] = (int16_t)w;
    }
    chunks[n_chunks++] = (Chunk){ now, bytes / 4, rate };
}

EXP int InitiateAudio(AUDIO_INFO info) { ai = info; return 1; }
EXP int RomOpen(void) { return 1; }
EXP void RomClosed(void) {}
EXP void ProcessAList(void) {}
EXP void SetSpeedFactor(int percent) { (void)percent; }
EXP void VolumeUp(void) {}
EXP void VolumeDown(void) {}
EXP int VolumeGetLevel(void) { return 0; }
EXP void VolumeSetLevel(int level) { (void)level; }
EXP void VolumeMute(void) {}
EXP const char *VolumeGetString(void) { return ""; }
