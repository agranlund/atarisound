;*****************************************************************************
;
; mp3_dsp3 - MPEG-1 layer III for DSP56303
; using DelfMPEG decoder by Michael Henke (mp3.asm)
;
; simple dsp<->cpu protocol using polled HI08:
;
;   CMD_INIT    freq_idx                    reset decoder + ring (0=44.1k 1=48k 2=32k)
;   CMD_DECODE  flags count data[count]     flags: bit0-1 modext, bit2 mono
;                                           data: side info + main_data, 3 bytes/word
;   CMD_PAUSE
;   CMD_RESUME
;   CMD_VOLUME  vol                         fraction, $7fffff = unity
;
; hostflag signalling:
;
;   HF2 = ready for CMD_DECODE
;   HF3 = output ringbuf empty
;
;*****************************************************************************
	include	'dsp56303.inc'

CMD_INIT	equ	1
CMD_DECODE	equ	2
CMD_PAUSE	equ	3
CMD_RESUME	equ	4
CMD_VOLUME	equ	5

; decoder memory
MP3_X_INT	equ	$0000
MP3_X_EXT	equ	$0800
MP3_Y_INT	equ	$0000
MP3_Y_EXT	equ	$0800
MP3_L_EXT	equ	$4000

HIST		equ	$4100			;l: previous input frame, followed by decoder output
OUTBUF		equ	HIST+1
RING		equ	$8000			;l: stereo output ringbuf
RING_N		equ	16384
RING_FRAME	equ	1600			;max output frames per mp3 frame (1152*44.1/32 + 1)

RS_F48		equ	$0B51DA			;48000/44100 fraction, 23 bit
RS_F32		equ	$5CE13C			;32000/44100 fraction, 23 bit

;--------------------------------------------------------------
; vectors
;--------------------------------------------------------------
	org	p:$0
	jmp	start

	org	p:$30
	jsr	int_essi			;essi0 rx data
	jsr	int_essi			;essi0 rx data with exception

;--------------------------------------------------------------
; decoder
;--------------------------------------------------------------
	org	p:M_START
	include	'mp3.asm'

ring_rp		equ	main_yvars+0
ring_wp		equ	main_yvars+1
paused		equ	main_yvars+2
vol		    equ	main_yvars+3
isr_right	equ	main_yvars+4
isr_b0		equ	main_yvars+5
isr_b1		equ	main_yvars+6
isr_b2		equ	main_yvars+7
isr_x0		equ	main_yvars+8
isr_r0		equ	main_yvars+9
isr_m0		equ	main_yvars+10
rs_f		equ	main_yvars+11
rs_stepf	equ	main_yvars+12
rs_stepi	equ	main_yvars+13
rs_pos		equ	main_yvars+14
dec_flags	equ	main_yvars+15

;--------------------------------------------------------------
; main
;--------------------------------------------------------------
	org	p:
start
	ori	    #$03,mr
	bclr	#M_HCIE,x:<<M_HCR
	bclr	#M_HF2,x:<<M_HCR
	bset	#M_HF3,x:<<M_HCR
	andi	#$b3,mr				;no DM, no scaling
	move	#>$ffff,m0
	move	#>$ffff,m1
	move	#>$ffff,m2
	move	#>$ffff,m3
	move	#>$ffff,m4
	move	#>$ffff,m5
	move	#>$ffff,m6
	move	#>$ffff,m7

	clr	a
	move	a,y:paused
	move	a,y:isr_right
	move	#>RING,x0
	move	x0,y:ring_rp
	move	x0,y:ring_wp
	move	#>$7fffff,x0
	move	x0,y:vol
	move	#0,y1
	jsr	    do_init

	bclr	#M_S0L0,x:<<M_IPRP
	bset	#M_S0L1,x:<<M_IPRP
	bset	#M_SSRIE,x:M_CRB0
	andi	#$fc,mr

main_loop
	move	y:ring_rp,a
	move	y:ring_wp,x0
	sub	    x0,a
	move	#>1,x0
	sub	    x0,a
	move	#>RING_N-1,x0
	and	    x0,a
	move	a1,a
	move	#>RING_FRAME,x0
	cmp	    x0,a
	jlt	    _full
	bset	#M_HF2,x:<<M_HCR
	jmp	    _poll
_full
	bclr	#M_HF2,x:<<M_HCR
_poll
	jclr	#M_HRDF,x:<<M_HSR,main_loop
	bclr	#M_HF2,x:<<M_HCR
	movep	x:<<M_HRX,a
	move	#>CMD_DECODE,x0
	cmp	    x0,a
	jeq	    cmd_decode
	move	#>CMD_INIT,x0
	cmp	    x0,a
	jeq	    cmd_init
	move	#>CMD_PAUSE,x0
	cmp	    x0,a
	jeq	    cmd_pause
	move	#>CMD_RESUME,x0
	cmp	    x0,a
	jeq	    cmd_resume
	move	#>CMD_VOLUME,x0
	cmp	    x0,a
	jeq	    cmd_volume
	jmp	    main_loop

cmd_init
	jsr	    rd_word
	move	a1,y1
	jsr	    do_init
	jmp	    main_loop

