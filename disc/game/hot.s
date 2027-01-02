| Main CPU start-up, interrupts and copies. Linked at 0xFFFF8000, so everything here can be
| reached with short addresses, and the interrupt handlers can patch themselves.
        .equ    VDATA, 0xC00000
        .equ    VCTRL, 0xC00004

        .section .text.start,"ax"
        .globl  _start
_start: move.w  #0x2700,%sr
        lea     0xFFFFFD00.w,%sp
        lea     __bss_start,%a0
        lea     __bss_end,%a1
1:      cmpa.l  %a1,%a0
        bcc.s   2f
        clr.w   (%a0)+
        bra.s   1b
2:      move.b  #0x40,0xA10009          | pad 1: TH is an output
        move.b  #0x40,0xA10003
        move.w  #0x4EF9,0xFFFFFD06.w    | level 6 jump table entry
        move.l  #vblank,0xFFFFFD08.w
        lea     0xFFFFFD7E.w,%a0        | the BIOS's jumps for crashes
        lea     faults,%a1
        moveq   #6,%d0
4:      move.w  #0x4EF9,(%a0)+
        move.l  %a1,(%a0)+
        addq.l  #4,%a1
        dbra    %d0,4b
        move.w  #hint_none,0xA12006
        move.w  #0x2000,%sr
        jsr     main
3:      bra.s   3b

faults: .rept   7                       | 1 illegal (0 address or bus error), 2 divide by 0, 3 TRAPV, 4 line A, 5 line F, 6 privilege, 7 trace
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
1:      lea     0xFFFFFD00.w,%sp
        move.l  %d1,-(%sp)
        move.l  %d0,-(%sp)
        clr.l   -(%sp)
        jsr     stopped

        .text
| Flat road: one vertical scroll value a line. The VDP address stays put (auto-increment 0),
| and the table address is inside the instruction, so no registers need saving.
        .globl  hint_flat, hint_ptr
        .even
hint_flat:
        .word   0x33F8                  | move.w (hint_ptr).w,(VDATA).l
hint_ptr: .word 0
        .long   VDATA
        addq.w  #2,(hint_ptr).w
        cmpi.w  #vs_table+352,(hint_ptr).w      | VS_N * 2
        beq.s   last_line
        rte

| Tilted road: 20 column values every second line.
        .globl  hint_tilt, hint_tilt_ptr
hint_tilt:
        movem.l %a0-%a1,-(%sp)
        .word   0x307C                  | movea.w #hint_tilt_ptr,%a0
hint_tilt_ptr: .word 0
        lea     VDATA,%a1
        move.l  #0x40020010,4(%a1)
        .rept   20
        move.w  (%a0)+,(%a1)
        .endr
        move.w  %a0,(hint_tilt_ptr).w
        cmpa.w  #vst_table+3520,%a0     | TILT_N * 40
        movem.l (%sp)+,%a0-%a1
        beq.s   last_line
        rte

| Two players: plane A's value and plane B's, every line.
        .globl  hint_split, hint_split_ptr
hint_split:
        move.l  #0x40000010,VCTRL
        .word   0x23F9                  | move.l (hint_split_ptr).l,(VDATA).l
hint_split_ptr: .long 0
        .long   VDATA
        addq.w  #4,(hint_split_ptr+2).w
        cmpi.w  #vst_table+704,(hint_split_ptr+2).w     | VS_N * 4
        beq.s   last_line
        rte

last_line:                              | table used up: the next interrupt ends the view
        move.w  #view_end,0xA12006
        rte
view_end:                               | line 208: screen off, no more line interrupts
        move.w  #0x8134,VCTRL
        move.w  #0x8004,VCTRL
        move.w  #0x8A0F,VCTRL           | the VDP starts counting to the next one (line 15) at line 0,
        rte                             | which can be before the main program is ready

| Fog: hint_flat's value, then two colours of the road's palette (weather.h). The address is left ready for the next line's scroll value,
| which has to go first. By the instruction timings the colours land
| a little way into the next line, so a real console may show specks near the left edge: not seen on hardware yet.
        .globl  hint_fog, hint_fog_ptr, fog_table, fog_where
hint_fog:
        .word   0x33F8                  | move.w (hint_fog_ptr).w,(VDATA).l
hint_fog_ptr: .word 0
        .long   VDATA
        .word   0x23F8                  | move.l (fog_where...).w,(VCTRL).l
fog_w:  .word   0
        .long   VCTRL
        .word   0x23F8                  | move.l (fog_table...).w,(VDATA).l
