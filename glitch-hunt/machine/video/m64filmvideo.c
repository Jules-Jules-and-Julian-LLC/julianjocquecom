/* m64filmvideo: the video plugin of the filming build. It draws every display list in software and hands
 * the finished picture to the host, without changing the timing the game sees.
 *
 * How: the emulator keeps its normal high-level RSP plugin, which passes each graphics task to
 * ProcessDList() below. There the task's real microcode runs to its end in the cxd4 RSP interpreter,
 * on COPIES of the signal processor's memory and registers, and its drawing commands go straight to the
 * angrylion RDP core. Only the result in main memory (colour and depth buffers, command buffers) is kept.
 * The emulated machine then sees exactly what it sees with m64nullvideo.c: a list that is done at once,
 * followed by the same "drawing done" interrupt at the same time.
 *
 * Installed under the name libm64nullvideo.so in the filming library directory, so that emu.py loads it
 * unchanged when GH_EMU_LIBDIR points there. Environment: GH_FILM_WORKERS = drawing threads (default 1).
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define M64P_PLUGIN_PROTOTYPES 1
#include "m64p_types.h"
#include "m64p_plugin.h"
#include "core/n64video.h"

#define MI_INTR_DP 0x20
#define SP_HALT  0x001
#define SP_BROKE 0x002

static GFX_INFO g_info;
static unsigned long long g_dlists, g_rdplists, g_unfinished;
static m64p_dynlib_handle g_core;
static void (*g_dbg)(void*, int, const char*);

/* ---- private copies of the signal processor ---- */
static uint32_t g_mem[2048] __attribute__((aligned(64)));      /* DMEM, then IMEM */
static uint32_t g_mi, g_sp[8], g_pc, g_dpc[DP_NUM_REG];
static void* g_rsp;
static unsigned int (*rsp_run)(unsigned int);
static int g_ready;

/* ---- the picture of the latest vertical interrupt ---- */
static uint32_t g_pic[640 * 625];
static int g_w, g_h, g_valid;

static void say(int level, const char* fmt, ...)
{
    char s[512]; va_list a;
    va_start(a, fmt); vsnprintf(s, sizeof(s), fmt, a); va_end(a);
    if (g_dbg) g_dbg(NULL, level, s);
}
#define MSG(name, level) void name(const char* f, ...) \
    { char s[512]; va_list a; va_start(a, f); vsnprintf(s, sizeof(s), f, a); va_end(a); say(level, "%s", s); }
MSG(msg_error, M64MSG_ERROR)
MSG(msg_warning, M64MSG_WARNING)
MSG(msg_debug, M64MSG_VERBOSE)

static void nothing(void) {}

static int load_rsp(void)
{
    char path[4096]; Dl_info me; char* slash;
    m64p_error (*startup)(m64p_dynlib_handle, void*, void (*)(void*, int, const char*));
    if (g_rsp) return 1;
    if (!dladdr((void*)load_rsp, &me)) return 0;
    snprintf(path, sizeof(path) - 32, "%s", me.dli_fname);
    slash = strrchr(path, '/');
    strcpy(slash ? slash + 1 : path, "film-rsp-cxd4.so");
    g_rsp = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!g_rsp) { say(M64MSG_ERROR, "cannot load %s: %s", path, dlerror()); return 0; }
    startup = (m64p_error (*)(m64p_dynlib_handle, void*, void (*)(void*, int, const char*)))dlsym(g_rsp, "PluginStartup");
    rsp_run = (unsigned int (*)(unsigned int))dlsym(g_rsp, "DoRspCycles");
    return startup && rsp_run && startup(g_core, NULL, g_dbg) == M64ERR_SUCCESS;
}

EXPORT m64p_error CALL PluginStartup(m64p_dynlib_handle core, void* ctx, void (*dbg)(void*, int, const char*))
{
    (void)ctx;
    g_core = core; g_dbg = dbg; g_dlists = g_rdplists = g_unfinished = 0;
    return M64ERR_SUCCESS;
}
EXPORT m64p_error CALL PluginShutdown(void) { return M64ERR_SUCCESS; }
EXPORT m64p_error CALL PluginGetVersion(m64p_plugin_type* type, int* version, int* api, const char** name, int* caps)
{
    if (type) *type = M64PLUGIN_GFX;
    if (version) *version = 0x010000;
    if (api) *api = 0x020200;
    if (name) *name = "glitch-hunt film video (software RSP + RDP)";
    if (caps) *caps = 0;
    return M64ERR_SUCCESS;
}

EXPORT int CALL InitiateGFX(GFX_INFO info) { g_info = info; return 1; }