cmd_pause
	move	#>1,x0
	move	x0,y:paused
	jmp	    main_loop

cmd_resume
	clr	a
	move	a,y:paused
	jmp	    main_loop

cmd_volume
	jsr	    rd_word
	move	a1,y:vol
	jmp	    main_loop

cmd_decode
	jsr	    rd_word
	move	a1,y:dec_flags
	jsr	    rd_word
	move	#>inbuf,r0
	tst	a
	jeq	    _rxdone
	move	a1,x0
	do	    x0,_rxdone
	jclr	#M_HRDF,x:<<M_HSR,*
	movep	x:<<M_HRX,x:(r0)+
	nop
_rxdone
	move	y:dec_flags,a
	move	#>3,x0
	and	    x0,a
	move	a1,y1				;modext
	move	y:dec_flags,a
	move	#>4,x0
	and	    x0,a
	move	a1,x1				;mono
	move	#>OUTBUF,x0
	jsr	    mp3_decode

	jclr	#2,y:dec_flags,_stereo
	move	#>OUTBUF,r0
	do      #1152,_stereo
	move	x:(r0),x0
	move	x0,y:(r0)+
_stereo
	jsr	    resample
	jmp	    main_loop

rd_word
	jclr	#M_HRDF,x:<<M_HSR,*
	movep	x:<<M_HRX,a
	rts

;--------------------------------------------------------------
; y1 = freq_idx
;--------------------------------------------------------------
do_init
	ori	    #$03,mr
	move	y:ring_rp,x0
	move	x0,y:ring_wp
	andi	#$fc,mr
	bset	#M_HF3,x:<<M_HCR

	tfr	    y1,a
	move	#>1,x0
	clr	    b
	tst	    a
	jeq	    _set
	cmp	    x0,a
	jne	    _f32
	move	#>RS_F48,b
	jmp	    _set
_f32
	move	#0,x0
	move	#>RS_F32,b
_set
	move	x0,y:rs_stepi
	move	b1,y:rs_stepf
	clr	    a
	move	a,y:rs_f
	move	a,x:HIST
	move	a,y:HIST
	move	#>HIST,x0
	move	x0,y:rs_pos
	jsr	    mp3_init
	rts

;--------------------------------------------------------------
; resample HIST..HIST+1152 -> ringbuf
; linear interpolation + volume
; output = h[i]*(1-f) + h[i+1]*f
;--------------------------------------------------------------
resample
	move	y:rs_pos,r0
	move	y:ring_wp,r4
	move	#>RING_N-1,m4
	move	y:rs_stepi,n0
_loop
	move	y:rs_f,a
	move	a1,y1
	move	#>$7fffff,b
	sub	    y1,b
	move	b1,y0
	lua	    (r0)+,r2
	move	x:(r0),x0
	move	x:(r2),x1
	mpy	    x0,y0,a
	mac	    x1,y1,a
	move	y:(r0),x0
	move	y:(r2),x1
	mpy	    x0,y0,b
	mac	    x1,y1,b
	move	a,x0
	move	b,x1
	move	y:vol,y0
	mpyr	x0,y0,a
	mpyr	x1,y0,b
	move	ab,l:(r4)+
	move	y:rs_f,a
	move	y:rs_stepf,x0
	add	    x0,a
	move	(r0)+n0
	jclr	#23,a1,_nc
	bclr	#23,a1
	move	(r0)+
_nc
	move	a1,y:rs_f
	move	r0,a
	move	#>HIST+1152,x0
	cmp	    x0,a
	jlt	    _loop

	move	#>1152,x0
	sub	    x0,a
	move	a1,y:rs_pos
	move	l:HIST+1152,x
	move	x,l:HIST
	move	r4,y:ring_wp
	bclr	#M_HF3,x:<<M_HCR
	move	#>$ffff,m4
	rts

;--------------------------------------------------------------
; essi0 rx interrupt
;
; left slot  : pull frame from ringbuf
; right slot : sends the stashed right sample
; outputs 0 when paused or empty.
;--------------------------------------------------------------
int_essi
	move	b0,y:isr_b0
	move	b1,y:isr_b1
	move	b2,y:isr_b2
	move	x:M_SSISR0,b
	move	x:M_RX0,b0
	jset	#M_RFS,b1,_right
	move	x0,y:isr_x0
	move	r0,y:isr_r0
	move	m0,y:isr_m0
	move	#>RING_N-1,m0
	clr	    b
	jset	#0,y:paused,_out
	move	y:ring_rp,r0
	move	y:ring_wp,x0
	move	r0,b
	cmp	    x0,b
	jne	    _play
	bset	#M_HF3,x:<<M_HCR
	clr	    b
	jmp	    _out
_play
	move	l:(r0)+,b
	move	r0,y:ring_rp
_out
	move	b1,x:M_TX00
	move	b0,y:isr_right
	move	y:isr_m0,m0
	move	y:isr_r0,r0
	move	y:isr_x0,x0
	jmp	    _done
_right
	move	y:isr_right,b1
	move	b1,x:M_TX00
_done
	move	y:isr_b2,b2
	move	y:isr_b1,b1
	move	y:isr_b0,b0
	rti

main_p_end
