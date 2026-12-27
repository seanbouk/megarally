| Example kernel: d0 = sum of d1 words starting at a0. Shows the harness calling convention.
| Run: echo "0 4 | 0x2000 @2000=0001000200030004" | ~/ascent-harness/bin/m68kcall harness/build/example.bin harness/build/example.sym sum
    .text
    .globl sum
sum:
    moveq   #0, %d0
    subq.w  #1, %d1
1:  add.w   (%a0)+, %d0
    dbra    %d1, 1b
    rts