EXPORT int CALL RomOpen(void)
{
    static uint32_t* vi[VI_NUM_REG];
    static uint32_t* dp[DP_NUM_REG];
    static unsigned int cycles;
    struct n64video_config c;
    RSP_INFO r;
    void (*initiate)(RSP_INFO, unsigned int*);
    int (*rom_open)(void);
    const char* w = getenv("GH_FILM_WORKERS");
    int i, workers = w ? atoi(w) : 1;

    if (!load_rsp()) return 0;
    vi[VI_STATUS] = g_info.VI_STATUS_REG;   vi[VI_ORIGIN] = g_info.VI_ORIGIN_REG; vi[VI_WIDTH] = g_info.VI_WIDTH_REG;
    vi[VI_INTR] = g_info.VI_INTR_REG;       vi[VI_V_CURRENT_LINE] = g_info.VI_V_CURRENT_LINE_REG;
    vi[VI_TIMING] = g_info.VI_TIMING_REG;   vi[VI_V_SYNC] = g_info.VI_V_SYNC_REG; vi[VI_H_SYNC] = g_info.VI_H_SYNC_REG;
    vi[VI_LEAP] = g_info.VI_LEAP_REG;       vi[VI_H_START] = g_info.VI_H_START_REG; vi[VI_V_START] = g_info.VI_V_START_REG;
    vi[VI_V_BURST] = g_info.VI_V_BURST_REG; vi[VI_X_SCALE] = g_info.VI_X_SCALE_REG; vi[VI_Y_SCALE] = g_info.VI_Y_SCALE_REG;
    for (i = 0; i < DP_NUM_REG; i++) dp[i] = &g_dpc[i];

    n64video_config_init(&c);
    c.gfx.rdram = g_info.RDRAM;
    c.gfx.rdram_size = g_info.version >= 2 && g_info.RDRAM_SIZE ? *g_info.RDRAM_SIZE : RDRAM_MAX_SIZE;
    c.gfx.dmem = (uint8_t*)g_mem;
    c.gfx.vi_reg = vi; c.gfx.dp_reg = dp;
    c.gfx.mi_intr_reg = &g_mi; c.gfx.mi_intr_cb = nothing;
    c.vi.mode = VI_MODE_NORMAL;              /* the console's own edge smoothing and undithering */
    c.vi.hide_overscan = false;
    c.dp.compat = DP_COMPAT_HIGH;            /* exact also with several drawing threads */
    c.parallel = workers > 1; c.num_workers = (uint32_t)workers; c.busyloop = false;
    n64video_init(&c);

    memset(&r, 0, sizeof(r));
    r.RDRAM = g_info.RDRAM; r.DMEM = (unsigned char*)g_mem; r.IMEM = (unsigned char*)(g_mem + 1024);
    r.MI_INTR_REG = &g_mi;
    r.SP_MEM_ADDR_REG = &g_sp[0]; r.SP_DRAM_ADDR_REG = &g_sp[1]; r.SP_RD_LEN_REG = &g_sp[2]; r.SP_WR_LEN_REG = &g_sp[3];
    r.SP_STATUS_REG = &g_sp[4]; r.SP_DMA_FULL_REG = &g_sp[5]; r.SP_DMA_BUSY_REG = &g_sp[6]; r.SP_SEMAPHORE_REG = &g_sp[7];
    r.SP_PC_REG = &g_pc;
    r.DPC_START_REG = &g_dpc[DP_START]; r.DPC_END_REG = &g_dpc[DP_END]; r.DPC_CURRENT_REG = &g_dpc[DP_CURRENT];
    r.DPC_STATUS_REG = &g_dpc[DP_STATUS]; r.DPC_CLOCK_REG = &g_dpc[DP_CLOCK]; r.DPC_BUFBUSY_REG = &g_dpc[DP_BUFBUSY];
    r.DPC_PIPEBUSY_REG = &g_dpc[DP_PIPEBUSY]; r.DPC_TMEM_REG = &g_dpc[DP_TMEM];
    r.CheckInterrupts = nothing; r.ProcessDlistList = nothing; r.ProcessAlistList = nothing; r.ShowCFB = nothing;
    r.ProcessRdpList = n64video_process_list;
    initiate = (void (*)(RSP_INFO, unsigned int*))dlsym(g_rsp, "InitiateRSP");
    rom_open = (int (*)(void))dlsym(g_rsp, "RomOpen");
    if (!initiate) return 0;
    initiate(r, &cycles);
    if (rom_open) rom_open();
    g_ready = 1;
    return 1;
}

EXPORT void CALL RomClosed(void)
{
    if (g_ready) n64video_close();
    g_ready = 0;
}

