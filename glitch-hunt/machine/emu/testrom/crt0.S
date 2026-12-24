/* entry at 0x80000400: CP0 status, stack, exception vectors, then main() */
    .set noreorder
    .set noat
    .section .text.start, "ax"
    .globl _start
_start:
    lui   $t0, 0x2000          /* Status: CU1 on, FR=0, interrupts off, EXL/ERL clear */
    mtc0  $t0, $12
    nop
    lui   $sp, 0x803F
    ori   $sp, $sp, 0xFFF0
    /* install "j exc_entry; nop" at the three exception vectors */
    lui   $t0, %hi(vec_stub)
    addiu $t0, $t0, %lo(vec_stub)
    lw    $t1, 0($t0)
    lw    $t2, 4($t0)
    lui   $t3, 0x8000
    sw    $t1, 0x000($t3)
    sw    $t2, 0x004($t3)
    sw    $t1, 0x080($t3)
    sw    $t2, 0x084($t3)
    sw    $t1, 0x180($t3)
    sw    $t2, 0x184($t3)
    jal   main
    nop
2:  b     2b
    nop
vec_stub:
    j     exc_entry
    nop

    .globl exc_entry
exc_entry:
    mfc0  $a0, $13             /* Cause */
    mfc0  $a1, $14             /* EPC */
    mfc0  $a2, $8              /* BadVAddr */
    lui   $sp, 0x803E
    j     exc_handler
    nop
