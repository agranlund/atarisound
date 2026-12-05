    .global _mp3_dspProg
    .global _mp3_dspProgEnd

    .data
    .even
_mp3_dspProg:
    .incbin "dsp/mp3.p56"
_mp3_dspProgEnd:
    .even
