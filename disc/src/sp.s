/*
  Boot, sub CPU side (SP). Loads the sub CPU program (SUB.BIN, to 0x10000) and the main CPU's
  program and art (GAME.BIN, to Word RAM), gives Word RAM to the main CPU and starts SUB.BIN.
  The file loader is Megadev's cdrom.s; it runs from INT2.
*/

#include <macros.s>
#include <sub/bios.def.h>
#include <sub/sub.macro.s>
#include <sub/memmap.def.h>
#include <sub/gate_arr.def.h>
#include <sub/cdrom.def.h>
#include <sub/cdrom.macro.s>

.section .text

#define STEP GA_REG_COMSTAT0+2       /* for the main CPU to show: see ip.s */

GLABEL sp_init
  lea      drv_init_tracklist, a0
  BIOSCALL #BIOS_DRV_INIT
1:BIOSCALL #BIOS_CDB_STAT
  andi.b   #0xF0, (CDSTAT).w
  bne      1b
  CLEAR_COMM_REGS
  /* 2M Word RAM mode, owned by us */
  andi.w   #~(GA_MASK_RETURN_2M | GA_MASK_WORDRAM_LAYOUT), GA_REG_MEMMODE
  INIT_ACC_LOOP
  rts

drv_init_tracklist:
  .byte 1, 0xFF
.align 2

GLABEL sp_main
  move.w   #1, STEP
1:move.w   #CDROM_LOAD_FILE_LIST, access_op
2:jsr      WAITVSYNC
  jbsr     check_status
  bcs      2b
  cmp.w    #CDROM_RESULT_OK, d0
  beq      3f
  or.w     #8, STEP
  bra      1b
3:move.w   #2, STEP
  lea      name_sub, a0
  lea      0x10000, a1
  bsr      load
  move.w   #3, STEP
  WAIT_2M
  lea      name_game, a0
  lea      0x80000, a1
  bsr      load
  move.w   #4, STEP
  bset     #0, GA_REG_MEMMODE+1     /* Word RAM to the main CPU */
  move.w   #0x4C44, GA_REG_COMSTAT0 /* "LD": loaded */
  jmp      0x10000

load:                               /* a0 = name, a1 = destination; tries until it works */
  movem.l  a0-a1, -(sp)
  jbsr     load_file_sub
  movem.l  (sp)+, a0-a1
  cmp.w    #CDROM_RESULT_OK, d0
  beq      1f
  or.w     #8, STEP
  bra      load
1:
  rts

name_sub:  .asciz "SUB.BIN;1"
name_game: .asciz "GAME.BIN;1"
.align 2

GLABEL sp_int2
  movem.l  d0-d7/a0-a6, -(sp)
  jbsr     access_step
  movem.l  (sp)+, d0-d7/a0-a6
GLABEL sp_user
  rts

access_step:
  PROCESS_ACC_LOOP

#include <sub/cdrom.s>
