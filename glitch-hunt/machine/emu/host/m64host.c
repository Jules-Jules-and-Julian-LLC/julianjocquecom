/* m64host: scripted input plugin + frame-step host for a patched libmupen64plus.
 *
 * One shared object plays two roles:
 *   1. It is a mupen64plus *input plugin* (PluginStartup, GetKeys, ...) whose controller state
 *      comes from an array handed over by the controlling thread.
 *   2. It owns the hand-off between the emulation thread (which runs CoreDoCommand(M64CMD_EXECUTE))
 *      and the controlling thread: the patched core calls hs_vi_hook() on the emulation thread at a
 *      savestate-safe point after every vertical interrupt; there the emulation thread either keeps
 *      going (frames left to run) or parks and serves commands (run / save / load / quit).
 *
 * No Python code ever runs on the emulation thread, so there is no interpreter lock contention.
 * Build: see build.sh.
 */
#define _GNU_SOURCE
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <errno.h>
#include <dlfcn.h>

#define EXPORT __attribute__((visibility("default")))

/* ---- minimal copies of the mupen64plus plugin types (api/m64p_plugin.h, m64p_types.h) ---- */
typedef union { uint32_t Value; } BUTTONS;
typedef struct { int Present; int RawData; int Plugin; int Type; } CONTROL;
typedef struct { CONTROL* Controls; } CONTROL_INFO;
typedef int m64p_error;
typedef void* m64p_dynlib_handle;
enum { M64PLUGIN_INPUT = 4 };
enum { PLUGIN_NONE = 1, PLUGIN_MEMPAK = 2, PLUGIN_RUMBLE_PAK = 3 };

/* ---- functions of the patched core, resolved in PluginStartup ---- */
static unsigned int (*CoreHsGetViCount)(void);
static int (*CoreHsSaveState)(unsigned char*, size_t);
static int (*CoreHsLoadState)(const unsigned char*, size_t);

enum { CMD_NONE = 0, CMD_RUN, CMD_SAVE, CMD_LOAD, CMD_QUIT };

#define HS_FLAG_PER_POLL      1   /* inputs are indexed by controller poll (.m64 semantics), not by VI */
#define HS_FLAG_STOP_ON_POLLS 2   /* per-poll mode: park at the first VI after the samples run out */

static struct {
    pthread_mutex_t mu;
    pthread_cond_t cv_cmd, cv_done;
    int cmd, parked, exited, quit;
    long result;

    /* run */
    const uint32_t* inputs;   /* n_samples rows of 4 controller words (BUTTONS.Value layout) */
    long n_samples;
    int flags;
    unsigned int vi_start, vi_target, vi_end;
    uint64_t polls_run[4];    /* GetKeys calls per controller during the current run */

    /* save / load */
    unsigned char* buf; size_t cap;

    /* statistics */
    uint64_t polls_total[4];
    uint64_t vis_total;
    unsigned int last_poll_vi;    /* VI count at the most recent controller poll */
    int present[4], pak[4];
} H = { PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER, PTHREAD_COND_INITIALIZER };

/* ------------------------------------------------------------------ emulation-thread side */

