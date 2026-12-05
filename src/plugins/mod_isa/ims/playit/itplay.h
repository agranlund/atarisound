// OpenCP Module Player
// copyright (c) '94-'98 Niklas Beisert <nbeisert@physik.tu-muenchen.de>
//
// ITPlayer - player for Impulse Tracker 2.xx modules

// modified for c99 and Atari by agranlund 2026

#ifndef __ITPLAY_H_
#define __ITPLAY_H_

#include "binfile.h"
#include "mcp.h"

enum
{
  itpEnvActive=1, itpEnvLooped=2, itpEnvSLooped=4, itpEnvCarry=8, itpEnvFilter=128
};

typedef struct
{
  int len;
  int loops, loope;
  int sloops, sloope;
  int type;
  unsigned short x[26];
  signed char y[28];
} itpenvelope;

typedef struct
{
  char name[32];
  char packed;
  unsigned short handle;
  signed short normnote;
  unsigned char gvl;
  unsigned char vol;
  unsigned char vis;
  unsigned char vid;
  unsigned char vit;
  unsigned char vir;
  unsigned char dfp;
} itpsample;

typedef struct
{
  char name[32];
  char handle;
  unsigned char keytab[120][2];
  int fadeout;
  itpenvelope envs[3];
  unsigned char nna;
  unsigned char dct;
  unsigned char dca;
  unsigned char pps;
  unsigned char ppc;
  unsigned char gbv;
  unsigned char dfp;
  unsigned char rv;
  unsigned char rp;
  unsigned char ifp;
  unsigned char ifr;
  unsigned char mch;
  unsigned char mpr;
  unsigned short midibnk;
} itpinstrument;

typedef struct
{
  char name[32];
  int nchan;
  int ninst;
  int nsampi;
  int nsamp;
  int npat;
  int nord;
  int linearfreq;
  int endord;
  unsigned short *orders;
  unsigned short *patlens;
  unsigned char **patterns;
  itpsample *samples;
  itpinstrument *instruments;
  sampleinfo *sampleinfos;
  int deltapacked;
  int inispeed;
  int initempo;
  int inigvol;
  unsigned char inipan[64];
  unsigned char inivol[64];
  int chsep;
  int linear;
  int oldfx;
  int instmode;
  int geffect;
} itmodule;

int itpLoadModule(itmodule *m, binfile *f);
void itpFreeModule(itmodule *m);
void itpOptimizePatLens(itmodule *m);
int itpLoadSamples(itmodule *m);
int itpPlayModule(itmodule *m, int pchan);
void itpStopModule();
int itpGetPos();
int itpGetRealPos();
void itpSetPos(int ord, int row);
void itpMuteChan(int ch, int m);
void itpGetGlobInfo(int *speed, int *bpm, int *gvol, int *gs);
void itpSetLoop(int s);
int itpGetLoop();

int itpDecompress8(binfile *f, void *dst, int len, char it215);
int itpDecompress16(binfile *f, void *dst, int len, char it215);

// pattern/effect definitions, kept private to avoid clashing with other players
#ifdef ITPLAY_INTERNAL
enum
{
  cmdSpeed=1, cmdJump=2, cmdBreak=3, cmdVolSlide=4, cmdPortaD=5, cmdPortaU=6,
  cmdPortaNote=7, cmdVibrato=8, cmdTremor=9, cmdArpeggio=10, cmdVibVol=11,
  cmdPortaVol=12, cmdChanVol=13, cmdChanVolSlide=14, cmdOffset=15, cmdPanSlide=16,
  cmdRetrigger=17, cmdTremolo=18, cmdSpecial=19, cmdTempo=20, cmdFineVib=21,
  cmdGVolume=22, cmdGVolSlide=23, cmdPanning=24, cmdPanbrello=25, cmdMIDI=26,

  cmdSVibType=3, cmdSTremType=4, cmdSPanbrType=5, cmdSPatDelayTick=6,
  cmdSInstFX=7, cmdSPanning=8, cmdSSurround=9, cmdSOffsetHigh=10,
  cmdSPatLoop=11, cmdSNoteCut=12, cmdSNoteDelay=13, cmdSPatDelayRow=14,
  cmdSSetMIDIMacro=15,

  cmdSIPastCut=0, cmdSIPastOff=1, cmdSIPastFade=2, cmdSINNACut=3,
  cmdSINNACont=4, cmdSINNAOff=5, cmdSINNAFade=6, cmdSIVolEnvOff=7,
  cmdSIVolEnvOn=8, cmdSIPanEnvOff=9, cmdSIPanEnvOn=10, cmdSIPitchEnvOff=11,
  cmdSIPitchEnvOn=12,

  cmdVVolume=1, cmdVFVolSlU=66, cmdVFVolSlD=76, cmdVVolSlU=86,
  cmdVVolSlD=96, cmdVPortaD=106, cmdVPortaU=116, cmdVPanning=129,
  cmdVPortaNote=194, cmdVVibrato=204,

  cmdNNote=1, cmdNNoteFade=121, cmdNNoteCut=254, cmdNNoteOff=255,
  cmdSync=30303,
};

enum
{
  ifxGVSUp=1, ifxGVSDown,
  ifxVSUp=1, ifxVSDown,
  ifxPSUp=1, ifxPSDown, ifxPSToNote,
  ifxPnSRight=1, ifxPnSLeft,
  ifxVXVibrato=1, ifxVXTremor,
  ifxPXVibrato=1, ifxPXArpeggio,
  ifxPnXVibrato=1,
  ifxNXNoteCut=1, ifxNXRetrig, ifxNXDelay,

  ifxVolSlideUp=1, ifxVolSlideDown,
  ifxRowVolSlideUp, ifxRowVolSlideDown,
  ifxPitchSlideUp, ifxPitchSlideDown, ifxPitchSlideToNote,
  ifxRowPitchSlideUp, ifxRowPitchSlideDown,
  ifxPanSlideRight, ifxPanSlideLeft,
  ifxVolVibrato, ifxTremor,
  ifxPitchVibrato, ifxArpeggio,
  ifxNoteCut, ifxRetrig,
  ifxOffset, ifxEnvPos,
  ifxDelay,
  ifxChanVolSlideUp, ifxChanVolSlideDown,
  ifxRowChanVolSlideUp, ifxRowChanVolSlideDown,
  ifxPastCut, ifxPastOff, ifxPastFade,
  ifxVEnvOff, ifxVEnvOn, ifxPEnvOff, ifxPEnvOn, ifxFEnvOff, ifxFEnvOn,
  ifxPanBrello
};
#endif

#endif
