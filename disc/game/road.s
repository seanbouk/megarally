| Sub CPU: the road, from the camera outwards. One pass of the loop per course piece: project it,
| then fill the screen lines between it and the last one. The struct is Road in sub.c, which also has
| odd_strip(), for the rare stretches that don't fit the road plane as they stand.
| tools/road_bench.py times this and checks its output.
        .equ    SEGP, 0                 | this piece, its height, end of the course, course length in bytes
        .equ    HGTP, 4
        .equ    SEGEND, 8
        .equ    SEGLEN, 12
        .equ    SEG0, 16
        .equ    SECTAB, 20
        .equ    ROWTAB, 24
        .equ    CX, 28                  | camera
        .equ    CZ, 30
        .equ    SY, 32
        .equ    CY, 34
        .equ    HOR, 36
        .equ    EYE, 38
        .equ    YAW, 40
        .equ    TURN, 42                | backdrop scroll
        .equ    BOTTOM, 44
        .equ    Y, 46                   | lines from here down are done
        .equ    SET, 48                 | which of the plane's road sets the last piece uses
        .equ    I, 50
        .equ    PZ, 52                  | the last piece: distance (0: none yet), across, down, half width
        .equ    PX, 54
        .equ    PY, 56
        .equ    PW, 58
        .equ    PFIT, 60                | does it fit the plane? 0: always, 1: only with grass both sides, 2: no
        .equ    SIDE, 62                | roadside override + 1, or 0
        .equ    NZ, 64                  | the new piece, for odd_strip
        .equ    NX, 66
        .equ    NY, 68
        .equ    NW, 70
        .equ    TOP, 72
        .equ    SINTAB, 74
        .equ    SPOT, 78                | where to note the pieces for the canopy
        .equ    OUTSIDE, 4000           | 250 pixels from the middle
        .equ    WIDEST, 2               | no more than 4 times as wide as square on: a bend doesn't stay sideways for long

        .text
| void road_loop(Road *r), and road_loop_roofed for a course with a canopy
        .ifdef  CANOPY
        .globl  road_loop_roofed
road_loop_roofed:
        .else
        .globl  road_loop
road_loop:
        .endif
        move.l  4(%sp),%a0
        movem.l %d2-%d7/%a2-%a6,-(%sp)
        move.l  %a0,%a6
        move.l  SEGP(%a6),%a5
        move.l  HGTP(%a6),%a4
        move.l  ROWTAB(%a6),%a2
        bsr     line_pointers
piece:
        tst.w   drawn                   | draw the cars the moment Word RAM is ours
        bne.s   1f
        btst    #1,0xFF8003
        beq.s   1f
        jsr     cars_when_ready
        bsr     line_pointers
1:      move.w  2(%a5),%d0              | low words will do: everything in reach is within 256m
        sub.w   CX(%a6),%d0
        move.w  6(%a5),%d1
        sub.w   CZ(%a6),%d1
        movem.w SY(%a6),%d6-%d7
        move.w  %d0,%d2
        muls.w  %d6,%d2
        move.w  %d1,%d3
        muls.w  %d7,%d3
        add.l   %d3,%d2
        lsl.l   #2,%d2
        swap    %d2                     | distance ahead
        cmp.w   #384,%d2                | NEAR
        blt     skip
        cmp.w   PZ(%a6),%d2
        bgt.s   2f
        move.w  Y(%a6),%d3              | until something's drawn, keep looking for the nearest piece
        cmp.w   BOTTOM(%a6),%d3
        bne     skip
2:      muls.w  %d7,%d0
        muls.w  %d6,%d1
        sub.l   %d1,%d0
        lsl.l   #2,%d0
        swap    %d0                     | distance across
        move.l  #0x800000,%d1           | FOCAL * 128 * 256
        divu.w  %d2,%d1                 | pixels a metre, 8.8
        muls.w  %d1,%d0
        cmp.l   #61440000,%d0           | hold it to +-30000
        bgt     far_right
        cmp.l   #-61440000,%d0
        blt     far_left
        lsl.l   #5,%d0
        swap    %d0                     | d0: across the screen, 1/16 pixel from the middle
3:      move.w  EYE(%a6),%d3
        sub.w   (%a4),%d3
        muls.w  %d1,%d3
        lsl.l   #5,%d3
        swap    %d3
        add.w   HOR(%a6),%d3            | d3: down the screen, 1/16 pixel
        .ifdef  CANOPY                  | note each piece for roof.s. Built twice, as BANKS and MIX can't spare even a test
        move.l  SPOT(%a6),%a3
        move.w  %d0,(%a3)+
        move.w  %d3,(%a3)+
        move.w  %d1,(%a3)+
        move.w  I(%a6),(%a3)+
        move.l  %a5,(%a3)+
        move.l  %a3,SPOT(%a6)
        .endif
        move.w  10(%a5),%d4             | the road's angle to us widens it across the screen
        sub.w   YAW(%a6),%d4
        bpl.s   4f
        neg.w   %d4
