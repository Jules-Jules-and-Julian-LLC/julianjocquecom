#!/usr/bin/env python3
"""Apply the glitch-hunt host hooks to a mupen64plus-core and mupen64plus-rsp-hle checkout.

Usage: apply_patches.py <core_dir> <rsp_hle_dir>

Idempotent: a file that already carries the marker GLITCH_HUNT_HS is skipped.
The edits are textual (anchor -> replacement) so that they fail loudly when upstream
moves the code, instead of silently producing a wrong build.

What the patch adds to the core (all behind a hook pointer that stock front ends never set):
  * CoreHsSetViHook(fn)      fn is called on the emulation thread at the first *savestate-safe*
                             point after every vertical interrupt (end of gen_interrupt()).
  * CoreHsGetViCount()       number of vertical interrupts since power-on (not saved in states).
  * CoreHsSaveState/LoadState  synchronous savestate to/from a caller-owned memory buffer, in the
                             stock .st layout (the bytes are what stock mupen64plus gzips).
  * CoreHsGetMedia(i, &size) pointer to the in-memory EEPROM / FlashRAM / SRAM / controller-pak image.
  * CoreHsGetExcInfo()       per-ExcCode counters of CPU exceptions taken (TLB miss, address error, ...).
  * CoreHsSetFixedTime(t)    freezes the host clock seen by the cartridge/64DD real-time clock.
  * new_vi(): no speed limiter, no SDL event pump while the hook is installed.
  * controller-pak id seed and interrupt-jitter seed no longer come from time(NULL).
And to the RSP HLE plugin:
  * HsRspStateSize/Save/Load  snapshot of the HLE audio state that stock savestates leave out.
"""
import sys, os

MARK = "GLITCH_HUNT_HS"


def edit(path, pairs, prepend=None):
    s = open(path).read()
    if MARK in s:
        print("already patched:", path)
        return
    for old, new in pairs:
        if s.count(old) < 1:
            sys.exit("anchor not found in %s:\n%s" % (path, old))
        s = s.replace(old, new, 1)
    if prepend:
        s = prepend + s
    open(path, "w").write(s)
    print("patched:", path)


