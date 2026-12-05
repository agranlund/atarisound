ROOTDIR 	= ../../
OBJS 		= main.o dspprog.o
CPUFLAGS	= -m68020-60
NAME 		= mp3_dsp3
OPTS 		= -O2

#OPTS += -DDEBUG

include ../Makefile.common

dsp/mp3.p56: dsp/main.asm dsp/mp3.asm dsp/pow43.inc dsp/Makefile
	$(MAKE) -C dsp

dspclean:
	make -C dsp clean

$(OBJDIR)/dspprog.o: dsp/mp3.p56