4:      cmp.w   #16384,%d4
        bls.s   5f
        neg.w   %d4
        add.w   #0x8000,%d4
5:      lsr.w   #6,%d4
        add.w   %d4,%d4
        move.l  SECTAB(%a6),%a3
        cmp.w   #256,%d4                | well turned (45 degrees), and 16m off or more? then do it properly
        bls.s   by_angle
        cmp.w   #2048,%d2
        blt.s   by_angle
        tst.w   PZ(%a6)
        beq.s   by_angle
        move.w  (%a4),%d6
        cmp.w   -2(%a4),%d6
        bne.s   by_slope
by_angle:                               | 1/cos: right on level ground
        mulu.w  (%a3,%d4.w),%d1
        cmp.l   #491536383,%d1
        bhi     very_wide
        lsl.l   #2,%d1
        swap    %d1                     | d1: half width, 1/16 pixel
        bra     6f

        | How much of the road one line of the screen cuts across depends on which way the road runs on the
        | screen, and so on hills too: going sideways and climbing, it's far less than 1/cos.
        |   half width * cos + (how far down the screen its near edge is) * across / up, since the last piece
by_slope:
        mulu.w  (%a3),%d1
        lsl.l   #2,%d1
        swap    %d1                     | half width, square on
        move.w  %d0,%d6
        bpl.s   1f
        neg.w   %d6
1:      cmp.w   #OUTSIDE,%d6            | well off the screen: near enough
        bgt     twice
        move.w  %d0,%d6
        sub.w   PX(%a6),%d6             | across
        bvs     widest
        move.w  PY(%a6),%d7
        sub.w   %d3,%d7                 | up
        ble     widest
        move.l  SINTAB(%a6),%a3
        move.w  10(%a5),%d4
        sub.w   YAW(%a6),%d4
        lsr.w   #6,%d4
        add.w   %d4,%d4
        move.w  %d3,%d5
        sub.w   HOR(%a6),%d5
        muls.w  %d1,%d5
        asr.l   #8,%d5
        muls.w  (%a3,%d4.w),%d5
        lsl.l   #2,%d5
        swap    %d5                     | the near edge, 1/256 pixel
        muls.w  %d6,%d5
        asr.l   #4,%d5
        add.w   #512,%d4
        and.w   #2047,%d4
        move.w  (%a3,%d4.w),%d4
        bpl.s   1f
        neg.w   %d4
1:      mulu.w  %d1,%d4
        lsl.l   #2,%d4
        swap    %d4                     | half width * cos
        lsl.w   #WIDEST,%d1
        tst.l   %d5
        bmi.s   2f
        divu.w  %d7,%d5
        bvs     6f
        add.w   %d4,%d5
        bcs     6f
        bra.s   4f
2:      neg.l   %d5                     | above us: we see its other side
        divu.w  %d7,%d5
        bvs     6f
        sub.w   %d4,%d5
        bcc.s   4f
        neg.w   %d5
4:      move.w  %d5,%d4                 | the way since the last piece is half a piece out of date, which on a bend
        lsr.w   #2,%d4                  | makes it too thin
        add.w   %d4,%d5
        bcs     6f
        cmp.w   %d1,%d5
        bcc     6f
        moveq   #48,%d1                 | no thinner than the plane can show
        cmp.w   %d1,%d5
        bls     6f
        move.w  %d5,%d1
        bra     6f
twice:  add.w   %d1,%d1
        bra     6f
widest: lsl.w   #WIDEST,%d1
6:      move.w  #500,%d4
        cmp.w   #8000,%d3
        bgt.s   7f
        moveq   #15,%d4
        add.w   %d3,%d4
        asr.w   #4,%d4
        cmp.w   #32,%d4                 | VIEW_TOP
        bge.s   7f
        moveq   #32,%d4                 | d4: its first line
7:      moveq   #2,%d7                  | d7: does it fit? See PFIT
        cmp.w   #48,%d1
        blt.s   9f
        cmp.w   #3264,%d1
        bgt.s   9f
        move.w  %d0,%d5
        bpl.s   8f
        neg.w   %d5
