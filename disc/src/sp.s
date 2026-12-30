/*
  Boot, sub CPU side (SP). Loads the sub CPU program (SUB.BIN, to 0x10000) and the main CPU's
  program and art (GAME.BIN, to Word RAM), gives Word RAM to the main CPU and starts SUB.BIN.

  The loader is ours. Megadev's works in emulators but failed on Sean's Mega SD (30 December), and couldn't say why.
  This one doesn't mind being given sectors from before the one it asked for, tries different ways of reading until one works,
  and keeps a report of what went wrong for the main CPU to show (ip.s; docs/dev-setup.md, "If it won't start").
*/

#include <macros.s>
#include <sub/bios.def.h>
#include <sub/sub.macro.s>
#include <sub/memmap.def.h>
#include <sub/gate_arr.def.h>

.section .text

#define STEP GA_REG_COMSTAT0+2       /* for the main CPU to show: see ip.s */

.macro SET_STEP n                    /* bit 8 stays: something has failed since we started */
  move.w   STEP, d0
  and.w    #0x100, d0
  or.w     #\n, d0
  move.w   d0, STEP
.endm

/* ways of reading: any mixture, tried in order 0-7 */
#define WAY_SINGLE 0                 /* ask for one sector at a time */
#define WAY_BYHAND 1                 /* copy the data ourselves, not with the BIOS's CDC_TRN */
#define WAY_TRUST  2                 /* don't check the sector's own number */

#define NO_SECTOR  1                 /* what went wrong */
#define NOT_READY  2
#define WRONG_ONE  3
#define NO_DATA    4
#define BAD_COPY   5
#define NOT_ISO    6
#define NO_FILE    7

GLABEL sp_init
  lea      bss_start, a0
  move.w   #(bss_end - bss_start) / 2 - 1, d0
1:clr.w    (a0)+
  dbra     d0, 1b
  bsr      start_drive
  CLEAR_COMM_REGS
  /* 2M Word RAM mode, owned by us */
  andi.w   #~(GA_MASK_RETURN_2M | GA_MASK_WORDRAM_LAYOUT), GA_REG_MEMMODE
  move.w   #1, reporting
  rts

start_drive:
  lea      drv_init_tracklist(pc), a0
  BIOSCALL #BIOS_DRV_INIT
1:BIOSCALL #BIOS_CDB_STAT
  move.b   (CDSTAT).w, d0
  andi.b   #0xF0, d0
  bne      1b
  rts

drv_init_tracklist:
  .byte 1, 0xFF
.align 2

GLABEL sp_main
  SET_STEP 1
  bsr      find_root
  SET_STEP 2
  lea      name_sub(pc), a2
  lea      0x10000, a3
  bsr      load
  SET_STEP 3
  WAIT_2M
  lea      name_game(pc), a2
  lea      0x80000, a3
  bsr      load
  SET_STEP 4
  move.w   #0, reporting            /* those registers are the game's now */
  bset     #0, GA_REG_MEMMODE+1     /* Word RAM to the main CPU */
  move.w   #0x4C44, GA_REG_COMSTAT0 /* "LD": loaded */
  jmp      0x10000

name_sub:  .asciz "SUB.BIN;1"
name_game: .asciz "GAME.BIN;1"
.align 2

find_root:                          /* reads the disc's root directory (one sector of it) into buffer; tries until it works */
  moveq    #16, d2
  moveq    #1, d3
  lea      buffer, a3
  bsr      read_surely
  cmp.l    #0x01434430, buffer      /* 1, "CD0" */
  beq      1f
  moveq    #NOT_ISO, d0
  bsr      failed
  bsr      next_way
  bra      find_root
1:move.l   buffer+0xA2, d2
  moveq    #1, d3
  lea      buffer, a3
  bra      read_surely

load:                               /* a2 = name, a3 = destination; tries until it works */
  lea      buffer, a0
1:tst.b    (a0)
  beq      5f
  lea      33(a0), a1
  move.l   a2, a4
2:move.b   (a4)+, d0
  beq      3f
  cmp.b    (a1)+, d0
  beq      2b
  moveq    #0, d0                   /* not this one */
  move.b   (a0), d0
  add.w    d0, a0
  cmp.l    #buffer + 2048, a0
  bcs      1b
