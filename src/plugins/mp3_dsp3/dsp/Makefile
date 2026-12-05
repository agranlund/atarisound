DSPTOOLS = ../../../../../raven/sw/dsp/bin

all: mp3.p56

mp3.p56: main.asm mp3.asm pow43.inc dsp56303.inc
	$(DSPTOOLS)/asm56000 -A -Bmp3.cld -Lmp3.lst main.asm
	$(DSPTOOLS)/cldlod mp3.cld > mp3.lod
	$(DSPTOOLS)/lod2p56 mp3.lod mp3.p56

clean:
	rm -f mp3.cld mp3.lst mp3.lod mp3.p56

.PHONY: all clean