fog_t:  .word   0
        .long   VDATA
        move.l  #0x40020010,VCTRL
        addq.w  #2,(hint_fog_ptr).w
        addq.w  #4,(fog_w).w
        addq.w  #4,(fog_t).w
        cmpi.w  #fog_table+448,(fog_t).w        | FOG_LINES * 4
        beq.s   1f
        rte
1:      move.w  (hint_fog_ptr).w,(hint_ptr).w   | the rest is plain road
        move.w  #0x8F00,VCTRL
        move.l  #0x40020010,VCTRL
        move.w  #hint_flat,0xA12006
        rte
        .globl  fog_ready
fog_ready:                              | void: start again from the top
        move.w  #vs_table,(hint_fog_ptr).w
        move.w  #fog_where,(fog_w).w
        move.w  #fog_table,(fog_t).w
        rts

| Line 15: screen on. The next one comes at line 31, then at every line or every second line.
        .globl  hint_top, hint_next, hint_rate, hint_none
hint_top:
        move.w  #0x8174,VCTRL
        move.w  (hint_rate).w,VCTRL
        move.l  #0x40020010,VCTRL       | road scroll address for hint_flat; register writes lose it
        move.w  (hint_next).w,0xA12006
hint_none:
        rte

        .globl  vblank
vblank: movem.l %d0-%d1/%a0,-(%sp)
        bset    #0,0xA12000             | INT2 on the sub CPU
        lea     0xA10003,%a0
        move.b  #0x40,(%a0)
        nop
        nop
        move.b  (%a0),%d0               | ? 1 C B R L D U
        move.b  #0,(%a0)
        nop
        nop
        move.b  (%a0),%d1               | ? 0 S A 0 0 D U
        not.b   %d0
        and.w   #0x3F,%d0
        not.b   %d1
        and.w   #0x30,%d1
        lsl.w   #2,%d1
        or.w    %d1,%d0
        move.b  #0x40,(%a0)             | six buttons: the third time low, the bottom four bits read 0,
        nop
        nop
        move.b  #0,(%a0)
        nop
        nop
        move.b  #0x40,(%a0)
        nop
        nop
        move.b  #0,(%a0)
        nop
        nop
        move.b  (%a0),%d1
        move.b  #0x40,(%a0)
        and.b   #0x0F,%d1
        bne.s   1f
        nop
        move.b  (%a0),%d1               | and then high again they're MODE X Y Z
        not.b   %d1
        and.w   #7,%d1
        lsl.w   #8,%d1
        or.w    %d1,%d0
1:
        move.w  pad_held,%d1
        not.w   %d1
        and.w   %d0,%d1
        or.w    %d1,pad_hit
        move.w  %d0,pad_held
        addq.w  #1,vblanks
        tst.w   fm_auto                 | menus: keep the sounds going (fm.h)
        beq.s   2f
        move.l  %a1,-(%sp)
        jsr     fm_step
        move.l  (%sp)+,%a1
2:
        movem.l (%sp)+,%d0-%d1/%a0
        rte

| u16 idle_wait(void): wait for the next vblank, counting spare time in 40-cycle loops
        .globl  idle_wait
idle_wait:
        moveq   #0,%d0
        move.w  vblanks,%d1
1:      addq.w  #1,%d0
        cmp.w   vblanks,%d1
        beq.s   1b
        rts

| void copy_longs(void *dst, const void *src, u16 longs)
        .globl  copy_longs
copy_longs:
        move.l  4(%sp),%a1
        move.l  8(%sp),%a0
        move.l  12(%sp),%d0
        movem.l %d2-%d7/%a2,-(%sp)
        move.w  %d0,-(%sp)
        lsr.w   #3,%d0
        bra.s   2f
1:      movem.l (%a0)+,%d1-%d7/%a2
        movem.l %d1-%d7/%a2,(%a1)
        lea     32(%a1),%a1
2:      dbra    %d0,1b
        move.w  (%sp)+,%d0
        and.w   #7,%d0
        bra.s   4f
3:      move.l  (%a0)+,(%a1)+
4:      dbra    %d0,3b
        movem.l (%sp)+,%d2-%d7/%a2
        rts

        .bss
        .even
        .globl  vblanks, pad_held, pad_hit, vs_table, vst_table
vblanks:  .space 2
pad_held: .space 2
pad_hit:  .space 2
hint_next: .space 2
hint_rate: .space 2
vs_table:  .space 360
fog_table: .space 480
fog_where: .space 448
vst_table: .space 3568
