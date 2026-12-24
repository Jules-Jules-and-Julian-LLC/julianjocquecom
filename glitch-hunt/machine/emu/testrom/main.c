/* glitch-hunt plumbing ROM: a tiny bare-metal N64 program written for this project (no SDK, no
 * Nintendo code). Every video frame it reads the four controllers through the serial interface,
 * mixes what it read into integer and floating-point state spread over 64 KB of RAM, and publishes
 * a few values at fixed addresses. Two button chords make it misbehave on purpose so that the
 * crash and hang detectors of the host can be tested:
 *     L + R + Z      read through a null pointer  -> TLB-miss exception -> handler parks forever
 *     L + R + START  spin forever without ever reading the controller again
 *
 * Fixed addresses (big-endian u32 unless noted):
 *   0x80200000 frame counter          0x80200004 last controller-1 word (buttons<<16 | x<<8 | y)
 *   0x80200008 integer mix state      0x8020000C float accumulator (f32)
 *   0x80200010 number of polls        0x80200014..0x80200020 last words of controllers 2-4
 *   0x80200020 crash marker 0xDEAD0000|ExcCode, 0x80200024 EPC, 0x80200028 BadVAddr
 *   0x80200030 stick-integrated position x (f32), 0x80200034 y (f32)
 *   0x80200038 graphics tasks whose "SP done" interrupt arrived, 0x8020003C ... "DP done" arrived
 *   0x80200040 audio tasks completed, 0x80200044 mix state after folding in the decoded audio
 *   0x80217000 last decoded PCM block (64 bytes)
 *   0x80202000 optional per-frame rules (see run_rules), off unless the host writes the magic word
 *   0x80300000..0x8030FFFF work buffer
 */
typedef unsigned int u32;
typedef unsigned char u8;
#define REG(a) (*(volatile u32 *)(a))
#define MI_INTR        0xA4300008
#define VI_STATUS      0xA4400000
#define VI_V_INTR      0xA440000C
#define VI_CURRENT     0xA4400010
#define VI_V_SYNC      0xA4400018
#define VI_H_SYNC      0xA440001C
#define MI_MODE        0xA4300000
#define SP_STATUS      0xA4040010
#define SP_PC          0xA4080000
#define SI_DRAM_ADDR   0xA4800000
#define SI_PIF_RD64B   0xA4800004
#define SI_PIF_WR64B   0xA4800010
#define SI_STATUS      0xA4800018
#define PIF_RAM_PHYS   0x1FC007C0

#define OUT   ((volatile u32 *)0x80200000)
#define FOUT  ((volatile float *)0x80200000)
#define WORK  ((volatile u8 *)0x80300000)
#define PIFBUF ((volatile u8 *)0x80201000)

static void si_wait(void)
{
    while (!(REG(MI_INTR) & 2)) { }
    REG(SI_STATUS) = 0;
}

static void poll_pads(u32 *words)
{
    int i, c;
    volatile u8 *p = PIFBUF;
    for (i = 0; i < 64; i++) p[i] = 0;
    for (c = 0; c < 4; c++) {          /* per channel: pad FF, tx=1, rx=4, cmd=01, 4 reply bytes */
        p[c * 8 + 0] = 0xFF; p[c * 8 + 1] = 0x01; p[c * 8 + 2] = 0x04; p[c * 8 + 3] = 0x01;
        p[c * 8 + 4] = 0xFF; p[c * 8 + 5] = 0xFF; p[c * 8 + 6] = 0xFF; p[c * 8 + 7] = 0xFF;
    }
    p[32] = 0xFE;
    p[63] = 0x01;
    REG(SI_DRAM_ADDR) = 0x00201000;
    REG(SI_PIF_WR64B) = PIF_RAM_PHYS;
    si_wait();
    REG(SI_DRAM_ADDR) = 0x00201000;
    REG(SI_PIF_RD64B) = PIF_RAM_PHYS;
    si_wait();
    for (c = 0; c < 4; c++) {
        if (p[c * 8 + 2] & 0x80) { words[c] = 0; continue; }   /* nothing plugged in */
        words[c] = ((u32)p[c * 8 + 4] << 24) | ((u32)p[c * 8 + 5] << 16) | ((u32)p[c * 8 + 6] << 8) | p[c * 8 + 7];
    }
}

/* Submit one (empty) graphics task to the RSP and wait - bounded - for "SP done" and "DP done".
 * The Zelda engine does the same every frame and gives up after three seconds without DP done. */