static void draw_list(void)
{
    int i;
    memcpy(g_mem, g_info.DMEM, 4096);
    memcpy(g_mem + 1024, g_info.IMEM, 4096);
    memset(g_sp, 0, sizeof(g_sp));
    g_pc = 0; g_mi = 0;
    g_dpc[DP_STATUS] = 0x88;                 /* idle, ready for commands, reading from main memory */
    for (i = 0; i < 64; i++) {               /* returns early only when the program waits for the CPU */
        rsp_run(0xffffffff);
        if (g_sp[4] & SP_BROKE) return;
        g_sp[4] &= ~(uint32_t)SP_HALT; g_sp[7] = 0; g_mi = 0;
    }
    if (!g_unfinished++) say(M64MSG_WARNING, "a display list did not run to its end");
}

static void dp_done(void)
{
    if (g_info.MI_INTR_REG) *g_info.MI_INTR_REG |= MI_INTR_DP;
    if (g_info.CheckInterrupts) g_info.CheckInterrupts();
}

EXPORT void CALL ProcessDList(void) { g_dlists++; if (g_ready) draw_list(); dp_done(); }
EXPORT void CALL ProcessRDPList(void) { g_rdplists++; dp_done(); }

/* called once per vertical interrupt */
EXPORT void CALL UpdateScreen(void)
{
    static uint32_t shown[5];
    static unsigned long long shown_lists;
    struct n64video_frame_buffer fb;
    uint32_t now[5];
    int x, y, step;
    if (!g_ready) return;
    /* the same buffer again with nothing drawn since: the picture cannot have changed (interlaced: it can) */
    now[0] = *g_info.VI_ORIGIN_REG; now[1] = *g_info.VI_STATUS_REG; now[2] = *g_info.VI_H_START_REG;
    now[3] = *g_info.VI_V_START_REG; now[4] = *g_info.VI_Y_SCALE_REG;
    if (g_valid && shown_lists == g_dlists && !memcmp(now, shown, sizeof(now)) && !(now[1] & 0x40)) return;
    memcpy(shown, now, sizeof(now)); shown_lists = g_dlists;
    memset(&fb, 0, sizeof(fb));
    n64video_update_screen(&fb);
    g_valid = fb.valid && fb.width <= 640 && fb.height <= 625;
    if (!g_valid) return;
    /* a 320 wide game picture is stretched to 640 by the video chip: every second column is an original pixel */
    step = (*g_info.VI_X_SCALE_REG & 0xfff) <= 0x200 ? 2 : 1;
    g_w = (int)fb.width / step; g_h = (int)fb.height;
    for (y = 0; y < g_h; y++) {
        const uint32_t* s = (const uint32_t*)fb.pixels + (size_t)y * fb.pitch;
        for (x = 0; x < g_w; x++) g_pic[y * g_w + x] = s[x * step];
    }
}

/* the latest picture as width x height x RGBA bytes; 0 = the screen is blank */
EXPORT int CALL HsFilmPicture(unsigned char* dst, int cap, int* width, int* height)
{
    *width = g_w; *height = g_h;
    if (!g_valid || g_w * g_h * 4 > cap) return 0;
    memcpy(dst, g_pic, (size_t)(g_w * g_h) * 4);
    return 1;
}
/* address of the colour buffer on screen: it changes when the game shows a newly drawn picture */
EXPORT unsigned int CALL HsFilmOrigin(void) { return g_info.VI_ORIGIN_REG ? *g_info.VI_ORIGIN_REG : 0; }
/* display lists that did not run to their end (must stay 0) */
EXPORT unsigned long long CALL HsFilmUnfinished(void) { return g_unfinished; }

EXPORT void CALL ChangeWindow(void) {}
EXPORT void CALL MoveScreen(int x, int y) { (void)x; (void)y; }
EXPORT void CALL ShowCFB(void) {}
EXPORT void CALL ViStatusChanged(void) {}
EXPORT void CALL ViWidthChanged(void) {}
EXPORT void CALL ReadScreen2(void* dest, int* width, int* height, int front)
{ (void)dest; (void)front; if (width) *width = 0; if (height) *height = 0; }
EXPORT void CALL SetRenderingCallback(void (*cb)(int)) { (void)cb; }
EXPORT void CALL ResizeVideoOutput(int w, int h) { (void)w; (void)h; }
EXPORT void CALL FBRead(unsigned int addr) { (void)addr; }
EXPORT void CALL FBWrite(unsigned int addr, unsigned int size) { (void)addr; (void)size; }
EXPORT void CALL FBGetFrameBufferInfo(void* p) { (void)p; }
EXPORT unsigned long long CALL HsVideoDlistCount(void) { return g_dlists; }
EXPORT unsigned long long CALL HsVideoRdpListCount(void) { return g_rdplists; }
