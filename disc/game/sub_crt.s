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
| void fill_lines(Lines *p): the ordinary road lines, from the bottom up. See sub.c.
        .globl  fill_lines
fill_lines:
        move.l  4(%sp),%a0
        movem.l %d2-%d7/%a2-%a3,-(%sp)
        movem.l (%a0),%d0-%d3/%a0-%a3   | centre, width, their steps, v, hs, rowtab, backdrop scroll
        move.l  36(%sp),%a2
        movem.w 32(%a2),%d6-%d7         | base, count - 1
        move.l  24(%a2),%a2
1:      move.l  %d1,%d4
        swap    %d4
        add.w   %d4,%d4
        move.w  (%a2,%d4.w),%d5
        add.w   %d6,%d5
        addq.w  #1,%d6
        move.w  %d5,-(%a0)
        move.l  %d0,%d4
        swap    %d4
        move.w  %d4,-(%a1)
        move.w  %a3,-(%a1)
        add.l   %d2,%d0
        add.l   %d3,%d1
        dbra    %d7,1b
        movem.l (%sp)+,%d2-%d7/%a2-%a3
        rts

| void split(s16 *even, s16 *odd, const s16 *src): 224 lines
        .globl  split
split:  move.l  %a2,-(%sp)
        movem.l 8(%sp),%a0-%a2
        .rept   112
        move.l  (%a2)+,%d0
        move.w  %d0,(%a1)+
        swap    %d0
        move.w  %d0,(%a0)+
        .endr
        move.l  (%sp)+,%a2
        rts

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

| void copy_vs(s16 *dst, const s16 *src): 176 words. copy_hs: 176 longs
        .globl  copy_vs, copy_hs
copy_hs:
        move.l  4(%sp),%a1
        move.l  8(%sp),%a0
        .rept   176
        move.l  (%a0)+,(%a1)+
        .endr
        rts
copy_vs:
        move.l  4(%sp),%a1
        move.l  8(%sp),%a0
        .rept   88
        move.l  (%a0)+,(%a1)+
        .endr
        rts
