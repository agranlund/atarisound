ROOTDIR 	= ../../
OBJS 		= main.o minimp3.o mainA.o
CPUFLAGS	= -m68060

# 22khz, stereo
NAME 		= mp3_cpu
OPTS 		= -DMINIMP3_RATE_SHIFT=1

ifeq ($(variant),hi)
# 44khz, stereo
NAME 		= mp3_cpuh
OPTS 		= -DMINIMP3_RATE_SHIFT=0
else ifeq ($(variant),lo)
# 11khz, mono
NAME 		= mp3_cpul
OPTS 		= -DMINIMP3_RATE_SHIFT=2 -DMINIMP3_MONO
else ifeq ($(variant),)
VARIANTS	= hi
endif

OPTS += -O2
#OPTS += -DDEBUG

include ../Makefile.common
