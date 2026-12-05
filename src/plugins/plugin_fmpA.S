//-------------------------------------------------------------------------------------
// FalcAMP startup / glue
//
// FalcAMP is PureC and using cdecl calling convention when talking to plugin
// all calls to use are in usermode.
//-------------------------------------------------------------------------------------
#ifdef PLUGIN_FMP

#include "conf.h"

    .text

    .global fmp_header
    .global _fmp_Fopen
    .global _fmp_Fclose
    .global _fmp_Fread

fmp_header:
    clr.w   -(sp)                       // Pterm0
    trap    #1
    dc.l    PLG_ID
    dc.w    PLG_VERSION
    dc.l    fmp_asm_file_info           //  0
    dc.l    fmp_asm_open_file           //  1
    dc.l    fmp_asm_close_file          //  2
    dc.l    fmp_asm_install_player      //  3
    dc.l    fmp_asm_remove_player       //  4
    dc.l    fmp_asm_check               //  5
    dc.l    fmp_asm_start_replay        //  6
    dc.l    fmp_asm_stop_replay         //  7
    dc.l    fmp_asm_pause_replay        //  8
    dc.l    fmp_asm_fast_forward        //  9
    dc.l    fmp_asm_seek_file           // 10
    dc.l    fmp_asm_kernel              // 11
    dc.l    fmp_asm_time                // 12
    dc.l    fmp_asm_position            // 13
    dc.l    fmp_asm_setup               // 14
    dc.l    _fmp_PluginInfo             // 15


//-------------------------------------------------------------------------------------
// Falcamp -> plugin
//-------------------------------------------------------------------------------------

// file_info(char* name, FILEINFO* info, void* tmp, short full)
fmp_asm_file_info:
    bsr     plg_super_enter
    move.w  20(sp),d0
    ext.l   d0
    move.l  d0,-(sp)
    move.l  20(sp),-(sp)                // tmp
    move.l  20(sp),-(sp)                // info
    move.l  20(sp),-(sp)                // name
    jsr     _fmp_FileInfo
    lea.l   16(sp),sp
    bsr     plg_super_leave
    rts

// open_file(char* name, FILEINFO* info, void* tmp)
fmp_asm_open_file:
    bsr     plg_super_enter
    move.l  16(sp),-(sp)                // tmp
    move.l  16(sp),-(sp)                // info
    move.l  16(sp),-(sp)                // name
    jsr     _fmp_FileOpen
    lea.l   12(sp),sp
    bsr     plg_super_leave
    rts

fmp_asm_close_file:
    bsr     plg_super_enter
    jsr     _fmp_FileClose
    bsr     plg_super_leave
    rts

fmp_asm_install_player:
    bsr     plg_super_enter
    jsr     _fmp_Install
    bsr     plg_super_leave
    rts

fmp_asm_check:
    bsr     plg_super_enter
    jsr     _fmp_Check
    bsr     plg_super_leave
    rts

fmp_asm_remove_player:
    bsr     plg_super_enter
    jsr     _fmp_Remove
    bsr     plg_super_leave
    rts

// start_replay(short subsong)
fmp_asm_start_replay:
    bsr     plg_super_enter
    move.w  8(sp),d0
    ext.l   d0
    move.l  d0,-(sp)
    jsr     _fmp_Play
    addq.l  #4,sp
    bsr     plg_super_leave
    rts

fmp_asm_stop_replay:
    bsr     plg_super_enter
    jsr     _fmp_Stop
    bsr     plg_super_leave
    rts

fmp_asm_pause_replay:
    bsr     plg_super_enter
    jsr     _fmp_Pause
    bsr     plg_super_leave
    rts

fmp_asm_fast_forward:
    bsr     plg_super_enter
    jsr     _fmp_FastFwd
    bsr     plg_super_leave
    rts

// seek_file(long pos, long range)
fmp_asm_seek_file:
    bsr     plg_super_enter
    move.l  12(sp),-(sp)                // range
    move.l  12(sp),-(sp)                // pos
    jsr     _fmp_Seek
    addq.l  #8,sp
    bsr     plg_super_leave
    rts