static void gfx_task(u32 *sp_total, u32 *dp_total)
{
    volatile u32 *t = (volatile u32 *)0xA4000FC0;   /* OSTask header at the end of SP DMEM */
    int i, sp = 0, dp = 0;
    for (i = 0; i < 16; i++) t[i] = 0;
    t[0] = 1;                    /* type: graphics task */
    t[3] = 0x100;                /* ucode_boot_size */
    t[12] = 0x00210000;          /* data_ptr: display list */
    t[13] = 8;
    *(volatile u32 *)0x80210000 = 0xDF000000u;      /* end of display list */
    *(volatile u32 *)0x80210004 = 0;
    REG(SP_PC) = 0;
    REG(SP_STATUS) = 0x0001 | 0x0004 | 0x0100;      /* clear halt, clear broke, interrupt on break */
    for (i = 0; i < 20000 && !(sp && dp); i++) {
        u32 m = REG(MI_INTR);
        if (m & 0x01) { sp = 1; REG(SP_STATUS) = 0x0008; }   /* acknowledge SP interrupt */
        if (m & 0x20) { dp = 1; REG(MI_MODE) = 0x0800; }     /* acknowledge DP interrupt */
    }
    *sp_total += sp;
    *dp_total += dp;
}

/* Audio tasks, in the command set that the high-level RSP emulation selects for the audio
 * microcode of Zelda: Majora's Mask (US) ("nead" list, identified by the word 0x1f801250 at offset
 * 0x10 of the microcode data). No microcode is included: the high-level emulation only looks at
 * that signature and then interprets the command list itself.
 *   even frames: LOADADPCM a fresh codebook + SETLOOP, then wipe the RAM copy of the codebook
 *   odd frames:  decode two ADPCM frames with the codebook loaded by the *previous* task
 * so the result depends on state that lives inside the RSP plugin between tasks - the part a stock
 * savestate does not contain. The decoded samples are fed back into the game's mix state. */
#define A_UCODE_DATA 0x80212000
#define A_TABLE      0x80213000
#define A_LIST       0x80214000
#define A_INPUT      0x80215000
#define A_STATE      0x80216000
#define A_PCM        0x80217000
#define PHYS(a)      ((a) & 0x00FFFFFF)

static u32 audio_task(u32 frame, u32 s, u32 *done)
{
    volatile u32 *t = (volatile u32 *)0xA4000FC0;
    volatile u32 *ud = (volatile u32 *)A_UCODE_DATA;
    volatile u32 *al = (volatile u32 *)A_LIST;
    volatile unsigned short *tab = (volatile unsigned short *)A_TABLE;
    volatile u8 *in = (volatile u8 *)A_INPUT;
    volatile u32 *pcm = (volatile u32 *)A_PCM;
    u32 r = s, n = 0;
    int i;

    for (i = 0; i < 16; i++) ud[i] = 0;
    ud[0] = 1;
    ud[4] = 0x1f801250;
    if ((frame & 1) == 0) {
        for (i = 0; i < 128; i++) { r = r * 1664525u + 1013904223u; tab[i] = (unsigned short)((r >> 16) & 0x0FFF) - 0x0800; }
        al[n++] = 0x0B000000 | 0x100;  al[n++] = PHYS(A_TABLE);      /* LOADADPCM, 256 bytes */
        al[n++] = 0x0F000000;          al[n++] = PHYS(A_STATE) + 0x800; /* SETLOOP */
    } else {
        for (i = 0; i < 32; i++) { r = r * 1664525u + 1013904223u; in[i] = (u8)(r >> 24); }
        in[0] = (u8)(((in[0] >> 4) % 12) << 4) | (in[0] & 7);         /* scale < 12, predictor < 8 */
        in[9] = (u8)(((in[9] >> 4) % 12) << 4) | (in[9] & 7);
        al[n++] = 0x02000000;                      al[n++] = 0x800;               /* CLEARBUFF */
        al[n++] = 0x14000000 | (0x20 << 12) | 0x100; al[n++] = PHYS(A_INPUT);     /* LOADBUFF */
        al[n++] = 0x08000000 | 0x0100;             al[n++] = (0x400u << 16) | 0x40; /* SETBUFF in,out,count */
        al[n++] = 0x01000000 | (1 << 16);          al[n++] = PHYS(A_STATE);       /* ADPCM, init */
        al[n++] = 0x15000000 | (0x40 << 12) | 0x400; al[n++] = PHYS(A_PCM);       /* SAVEBUFF */
    }
    for (i = 0; i < 16; i++) t[i] = 0;
    t[0] = 2;                        /* type: audio task */
    t[3] = 0x100;                    /* ucode_boot_size */
    t[6] = PHYS(A_UCODE_DATA);       /* ucode_data */
    t[7] = 0x800;
    t[12] = PHYS(A_LIST);            /* data_ptr: command list */
    t[13] = n * 4;
    REG(SP_PC) = 0;
    REG(SP_STATUS) = 0x0001 | 0x0004 | 0x0100;
    for (i = 0; i < 20000; i++) {
        if (REG(MI_INTR) & 0x01) { REG(SP_STATUS) = 0x0008; (*done)++; break; }
    }
    if ((frame & 1) == 0) {
        for (i = 0; i < 128; i++) tab[i] = 0;      /* the codebook now exists only inside the RSP */
    } else {
        for (i = 0; i < 16; i++) { s ^= pcm[i]; s = s * 1664525u + 1013904223u; }
    }
    return s;
}

