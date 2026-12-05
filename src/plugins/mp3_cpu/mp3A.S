//------------------------------------------------------------------------------
// MP3 plugin
// 2026, anders.granlund
//------------------------------------------------------------------------------
//  This library is free software; you can redistribute it and/or
//  modify it under the terms of the GNU Lesser General Public
//  License as published by the Free Software Foundation; either
//  version 2.1 of the License, or (at your option) any later version.
//
//  This library is distributed in the hope that it will be useful,
//  but WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
//  Lesser General Public License for more details.
//
//  You should have received a copy of the GNU Lesser General Public
//  License along with this library; if not, write to the Free Software
//  Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
//------------------------------------------------------------------------------

//-------------------------------------------------------------------------
//
// Decode context
//
// Private stack, interrupted FPU state preserved, FPCR round-to-nearest.
// gcc preserves fp2-fp7 itself so only fp0-fp1 and control regs are saved,
// and only when the fsave frame is not null.
//
//-------------------------------------------------------------------------
    .global _mp3_timerVec
    .global _mp3_safeCall
    .global _mp3_fpuInfo

    .lcomm  mp3_stack,8192

_mp3_fpuInfo:
    dc.w 0  // fpu: 0 = 68881/68882/68040, 2 = 68060

    // void mp3_timerVec(void)
_mp3_timerVec:
    lea     _mp3_tick,a0
    bra.s   1f

    // void mp3_safeCall(void(*func)(void))
_mp3_safeCall:
    move.l  4(sp),a0                    // a0 = function
1:  move.l  sp,d0
    lea     mp3_stack+8192,sp           // use private stack
    move.l  d0,-(sp)
    fsave   -(sp)                       // save fpu state
    move.w  _mp3_fpuInfo,d0
    move.b  (sp,d0.w),d0
    beq.s   2f
    fmovem.x fp0-fp1,-(sp)
    fmovem.l fpcr/fpsr/fpiar,-(sp)
2:  move.w  d0,-(sp)
    moveq   #0,d0
    fmove.l d0,fpcr
    jsr     (a0)                        // call func
    move.w  (sp)+,d0                    // restore fpu state
    tst.b   d0
    beq.s   3f
    fmovem.l (sp)+,fpcr/fpsr/fpiar
    fmovem.x (sp)+,fp0-fp1
3:  frestore (sp)+
    move.l  (sp),sp
    rts
