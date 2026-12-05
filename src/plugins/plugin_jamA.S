//-------------------------------------------------------------------------------------
// Jam startup / glue
//
// All jam->plugin calls are made through Supexec
// d0-a6 are saved by it before calling us
//-------------------------------------------------------------------------------------

#ifdef PLUGIN_JAM

    .text

jam_entry:
    movem.l d2-d7/a2-a6,-(sp)
    lea.l   jam_started(pc),a2
    tst.w   (a2)
    bne.s   jam_handler
    move.w  #1,(a2)

    // flush cache because Jam does not after relocating
    moveq.l #0,d2
    move.l  0x5a0.w,d3
    beq.s   2f
    move.l  d3,a2
1:  move.l  (a2),d3
    beq.s   2f
    addq.l  #8,a2
    cmp.l   #0x5f435055,d3              // '_CPU'
    bne.s   1b
    move.l  -4(a2),d2
2:  cmp.l   #40,d2
    bcs.s   3f
    nop                                 // 68040-60
    dc.w    0xf4f8                      // cpusha bc
    nop
    bra.s   5f
3:  cmp.l   #20,d2
    bcs.s   5f
    nop                                 // 68020-30
    dc.w    0x4e7a,0x3002               // movec cacr,d3: 020/030 data cache is write-through
    or.w    #0x0808,d3                  // clear data and instruction caches
    nop
    dc.w    0x4e7b,0x3002               // movec d3,cacr
    nop

    // clear bss because Jam does not
5:  lea.l   __bss_start,a2
    lea.l   _end,a3
6:  cmp.l   a3,a2
    bcc.s   jam_handler
    clr.b   (a2)+
    bra.s   6b

jam_handler:
    move.l  a1,-(sp)                    // data2
    move.l  a0,-(sp)                    // data1
    move.l  d0,-(sp)                    // param
    move.l  d1,-(sp)                    // msg
    jsr     _jam_Message
    lea.l   16(sp),sp
    move.l  d0,a0
    movem.l (sp)+,d2-d7/a2-a6
    rts

jam_started:
    dc.w    0

#endif //PLUGIN_JAM
