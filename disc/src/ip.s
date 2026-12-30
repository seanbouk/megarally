/*
  Boot, main CPU side (IP). Waits for the sub CPU to load GAME.BIN from the disc into Word RAM,
  copies the game's main program (its first 32KB at most) to work RAM at 0xFF8000 and jumps there.
  The screen shows the build number, and its colour says how far loading has got (docs/dev-setup.md, "If it won't start").
*/

.section .text

#include <macros.s>
#include <system.macros.s>
#include <main/memmap.def.h>
#include <main/gate_arr.def.h>
#include <main/bios.def.h>

  DISABLE_INTERRUPTS
  lea      0xFFFD00, sp
  move.w   #0x8004, 0xC00004
  move.w   #0x8124, 0xC00004    /* display off, vblank interrupt on */
  move.w   #0x8700, 0xC00004
  move.l   #vblank, EXVEC_LEVEL6
  ENABLE_INTERRUPTS

  bsr      screen_on

  /* wait for "loaded", showing how it's going. If anything fails, or it takes 6 seconds, show everything we can see */
  moveq    #0, d7                        /* 1 once the report is up */
  moveq    #0, d4                        /* 1 once Word RAM is handed over for loading: the BIOS leaves it with us */
  moveq    #-1, d3                       /* the step on show */
wait:
  tst.w    d4
  bne      1f
  move.w   GA_REG_COMSTAT0+2, d0         /* not until the sub CPU has set the mode up */
  and.w    #0xF000, d0
  cmp.w    #0xA000, d0
  bne      1f
  btst     #GA_BIT_DMNA, GA_REG_MEMMODE+1     /* and don't ask if it already has it */
  bne      2f
  bset     #GA_BIT_DMNA, GA_REG_MEMMODE+1
  bra      1f
2:moveq    #1, d4
1:move.w   GA_REG_COMSTAT0+2, d6         /* the sub CPU's step: 0xA001-0xA006; bit 8 if something has failed */
  cmp.w    d6, d3
  beq      3f
  move.w   d6, d3
  move.w   d6, d0
  and.w    #0xF000, d0
  cmp.w    #0xA000, d0
  beq      2f
  moveq    #0, d6                        /* not a number of ours */
2:move.w   d6, d0
  and.w    #7, d0
  btst     #8, d6
  beq      2f
  moveq    #7, d0
2:add.w    d0, d0
  lea      colours(pc), a0
  move.l   #0xC0000000, 0xC00004
  move.w   (a0,d0.w), 0xC00000
3:move.w   ticks(pc), d0
  tst.w    d7
  bne      4f
  cmp.w    #300, d0
  bcc      5f
  move.w   d3, d1
  and.w    #0xF100, d1
  cmp.w    #0xA100, d1
  bne      6f
  bra      5f
4:sub.w    d5, d0                        /* again every second */
  cmp.w    #50, d0
  bcs      6f
5:moveq    #1, d7
  move.w   ticks(pc), d5
  movem.l  d3-d7, -(sp)
  bsr      report
  movem.l  (sp)+, d3-d7
6:cmp.w    #0x4C44, GA_REG_COMSTAT0
  bne      wait
  btst     #GA_BIT_RETURN_2M, GA_REG_MEMMODE+1
  beq      wait
  tst.w    d7
  beq      2f
  move.w   #250, d0                      /* it got there in the end: leave the report up for 5 seconds */
6:move.w   ticks(pc), d1
7:cmp.w    ticks(pc), d1
  beq      7b
  dbra     d0, 6b
2:
  DISABLE_INTERRUPTS
  lea      0x200000, a0
  lea      0xFFFF8000, a1
  move.w   #0x7000 / 4 - 1, d0
1:move.l   (a0)+, (a1)+
  dbra     d0, 1b
  move.w   #0x4F4B, GA_REG_COMCMD0       /* "OK": the sub CPU can start the game too */
  jmp      0xFFFF8000

colours:   /* blue: the sub CPU hasn't started our code; purple: it has; orange: reading the file list; light blue: SUB.BIN;
              yellow: GAME.BIN; green: done. Grey: something failed. No red: the discs before build 3 had it */
  .word    0x800, 0x808, 0x808, 0x048, 0xA60, 0x088, 0x080, 0x222

vblank:
  bset     #GA_BIT_RAISE_INT2, GA_REG_RESET   /* the CD BIOS and the file loader need this */
  addq.w   #1, ticks
  rte
ticks:     .word 0

screen_on:                               /* a plain text screen, with the BIOS's font at its ASCII codes */
  lea      registers(pc), a0
  lea      0xC00004, a1
  moveq    #(registers_end - registers) / 2 - 1, d0
1:move.w   (a0)+, (a1)
  dbra     d0, 1b
  move.l   #0x40000000, (a1)
  move.w   #0x3FFF, d0
2:move.l   #0, 0xC00000
  dbra     d0, 2b
  move.l   #0x40000010, (a1)             /* vertical scroll */
  move.l   #0, 0xC00000
  move.l   #0xC0020000, (a1)
  move.w   #0xEEE, 0xC00000
  move.l   #0x44000000, d0
  move.l   #0x00011011, d1
  jsr      BIOS_LOAD_FONT
  lea      build(pc), a0
  move.l   #0x40840003, d0
  bsr      print
  move.w   #0x8164, 0xC00004             /* display on */
  rts

print:                                   /* a0 = text, d0 = where, as a VDP command */
  move.l   d0, 0xC00004
3:moveq    #0, d0
  move.b   (a0)+, d0
  beq      4f
  move.w   d0, 0xC00000
  bra      3b
4:rts
registers: .word 0x8004, 0x8230, 0x8300, 0x8407, 0x857E, 0x8B00, 0x8C81, 0x8D3E, 0x8F02, 0x9001, 0x9100, 0x9200
registers_end:
build:     .asciz "MEGA RALLY BUILD @BUILD@"          /* tools/build.sh puts in the number from disc/version.txt */
title:     .asciz "LOADING PROBLEM - PHOTO PLEASE"
.align 2

/* The report: lines A-T of seven words. The sub CPU may be dead, so we stop it for a moment and read its memory ourselves */
#define DUMP 0xFFFF4000
report:
  lea      DUMP, a1
  move.w   0xA12000, (a1)+               /* A: reset and Word RAM registers, stopwatch, flags, our vblanks; then two for later */
  move.w   0xA12002, (a1)+
  move.w   0xA1200C, (a1)+
  move.w   0xA1200E, (a1)+
  move.w   ticks(pc), (a1)+
  clr.l    (a1)+
  lea      0xA12020, a0                  /* B: the sub CPU's words to us (7 of 8) */
  moveq    #7, d0
  bsr      grab
  lea      0xA12010, a0                  /* C: ours to it */
  moveq    #7, d0
  bsr      grab
  move.w   sr, -(sp)
  move.w   #0x2700, sr
  bset     #1, 0xA12001
  move.w   #20000, d0
1:btst     #1, 0xA12001
  dbne     d0, 1b
  beq      4f                            /* never let go: lines D on are old or empty */
  move.w   #1, DUMP+10                   /* A6: we got in */
  move.b   0xA12003, d0
  and.b    #0x3D, d0                     /* its first 128KB, and don't hand over Word RAM */
  move.b   d0, 0xA12003
  lea      0x025E80, a0                  /* D: drive status */
  moveq    #7, d0
  bsr      grab
  lea      0x026000, a0                  /* E: our code's header: 4D41 494E... */
  moveq    #7, d0
  bsr      grab
  lea      0x02F000, a0                  /* F-M: what sp.s wrote down */
  moveq    #56, d0
  bsr      grab
  lea      0x020000, a0                  /* N: start of its memory: the stack's top (2 words), where it starts */
  moveq    #7, d0
  bsr      grab
  move.l   0x020000, d0                  /* O-T: the last 42 words of the stack: says where it's been */
  and.l    #0x1FFFE, d0
  add.l    #0x020000 - 84, d0
  move.l   d0, a0
  moveq    #42, d0
  bsr      grab
  lea      0x026000, a0                  /* A7: sum of the first 1KB of our code */
  moveq    #0, d1
  move.w   #511, d0
2:add.w    (a0)+, d1
  dbra     d0, 2b
  move.w   d1, DUMP+12
4:bclr     #1, 0xA12001
  move.w   (sp)+, sr

  lea      title(pc), a0
  move.l   #0x41840003, d0
  bsr      print
  lea      DUMP, a0
  move.l   #0x42840003, d5               /* from row 5 of the plane at 0xC000 */
  moveq    #'A', d4
1:move.l   d5, 0xC00004
  move.w   d4, 0xC00000
  moveq    #6, d3
2:move.w   #' ', 0xC00000
  move.w   (a0)+, d1
  moveq    #3, d2
3:rol.w    #4, d1
  moveq    #15, d0
  and.w    d1, d0
  move.b   digits(pc,d0.w), d0
  move.w   d0, 0xC00000
  dbra     d2, 3b
  dbra     d3, 2b
  add.l    #0x00800000, d5
  cmp.w    #'E', d4                      /* a gap after E and M */
  beq      4f
  cmp.w    #'M', d4
  bne      5f
4:add.l    #0x00800000, d5
5:  addq.w   #1, d4
  cmp.w    #'T' + 1, d4
  bne      1b
  rts
digits:    .ascii "0123456789ABCDEF"

grab:                                    /* d0 words from a0 to a1 */
  subq.w   #1, d0
1:move.w   (a0)+, (a1)+
  dbra     d0, 1b
  rts