EXPORT void hs_vi_hook(void)
{
    unsigned int vi;
    if (H.quit) return;
    vi = CoreHsGetViCount();
    H.vis_total++;

    if (H.cmd == CMD_NONE && !H.parked) {   /* a run is in progress (cmd was consumed) */
        int more = (int)(vi - H.vi_start) < (int)(H.vi_target - H.vi_start);
        if (more && (H.flags & HS_FLAG_STOP_ON_POLLS) && (long)H.polls_run[0] >= H.n_samples)
            more = 0;
        if (more) return;
    }

    pthread_mutex_lock(&H.mu);
    H.vi_end = vi;
    H.parked = 1;
    H.result = 0;
    pthread_cond_broadcast(&H.cv_done);
    for (;;) {
        int cmd;
        while (H.cmd == CMD_NONE) pthread_cond_wait(&H.cv_cmd, &H.mu);
        cmd = H.cmd;
        if (cmd == CMD_SAVE) {
            H.result = CoreHsSaveState(H.buf, H.cap);
            H.cmd = CMD_NONE;
            pthread_cond_broadcast(&H.cv_done);
        } else if (cmd == CMD_LOAD) {
            H.result = CoreHsLoadState(H.buf, H.cap);
            H.cmd = CMD_NONE;
            pthread_cond_broadcast(&H.cv_done);
        } else if (cmd == CMD_RUN) {
            H.vi_start = vi;
            H.vi_target = vi + (unsigned int)H.result;
            memset(H.polls_run, 0, sizeof(H.polls_run));
            H.parked = 0;
            H.cmd = CMD_NONE;
            break;
        } else { /* CMD_QUIT */
            H.quit = 1;
            H.parked = 0;
            H.cmd = CMD_NONE;
            pthread_cond_broadcast(&H.cv_done);
            break;
        }
    }
    pthread_mutex_unlock(&H.mu);
}

/* ------------------------------------------------------------------ controlling-thread side */

static void deadline_after(struct timespec* ts, double seconds)
{
    clock_gettime(CLOCK_REALTIME, ts);
    ts->tv_sec += (time_t)seconds;
    ts->tv_nsec += (long)((seconds - (double)(time_t)seconds) * 1e9);
    if (ts->tv_nsec >= 1000000000L) { ts->tv_sec++; ts->tv_nsec -= 1000000000L; }
}

/* wait until the emulation thread is parked. 0 = parked, 1 = timeout, 2 = core exited */
static int wait_parked_locked(double timeout_s)
{
    struct timespec ts;
    deadline_after(&ts, timeout_s);
    while (!(H.parked && H.cmd == CMD_NONE) && !H.exited) {
        if (pthread_cond_timedwait(&H.cv_done, &H.mu, &ts) == ETIMEDOUT) return 1;
    }
    return H.exited ? 2 : 0;
}

EXPORT int hs_wait_parked(double timeout_s)
{
    int r;
    pthread_mutex_lock(&H.mu);
    r = wait_parked_locked(timeout_s);
    pthread_mutex_unlock(&H.mu);
    return r;
}

/* Run n_vis vertical interrupts. inputs: n_samples x 4 uint32 (may be NULL = neutral pad).
 * Returns 0 ok, 1 timeout (emulation thread never reached the next VI), 2 core exited, 3 not parked. */
EXPORT int hs_run(const uint32_t* inputs, long n_samples, long n_vis, int flags, double timeout_s)
{
    int r;
    pthread_mutex_lock(&H.mu);
    if (H.exited) { pthread_mutex_unlock(&H.mu); return 2; }
    if (!H.parked) { pthread_mutex_unlock(&H.mu); return 3; }
    H.inputs = inputs;
    H.n_samples = inputs ? n_samples : 0;
    H.flags = flags;
    H.result = n_vis;
    H.parked = 0;          /* claimed: the hook flips it back when the run is over */
    H.cmd = CMD_RUN;
    pthread_cond_broadcast(&H.cv_cmd);
    /* wait for the hook to consume the command and park again */
    {
        struct timespec ts;
        deadline_after(&ts, timeout_s);
        r = 0;
        while (!(H.parked && H.cmd == CMD_NONE) && !H.exited) {
            if (pthread_cond_timedwait(&H.cv_done, &H.mu, &ts) == ETIMEDOUT) { r = 1; break; }
        }
        if (H.exited) r = 2;
    }
    H.inputs = NULL;
    H.n_samples = 0;
    pthread_mutex_unlock(&H.mu);
    return r;
}

static long sync_cmd(int cmd, unsigned char* buf, size_t cap)
{
    long r;
    pthread_mutex_lock(&H.mu);
    if (H.exited || !H.parked) { pthread_mutex_unlock(&H.mu); return -2; }
    H.buf = buf; H.cap = cap; H.cmd = cmd;
    pthread_cond_broadcast(&H.cv_cmd);
    while (H.cmd != CMD_NONE && !H.exited) pthread_cond_wait(&H.cv_done, &H.mu);
    r = H.exited ? -2 : H.result;
    pthread_mutex_unlock(&H.mu);
    return r;
}

