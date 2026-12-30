/*
  Boot, sub CPU side (SP). Loads the sub CPU program (SUB.BIN, to 0x10000) and the main CPU's
  program and art (GAME.BIN, to Word RAM), gives Word RAM to the main CPU and starts SUB.BIN.

  The loader is ours. Megadev's works in emulators but failed on Sean's Mega SD (30 December), and couldn't say why.
  This one doesn't mind being given sectors from before the one it asked for, tries different ways of reading until one works,
  and keeps a report of what went wrong at 0xF000, which the main CPU reads for itself and shows (ip.s; docs/dev-setup.md, "If it won't start").
*/

#include <macros.s>
#include <sub/bios.def.h>
#include <sub/sub.macro.s>
#include <sub/memmap.def.h>
#include <sub/gate_arr.def.h>

.section .text

#define STEP GA_REG_COMSTAT0+2       /* for the main CPU to show: see ip.s. 0xA000 + how far we've got, so nobody else's number passes for ours */

.macro SET_STEP n                    /* bit 8 stays: something has failed since we started */
  move.w   STEP, d0
  and.w    #0x100, d0
  or.w     #0xA000 + \n, d0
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

GLABEL sp_init                       /* nothing here may wait: the first loaders waited for the drive, and that may be what hung on the Mega SD */
  move.w   #0xA001, STEP
  lea      bss_start, a0
  move.w   #(bss_end - bss_start) / 2 - 1, d0
1:clr.w    (a0)+
  dbra     d0, 1b
  lea      report, a0
  moveq    #REPORT_WORDS - 1, d0
2:clr.w    (a0)+
  dbra     d0, 2b
  lea      0x5F40, a0                /* the BIOS's jumps for crashes */
  lea      faults(pc), a1
  moveq    #6, d0
3:move.w   #0x4EF9, (a0)+
  move.l   a1, (a0)+
  addq.l   #4, a1
  dbra     d0, 3b
  CLEAR_COMM_REGS
  /* 2M Word RAM mode, owned by us */
  andi.w   #~(GA_MASK_RETURN_2M | GA_MASK_WORDRAM_LAYOUT), GA_REG_MEMMODE
  move.w   #0xA002, STEP
  rts

faults:                              /* 1 address, bus or illegal, then in the BIOS's order. See sub_crt.s */
.rept 7
  bsr.w    fault
.endr
fault:
  move.w   #0x2700, sr
  move.l   (sp)+, d0
  sub.l    #faults, d0
  lsr.w    #2, d0
  lea      r_fault, a0
  move.w   d0, (a0)+
  move.l   (sp)+, (a0)+              /* six words of what the CPU left on the stack */
  move.l   (sp)+, (a0)+
  move.l   (sp)+, (a0)+
  or.w     #0x100, STEP
1:bra      1b

start_drive:                         /* the BIOS has already done this to boot us, so only when a read has failed. Gives up after 8 seconds */
  addq.w   #1, r_starts
  lea      drv_init_tracklist(pc), a0
  BIOSCALL #BIOS_DRV_INIT
  move.w   ticks, d6
1:BIOSCALL #BIOS_CDB_STAT
  move.w   (CDSTAT).w, r_started     /* 0xxx: ready */
  move.b   (CDSTAT).w, d0
  andi.b   #0xF0, d0
  beq      2f
  move.w   ticks, d0
  sub.w    d6, d0
  cmp.w    #400, d0
  bcs      1b
2:rts

drv_init_tracklist:
  .byte 1, 0xFF
.align 2

GLABEL sp_main
  SET_STEP 3
  bsr      find_root
  SET_STEP 4
  lea      name_sub(pc), a2
  lea      0x10000, a3
  bsr      load
  SET_STEP 5
  WAIT_2M
  lea      name_game(pc), a2
  lea      0x80000, a3
  bsr      load
  SET_STEP 6
  move.w   #0x4C44, GA_REG_COMSTAT0 /* "LD": loaded */
  /* Word RAM to the main CPU. On the Mega SD setting the bit once did nothing, so keep at it, in different ways,
     until the main CPU says it has copied its program. If it took more than one go, say so (bit 8) */
  move.w   GA_REG_MEMMODE, r_before
  move.w   ticks, d6