5:moveq    #NO_FILE, d0
  bsr      failed
  bsr      next_way
  move.l   a3, -(sp)
  bsr      find_root
  move.l   (sp)+, a3
  bra      load
3:move.l   6(a0), d2
  move.l   14(a0), d3
  add.l    #2047, d3
  moveq    #11, d0
  lsr.l    d0, d3
  /* fall through */

read_surely:                        /* d2 = first sector, d3 = how many, a3 = destination; tries every way until one works */
  movem.l  d2-d3/a3, -(sp)
  bsr      read
  movem.l  (sp)+, d2-d3/a3
  bcc      1f
  bsr      next_way
  bra      read_surely
1:rts

next_way:
  move.w   way, d0
  addq.w   #1, d0
  and.w    #7, d0
  move.w   d0, way
  bne      1f
  movem.l  d2-d3/a2-a3, -(sp)
  bsr      start_drive              /* tried them all: start the drive again */
  movem.l  (sp)+, d2-d3/a2-a3
1:rts

/* one try: d2 = first sector, d3 = how many, a3 = destination. Carry set if it failed. d4 = goes left for this sector */
read:
  moveq    #2, d4
ask:
  move.w   d2, r_sector
  move.b   #3, GA_REG_CDCMODE       /* to the sub CPU */
  BIOSCALL #BIOS_CDC_STOP
  move.l   d2, ask_first
  move.l   d3, ask_count
  addq.l   #8, ask_count            /* some to spare, in case it starts early */
  btst     #WAY_SINGLE, way+1
  beq      1f
  move.l   #1, ask_count
1:lea      ask_first, a0
  BIOSCALL #BIOS_ROM_READN
  move.w   #100, d5                 /* 2 seconds for it to find the place */
next:
  bsr      header_for               /* what the sector's header should say */
  move.w   ticks, d6
1:BIOSCALL #BIOS_CDC_STAT
  bcc      2f
  move.w   ticks, d0
  sub.w    d6, d0
  cmp.w    d5, d0
  bcs      1b
  moveq    #NO_SECTOR, d0
  bra      again
2:clr.l    r_got
  clr.l    r_copied
  move.b   #3, GA_REG_CDCMODE
  BIOSCALL #BIOS_CDCREAD
  bcc      3f
  moveq    #NOT_READY, d0
  bra      again
3:move.l   d0, r_got
  move.w   #20000, d0
4:btst     #GA_BIT_CDCMODE_DSR, GA_REG_CDCMODE
  dbne     d0, 4b
  bne      5f
  moveq    #NO_DATA, d0
  bra      again
5:btst     #WAY_BYHAND, way+1
  bne      6f
  move.l   a3, a0
  lea      r_copied, a1
  BIOSCALL #BIOS_CDC_TRN
  bcc      8f
  moveq    #BAD_COPY, d0
  bra      again
6:move.l   a3, a0                   /* by hand: 4 bytes of header, then 2048 of data */
  move.w   GA_REG_CDCHOSTDATA, r_copied
  move.w   GA_REG_CDCHOSTDATA, r_copied+2
  move.w   #1023, d1
7:move.w   GA_REG_CDCHOSTDATA, (a0)+
  dbra     d1, 7b
8:BIOSCALL #BIOS_CDC_ACK
  btst     #WAY_TRUST, way+1
  bne      9f
  move.l   r_got, d0
  lsr.l    #8, d0
  move.l   r_want, d1
  lsr.l    #8, d1
  cmp.l    d1, d0
  beq      9f
  bcc      1f
  addq.w   #1, r_early              /* one from before ours: ours should be along soon */
  move.w   ticks, d0
  sub.w    d6, d0
  cmp.w    #200, d0
  bcs      1b
1:moveq    #WRONG_ONE, d0
  bra      again
9:addq.w   #1, r_sectors
  addq.l   #1, d2
  lea      2048(a3), a3
  moveq    #2, d4
  moveq    #50, d5
  subq.l   #1, d3
  beq      1f
  btst     #WAY_SINGLE, way+1
  bne      ask
  bra      next
1:BIOSCALL #BIOS_CDC_STOP
  move     #0, ccr
  rts

again:
  bsr      failed
  subq.w   #1, d4
  bne      ask
  move     #1, ccr
  rts

