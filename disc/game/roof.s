| Sub CPU: the canopy, from the camera outwards. One pass for each piece of the course road.s noted: lift it, find the
| edges of the gap there, then fill the screen lines between it and the last one. The struct is Roof in roof.h.
| tools/road_bench.py times this and checks its output.
        .equ    UP, 0
        .equ    GAP, 2
        .equ    YAW, 4
        .equ    HAVE, 6                 | is there a last piece?
        .equ    SPOTS, 8
        .equ    END, 12
        .equ    SECTAB, 16
        .equ    SEG0, 20
        .equ    RECIP, 24
        .equ    WAS, 28                 | the last piece: across, half the gap, its edges, down the screen (1/16 pixel), pixels a metre, how many from the first
        .equ    WAS_X, 28
        .equ    WAS_W, 30
        .equ    WAS_L, 32
        .equ    WAS_R, 34
        .equ    WAS_Y, 36
        .equ    WAS_S, 38
        .equ    WAS_I, 40
        .equ    NEW, 42                 | this one, the same
        .equ    NEW_L, 46
        .equ    NEW_Y, 50
        .equ    FIRST, 56               | its first line (straight after NEW)
        .equ    WAS_SEG, 58
        .equ    NEW_SEG, 62
        .equ    BAND, 66                | how tall each band is, 1/16 pixel, and how many are left
        .equ    BANDS, 68
        .equ    SCREEN, 160*16
        .equ    WRAP, 352*16            | see fit
        .equ    WIDEST, 46*4*16         | ROOF_W: the widest gap there's a row for
        .equ    SET, 48                 | rows in a set
        .equ    ROW0, 320               | the first set's
        .equ    VIEW_TOP, 32
        .equ    VIEW_END, 208

        .text
        .globl  roof_loop
roof_loop:
        move.l  4(%sp),%a0
        movem.l %d2-%d7/%a2-%a6,-(%sp)
        move.l  %a0,%a6
        move.l  SPOTS(%a6),%a4
        move.l  END(%a6),%a5
        lea     avs+VIEW_END*2,%a0
        lea     lhs+VIEW_END*4-4,%a1    | the line above y
        move.w  #VIEW_END,%d7           | d7: lines from here down are done
next:   cmpa.l  %a5,%a4
        bcc     done
        movem.w (%a4)+,%d0-%d3          | across, down, pixels a metre, how many from the first
        move.l  (%a4)+,%a2
        move.w  UP(%a6),%d4
        muls.w  %d2,%d4
        lsl.l   #5,%d4
        swap    %d4
        sub.w   %d4,%d1                 | d1: down, once it's lifted
        moveq   #15,%d4
        add.w   %d1,%d4
        asr.w   #4,%d4
        cmp.w   #VIEW_TOP,%d4
        bge.s   1f
        moveq   #VIEW_TOP,%d4           | d4: its first line
1:      tst.w   HAVE(%a6)
        beq.s   edges
        cmp.w   #VIEW_END,%d7
        beq.s   edges
        cmp.w   WAS_S(%a6),%d2          | the road doubles back
        bge.s   next
        move.w  WAS_Y(%a6),%d5          | behind a hill? then it's still where the next one starts from
        asr.w   #4,%d5
        cmp.w   %d5,%d4
        bge.s   edges
        move.w  %d7,%d5                 | under 2 lines, or 4 far off, isn't worth what it costs: go on to the next
        subq.w  #2,%d5
        cmp.w   #7,%d3
        blt.s   2f
        subq.w  #2,%d5
2:      cmp.w   %d5,%d4
        bgt.s   next

edges:  movem.w %d1-%d4,NEW_Y(%a6)
        move.l  %a2,NEW_SEG(%a6)
        move.w  10(%a2),%d5             | the road's angle to us widens the gap across the screen: 1/cos, up to 2.5
        sub.w   YAW(%a6),%d5
        bpl.s   1f
        neg.w   %d5
1:      cmp.w   #16384,%d5
        bls.s   2f
        neg.w   %d5
        add.w   #0x8000,%d5
2:      lsr.w   #6,%d5
        add.w   %d5,%d5
        move.l  SECTAB(%a6),%a3
        move.w  (%a3,%d5.w),%d5
        cmp.w   #10240,%d5
        bls.s   3f
        move.w  #10240,%d5
3:      mulu.w  %d2,%d5
        lsl.l   #4,%d5
        swap    %d5
        mulu.w  GAP(%a6),%d5
        lsr.l   #8,%d5
        moveq   #0,%d6
        move.b  14(%a2),%d6
        mulu.w  %d5,%d6
        lsr.l   #2,%d6
        move.l  %d0,%d1
        sub.l   %d6,%d1                 | d1: its left edge
        moveq   #0,%d2
        move.b  15(%a2),%d2
        mulu.w  %d5,%d2
        lsr.l   #2,%d2
        add.l   %d0,%d2                 | d2: its right
        move.l  #WRAP,%d5
        move.l  #-WRAP,%d6
        cmp.l   %d5,%d1
        ble.s   1f
        move.w  %d5,%d1
