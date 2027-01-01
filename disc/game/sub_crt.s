| Sub CPU game program, loaded at 0x10000 by sp.s
        .section .text.start,"ax"
        .globl  _start
_start: lea     0x7FFF0,%sp
        move.w  #5,0xFF8022             | how far we've got, for the main CPU to report
        lea     0x5F40,%a0              | the BIOS's jumps for crashes
        lea     faults,%a1
        moveq   #6,%d0
3:      move.w  #0x4EF9,(%a0)+
        move.l  %a1,(%a0)+
        addq.l  #4,%a1
        dbra    %d0,3b
        lea     __bss_start,%a0
        lea     __bss_end,%a1
1:      cmpa.l  %a1,%a0
        bcc.s   2f
        clr.w   (%a0)+
        bra.s   1b
2:      jmp     main

faults: .rept   7                       | 1 illegal (0 address or bus error), then in the BIOS's order
        bsr.w   fault
        .endr
fault:  move.w  #0x2700,%sr
        move.l  (%sp)+,%d0              | which
        sub.l   #faults,%d0
        lsr.w   #2,%d0
        move.l  2(%sp),%d1              | where
        cmp.w   #1,%d0
        bne.s   1f
        move.w  (%sp),%d2               | an illegal instruction and an address error share a jump; only the first has the status
        and.w   #0xF8E0,%d2             | register here, and the second leaves more on the stack
        cmp.w   #0x2000,%d2
        beq.s   1f
        moveq   #0,%d0
        move.l  10(%sp),%d1
1:      move.w  %d0,0xFF8024
        move.l  %d1,0xFF8026
        move.w  #0xDEAD,0xFF8020
2:      bra.s   2b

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

| s32 bram(u16 what, const void *a0, const void *a1): the BIOS's backup RAM routines (save.h)
        .globl  bram, bram_d1
bram:   movem.l %d2-%d7/%a2-%a6,-(%sp)
        move.l  48(%sp),%d0
        move.l  52(%sp),%a0
        move.l  56(%sp),%a1
        moveq   #0,%d1
        jsr     0x5F16
        bcs.s   1f
        move.w  %d1,bram_d1
        swap    %d0
        clr.w   %d0
        swap    %d0
        bra.s   2f
1:      move.w  %d1,bram_d1
        moveq   #-1,%d0
2:      movem.l (%sp)+,%d2-%d7/%a2-%a6
        rts
        .comm   bram_d1,2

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
        movem.l %d2-%d7,-(%sp)
        .set    i, 0
        .macro  put r
        sub.w   %d1,\r
        move.w  \r,i(%a1)
        .set    i, i+40
        .endm
        .rept   12                      | seven at a time, which is quicker than one by one
        movem.w (%a0)+,%d0/%d2-%d7
        .irp    r, %d0,%d2,%d3,%d4,%d5,%d6,%d7
        put     \r
        .endr
        .endr
        movem.w (%a0)+,%d0/%d2-%d4
        .irp    r, %d0,%d2,%d3,%d4
        put     \r
        .endr
        movem.l (%sp)+,%d2-%d7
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

| void both_planes(s16 *dst, const s16 *a, const s16 *b): 176 lines' values for plane A and plane B
        .globl  both_planes
both_planes:
        move.l  %a2,-(%sp)
        movem.l 8(%sp),%a0-%a2
        .rept   176
        move.w  (%a1)+,(%a0)+
        move.w  (%a2)+,(%a0)+
        .endr
        move.l  (%sp)+,%a2
        rts

| ---- the graphics chip's job queue (paper.h). A job: map, buffer's height, start, offset, width, height, trace
        .globl  chip_done, chip_kick
chip_done:                              | level 1 interrupt: a job has finished
        movem.l %a0-%a1,-(%sp)
        move.l  job_next,%a0
        cmpa.l  job_end,%a0
        beq.s   1f
        bsr.s   launch
        movem.l (%sp)+,%a0-%a1
        rte
1:      move.w  #1,chip_idle
        move.w  0xFF800C,chip_stopped
        movem.l (%sp)+,%a0-%a1
        rte
launch: lea     0xFF805A,%a1
        move.l  (%a0)+,(%a1)
        move.l  (%a0)+,4(%a1)
        move.l  (%a0)+,8(%a1)
        move.w  (%a0)+,12(%a1)          | writing the trace address starts it
        move.l  %a0,job_next
        rts
chip_kick:
        move.w  %sr,-(%sp)
        ori.w   #0x0700,%sr
        tst.w   chip_idle
        beq.s   1f
        clr.w   chip_idle
        move.l  job_next,%a0
        bsr.s   launch
1:      move.w  (%sp)+,%sr
        rts

| void clear_buf(void *end, u16 kb)
        .globl  clear_buf
clear_buf:
        move.l  4(%sp),%a0
        move.w  10(%sp),%d1
        movem.l %d2-%d7/%a2-%a6,-(%sp)
        move.w  %d1,%a6
        moveq   #0,%d0
        .irp    r, %d1,%d2,%d3,%d4,%d5,%d6,%d7,%a1,%a2,%a3,%a4,%a5
        move.l  %d0,\r
        .endr