/* savestate into / out of caller memory; executed on the emulation thread at the safe point */
EXPORT long hs_save(unsigned char* buf, size_t cap) { return sync_cmd(CMD_SAVE, buf, cap); }
EXPORT long hs_load(const unsigned char* buf, size_t len) { return sync_cmd(CMD_LOAD, (unsigned char*)buf, len); }

/* let the emulation thread run free so that M64CMD_STOP can end it */
EXPORT void hs_quit(void)
{
    pthread_mutex_lock(&H.mu);
    H.quit = 1;
    if (H.parked) { H.cmd = CMD_QUIT; pthread_cond_broadcast(&H.cv_cmd); }
    pthread_mutex_unlock(&H.mu);
}

/* the thread that called M64CMD_EXECUTE reports that it returned */
EXPORT void hs_core_exited(void)
{
    pthread_mutex_lock(&H.mu);
    H.exited = 1;
    H.parked = 0;
    pthread_cond_broadcast(&H.cv_done);
    pthread_mutex_unlock(&H.mu);
}

EXPORT void hs_reset_host(void)
{
    pthread_mutex_lock(&H.mu);
    H.cmd = CMD_NONE; H.parked = 0; H.exited = 0; H.quit = 0; H.inputs = NULL; H.n_samples = 0;
    H.vi_start = 0; H.vi_target = 0; H.vi_end = 0; H.flags = 0; H.result = 0;
    memset(H.polls_run, 0, sizeof(H.polls_run));
    memset(H.polls_total, 0, sizeof(H.polls_total));
    H.vis_total = 0; H.last_poll_vi = 0;
    pthread_mutex_unlock(&H.mu);
}

/* out[0..3] polls per controller (total), out[4] VIs seen by the hook, out[5] VI count at last poll,
 * out[6] current VI count, out[7..10] polls per controller in the last run, out[11] VIs in the last run */
EXPORT void hs_stats(uint64_t* out)
{
    int i;
    for (i = 0; i < 4; i++) { out[i] = H.polls_total[i]; out[7 + i] = H.polls_run[i]; }
    out[4] = H.vis_total;
    out[5] = H.last_poll_vi;
    out[6] = CoreHsGetViCount ? CoreHsGetViCount() : 0;
    out[11] = (uint64_t)(H.vi_end - H.vi_start);
}

/* which controllers are plugged in and what is in their pak slot (call before starting the core) */
EXPORT void hs_set_controller(int idx, int present, int pak)
{
    if (idx < 0 || idx > 3) return;
    H.present[idx] = present;
    H.pak[idx] = pak;
}

/* ------------------------------------------------------------------ input plugin */

EXPORT m64p_error PluginStartup(m64p_dynlib_handle core, void* ctx, void (*dbg)(void*, int, const char*))
{
    (void)ctx; (void)dbg;
    CoreHsGetViCount = (unsigned int (*)(void))dlsym(core, "CoreHsGetViCount");
    CoreHsSaveState = (int (*)(unsigned char*, size_t))dlsym(core, "CoreHsSaveState");
    CoreHsLoadState = (int (*)(const unsigned char*, size_t))dlsym(core, "CoreHsLoadState");
    if (!CoreHsGetViCount || !CoreHsSaveState || !CoreHsLoadState) return 11; /* M64ERR_INCOMPATIBLE */
    return 0;
}

EXPORT m64p_error PluginShutdown(void) { return 0; }

EXPORT m64p_error PluginGetVersion(int* type, int* version, int* api, const char** name, int* caps)
{
    if (type) *type = M64PLUGIN_INPUT;
    if (version) *version = 0x010000;
    if (api) *api = 0x020100;
    if (name) *name = "glitch-hunt scripted input";
    if (caps) *caps = 0;
    return 0;
}

