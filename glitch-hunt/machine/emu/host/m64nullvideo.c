/* m64nullvideo: a video plugin that draws nothing but completes every display list.
 *
 * The dummy video plugin built into the mupen64plus core returns from ProcessDList() without
 * raising the RDP "full sync" interrupt (MI_INTR_DP). Games whose scheduler waits for that
 * interrupt after each graphics task (the Zelda engine does: graph.c gives the RCP three seconds
 * and then calls its fault handler) would hang under it. This plugin does the one thing a
 * renderer must do for the game logic to proceed: it flags DP-done at the end of each list.
 * The core then schedules the interrupt itself (rsp_core.c: do_SP_Task).
 *
 * Nothing is rendered: the frame buffer and Z buffer in RDRAM are never written, so anything a
 * game computes from reading them back (e.g. a photograph) will not match a real console.
 */
#include <stddef.h>
#define M64P_PLUGIN_PROTOTYPES 1
#include "m64p_types.h"
#include "m64p_plugin.h"

#define MI_INTR_DP 0x20

static GFX_INFO g_info;
static unsigned long long g_dlists, g_rdplists;

static void dp_done(void)
{
    if (g_info.MI_INTR_REG) *g_info.MI_INTR_REG |= MI_INTR_DP;
    if (g_info.CheckInterrupts) g_info.CheckInterrupts();
}

EXPORT m64p_error CALL PluginStartup(m64p_dynlib_handle core, void* ctx, void (*dbg)(void*, int, const char*))
{ (void)core; (void)ctx; (void)dbg; g_dlists = g_rdplists = 0; return M64ERR_SUCCESS; }
EXPORT m64p_error CALL PluginShutdown(void) { return M64ERR_SUCCESS; }
EXPORT m64p_error CALL PluginGetVersion(m64p_plugin_type* type, int* version, int* api, const char** name, int* caps)
{
    if (type) *type = M64PLUGIN_GFX;
    if (version) *version = 0x010000;
    if (api) *api = 0x020200;
    if (name) *name = "glitch-hunt null video (DP interrupt only)";
    if (caps) *caps = 0;
    return M64ERR_SUCCESS;
}
EXPORT int CALL InitiateGFX(GFX_INFO info) { g_info = info; return 1; }
EXPORT void CALL ProcessDList(void) { g_dlists++; dp_done(); }
EXPORT void CALL ProcessRDPList(void) { g_rdplists++; dp_done(); }
EXPORT void CALL ChangeWindow(void) {}
EXPORT void CALL MoveScreen(int x, int y) { (void)x; (void)y; }
EXPORT void CALL RomClosed(void) {}
EXPORT int CALL RomOpen(void) { return 1; }
EXPORT void CALL ShowCFB(void) {}
EXPORT void CALL UpdateScreen(void) {}
EXPORT void CALL ViStatusChanged(void) {}
EXPORT void CALL ViWidthChanged(void) {}
EXPORT void CALL ReadScreen2(void* dest, int* width, int* height, int front)
{ (void)dest; (void)front; if (width) *width = 0; if (height) *height = 0; }
EXPORT void CALL SetRenderingCallback(void (*cb)(int)) { (void)cb; }
EXPORT void CALL ResizeVideoOutput(int w, int h) { (void)w; (void)h; }
EXPORT void CALL FBRead(unsigned int addr) { (void)addr; }
EXPORT void CALL FBWrite(unsigned int addr, unsigned int size) { (void)addr; (void)size; }
EXPORT void CALL FBGetFrameBufferInfo(void* p) { (void)p; }

/* how many display lists / raw RDP lists the game has submitted (liveness signal for the host) */
EXPORT unsigned long long CALL HsVideoDlistCount(void) { return g_dlists; }
EXPORT unsigned long long CALL HsVideoRdpListCount(void) { return g_rdplists; }