8:      add.w   %d1,%d5
        move.w  %d1,%d6
        lsr.w   #1,%d6
        cmp.w   #5600,%d5
        bgt.s   9f
        move.w  %d6,%a3
        lsr.w   #2,%d6
        add.w   %d6,%d5
        cmp.w   #5600,%d5
        bgt.s   9f
        moveq   #1,%d7
        add.w   %a3,%d5
        cmp.w   #5600,%d5
        bgt.s   9f
        moveq   #0,%d7
9:
        move.w  Y(%a6),%d5
        cmp.w   %d5,%d4                 | anything to draw?
        bge     remember
        tst.w   PZ(%a6)
        beq     remember
        cmp.w   PZ(%a6),%d2
        ble     remember

        | ---- the lines from d4 up to d5: between two pieces that both fit?
        move.w  %d7,%d6
        or.w    PFIT(%a6),%d6
        beq.s   1f
        subq.w  #1,%d6
        bne     odd
        btst    #0,SET(%a6)             | cliff and water need more room
        bne     odd
1:      move.w  %d5,%d6
        subq.w  #1,%d6
        lsl.w   #4,%d6
        neg.w   %d6
        add.w   PY(%a6),%d6             | d6: how far the last piece is below the first line
        bmi     odd

        movem.w PX(%a6),%a3             | the last piece's place, before we replace it
        move.w  PW(%a6),-(%sp)
        move.w  %d7,PFIT(%a6)
        move.w  %d2,PZ(%a6)
        move.w  PY(%a6),%d7
        sub.w   %d3,%d7                 | d7: height of the stretch, 1/16 pixel
        movem.w %d0/%d3,PX(%a6)
        move.w  %d1,PW(%a6)
        move.w  %d4,Y(%a6)
        move.w  %d1,%d3                 | both ends 48 pixels or less? then a row is just its width
        or.w    (%sp),%d3
        move.w  %d3,-(%sp)              | (a quick test: under 512 is certainly small enough)
        sub.w   %a3,%d0
        sub.w   2(%sp),%d1
        cmp.w   #16,%d7
        blt.s   flat
        cmp.w   #362,%d7                | too steep for the sums below? only possible on short stretches
        bge.s   2f
        move.w  %d7,%d3
        lsl.w   #5,%d3
        sub.w   %d7,%d3
        cmp.w   %d3,%d0
        bgt.s   steep
        cmp.w   %d3,%d1
        bgt.s   steep
        neg.w   %d3
        cmp.w   %d3,%d0
        blt.s   steep
        cmp.w   %d3,%d1
        blt.s   steep
2:      swap    %d0
        clr.w   %d0
        asr.l   #6,%d0
        divs.w  %d7,%d0
        swap    %d1
        clr.w   %d1
        asr.l   #6,%d1
        divs.w  %d7,%d1
        bra.s   slopes
flat:   moveq   #0,%d0
        moveq   #0,%d1
        bra.s   slopes
steep:  | d3 is h * 31, or minus that
        tst.w   %d3
        bpl.s   1f
        neg.w   %d3
1:      move.w  %d0,-(%sp)
        move.w  %d1,%d0
        bsr.s   slope
        move.w  %d0,%d1
        move.w  (%sp)+,%d0
        bsr.s   slope
        bra.s   slopes
slope:  cmp.w   %d3,%d0
        bgt.s   1f
        neg.w   %d3
        cmp.w   %d3,%d0
        blt.s   2f
        neg.w   %d3
        swap    %d0
        clr.w   %d0
        asr.l   #6,%d0
        divs.w  %d7,%d0
        rts
1:      move.w  #32767,%d0
        rts
2:      neg.w   %d3
        move.w  #-32767,%d0
        rts

slopes: move.w  %d5,%d7
        sub.w   %d4,%d7
        subq.w  #1,%d7                  | d7: lines - 1
        move.w  %d0,%d2
        muls.w  %d6,%d2
        add.l   %d2,%d2
        add.l   %d2,%d2
        move.w  %d1,%d3
        muls.w  %d6,%d3
        add.l   %d3,%d3
        add.l   %d3,%d3
        move.w  SET(%a6),%d6
        sub.w   %d5,%d6
        addq.w  #1,%d6                  | d6: added to the row, going up as the line goes down
        move.w  %a3,%d4
        swap    %d4
        clr.w   %d4
        asr.l   #4,%d4
        add.l   %d2,%d4
        sub.l   #96<<16,%d4             | 160 - 256: the plane's middle to the screen's
        ext.l   %d0
        lsl.l   #6,%d0
        move.l  %d0,%d2                 | d2: step across a line
        move.l  %d4,%d0                 | d0: across, 16.16
        move.w  (%sp)+,%d5
        move.w  (%sp)+,%d4
        swap    %d4
        clr.w   %d4
        asr.l   #4,%d4
        add.l   %d3,%d4
        ext.l   %d1
        lsl.l   #6,%d1
        move.l  %d1,%d3                 | d3: step in width
        move.l  %d4,%d1                 | d1: half width, 16.16
        move.w  TURN(%a6),%a3
        cmp.w   #512,%d5
        bcs.s   thin