/* Optional rules the host can write into RAM (standin.py): once per frame, small updates of memory driven by the
 * pad, so that a made-up game image placed in RAM behaves a little like a running game. Off without the magic. */
#define RULES       ((volatile u32 *)0x80202000)
#define RULES_MAGIC 0x47485255u    /* "GHRU" */
#define F32(a)      (*(volatile float *)(a))

static void run_rules(u32 pad)
{
    volatile u32 *r = RULES;
    float stick[2];
    if (*r++ != RULES_MAGIC) return;
    stick[0] = (float)(signed char)(pad >> 8);
    stick[1] = (float)(signed char)pad;
    for (; r[0]; r += 8) {
        if (r[0] == 1) {                       /* word[1] = the pad as the game reads it */
            REG(r[1]) = pad;
        } else if (r[0] == 2) {                /* word[1] += n */
            REG(r[1]) += r[2];
        } else if (r[0] == 3) {                /* word[1] = word[2] */
            REG(r[1]) = REG(r[2]);
        } else if (r[0] == 4) {                /* float[1] += stick axis * factor, kept between low and high */
            float v = F32(r[1]) + stick[r[2] & 1] * F32(&r[3]);
            if (v < F32(&r[4])) v = F32(&r[4]);
            if (v > F32(&r[5])) v = F32(&r[5]);
            F32(r[1]) = v;
        } else if (r[0] == 5) {                /* buttons held and two floats above limits: byte[6] = n */
            if (((pad >> 16) & r[1]) && F32(r[2]) > F32(&r[3]) && F32(r[4]) > F32(&r[5]))
                *(volatile u8 *)r[6] = (u8)r[7];
        }
    }
}

void exc_handler(u32 cause, u32 epc, u32 badvaddr)
{
    OUT[8] = 0xDEAD0000u | ((cause >> 2) & 31);
    OUT[9] = epc;
    OUT[10] = badvaddr;
    for (;;) { }
}

int main(void)
{
    u32 frame = 0, s = 0x12345678u, polls = 0, w[4], sp_done = 0, dp_done = 0, au_done = 0;
    float acc = 1.0f, px = 0.0f, py = 0.0f;
    int i;

    REG(VI_V_SYNC) = 0x20D;      /* NTSC: 525 half-lines per frame */
    REG(VI_H_SYNC) = 0xC15;
    REG(VI_V_INTR) = 2;
    REG(VI_STATUS) = 0;
    for (i = 0; i < 32; i++) OUT[i] = 0;

    for (;;) {
        while (!(REG(MI_INTR) & 8)) { }   /* wait for the vertical interrupt flag */
        REG(VI_CURRENT) = 0;              /* acknowledge it */

        poll_pads(w);
        polls++;

        if ((w[0] >> 16) == 0x2030) {     /* L + R + Z */
            s += *(volatile u32 *)0x00000010;
        }
        if ((w[0] >> 16) == 0x1030) {     /* L + R + START */
            for (;;) { }
        }

        run_rules(w[0]);
        frame++;
        s ^= w[0] + (w[1] << 1) + (w[2] << 2) + (w[3] << 3) + frame;
        for (i = 0; i < 4096; i++) {
            s = s * 1664525u + 1013904223u;
            WORK[(s >> 12) & 0xFFFF] ^= (u8)(s >> 24);
        }
        {
            float sx = (float)(signed char)(w[0] >> 8), sy = (float)(signed char)w[0];
            px += sx * 0.0625f;
            py += sy * 0.0625f;
            acc = acc * 0.99609375f + (sx * sy + (float)(s & 0xFF)) * 0.001953125f;
            if (w[0] & 0x80000000u) acc = acc / 3.0f;          /* A */
            if (w[0] & 0x40000000u) acc = acc * acc * 0.001f;  /* B */
        }
        OUT[0] = frame;
        OUT[1] = w[0];
        OUT[2] = s;
        FOUT[3] = acc;
        OUT[4] = polls;
        OUT[5] = w[1]; OUT[6] = w[2]; OUT[7] = w[3];
        FOUT[12] = px;
        FOUT[13] = py;
        gfx_task(&sp_done, &dp_done);
        OUT[14] = sp_done;
        OUT[15] = dp_done;
        s = audio_task(frame, s, &au_done);
        OUT[16] = au_done;
        OUT[17] = s;
    }
    return 0;
}