1:btst     #0, GA_REG_MEMMODE+1
  bne      6f
  addq.w   #1, r_gives
  move.w   ticks, d0
  sub.w    d6, d0
  lsr.w    #5, d0                   /* about two thirds of a second each */
  and.w    #3, d0
  move.w   d0, r_giveway
  beq      2f
  subq.w   #1, d0
  beq      3f
  subq.w   #1, d0
  beq      4f
  bset     #2, GA_REG_MEMMODE+1     /* 3: into 1M mode and back */
  bset     #0, GA_REG_MEMMODE+1
  nop
  bclr     #2, GA_REG_MEMMODE+1
2:bset     #0, GA_REG_MEMMODE+1     /* 0: the usual way */
  bra      5f
3:move.w   #1, GA_REG_MEMMODE       /* 1: the whole register */
  bra      5f
4:bclr     #0, GA_REG_MEMMODE+1     /* 2: off, then on */
  bset     #0, GA_REG_MEMMODE+1
5:move.w   GA_REG_MEMMODE, r_after
  cmp.w    #1, r_gives
  bne      7f
  move.w   r_after, r_after1
  bra      6f
7:or.w     #0x100, STEP
6:cmp.w    #0x4F4B, GA_REG_COMCMD0  /* "OK" */
  bne      1b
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
  tst.w    r_starts                 /* the first thing to try is starting the drive, and the same way again */
  beq      2f
  move.w   way, d0
  addq.w   #1, d0
  and.w    #7, d0
  move.w   d0, way
  bne      1f
2:movem.l  d2-d3/a2-a3, -(sp)       /* or tried them all: start it again */
  bsr      start_drive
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
  or.w     #0x100, STEP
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

GLABEL sp_int2                      /* every vblank, from the BIOS */
  addq.w   #1, ticks
GLABEL sp_user
  rts

.section .bss
bss_start:
way:       .space 2
ask_first: .space 4                 /* these two together: ROM_READN's */
ask_count: .space 4
buffer:    .space 0x930
bss_end:

/* the report: seven words a line, shown as F-M by ip.s, which reads them straight from here */
.set at, 0xF000
.macro R name words
  .set \name, at
  .set at, at + 2 * \words
.endm
.set report, at
  R r_fault, 1                      /* F: which crash (1-7), and what it left on the stack */
  R r_frame, 6
  R r_tries, 1                      /* G: goes that failed; the last one's cause and way; sectors read; sector asked for; */
  R r_cause, 1
  R r_way, 1
  R r_sectors, 1
  R r_sector, 1
  R ticks, 1                        /*    vblanks counted; times we've started the drive */
  R r_starts, 1
  R r_counts, 7                     /* H: how many of causes 1-7 */
  R r_early, 1                      /* I: sectors from before ours; the CDC mode and Word RAM registers; */
  R r_cdcmode, 1
  R r_memmode, 1
  R r_want, 2                       /*    the header we wanted, and the one CDCREAD gave */
  R r_got, 2
  R r_first, 1                      /* J: the first failure's cause, header, sector and way; */
  R r_fgot, 2
  R r_fsector, 1
  R r_fway, 1
  R r_spare, 1                      /*    vblanks at the last failure; the drive's status after we last started it */
  R r_started, 1
  R r_drive, 7                      /* K: the BIOS's drive status at the last failure */
  R r_copied, 2                     /* L: the header that came with the data, and the start of the buffer */
  R r_buffer, 5
  R r_gives, 1                      /* M: giving Word RAM to the main CPU: goes, the last one's way; our side of the register */
  R r_giveway, 1                    /*    before, after the first go, and after the last */
  R r_before, 1
  R r_after1, 1
  R r_after, 1
  R r_spare2, 2
.set REPORT_WORDS, 56