wide:   move.l  %d0,%d4
        move.w  %a3,%d4
        swap    %d4
        move.l  %d4,-(%a1)              | backdrop and road scroll
        move.l  %d1,%d4
        swap    %d4
        add.w   %d4,%d4
        move.w  (%a2,%d4.w),%d5
        add.w   %d6,%d5
        addq.w  #1,%d6
        move.w  %d5,-(%a0)
        add.l   %d2,%d0
        add.l   %d3,%d1
        dbra    %d7,wide
        bra     filled
thin:   addq.w  #2,%d6                  | row = half width + 2 up here: see row_width in gen_game.py
narrow: move.l  %d0,%d4
        move.w  %a3,%d4
        swap    %d4
        move.l  %d4,-(%a1)
        move.l  %d1,%d4
        swap    %d4
        add.w   %d6,%d4
        addq.w  #1,%d6
        move.w  %d4,-(%a0)
        add.l   %d2,%d0
        add.l   %d3,%d1
        dbra    %d7,narrow
filled: cmp.w   #32,Y(%a6)
        ble   done
next:   move.w  I(%a6),%d0
        moveq   #1,%d1                  | far off, fewer pieces will do
        cmp.w   #12,%d0
        ble.s   1f
        moveq   #2,%d1
        cmp.w   #28,%d0
        ble.s   1f
        moveq   #4,%d1
1:      add.w   %d1,%d0
        move.w  %d0,I(%a6)
        cmp.w   #58,%d0                 | DRAW
        bge.s   done
        move.l  %a5,%d2                 | the set: roadside, then every other piece dark
        sub.l   SEG0(%a6),%d2
        and.w   #16,%d2
        cmp.w   #1,%d1
        beq.s   1f
        moveq   #0,%d2                  | skipping pieces, they'd all be the same shade and flash: keep to light
1:
        lsl.w   #3,%d2
        move.w  SIDE(%a6),%d3
        bne.s   2f
        move.b  13(%a5),%d3
        addq.w  #1,%d3
2:      subq.w  #1,%d3
        lsl.w   #8,%d3
        or.w    %d3,%d2
        move.w  %d2,SET(%a6)
        add.w   %d1,%d1
        add.w   %d1,%a4
        lsl.w   #3,%d1
        add.w   %d1,%a5
        cmpa.l  SEGEND(%a6),%a5
        bcs     piece
        move.l  SEGLEN(%a6),%d1
        suba.l  %d1,%a5
        lsr.w   #3,%d1
        suba.w  %d1,%a4
        bra     piece

remember:
        movem.w %d0/%d3,PX(%a6)
        move.w  %d1,PW(%a6)
        move.w  %d2,PZ(%a6)
        move.w  %d7,PFIT(%a6)
        bra     filled

skip:   tst.w   PZ(%a6)
        beq     next
        move.w  Y(%a6),%d3
        cmp.w   BOTTOM(%a6),%d3
        bge     next                    | below here: the road doubles back
done:   movem.l (%sp)+,%d2-%d7/%a2-%a6
        rts

far_right:
        move.w  #30000,%d0
        bra     3b
far_left:
        move.w  #-30000,%d0
        bra     3b
very_wide:
        move.w  #30000,%d1
        bra     6b

odd:    movem.w %d0/%d3,NX(%a6)
        move.w  %d1,NW(%a6)
        move.w  %d2,NZ(%a6)
        move.w  %d4,TOP(%a6)
        movem.w %d0-%d3/%d7,-(%sp)
        move.l  %a6,-(%sp)
        jsr     odd_strip
        addq.l  #4,%sp
        move.w  TOP(%a6),Y(%a6)
        bsr.s   line_pointers
        movem.w (%sp)+,%d0-%d3/%d7
        bra.s   remember

line_pointers:                          | a0, a1: just past the last line to do
        move.w  Y(%a6),%d0
        ext.l   %d0
        add.l   %d0,%d0
        lea     lvs,%a0
        add.l   %d0,%a0
        add.l   %d0,%d0
        lea     lhs,%a1
        add.l   %d0,%a1
        rts