header_for:                         /* r_want = minutes, seconds, frames in BCD, and mode 1, for sector d2 */
  move.l   d2, d1
  add.l    #150, d1
  divu     #75, d1
  move.l   d1, d7
  swap     d7
  move.w   d7, d0
  bsr      bcd
  move.b   d0, r_want+2
  and.l    #0xFFFF, d1
  divu     #60, d1
  move.w   d1, d0
  bsr      bcd
  move.b   d0, r_want
  swap     d1
  move.w   d1, d0
  bsr      bcd
  move.b   d0, r_want+1
  move.b   #1, r_want+3
  rts
bcd:                                /* d0.w, 0-99 */
  and.l    #0xFFFF, d0
  divu     #10, d0
  move.w   d0, d7
  lsl.w    #4, d7
  swap     d0
  or.w     d7, d0
  rts

failed:                             /* d0 = what went wrong: note it */
  or.w     #0x108, STEP
  addq.w   #1, r_tries
  move.w   d0, r_cause
  lea      r_counts, a0
  add.w    d0, d0
  addq.w   #1, -2(a0,d0.w)
  move.w   way, r_way
  move.w   GA_REG_CDCMODE, r_cdcmode
  move.w   GA_REG_MEMMODE, r_memmode
  tst.w    r_first
  bne      1f
  move.w   r_cause, r_first
  move.l   r_got, r_fgot
  move.w   r_sector, r_fsector
  move.w   r_way, r_fway
1:movem.l  d2-d7/a2-a4, -(sp)
  BIOSCALL #BIOS_CDB_STAT
  movem.l  (sp)+, d2-d7/a2-a4
  lea      (CDSTAT).w, a0
  lea      r_drive, a1
  move.w   ticks, r_spare
  moveq    #6, d0
2:move.w   (a0)+, (a1)+
  dbra     d0, 2b
  lea      buffer, a0
  lea      r_buffer, a1
  moveq    #4, d0
3:move.w   (a0)+, (a1)+
  dbra     d0, 3b
  rts

GLABEL sp_int2                      /* every vblank, from the BIOS: count it, and give the main CPU the line of the report it asks for */
  addq.w   #1, ticks
  tst.w    reporting
  beq      GLOBAL_user
  movem.l  d0/a0-a1, -(sp)
  move.w   GA_REG_COMCMD0, d0
  and.w    #7, d0
  move.w   d0, -(sp)
  mulu     #10, d0
  lea      report, a0
  add.w    d0, a0
  lea      GA_REG_COMSTAT0+6, a1
  move.l   (a0)+, (a1)+
  move.l   (a0)+, (a1)+
  move.w   (a0)+, (a1)+
  move.w   (sp)+, d0
  or.w     #0x80, d0
  move.w   d0, GA_REG_COMSTAT0+4
  movem.l  (sp)+, d0/a0-a1
GLOBAL_user:
GLABEL sp_user
  rts

.section .bss
bss_start:
ticks:     .space 2
reporting: .space 2
way:       .space 2
ask_first: .space 4                 /* these two together: ROM_READN's */
ask_count: .space 4
report:                             /* 8 lines of 5 words, shown as A-H */
r_tries:   .space 2                 /* A: goes that failed; the last one's cause and way; sectors read; sector asked for */
r_cause:   .space 2
r_way:     .space 2
r_sectors: .space 2
r_sector:  .space 2
r_counts:  .space 14                /* B: how many of causes 1-5. C: of 6-7; */
r_early:   .space 2                 /*    sectors from before ours; the CDC mode and Word RAM registers */
r_cdcmode: .space 2
r_memmode: .space 2
r_want:    .space 4                 /* D: the header we wanted; the one CDCREAD gave; */
r_got:     .space 4
r_first:   .space 2                 /*    the first failure's cause. */
r_fgot:    .space 4                 /* E: its header, sector and way; */
r_fsector: .space 2
r_fway:    .space 2
r_spare:   .space 2                 /*    vblanks counted so far */
r_drive:   .space 14                /* F, G: the BIOS's drive status (7 words); */
r_copied:  .space 4                 /*    the header that came with the data; */
r_spare2:  .space 2
r_buffer:  .space 10                /* H: the start of the buffer */
buffer:    .space 0x930
bss_end:
