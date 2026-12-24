/* Emulator-only boot stub (replaces the console's IPL3, which is not redistributable).
 * The PIF boot ROM (emulated at high level by mupen64plus) copies the first 0x1000 bytes of the
 * cartridge to SP DMEM and jumps to 0xA4000040, i.e. here. A real IPL3 would now initialise
 * RDRAM; an emulator does not need that, so this ROM does NOT boot on a real console.
 * It copies 256 KB from cartridge offset 0x1000 to 0x80000400 and jumps there. */
    .set noreorder
    .set noat
    .section .boot, "ax"
    .globl _boot
_boot:
    lui   $t0, 0xB000
    ori   $t0, $t0, 0x1000
    lui   $t1, 0x8000
    ori   $t1, $t1, 0x0400
    lui   $t2, 0x0004
1:  lw    $t3, 0($t0)
    sw    $t3, 0($t1)
    addiu $t0, $t0, 4
    addiu $t1, $t1, 4
    addiu $t2, $t2, -4
    bnez  $t2, 1b
    nop
    lui   $t0, 0x8000
    ori   $t0, $t0, 0x0400
    jr    $t0
    nop