1:      .rept   19                      | 13 longs each
        movem.l %d0-%d7/%a1-%a5,-(%a0)
        .endr
        movem.l %d0-%d7/%a1,-(%a0)
        subq.w  #1,%a6
        cmpa.w  %d0,%a6
        bne     1b
        movem.l (%sp)+,%d2-%d7/%a2-%a6
        rts

| void trace_curve(void *t, s32 *p, u16 n): p has 8 values, the last three being changes to the 3rd-5th
        .globl  trace_curve
trace_curve:
        move.l  4(%sp),%a0
        move.l  8(%sp),%a1
        movem.l %d2-%d5/%a2-%a3,-(%sp)
        move.w  38(%sp),%d5
        subq.w  #1,%d5
        movem.l 20(%a1),%a2-%a3
        movem.l (%a1),%d0-%d4
        move.l  28(%a1),%a1
1:      move.l  %d0,(%a0)+
        move.l  %d1,-2(%a0)
        move.l  %d2,(%a0)+
        add.l   %d3,%d0
        add.l   %d4,%d1
        add.l   %a2,%d2
        add.l   %a3,%d3
        add.l   %a1,%d4
        dbra    %d5,1b
        movem.l (%sp)+,%d2-%d5/%a2-%a3
        rts

| void trace_lines(void *t, s32 *p, u16 n)
        .globl  trace_lines
trace_lines:
        move.l  4(%sp),%a0
        move.l  8(%sp),%a1
        movem.l %d2-%d5,-(%sp)
        movem.l (%a1),%d0-%d4
        move.w  30(%sp),%d5             | in at the right place for eight lines a time round
        neg.w   %d5
        and.w   #7,%d5
        add.w   %d5,%d5
        add.w   %d5,%d5
        move.w  %d5,%a1
        add.w   %d5,%d5
        add.w   %d5,%a1                 | 12 bytes of code a line
        move.w  30(%sp),%d5
        subq.w  #1,%d5
        lsr.w   #3,%d5
        jmp     1f(%pc,%a1.w)
1:      .rept   8
        move.l  %d0,(%a0)+              | u, then v over its fraction, then the steps over that
        move.l  %d1,-2(%a0)
        move.l  %d2,(%a0)+
        add.l   %d3,%d0
        add.l   %d4,%d1
        .endr
        dbra    %d5,1b
        movem.l (%sp)+,%d2-%d5
        rts

| Boxes (props.h). void trace_wall(void *t, s32 *p, u16 n): u, v, steps along; then how v and its step change each line
        .globl  trace_wall, trace_top
trace_wall:
        move.l  4(%sp),%a0
        move.l  8(%sp),%a1
        move.w  14(%sp),%d1
        movem.l %d2-%d5,-(%sp)
        movem.l (%a1),%d0/%d2-%d5
        move.l  20(%a1),%a1             | d0 u, d2 v, d3 du, d4 dv, d5 v's change, a1 dv's
        subq.w  #1,%d1
1:      move.l  %d0,(%a0)+
        move.l  %d2,-2(%a0)
        move.l  %d3,(%a0)+
        move.l  %d4,-2(%a0)
        add.l   %d5,%d2
        add.l   %a1,%d4
        dbra    %d1,1b
        movem.l (%sp)+,%d2-%d5
        rts
| void trace_top(void *t, s32 *p, u16 n): u, v, du, dv; how each changes a line; how that does
trace_top:
        movem.l %d2-%d7/%a2-%a5,-(%sp)
        move.l  44(%sp),%a0
        move.l  48(%sp),%a5
        moveq   #0,%d0
        move.w  54(%sp),%d0
        lsl.l   #3,%d0
        add.l   %a0,%d0
        move.l  %d0,-(%sp)
        movem.l (%a5),%d0-%d7/%a1-%a4
        move.l  (%sp)+,%a5
1:      move.l  %d0,(%a0)+
        move.l  %d1,-2(%a0)
        move.l  %d2,(%a0)+
        move.l  %d3,-2(%a0)
        add.l   %d4,%d0
        add.l   %d5,%d1
        add.l   %d6,%d2
        add.l   %d7,%d3
        add.l   %a1,%d4
        add.l   %a2,%d5
        add.l   %a3,%d6
        add.l   %a4,%d7
        cmpa.l  %a5,%a0
        bne.s   1b
        movem.l (%sp)+,%d2-%d7/%a2-%a5
        rts

| two players: void half_lines(s16 *vs, s16 *hs, const s16 *lvs, const s16 *lhs, s16 add): one plane's
| values for 176 lines, leaving the other plane's alone
        .globl  half_lines
half_lines:
        move.l  %a2,-(%sp)
        move.l  8(%sp),%a0
        move.l  16(%sp),%a1
        .rept   176
        move.w  (%a1)+,(%a0)+
        addq.l  #2,%a0
        .endr
        move.l  12(%sp),%a0
        move.l  20(%sp),%a1
        move.w  26(%sp),%d1
        .rept   176
        addq.l  #2,%a1
        move.w  (%a1)+,%d0
        add.w   %d1,%d0
        move.w  %d0,(%a0)+
        addq.l  #2,%a0
        .endr
        move.l  (%sp)+,%a2
        rts