1:      cmp.l   %d6,%d1
        bge.s   2f
        move.w  %d6,%d1
2:      cmp.l   %d5,%d2
        ble.s   3f
        move.w  %d5,%d2
3:      cmp.l   %d6,%d2
        bge.s   4f
        move.w  %d6,%d2
4:      bsr     fit
        movem.w %d0/%d3,NEW(%a6)
        movem.w %d1-%d2,NEW_L(%a6)

        tst.w   HAVE(%a6)
        beq     remember
        cmp.w   FIRST(%a6),%d7
        ble     remember
        move.w  WAS_Y(%a6),%d5
        sub.w   NEW_Y(%a6),%d5          | d5: height of the stretch, 1/16 pixel
        ble     remember
        cmp.w   #VIEW_END,%d7
        beq     bottom

fill:   move.w  WAS_Y(%a6),%d4
        move.w  %d7,%d6
        subq.w  #1,%d6
        lsl.w   #4,%d6
        sub.w   %d6,%d4                 | d4: how far the last piece is below the first line: no more than d5
        move.w  %d0,%a2
        moveq   #0,%d6
        cmp.w   #16,%d5
        blt.s   2f
        cmp.w   #512,%d5
        bcc.s   1f
        move.w  %d5,%d6
        add.w   %d6,%d6
        move.l  RECIP(%a6),%a3
        move.w  (%a3,%d6.w),%d6         | d6: 65536 / the height, from a table as dividing's slow
        bra.s   2f
1:      moveq   #1,%d6
        swap    %d6
        divu.w  %d5,%d6
2:      mulu.w  %d6,%d4
        lsr.l   #1,%d4                  | d4: that as a share of the height, 1.15
        move.w  %d3,%d1
        sub.w   WAS_W(%a6),%d1
        move.w  %d1,%d3
        muls.w  %d6,%d3
        asr.l   #2,%d3                  | 4 pixels a row
        add.l   #0x10000,%d3            | d3: how much the row goes up each line, 16.16, and 1: the scroll is the row less the line
        muls.w  %d4,%d1
        asr.l   #5,%d1
        move.w  %a2,%d0
        move.w  WAS_X(%a6),%a2
        sub.w   %a2,%d0
        move.w  %d0,%d2
        muls.w  %d6,%d2                 | d2: step across a line, 16.16
        muls.w  %d4,%d0
        asr.l   #3,%d0
        move.w  %a2,%d4
        swap    %d4
        clr.w   %d4
        asr.l   #4,%d4
        add.l   %d4,%d0
        sub.l   #96<<16,%d0             | d0: across. 160 - 256: the plane's middle to the screen's
        move.w  WAS_W(%a6),%d4
        swap    %d4
        clr.w   %d4
        asr.l   #6,%d4
        add.l   %d1,%d4                 | d4: row

        move.w  #ROW0+SET+1,%d1         | far off, one shade: road.s skips pieces, and they'd flash
        moveq   #1,%d6
        cmp.w   #256,%d5
        blt.s   1f
        move.w  #ROW0+1,%d1             | near: both rows of trees in each piece
        moveq   #8,%d6
        lsr.w   #3,%d5
        bra.s   2f
1:      cmp.w   #12,WAS_I(%a6)
        bge.s   2f
        cmp.w   #64,%d5
        blt.s   2f
        move.l  WAS_SEG(%a6),%d1        | further: one row in each, in turn
        sub.l   SEG0(%a6),%d1
        and.w   #16,%d1
        beq.s   3f
        move.w  #SET*4,%d1
3:      add.w   #ROW0+1,%d1
        moveq   #4,%d6
        lsr.w   #2,%d5
2:      movem.w %d5-%d6,BAND(%a6)
        sub.w   %d7,%d1
        swap    %d1
        clr.w   %d1
        add.l   %d4,%d1                 | d1: scroll, 16.16
        move.w  WAS_Y(%a6),%a2          | a2: where the band ends
        move.w  FIRST(%a6),%d6

band:   move.w  %d6,%d5                 | d5: its top line
        subq.w  #1,BANDS(%a6)
        beq.s   2f
        suba.w  BAND(%a6),%a2
        move.w  %a2,%d5
        add.w   #15,%d5
        asr.w   #4,%d5
        cmp.w   %d6,%d5
        bge.s   1f
        move.w  %d6,%d5
1:      cmp.w   %d7,%d5
        ble.s   2f
        move.w  %d7,%d5
2:      exg     %d5,%d7
        sub.w   %d7,%d5
        subq.w  #1,%d5
        bmi.s   4f
3:      move.l  %d0,%d4
        swap    %d4
        move.w  %d4,(%a1)
        subq.l  #4,%a1
        move.l  %d1,%d4
        swap    %d4
        move.w  %d4,-(%a0)
        add.l   %d2,%d0
        add.l   %d3,%d1
        dbra    %d5,3b
4:      add.l   #SET<<16,%d1
        cmp.w   %d6,%d7
        bgt.s   band

remember:
        movem.w NEW(%a6),%d0-%d6
        movem.w %d0-%d6,WAS(%a6)
        move.l  NEW_SEG(%a6),WAS_SEG(%a6)
        move.w  #1,HAVE(%a6)
        cmp.w   #VIEW_TOP,%d7
        bgt     next
done:   move.w  %d7,%d0
        ext.l   %d0
        movem.l (%sp)+,%d2-%d7/%a2-%a6
        rts

| The nearest piece isn't at the bottom of the screen: carry its edges on down to there
bottom: cmp.w   #VIEW_END*16,WAS_Y(%a6)
        bge     fill
        cmp.w   #16,%d5
        blt     fill
        move.w  #VIEW_END*16,%d4
        sub.w   WAS_Y(%a6),%d4          | how much further
        move.w  WAS_L(%a6),%d0
        sub.w   NEW_L(%a6),%d0
        bsr.s   slope
        muls.w  %d4,%d0
        moveq   #10,%d6
        asr.l   %d6,%d0
        move.w  WAS_L(%a6),%d1
        bsr.s   carry
        move.w  %d1,-(%sp)
        move.w  WAS_R(%a6),%d0
        sub.w   NEW_L+2(%a6),%d0
        bsr.s   slope
        muls.w  %d4,%d0
        asr.l   %d6,%d0
        move.w  WAS_R(%a6),%d1
        bsr.s   carry
        move.w  %d1,%d2
        move.w  (%sp)+,%d1
        add.w   %d4,%d5
        bsr.s   fit
        movem.w %d0/%d3,WAS(%a6)
        move.w  #VIEW_END*16,WAS_Y(%a6)
        movem.w NEW(%a6),%d0/%d3
        bra     fill
carry:  ext.l   %d1                     | d1 += d0, up to WRAP
        add.l   %d0,%d1
        cmp.l   #WRAP,%d1
        ble.s   1f
        move.w  #WRAP,%d1
1:      cmp.l   #-WRAP,%d1
        bge.s   2f
        move.w  #-WRAP,%d1
2:      rts

| d0 = d0 / d5, 6.10, held to +-31. Uses d6, unless d5 is so tall that it can't be more
slope:  cmp.w   #364,%d5
        bge.s   1f
        move.w  %d6,-(%sp)
        move.w  %d5,%d6
        lsl.w   #5,%d6
        sub.w   %d5,%d6
        cmp.w   %d6,%d0
        bgt.s   2f
        neg.w   %d6
        cmp.w   %d6,%d0
        blt.s   3f
        move.w  (%sp)+,%d6
1:      swap    %d0
        clr.w   %d0
        asr.l   #6,%d0
        divs.w  %d5,%d0
        rts
2:      move.w  (%sp)+,%d6
        move.w  #31743,%d0
        rts
3:      move.w  (%sp)+,%d6
        move.w  #-31743,%d0
        rts

| Where the plane goes for a gap from d1 to d2: d0 is its middle, d3 half its width. The plane's 512 wide and comes round
| again, so an edge that's out of sight goes wherever suits it
fit:    move.w  %d1,%d0
        cmp.w   #SCREEN,%d1
        bge.s   3f                      | the gap's off the side: just trees
        cmp.w   #-SCREEN,%d2
        ble.s   4f
        move.w  %d2,%d3
        sub.w   %d1,%d3
        asr.w   #1,%d3
        add.w   %d3,%d0
        cmp.w   #WIDEST,%d3
        ble.s   2f
        move.w  #WIDEST,%d3             | keep the edge we can see
        move.w  %d1,%d0
        add.w   %d3,%d0
        cmp.w   #-SCREEN,%d1
        bgt.s   2f
        move.w  %d2,%d0
        sub.w   %d3,%d0
        cmp.w   #SCREEN,%d2
        blt.s   2f
        moveq   #0,%d0
2:      rts
3:      moveq   #0,%d3
        cmp.w   #336*16,%d0
        ble.s   2b
        move.w  #336*16,%d0
        rts
4:      moveq   #0,%d3
        move.w  %d2,%d0
        cmp.w   #-336*16,%d0
        bge.s   2b
        move.w  #-336*16,%d0
        rts