EXPORT void InitiateControllers(CONTROL_INFO info)
{
    int i;
    for (i = 0; i < 4; i++) {
        info.Controls[i].Present = H.present[i];
        info.Controls[i].RawData = 0;
        info.Controls[i].Plugin = H.pak[i] ? H.pak[i] : PLUGIN_NONE;
        info.Controls[i].Type = 0; /* standard controller */
    }
}

EXPORT void GetKeys(int c, BUTTONS* keys)
{
    long idx;
    uint32_t v = 0;
    if (c < 0 || c > 3) { keys->Value = 0; return; }
    if (H.flags & HS_FLAG_PER_POLL) idx = (long)H.polls_run[c];
    else                            idx = (long)(CoreHsGetViCount() - H.vi_start);
    if (H.inputs && H.n_samples > 0) {
        if (idx < 0) idx = 0;
        if (idx < H.n_samples) v = H.inputs[idx * 4 + c];
        else if (!(H.flags & HS_FLAG_PER_POLL)) v = H.inputs[(H.n_samples - 1) * 4 + c];
    }
    keys->Value = v;
    H.polls_run[c]++;
    H.polls_total[c]++;
    H.last_poll_vi = CoreHsGetViCount();
}

EXPORT void ControllerCommand(int c, unsigned char* cmd) { (void)c; (void)cmd; }
EXPORT void ReadController(int c, unsigned char* cmd) { (void)c; (void)cmd; }
EXPORT int RomOpen(void) { return 1; }
EXPORT void RomClosed(void) {}
EXPORT void SDL_KeyDown(int mod, int sym) { (void)mod; (void)sym; }
EXPORT void SDL_KeyUp(int mod, int sym) { (void)mod; (void)sym; }

/* ------------------------------------------------------------------ misc helpers for the Python side */

static int g_msg_level = 2;   /* 1 error, 2 warning, 3 info, 4 status, 5 verbose */
static char g_last_error[512];
EXPORT void hs_set_msg_level(int lvl) { g_msg_level = lvl; }
EXPORT const char* hs_last_error(void) { return g_last_error; }
EXPORT void hs_debug_callback(void* ctx, int level, const char* msg)
{
    if (level <= 1) { strncpy(g_last_error, msg, sizeof(g_last_error) - 1); }
    if (level <= g_msg_level) fprintf(stderr, "[m64p %s:%d] %s\n", ctx ? (const char*)ctx : "?", level, msg);
}

/* big-endian view of RDRAM. The core stores RDRAM as host-endian 32-bit words, so on a
 * little-endian host byte i of the console lives at index i^3. */
EXPORT void hs_rdram_read(const uint8_t* rdram, uint32_t off, uint8_t* dst, uint32_t len)
{
    uint32_t i = 0;
    while (i < len && ((off + i) & 3)) { dst[i] = rdram[(off + i) ^ 3]; i++; }
    for (; i + 4 <= len; i += 4) {
        uint32_t w;
        memcpy(&w, rdram + off + i, 4);
        w = __builtin_bswap32(w);
        memcpy(dst + i, &w, 4);
    }
    for (; i < len; i++) dst[i] = rdram[(off + i) ^ 3];
}

EXPORT void hs_rdram_write(uint8_t* rdram, uint32_t off, const uint8_t* src, uint32_t len)
{
    uint32_t i;
    for (i = 0; i < len; i++) rdram[(off + i) ^ 3] = src[i];
}

/* FNV-1a 64 over the big-endian view (cheap fingerprint; use hashlib on a copy for a real digest) */
EXPORT uint64_t hs_rdram_fnv(const uint8_t* rdram, uint32_t off, uint32_t len)
{
    uint64_t h = 1469598103934665603ULL;
    uint32_t i;
    for (i = 0; i < len; i++) { h ^= rdram[(off + i) ^ 3]; h *= 1099511628211ULL; }
    return h;
}