def main():
    core, rsp = sys.argv[1], sys.argv[2]
    src = os.path.join(core, "src")

    # ---- export list --------------------------------------------------------------------
    edit(os.path.join(src, "api/api_export.ver"),
         [("local: *; };", "CoreHsSetViHook; CoreHsGetViCount; CoreHsSetFixedTime; CoreHsSaveState;\n"
                           "CoreHsLoadState; CoreHsStateSize; CoreHsRdramSize; CoreHsGetMedia; CoreHsGetExcInfo; /* %s */\nlocal: *; };" % MARK)])

    # ---- main.c -------------------------------------------------------------------------
    edit(os.path.join(src, "main/main.c"), [
        ("m64p_frame_callback g_FrameCallback = NULL;",
         "m64p_frame_callback g_FrameCallback = NULL;\n"
         "\n/* " + MARK + ": host hooks */\n"
         "void (*g_hs_vi_hook)(void) = NULL;\n"
         "unsigned int g_hs_vi_count = 0;\n"
         "int g_hs_vi_pending = 0;\n"
         "long long g_hs_fixed_time = 0;\n"
         "int savestates_hs_save(unsigned char* buf, size_t cap);\n"
         "int savestates_hs_load(const unsigned char* buf, size_t len);\n"
         "size_t savestates_hs_size(void);\n"
         "EXPORT void CALL CoreHsSetViHook(void (*hook)(void)) { g_hs_vi_hook = hook; }\n"
         "EXPORT unsigned int CALL CoreHsGetViCount(void) { return g_hs_vi_count; }\n"
         "EXPORT void CALL CoreHsSetFixedTime(long long t) { g_hs_fixed_time = t; }\n"
         "EXPORT int CALL CoreHsSaveState(unsigned char* buf, size_t cap) { return savestates_hs_save(buf, cap); }\n"
         "EXPORT int CALL CoreHsLoadState(const unsigned char* buf, size_t len) { return savestates_hs_load(buf, len); }\n"
         "EXPORT size_t CALL CoreHsStateSize(void) { return savestates_hs_size(); }\n"
         "EXPORT size_t CALL CoreHsRdramSize(void) { return g_dev.rdram.dram_size; }\n"
         "/* save media (0 eeprom, 1 flashram, 2 sram, 3 controller paks): not part of stock savestates */\n"
         "static struct file_storage* g_hs_media[4];\n"
         "EXPORT unsigned char* CALL CoreHsGetMedia(int idx, size_t* size)\n"
         "{\n    if (idx < 0 || idx > 3 || g_hs_media[idx] == NULL) { *size = 0; return NULL; }\n"
         "    *size = g_hs_media[idx]->size; return g_hs_media[idx]->data;\n}\n"),
        ("    open_sra_file(&sra);\n",
         "    open_sra_file(&sra);\n"
         "    g_hs_media[0] = &eep; g_hs_media[1] = &fla; g_hs_media[2] = &sra; g_hs_media[3] = &mpk;\n"),
        ("    gs_apply_cheats(&g_cheat_ctx);\n\n    apply_speed_limiter();\n    main_check_inputs();\n",
         "    g_hs_vi_count++;\n    g_hs_vi_pending = 1;\n\n"
         "    gs_apply_cheats(&g_cheat_ctx);\n\n"
         "    if (g_hs_vi_hook == NULL) {\n        apply_speed_limiter();\n        main_check_inputs();\n    }\n"),
        ("uint64_t mpk_seed = !netplay_is_init() ? (uint64_t)time(NULL) : 0;",
         "uint64_t mpk_seed = (!netplay_is_init() && g_hs_vi_hook == NULL) ? (uint64_t)time(NULL) : 0;\n"
         "    g_hs_vi_count = 0; g_hs_vi_pending = 0;"),
    ])

    # ---- interrupt.c: call the hook at the savestate-safe point -----------------------------
    edit(os.path.join(src, "device/r4300/interrupt.c"), [
        ("        if (savestates_get_job() == savestates_job_save)\n        {\n            savestates_save();\n            return;\n        }\n",
         "        if (savestates_get_job() == savestates_job_save)\n        {\n            savestates_save();\n            return;\n        }\n"
         "        /* " + MARK + " */\n"
         "        if (g_hs_vi_pending && g_hs_vi_hook != NULL)\n        {\n"
         "            g_hs_vi_pending = 0;\n            g_hs_vi_hook();\n        }\n"),
        ("void gen_interrupt(struct r4300_core* r4300)\n{",
         "extern void (*g_hs_vi_hook)(void);\nextern int g_hs_vi_pending;\n\n"
         "void gen_interrupt(struct r4300_core* r4300)\n{"),
    ])

    # ---- r4300_core.c: fixed seed for the (disabled anyway) interrupt jitter -----------------
    edit(os.path.join(src, "device/r4300/r4300_core.c"), [
        ("    srand((unsigned int) time(NULL));",
         "    { extern void (*g_hs_vi_hook)(void); /* " + MARK + " */\n"
         "      srand(g_hs_vi_hook ? 1u : (unsigned int) time(NULL)); }"),
    ])

    # ---- cp0.c: count CPU exceptions by ExcCode (crash detection) -----------------------------
    edit(os.path.join(src, "device/r4300/cp0.c"), [
        ("void TLB_refill_exception(struct r4300_core* r4300, uint32_t address, int w)\n{",
         "/* " + MARK + ": [0..31] count, [32..63] last pc, [64..95] last bad address, [96..127] VI count at last hit,\n"
         " * indexed by MIPS ExcCode (0 interrupt, 1 mod, 2 TLBL, 3 TLBS, 4 AdEL, 5 AdES, 8 syscall, 9 break, 10 RI, 11 CpU ...) */\n"
         "#include \"api/m64p_types.h\"\n"
         "uint32_t g_hs_exc[128];\n"
         "extern unsigned int g_hs_vi_count;\n"
         "EXPORT uint32_t* CALL CoreHsGetExcInfo(void) { return g_hs_exc; }\n"
         "static void hs_exc_note(struct r4300_core* r4300, unsigned code, uint32_t bad)\n"
         "{\n    code &= 31; g_hs_exc[code]++; g_hs_exc[32 + code] = *r4300_pc(r4300);\n"
         "    g_hs_exc[64 + code] = bad; g_hs_exc[96 + code] = g_hs_vi_count;\n}\n\n"
         "void TLB_refill_exception(struct r4300_core* r4300, uint32_t address, int w)\n{\n"
         "    hs_exc_note(r4300, (w == 1) ? 3 : 2, address);"),
        ("void exception_general(struct r4300_core* r4300)\n{\n    uint32_t* cp0_regs = r4300_cp0_regs(&r4300->cp0);\n",
         "void exception_general(struct r4300_core* r4300)\n{\n    uint32_t* cp0_regs = r4300_cp0_regs(&r4300->cp0);\n"
         "    hs_exc_note(r4300, (cp0_regs[CP0_CAUSE_REG] >> 2) & 31, cp0_regs[CP0_BADVADDR_REG]);\n"),
    ])

    # ---- real-time clock ----------------------------------------------------------------------
    edit(os.path.join(src, "backends/clock_ctime_plus_delta.c"), [
        ("    return user_delta + time(NULL);",
         "    { extern long long g_hs_fixed_time; /* " + MARK + " */\n"
         "      return user_delta + (g_hs_fixed_time ? (time_t)g_hs_fixed_time : time(NULL)); }"),
    ])

    # ---- savestates.c: memory save / load -----------------------------------------------------
    p = os.path.join(src, "main/savestates.c")
    s = open(p).read()
    if MARK in s:
        print("already patched:", p)
    else:
        helpers = (
            "\n/* " + MARK + ": savestate to / from memory */\n"
            "static unsigned char* hs_save_dst = NULL;\n"
            "static size_t hs_save_len = 0;\n"
            "static const unsigned char* hs_load_src = NULL;\n"
            "static size_t hs_load_len = 0, hs_load_pos = 0;\n"
            "static gzFile hs_gzopen(const char* p, const char* m)\n"
            "{ if (hs_load_src) { hs_load_pos = 0; return (gzFile)(void*)&hs_load_pos; } return osal_gzopen(p, m); }\n"
            "static int hs_gzread(gzFile f, void* b, unsigned n)\n"
            "{\n    if (hs_load_src) {\n        size_t avail = hs_load_len - hs_load_pos;\n"
            "        if (n > avail) n = (unsigned)avail;\n"
            "        if ((const unsigned char*)b != hs_load_src + hs_load_pos) memcpy(b, hs_load_src + hs_load_pos, n);\n"
            "        hs_load_pos += n;\n        return (int)n;\n    }\n    return gzread(f, b, n);\n}\n"
            "static int hs_gzclose(gzFile f) { if (hs_load_src) return 0; return gzclose(f); }\n\n"
        )
        a = s.index("static int savestates_load_m64p(struct device* dev, char *filepath)")
        b = s.index("    // Parse savestate", a)
        head, load_read, rest = s[:a], s[a:b], s[b:]
        load_read = load_read.replace("osal_gzopen(", "hs_gzopen(").replace("gzread(", "hs_gzread(") \
                             .replace("hs_hs_gzread(", "hs_gzread(").replace("gzclose(", "hs_gzclose(") \
                             .replace("hs_hs_gzclose(", "hs_gzclose(")
        old = "    savestateData = curr = (unsigned char *)malloc(savestateSize);"
        assert load_read.count(old) == 1
        load_read = load_read.replace(
            old,
            "    savestateData = curr = hs_load_src ? (unsigned char *)(hs_load_src + hs_load_pos)\n"
            "                                       : (unsigned char *)malloc(savestateSize);")
        assert load_read.count("free(savestateData);") >= 3
        load_read = load_read.replace("free(savestateData);", "if (!hs_load_src) free(savestateData);")
        # the tail of savestates_load_m64p: the final free + message
        c = rest.index("static int savestates_load_pj64(")
        tail_load, rest2 = rest[:c], rest[c:]
        old = "    free(savestateData);\n    main_message(M64MSG_STATUS, OSD_BOTTOM_LEFT, \"State loaded from: %s\", namefrompath(filepath));"
        assert tail_load.count(old) == 1
        tail_load = tail_load.replace(
            old,
            "    if (hs_load_src) return 1;\n" + old)
        s = head + helpers + load_read + tail_load + rest2

        # the event-queue block is a stack array that stock code leaves uninitialised past its
        # terminator: zero it, otherwise identical machines give different savestate bytes
        a2 = s.index("static int savestates_save_m64p(")
        old = "    save_eventqueue_infos(&dev->r4300.cp0, queue);"
        assert s.count(old, a2) >= 1
        s = s[:a2] + s[a2:].replace(old, "    memset(queue, 0, sizeof(queue));\n" + old, 1)
        old = "    save->data = curr = malloc(save->size);"
        assert s.count(old) == 1
        s = s.replace(old, "    save->data = curr = hs_save_dst ? (char*)hs_save_dst : malloc(save->size);")
        old = "    init_work(&save->work, savestates_save_m64p_work);\n    queue_work(&save->work);"
        assert s.count(old) == 1
        s = s.replace(
            old,
            "    if (hs_save_dst) { hs_save_len = save->size; free(save->filepath); free(save); return 1; }\n\n" + old)
        old = "int savestates_save(void)\n{"
        assert s.count(old) == 1
        s = s.replace(
            old,
            "size_t savestates_hs_size(void) { return 16788288 + 1024 + 4 + 4096; }\n\n"
            "int savestates_hs_save(unsigned char* buf, size_t cap)\n{\n"
            "    int ok;\n    if (buf == NULL || cap < savestates_hs_size()) return -1;\n"
            "    hs_save_dst = buf; hs_save_len = 0;\n"
            "    ok = savestates_save_m64p(&g_dev, (char*)\":mem:\");\n"
            "    hs_save_dst = NULL;\n    return ok ? (int)hs_save_len : -1;\n}\n\n"
            "int savestates_hs_load(const unsigned char* buf, size_t len)\n{\n"
            "    int ok;\n    if (buf == NULL || len < savestates_hs_size()) return 0;\n"
            "    hs_load_src = buf; hs_load_len = len; hs_load_pos = 0;\n"
            "    ok = savestates_load_m64p(&g_dev, (char*)\":mem:\");\n"
            "    hs_load_src = NULL;\n    return ok;\n}\n\n" + old)
        open(p, "w").write(s)
        print("patched:", p)

    # ---- rsp-hle: snapshot of HLE audio state ---------------------------------------------------
    edit(os.path.join(rsp, "src/rsp_api_export.ver"),
         [("local: *; };", "HsRspStateSize; HsRspStateSave; HsRspStateLoad; /* %s */\nlocal: *; };" % MARK)])
    edit(os.path.join(rsp, "src/plugin.c"), [
        ("EXPORT void CALL RomClosed(void)",
         "/* " + MARK + ": the HLE audio lists keep state in the plugin instead of in RSP DMEM, so stock\n"
         " * savestates miss it. Snapshot everything between alist_buffer and the ucode cache. */\n"
         "#include <stddef.h>\n"
         "#define HS_RSP_OFF  offsetof(struct hle_t, alist_buffer)\n"
         "#define HS_RSP_END  offsetof(struct hle_t, cached_ucodes)\n"
         "EXPORT unsigned int CALL HsRspStateSize(void) { return (unsigned int)(HS_RSP_END - HS_RSP_OFF); }\n"
         "EXPORT void CALL HsRspStateSave(unsigned char* buf)\n"
         "{ memcpy(buf, (unsigned char*)&g_hle + HS_RSP_OFF, HS_RSP_END - HS_RSP_OFF); }\n"
         "EXPORT void CALL HsRspStateLoad(const unsigned char* buf)\n"
         "{ memcpy((unsigned char*)&g_hle + HS_RSP_OFF, buf, HS_RSP_END - HS_RSP_OFF); g_hle.cached_ucodes.count = 0; }\n\n"
         "EXPORT void CALL RomClosed(void)"),
    ])


if __name__ == "__main__":
    main()