fmp_asm_kernel:
    bsr     plg_super_enter
    jsr     _fmp_Status
    bsr     plg_super_leave
    move.l  d0,-(sp)
    move.l  d0,-(sp)
    jsr     _fmp_Work
    addq.l  #4,sp
    move.l  (sp)+,d0
    rts

fmp_asm_time:
    bsr     plg_super_enter
    jsr     _fmp_Time
    bsr     plg_super_leave
    rts

// position(long range)
fmp_asm_position:
    bsr     plg_super_enter
    move.l  8(sp),-(sp)
    jsr     _fmp_Pos
    addq.l  #4,sp
    bsr     plg_super_leave
    rts

// setup(short code, long a, long b)
fmp_asm_setup:
    lea.l   fmp_started(pc),a0          // flush cache on first call
    tst.w   (a0)                        // because FalcAMP does not flush after relocating
    bne.b   2f
    move.w  #1,(a0)
    movem.l d2/a2,-(sp)
    pea     fmp_flush_cache(pc)
    move.w  #0x26,-(sp)                 // Supexec
    trap    #14
    addq.l  #6,sp
    movem.l (sp)+,d2/a2
2:  cmp.w   #0x5049,4(sp)               // 'PI': FalcAMP service functions, unused
    bne.b   1f
    moveq.l #0,d0
    rts
1:  bsr     plg_super_enter
    move.l  14(sp),-(sp)                // b
    move.l  14(sp),-(sp)                // a
    move.w  16(sp),d0                   // code
    ext.l   d0
    move.l  d0,-(sp)
    jsr     _fmp_Setup
    lea.l   12(sp),sp
    bsr     plg_super_leave
    rts

fmp_started:
    dc.w    0

fmp_flush_cache:
    moveq.l #0,d0
    move.l  0x5a0.w,d1
    beq.b   2f
    move.l  d1,a0
1:  move.l  (a0),d1
    beq.b   2f
    addq.l  #8,a0
    cmp.l   #0x5f435055,d1              // '_CPU'
    bne.b   1b
    move.l  -4(a0),d0
2:  cmp.l   #40,d0
    bcs.b   3f
    nop                                 // 68040-60
    dc.w    0xf4f8                      // cpusha bc
    nop
    rts
3:  cmp.l   #20,d0
    bcs.b   4f
    nop                                 // 68020-30
    dc.w    0x4e7a,0x1002               // movec cacr,d1: 020/030 data cache is write-through
    or.w    #0x0808,d1                  // clear data and instruction caches
    nop
    dc.w    0x4e7b,0x1002               // movec d1,cacr
    nop
4:  rts


//-------------------------------------------------------------------------------------
// not calling the FalcAMP file services because they manipulate fixed
// undocumented addresses in TOS4 specifically
//-------------------------------------------------------------------------------------

// int32 fmp_Fopen(const char* name, int32 mode)
_fmp_Fopen:
    movem.l d2/a2,-(sp)
    move.w  18(sp),-(sp)              // mode.w
    move.l  14(sp),-(sp)              // name
    move.w  #0x3d,-(sp)               // Fopen
    trap    #1
    addq.l  #8,sp
    movem.l (sp)+,d2/a2
    rts

// int32 fmp_Fclose(int32 handle)
_fmp_Fclose:
    movem.l d2/a2,-(sp)
    move.w  14(sp),-(sp)              // handle.w
    move.w  #0x3e,-(sp)               // Fclose
    trap    #1
    addq.l  #4,sp
    movem.l (sp)+,d2/a2
    rts

// int32 fmp_Fread(int32 handle, int32 count, void* buf)
_fmp_Fread:
    movem.l d2/a2,-(sp)
    move.l  20(sp),-(sp)              // buf
    move.l  20(sp),-(sp)              // count
    move.w  22(sp),-(sp)              // handle.w
    move.w  #0x3f,-(sp)               // Fread
    trap    #1
    lea.l   12(sp),sp
    movem.l (sp)+,d2/a2
    rts

#endif //PLUGIN_FMP
