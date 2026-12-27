| Sub CPU game program, loaded at 0x10000 by sp.s
        .section .text.start,"ax"
        .globl  _start
_start: lea     0x7FFF0,%sp
        lea     __bss_start,%a0
        lea     __bss_end,%a1
1:      cmpa.l  %a1,%a0
        bcc.s   2f
        clr.w   (%a0)+
        bra.s   1b
2:      jmp     main

        .text
| void tilt_column(s16 *dst, const s16 *src, s16 off): dst[i * 20] = src[i] - off, 88 times
        .globl  tilt_column
tilt_column:
        move.l  4(%sp),%a1
        move.l  8(%sp),%a0
        move.w  14(%sp),%d1
        .set    i, 0
        .rept   88
        move.w  (%a0)+,%d0
        sub.w   %d1,%d0
        move.w  %d0,i(%a1)
        .set    i, i+40
        .endr
        rts

| void copy_vs(s16 *dst, const s16 *src): 176 words
        .globl  copy_vs
copy_vs:
        move.l  4(%sp),%a1
        move.l  8(%sp),%a0
        .rept   88
        move.l  (%a0)+,(%a1)+
        .endr
        rts
