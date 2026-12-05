// OpenCP Module Player
// copyright (c) '94-'98 Niklas Beisert <nbeisert@physik.tu-muenchen.de>
//
// ITPlayer - player for Impulse Tracker 2.xx modules
//
// revision history: (please note changes here)
//  -nb980510   Niklas Beisert <nbeisert@physik.tu-muenchen.de>
//    -first release
//  -kb980717   Tammo Hinrichs <kb@nwn.de>
//    -fixed many many uncountable small replay bugs
//    -strange division by zero on song start fixed (occurred when
//     the player irq/timer routine started before it was supposed
//     to do so)
//    -vastly improved channel allocation (uncontrollably vanishing
//     channels should belong to the past)
//    -implemented filter handling (not used tho, as the wavetable
//     system isn't able to handle them, so it's only for playing
//     filtered ITs right (pitch envelopes dont get messed up anymore))
//    -implemented exit on song loop function
//    -added many many various structures, data types, variables and
//     functions for the player's display
//    -again fixed even more uncountable replay bugs
//    -finally implemented Amiga frequency table on heavy public
//     demand
//    -rewritten envelope handling
//    -fixed replay bugs again (thx to maxx)
//  -kbwhenever Tammo Hinrichs <opencp@gmx.net>
//    -now plays correctly when first order pos contains "+++"
//    -vibrato tables fixed (were backwards according to some people)
//    -too fast note retrigs fixed
//  -ryg990426  Fabian Giesen  <fabian@jdcs.su.nw.schule.de>
//    -bla. again applied some SIMPLE bugfix from kb. this sucks :)
//  -kb990606 Tammo Hinrichs <opencp@gmx.net>
//    -bugfixed instrument filter settings
//    -added filter calls to the mcp

// modified for c99 and Atari by agranlund 2026
//  - midi macros (Zxx) ignored
//  - display-only stuff removed

#include <stdlib.h>
#include <string.h>
#include "mcp.h"
#define ITPLAY_INTERNAL
#include "itplay.h"
#include "imsrtns.h"

typedef struct logchan_t logchan;

typedef struct
{
  int no;
  int lch;
  logchan *lchp;
  const itpsample *smp;
  const itpinstrument *inst;
  int note;
  int newsamp;
  int newpos;
  int vol;
  int fvol;
  int pan;
  int fpan;
  int cutoff;
  int fcutoff;
  int reso;
  int srnd;
  int pitch;
  int fpitch;
  int fadeval;
  int fadespd;
  int notefade;
  int notecut;
  int noteoff;
  int dead;
  int looptype;
  int volenv;
  int panenv;
  int pitchenv;
  int filterenv;
  int penvtype;
  int panenvpos;
  int volenvpos;
  int pitchenvpos;
  int filterenvpos;
  int noteoffset;
  int avibpos;
  int avibdep;
} physchan;

struct logchan_t
{
  physchan *pch;
  physchan newchan;
  int lastins;
  int curnote;
  int lastnote;
  int cvol;
  int vol;
  int fvol;
  int cpan;
  int pan;
  int fpan;
  int srnd;
  int pitch;
  int fpitch;
  int dpitch;
  int cutoff;
  int fcutoff;
  int reso;
  int mute;
  int disabled;
  int vcmd;
  int command;
  int specialcmd;
  int specialdata;
  int volslide;
  int cvolslide;
  int panslide;
  int gvolslide;
  int vibspd;
  int vibdep;
  int vibtype;
  int vibpos;
  int tremspd;
  int tremdep;
  int tremtype;
  int trempos;
  int panbrspd;
  int panbrdep;
  int panbrtype;
  int panbrpos;
  int panbrrnd;
  int arpeggio1;
  int arpeggio2;
  int offset;
  int porta;
  int portanote;
  int vvolslide;
  int retrigpos;
  int retrigspd;
  int retrigvol;
  int tremoroff;
  int tremorlen;
  int tremorpos;
  int patloopstart;
  int patloopcount;
  int nna;
  int realnote;
  int basenote;
  unsigned char delayed[8];
  int tempo;
  int sfznum;
  unsigned char fnotehit;
  unsigned char fvolslide;
  unsigned char fpitchslide;
  unsigned char fpanslide;
  unsigned char fvolfx;
  unsigned char fpitchfx;
  unsigned char fnotefx;
  unsigned char fx;
};

enum
{
  quePos, queSync, queTempo, queSpeed, queGVol,
};

static int pitchhigh;
static int pitchlow;
static int randseed;
static int gotoord;
static int gotorow;
static int manualgoto;
static int patdelayrow;
static int patdelaytick;
static unsigned char *patptr;
static int linear;
static int oldfx;
static int instmode;
static int geffect;
static int chsep;
static int speed;
static int tempo;
static int gvol;
static int gvolslide;
static int curtick;
static int currow;
static int curord;
static int endord;
static int nord;
static int nchan;
static int npchan;
static int ninst;
static int nsamp;
static int nsampi;
static int noloop;
static int looped;
static logchan *channels;
static physchan *pchannels;
static const itpinstrument *instruments;
static const itpsample *samples;
static const sampleinfo *sampleinfos;
static const unsigned short *orders;
static unsigned char **patterns;
static const unsigned short *patlens;

static int (*que)[4];
static int querpos;
static int quewpos;
static int quelen;
static int proctime;
static int realpos;
static int realtempo;
static int realspeed;
static int realgvol;

static const signed char sintab[256]=
{
    0,  2,  3,  5,  6,  8,  9, 11, 12, 14, 16, 17, 19, 20, 22, 23,
   24, 26, 27, 29, 30, 32, 33, 34, 36, 37, 38, 39, 41, 42, 43, 44,
   45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 56, 57, 58, 59,
   59, 60, 60, 61, 61, 62, 62, 62, 63, 63, 63, 64, 64, 64, 64, 64,
   64, 64, 64, 64, 64, 64, 63, 63, 63, 62, 62, 62, 61, 61, 60, 60,
   59, 59, 58, 57, 56, 56, 55, 54, 53, 52, 51, 50, 49, 48, 47, 46,
   45, 44, 43, 42, 41, 39, 38, 37, 36, 34, 33, 32, 30, 29, 27, 26,
   24, 23, 22, 20, 19, 17, 16, 14, 12, 11,  9,  8,  6,  5,  3,  2,
    0, -2, -3, -5, -6, -8, -9,-11,-12,-14,-16,-17,-19,-20,-22,-23,
  -24,-26,-27,-29,-30,-32,-33,-34,-36,-37,-38,-39,-41,-42,-43,-44,
  -45,-46,-47,-48,-49,-50,-51,-52,-53,-54,-55,-56,-56,-57,-58,-59,
  -59,-60,-60,-61,-61,-62,-62,-62,-63,-63,-63,-64,-64,-64,-64,-64,
  -64,-64,-64,-64,-64,-64,-63,-63,-63,-62,-62,-62,-61,-61,-60,-60,
  -59,-59,-58,-57,-56,-56,-55,-54,-53,-52,-51,-50,-49,-48,-47,-46,
  -45,-44,-43,-42,-41,-39,-38,-37,-36,-34,-33,-32,-30,-29,-27,-26,
  -24,-23,-22,-20,-19,-17,-16,-14,-12,-11, -9, -8, -6, -5, -3, -2,
};

static const unsigned short arpnotetab[]={32768,30929,29193,27554,
                                          26008,24548,23170,21870,
                                          20643,19484,18390,17358,
                                          16384,15464,14596,13777};

static void dovibrato(logchan *c);
static void dotremolo(logchan *c);
static void dopanbrello(logchan *c);
static void dodelay(logchan *c);

static inline long imuldiv(long a, long b, long c)
{
  return (long)(((long long)a*b)/c);
}

static int itrandom()
{
  randseed=randseed*0x15A4E35+1;
  return (randseed>>16)&32767;
}

static int range64(int v)
{
  return (v<0)?0:(v>64)?64:v;
}

static int range128(int v)
{
  return (v<0)?0:(v>128)?128:v;
}

static int rangepitch(int p)
{
  return (p<pitchhigh)?pitchhigh:(p>pitchlow)?pitchlow:p;
}

static int rowslide(int data)
{
  if ((data&0x0F)==0x0F)
    return data>>4;
  else
  if ((data&0xF0)==0xF0)
    return -(data&0xF);
  return 0;
}

static int rowudslide(int data)
{
  if (data>=0xF0)
    return (data&0xF)*4;
  else if (data>=0xE0)
    return (data&0xF);
  return 0;
}

static int rowvolslide(int data)
{
  if (data==0xF0)
    return 0xF;
  else
  if (data==0x0F)
    return -0xF;
  else
    return rowslide(data);
}

static int tickslide(int data)
{
  if (!(data&0x0F))
    return data>>4;
  else
  if (!(data&0xF0))
    return -(data&0xF);
  return 0;
}

static int gettime()
{
  return mcpGet(-1, mcpGTimer);
}

static void putque(int type, int val1, int val2)
{
  if (((quewpos+1)%quelen)==querpos)
    return;
  que[quewpos][0]=proctime;
  que[quewpos][1]=type;
  que[quewpos][2]=val1;
  que[quewpos][3]=val2;
  quewpos=(quewpos+1)%quelen;
}

static void readque()
{
  int time=gettime();
  while (1)
  {
    if (querpos==quewpos)
      break;
    int t=que[querpos][0];
    if (time<t)
      break;
    int val2=que[querpos][3];
    switch (que[querpos][1])
    {
    case quePos: realpos=val2; break;
    case queGVol: realgvol=val2; break;
    case queTempo: realtempo=val2; break;
    case queSpeed: realspeed=val2; break;
    }
    querpos=(querpos+1)%quelen;
  }
}

static void playnote(logchan *c, const unsigned char *cmd)
{
  if (cmd[0])
    c->lastnote=cmd[0];

  int instchange=0;

  if (cmd[1])
  {
    if (cmd[1]!=c->lastins)
      instchange=1;
    c->lastins=cmd[1];
  }

  if (c->lastnote==cmdNNoteOff)
  {
    if (c->pch)
      c->pch->noteoff=1;
    return;
  }
  if (c->lastnote==cmdNNoteCut)
  {
    if (c->pch)
      c->pch->notecut=1;
    return;
  }
  if (c->lastnote>=cmdNNoteFade)
  {
    if (c->pch)
      c->pch->notefade=1;
    return;
  }

  if ((c->lastins>ninst)||!c->lastins||!c->lastnote||(c->lastnote>=cmdNNoteFade))
    return;

  c->curnote=c->lastnote;

  int porta=(cmd[3]==cmdPortaNote)||(cmd[3]==cmdPortaVol)||((cmd[2]>=cmdVPortaNote)&&(cmd[2]<(cmdVPortaNote+10)));

  if (!c->pch || c->pch->dead || !c->pch->fadeval)
    porta=0;

  if (instchange || !porta)
    c->fnotehit=1;

  if (c->fnotehit)
  {
    if (porta)
      c->pch->notecut=1;
    int smp=instruments[c->lastins-1].keytab[c->lastnote-cmdNNote][1];
    if (!smp||(smp>nsamp))
      return;
    if (!porta)
    {
      if (c->pch)
      {
        c->newchan=*c->pch;
        switch (c->nna)
        {
        case 0: c->pch->notecut=1; break;
        case 2: c->pch->noteoff=1; break;
        case 3: c->pch->notefade=1; break;
        }
        c->pch=0;
      }
      else
      {
        c->newchan.volenvpos=0;
        c->newchan.panenvpos=0;
        c->newchan.pitchenvpos=0;
        c->newchan.filterenvpos=0;
      }
      c->pch=&c->newchan;
      c->pch->avibpos=0;
      c->pch->avibdep=0;
      c->retrigpos=0;
    }
    if (samples[smp-1].handle==0xFFFF)
      return;

    c->pch->inst=&instruments[c->lastins-1];
    c->pch->smp=&samples[smp-1];
    c->basenote=c->pch->note=c->lastnote-cmdNNote;
    c->realnote=c->pch->inst->keytab[c->basenote][0];
    c->pch->noteoffset=(60-c->realnote+c->basenote)*256+c->pch->smp->normnote;
  }

  physchan *p=c->pch;
  if (!p || !p->smp || !p->inst)
    return;
  const itpsample *s=p->smp;
  const itpinstrument *in=p->inst;

  if (cmd[3]==cmdOffset)
  {
    if (cmd[4])
      c->offset=(c->offset&0xF00)|cmd[4];
    p->newsamp=s->handle;
    p->newpos=c->offset<<8;
    if (p->newpos>=sampleinfos[s->handle].length)
      p->newpos=sampleinfos[s->handle].length-16;
    if (p->newpos<0)
      p->newpos=0;
  }
  else
    if (c->fnotehit)
    {
      p->newsamp=s->handle;
      p->newpos=0;
    }

  if (c->fnotehit || cmd[1])
  {
    int i;

    if (in->dct)
    {
      for (i=0; i<npchan; i++)
      {
        physchan *dp=&pchannels[i];
        if (dp==p)
          continue;
        if (dp->lch!=p->lch)
          continue;
        if (dp->inst!=p->inst)
          continue;
        if ((in->dct!=3)&&(dp->smp!=p->smp))
          continue;
        if ((in->dct==1)&&(dp->note!=p->note))
          continue;
        switch (in->dca)
        {
        case 0: dp->notecut=1; break;
        case 1: dp->noteoff=1; break;
        case 2: dp->notefade=1; break;
        }
      }
    }

    if (cmd[1])
    {
      p->fadeval=1024;
      p->fadespd=in->fadeout;
      p->notefade=0;
      p->dead=0;
      p->notecut=0;
      p->noteoff=0;
      p->looptype=0;
      p->volenv=in->envs[0].type&itpEnvActive;
      p->panenv=in->envs[1].type&itpEnvActive;
      p->penvtype=(in->envs[2].type&itpEnvFilter);
      p->pitchenv=(in->envs[2].type&itpEnvActive) && !p->penvtype;
      p->filterenv=(in->envs[2].type&itpEnvActive) && p->penvtype;
      if (!(in->envs[0].type&itpEnvCarry))
        p->volenvpos=0;
      if (!(in->envs[1].type&itpEnvCarry))
        p->panenvpos=0;
      if (!(in->envs[2].type&itpEnvCarry))
      {
        p->pitchenvpos=0;
        p->filterenvpos=0;
      }

      c->nna=in->nna;
      c->vol=((100-in->rv)*s->vol+in->rv*(rand()%65))/100;
      c->fvol=c->vol;
      c->pan=(in->dfp&128)?c->cpan:in->dfp;
      c->pan=(s->dfp&128)?(s->dfp&127):c->pan;
      c->pan=range64(c->pan+(((c->lastnote-cmdNNote-in->ppc)*(signed char)in->pps)>>8));
      c->pan=(in->dfp&128)?c->pan:range64(c->pan+((in->rp*(rand() %129 -64))>>6));
      c->fpan=c->pan;
      c->cutoff=(in->ifp&128)?in->ifp:c->cutoff;
      c->fcutoff=c->cutoff;
      c->reso=(in->ifr&128)?in->ifr:c->reso;
    }
  }

  if (porta && instchange && !geffect)
  {
    c->basenote=c->lastnote-cmdNNote;
    c->realnote=in->keytab[c->basenote][0];
    p->noteoffset=(60-c->realnote+c->basenote)*256+s->normnote;
  }

  int frq=p->noteoffset-256*(c->lastnote-cmdNNote);
  if (!linear)
    frq=mcpGetFreq6848(frq);
  c->dpitch=frq;
  if (!porta)
    c->fpitch=c->pitch=c->dpitch;
}

static void playvcmd(logchan *c, int vcmd)
{
  c->vcmd=vcmd;
  if ((vcmd>=cmdVVolume)&&(vcmd<=(cmdVVolume+64)))
    c->fvol=c->vol=vcmd-cmdVVolume;
  else
  if ((vcmd>=cmdVPanning)&&(vcmd<=(cmdVPanning+64)))
  {
    c->fpan=c->pan=c->cpan=vcmd-cmdVPanning;
    c->srnd=0;
  }
  else
  if ((vcmd>=cmdVFVolSlU)&&(vcmd<(cmdVFVolSlU+10)))
  {
    if (vcmd!=cmdVFVolSlU)
      c->vvolslide=vcmd-cmdVFVolSlU;
    c->fvol=c->vol=range64(c->vol+c->vvolslide);
  }
  else
  if ((vcmd>=cmdVFVolSlD)&&(vcmd<(cmdVFVolSlD+10)))
  {
    if (vcmd!=cmdVFVolSlD)
      c->vvolslide=vcmd-cmdVFVolSlD;
    c->fvol=c->vol=range64(c->vol-c->vvolslide);
  }
  else
  if ((vcmd>=cmdVVolSlU)&&(vcmd<(cmdVVolSlU+10)))
  {
    if (vcmd!=cmdVVolSlU)
      c->vvolslide=vcmd-cmdVVolSlU;
    c->fvolslide=ifxVSUp;
  }
  else
  if ((vcmd>=cmdVVolSlD)&&(vcmd<(cmdVVolSlD+10)))
  {
    if (vcmd!=cmdVVolSlD)
      c->vvolslide=vcmd-cmdVVolSlD;
    c->fvolslide=ifxVSDown;
  }
  else
  if ((vcmd>=cmdVPortaD)&&(vcmd<(cmdVPortaD+10)))
  {
    if (vcmd!=cmdVPortaD)
      c->porta=4*(vcmd-cmdVPortaD);
    c->fpitchslide=ifxPSDown;
  }
  else
  if ((vcmd>=cmdVPortaU)&&(vcmd<(cmdVPortaU+10)))
  {
    if (vcmd!=cmdVPortaU)
      c->porta=4*(vcmd-cmdVPortaU);
    c->fpitchslide=ifxPSUp;
  }
  else
  if ((vcmd>=cmdVPortaNote)&&(vcmd<(cmdVPortaNote+10)))
  {
    if (vcmd!=cmdVPortaNote)
    {
      static const unsigned char vportatab[10]={0x00,0x01,0x04,0x08,0x10,0x20,0x40,0x60,0x80,0xFF};
      c->portanote=vportatab[vcmd-cmdVPortaNote];
      if (!geffect)
        c->porta=c->portanote;
    }
    c->fpitchslide=ifxPSToNote;
  }
  else
  if ((vcmd>=cmdVVibrato)&&(vcmd<(cmdVVibrato+10)))
  {
    if (vcmd!=cmdVVibrato)
      c->vibdep=(vcmd-cmdVVibrato)*(oldfx?8:4);
    c->fpitchfx=ifxPXVibrato;
    dovibrato(c);
  }
}

static void doretrigger(logchan *c)
{
  c->retrigpos++;
  if (c->retrigpos<=c->retrigspd)
    return;
  c->retrigpos=0;
  int x=c->vol;
  switch (c->retrigvol)
  {
  case 1: case 2: case 3: case 4: case 5: x-=1<<(c->retrigvol-1); break;
  case 6: x=(5*x)>>3; break;
  case 7: x=x>>1; break;
  case 9: case 10: case 11: case 12: case 13: x+=1<<(c->retrigvol-9); break;
  case 14: x=(3*x)>>1; break;
  case 15: x=2*x; break;
  }
  c->fvol=c->vol=range64(x);
  if (!c->pch)
    return;
  c->pch->newpos=0;
  c->pch->dead=0;
}

static void dotremor(logchan *c)
{
  if (c->tremorpos>=c->tremoroff)
    c->fvol=0;
  c->tremorpos++;
  if (c->tremorpos>=c->tremorlen)
    c->tremorpos=0;
}

static void volslidefx(logchan *c, int data)
{
  if (!(data&0x0F) && (data&0xF0))
  {
    c->fvolslide=ifxVSUp;
    c->fx=ifxVolSlideUp;
  }
  else if (!(data&0xF0) && (data&0x0F))
  {
    c->fvolslide=ifxVSDown;
    c->fx=ifxVolSlideDown;
  }
  else if ((data&0x0F)>0x0D && (data&0xF0))
    c->fx=ifxRowVolSlideUp;
  else if ((data&0xF0)>0xD0 && (data&0x0F))
    c->fx=ifxRowVolSlideDown;
}

static void playcmd(logchan *c, int cmd, int data)
{
  int i;
  c->command=cmd;
  switch (cmd)
  {
  case cmdSpeed:
    if (data)
      speed=data;
    putque(queSpeed, -1, speed);
    break;
  case cmdJump:
    gotorow=0;
    gotoord=data;
    break;
  case cmdBreak:
    if (gotoord==-1)
      gotoord=curord+1;
    gotorow=data;
    break;
  case cmdVolSlide:
    if (data)
      c->volslide=data;
    volslidefx(c, c->volslide);
    c->fvol=c->vol=range64(c->vol+rowvolslide(c->volslide));
    break;
  case cmdPortaD:
    if (data)
      c->porta=data;
    c->fpitchslide=ifxPSDown;
    c->fx=ifxPitchSlideDown;
    c->fpitch=c->pitch=c->pitch+4*rowudslide(c->porta);
    break;
  case cmdPortaU:
    if (data)
      c->porta=data;
    c->fpitchslide=ifxPSUp;
    c->fx=ifxPitchSlideUp;
    c->fpitch=c->pitch=c->pitch-4*rowudslide(c->porta);
    break;
  case cmdPortaNote:
    if (data)
    {
      c->portanote=data;
      if (!geffect)
        c->porta=c->portanote;
    }
    c->fpitchslide=ifxPSToNote;
    c->fx=ifxPitchSlideToNote;
    break;
  case cmdVibrato:
    if (data&0xF)
      c->vibdep=(data&0xF)*(oldfx?8:4);
    if (data>>4)
      c->vibspd=data>>4;
    c->fpitchfx=ifxPXVibrato;
    c->fx=ifxPitchVibrato;
    dovibrato(c);
    break;
  case cmdTremor:
    if (data&0xF0)
      c->tremoroff=(data>>4)+(oldfx?1:0);
    if (data&0xF)
      c->tremorlen=c->tremoroff+(data&0xF)+(oldfx?1:0);
    c->fvolfx=ifxVXTremor;
    c->fx=ifxTremor;
    dotremor(c);
    break;
  case cmdArpeggio:
    if (data)
    {
      c->arpeggio1=data>>4;
      c->arpeggio2=data&0xF;
    }
    c->fpitchfx=ifxPXArpeggio;
    c->fx=ifxArpeggio;
    break;
  case cmdPortaVol:
    if (data)
      c->volslide=data;
    c->fpitchslide=ifxPSToNote;
    c->fx=ifxPitchSlideToNote;
    volslidefx(c, c->volslide);
    c->fvol=c->vol=range64(c->vol+rowvolslide(c->volslide));
    break;
  case cmdVibVol:
    if (data)
      c->volslide=data;
    c->fpitchfx=ifxPXVibrato;
    c->fx=ifxPitchVibrato;
    volslidefx(c, c->volslide);
    c->fvol=c->vol=range64(c->vol+rowvolslide(c->volslide));
    dovibrato(c);
    break;
  case cmdChanVol:
    if (data<=64)
      c->cvol=data;
    break;
  case cmdChanVolSlide:
    if (data)
      c->cvolslide=data;
    data=c->cvolslide;
    if (!(data&0x0F) && (data&0xF0))
      c->fx=ifxChanVolSlideUp;
    else if (!(data&0xF0) && (data&0x0F))
      c->fx=ifxChanVolSlideDown;
    else if ((data&0x0F)>0x0D && (data&0xF0))
      c->fx=ifxRowChanVolSlideUp;
    else if ((data&0xF0)>0xD0 && (data&0x0F))
      c->fx=ifxRowChanVolSlideDown;
    c->cvol=range64(c->cvol+rowslide(c->cvolslide));
    break;
  case cmdOffset:
    c->fx=ifxOffset;
    break;
  case cmdPanSlide:
    if (data)
      c->panslide=data;
    data=c->panslide;
    if (!(data&0x0F))
    {
      c->fpanslide=ifxPnSLeft;
      c->fx=ifxPanSlideLeft;
    }
    else if (!(data&0xF0))
    {
      c->fpanslide=ifxPnSRight;
      c->fx=ifxPanSlideRight;
    }
    c->fpan=c->cpan=c->pan=range64(c->pan-rowslide(c->panslide));
    break;
  case cmdRetrigger:
    if (data)
    {
      c->retrigspd=data&0xF;
      c->retrigvol=data>>4;
    }
    c->fx=ifxRetrig;
    doretrigger(c);
    break;
  case cmdTremolo:
    if (data&0xF)
      c->tremdep=data&0xF;
    if (data>>4)
      c->tremspd=data>>4;
    c->fvolfx=ifxVXVibrato;
    c->fx=ifxVolVibrato;
    dotremolo(c);
    break;
  case cmdSpecial:
    switch (c->specialcmd)
    {
    case cmdSVibType:
      if (c->specialdata<4)
        c->vibtype=c->specialdata;
      break;
    case cmdSTremType:
      if (c->specialdata<4)
        c->tremtype=c->specialdata;
      break;
    case cmdSPanbrType:
      if (c->specialdata<4)
        c->panbrtype=c->specialdata;
      break;
    case cmdSPatDelayTick:
      patdelaytick=c->specialdata;
      break;
    case cmdSInstFX:
      switch (c->specialdata)
      {
      case cmdSIPastCut:
        c->fx=ifxPastCut;
        for (i=0; i<npchan; i++)
          if ((c==pchannels[i].lchp)&&(c->pch!=&pchannels[i]))
            pchannels[i].notecut=1;
        break;
      case cmdSIPastOff:
        c->fx=ifxPastOff;
        for (i=0; i<npchan; i++)
          if ((c==pchannels[i].lchp)&&(c->pch!=&pchannels[i]))
            pchannels[i].noteoff=1;
        break;
      case cmdSIPastFade:
        c->fx=ifxPastFade;
        for (i=0; i<npchan; i++)
          if ((c==pchannels[i].lchp)&&(c->pch!=&pchannels[i]))
            pchannels[i].notefade=1;
        break;
      case cmdSINNACut:
        c->nna=0;
        break;
      case cmdSINNACont:
        c->nna=1;
        break;
      case cmdSINNAOff:
        c->nna=2;
        break;
      case cmdSINNAFade:
        c->nna=3;
        break;
      case cmdSIVolEnvOff:
        c->fx=ifxVEnvOff;
        if (c->pch)
          c->pch->volenv=0;
        break;
      case cmdSIVolEnvOn:
        c->fx=ifxVEnvOn;
        if (c->pch)
          c->pch->volenv=1;
        break;
      case cmdSIPanEnvOff:
        c->fx=ifxPEnvOff;
        if (c->pch)
          c->pch->panenv=0;
        break;
      case cmdSIPanEnvOn:
        c->fx=ifxPEnvOn;
        if (c->pch)
          c->pch->panenv=1;
        break;
      case cmdSIPitchEnvOff:
        c->fx=ifxFEnvOff;
        if (c->pch)
        {
          if (c->pch->penvtype)
            c->pch->filterenv=0;
          else
            c->pch->pitchenv=0;
        }
        break;
      case cmdSIPitchEnvOn:
        c->fx=ifxFEnvOn;
        if (c->pch)
        {
          if (c->pch->penvtype)
            c->pch->filterenv=1;
          else
            c->pch->pitchenv=1;
        }
        break;
      }
      break;
    case cmdSPanning:
      c->srnd=0;
      c->fpan=c->pan=c->cpan=((c->specialdata*0x11)+1)>>2;
      break;
    case cmdSSurround:
      if (c->specialdata==1)
        c->srnd=1;
      break;
    case cmdSOffsetHigh:
      c->offset=(c->offset&0xFF)|(c->specialdata<<8);
      break;
    case cmdSPatLoop:
      if (!c->specialdata)
        c->patloopstart=currow;
      else
      {
        c->patloopcount++;
        if (c->patloopcount<=c->specialdata)
        {
          gotorow=c->patloopstart;
          gotoord=curord;
        }
        else
        {
          c->patloopcount=0;
          c->patloopstart=currow+1;
        }
      }
      break;
    case cmdSNoteCut:
      c->fx=ifxNoteCut;
      break;
    case cmdSNoteDelay:
      c->fx=ifxDelay;
      dodelay(c);
      break;
    case cmdSPatDelayRow:
      patdelayrow=c->specialdata;
      break;
    case cmdSSetMIDIMacro:
      c->sfznum=c->specialdata;
      break;
    }
    break;
  case cmdTempo:
    if (data)
      c->tempo=data;
    if (c->tempo>=0x20)
    {
      tempo=c->tempo;
      putque(queTempo, -1, tempo);
    }
    break;
  case cmdFineVib:
    if (data&0xF)
      c->vibdep=(data&(0xF<<oldfx))>>1;
    if (data>>4)
      c->vibspd=data>>4;
    dovibrato(c);
    break;
  case cmdGVolume:
    if (data<=128)
      gvol=data;
    putque(queGVol, -1, gvol);
    break;
  case cmdGVolSlide:
    if (data)
      c->gvolslide=data;
    gvolslide=data;
    gvol=range128(gvol+rowslide(c->gvolslide));
    putque(queGVol, -1, gvol);
    break;
  case cmdPanning:
    c->srnd=0;
    c->fpan=c->cpan=c->pan=(data+1)>>2;
    break;
  case cmdPanbrello:
    if (data&0xF)
      c->panbrdep=data&0xF;
    if (data>>4)
      c->panbrspd=data>>4;
    c->fx=ifxPanBrello;
    dopanbrello(c);
    break;
  case cmdMIDI:
    // midi macros only drive filters, which the wavetable devices lack
    break;
  }
}

static void dovibrato(logchan *c)
{
  int x=0;
  switch (c->vibtype)
  {
  case 0: x=sintab[4*(c->vibpos&63)]>>1; break;
  case 1: x=32-(c->vibpos&63); break;
  case 2: x=32-(c->vibpos&32); break;
  case 3: x=(itrandom()&63)-32; break;
  }
  if (curtick || !oldfx)
  {
    c->fpitch-=(c->vibdep*x)>>3;
    c->vibpos-=c->vibspd;
  }
}

static void dotremolo(logchan *c)
{
  int x=0;
  switch (c->tremtype)
  {
  case 0: x=sintab[4*(c->trempos&63)]>>1; break;
  case 1: x=32-(c->trempos&63); break;
  case 2: x=32-(c->trempos&32); break;
  case 3: x=(itrandom()&63)-32; break;
  }
  c->fvol=range64(c->fvol+((c->tremdep*x)>>4));
  c->trempos+=c->tremspd;
}

static void dopanbrello(logchan *c)
{
  if (c->panbrtype==3)
  {
    if (c->panbrpos>=c->panbrspd)
    {
      c->panbrpos=0;
      c->panbrrnd=itrandom();
    }
    c->fpan=range64(c->fpan+((c->panbrdep*((c->panbrrnd&255)-128))>>6));
    return;
  }
  int x=0;
  switch (c->panbrtype)
  {
  case 0: x=sintab[c->panbrpos&255]*2; break;
  case 1: x=128-(c->panbrpos&255); break;
  case 2: x=128-2*(c->panbrpos&128); break;
  }
  c->fpan=range64(c->fpan+((c->panbrdep*x)>>6));
  c->panbrpos+=c->panbrspd;
}

static void doportanote(logchan *c)
{
  if (c->pitch<c->dpitch)
  {
    c->pitch+=(geffect?c->portanote:c->porta)*16;
    if (c->pitch>c->dpitch)
      c->pitch=c->dpitch;
  }
  else
  {
    c->pitch-=(geffect?c->portanote:c->porta)*16;
    if (c->pitch<c->dpitch)
      c->pitch=c->dpitch;
  }
  c->fpitch=c->pitch;
}

static void dodelay(logchan *c)
{
  if (curtick==c->specialdata)
  {
    if (c->delayed[0]||c->delayed[1])
      playnote(c, c->delayed);
    if (c->delayed[2])
      playvcmd(c, c->delayed[2]);
  }
}

static void processfx(logchan *c)
{
  if ((c->vcmd>=cmdVVolSlD)&&(c->vcmd<(cmdVVolSlD+10)))
    c->fvol=c->vol=range64(c->vol-c->vvolslide);
  else
  if ((c->vcmd>=cmdVVolSlU)&&(c->vcmd<(cmdVVolSlU+10)))
    c->fvol=c->vol=range64(c->vol+c->vvolslide);
  else
  if ((c->vcmd>=cmdVVibrato)&&(c->vcmd<(cmdVVibrato+10)))
    dovibrato(c);
  else
  if ((c->vcmd>=cmdVPortaNote)&&(c->vcmd<(cmdVPortaNote+10)))
    doportanote(c);
  else
  if ((c->vcmd>=cmdVPortaU)&&(c->vcmd<(cmdVPortaU+10)))
  {
    c->fpitch=c->pitch=rangepitch(c->pitch-c->porta*16);
    if ((c->pitch==pitchhigh)&&c->pch)
      c->pch->notecut=1;
  }
  else
  if ((c->vcmd>=cmdVPortaD)&&(c->vcmd<(cmdVPortaD+10)))
    c->fpitch=c->pitch=rangepitch(c->pitch+c->porta*16);

  switch (c->command)
  {
  case cmdVolSlide:
    c->vol=range64(c->vol+tickslide(c->volslide));
    break;
  case cmdPortaD:
    if (c->porta>=0xE0)
      break;
    c->fpitch=c->pitch=rangepitch(c->pitch+c->porta*16);
    break;
  case cmdPortaU:
    if (c->porta>=0xE0)
      break;
    c->fpitch=c->pitch=rangepitch(c->pitch-c->porta*16);
    if ((c->pitch==pitchhigh)&&c->pch)
      c->pch->notecut=1;
    break;
  case cmdPortaNote:
    doportanote(c);
    break;
  case cmdVibrato:
    dovibrato(c);
    break;
  case cmdTremor:
    dotremor(c);
    break;
  case cmdArpeggio:
    {
      int arpnote=0;
      switch (curtick%3)
      {
      case 1:
        arpnote=c->arpeggio1;
        break;
      case 2:
        arpnote=c->arpeggio2;
        break;
      }
      if (linear)
        c->fpitch=c->fpitch-(arpnote<<8);
      else
        c->fpitch=(c->fpitch*arpnotetab[arpnote])>>15;
    }
    break;
  case cmdPortaVol:
    doportanote(c);
    c->fvol=c->vol=range64(c->vol+tickslide(c->volslide));
    break;
  case cmdVibVol:
    dovibrato(c);
    c->fvol=c->vol=range64(c->vol+tickslide(c->volslide));
    break;
  case cmdChanVolSlide:
    c->cvol=range64(c->cvol+tickslide(c->cvolslide));
    break;
  case cmdPanSlide:
    c->fpan=c->cpan=c->pan=range64(c->pan-tickslide(c->panslide));
    break;
  case cmdRetrigger:
    doretrigger(c);
    break;
  case cmdTremolo:
    dotremolo(c);
    break;
  case cmdSpecial:
    switch (c->specialcmd)
    {
    case cmdSNoteCut:
      if ((curtick>=c->specialdata)&&c->pch)
        c->pch->notecut=1;
      break;
    case cmdSNoteDelay:
      dodelay(c);
      break;
    }
    break;
  case cmdTempo:
    if (c->tempo<0x20)
    {
      tempo+=(c->tempo<0x10)?-c->tempo:(c->tempo&0xF);
      tempo=(tempo<0x20)?0x20:(tempo>0xFF)?0xFF:tempo;
      putque(queTempo, -1, tempo);
    }
    break;
  case cmdFineVib:
    dovibrato(c);
    break;
  case cmdGVolSlide:
    gvol=range128(gvol+tickslide(c->gvolslide));
    putque(queGVol, -1, gvol);
    break;
  case cmdPanbrello:
    dopanbrello(c);
    break;
  }
}

static void inittickchan(physchan *p)
{
  p->fvol=p->vol;
  p->fpan=p->pan;
  p->fpitch=p->pitch;
}

static void inittick(logchan *c)
{
  c->fvol=c->vol;
  c->fpan=c->pan;
  c->fpitch=c->pitch;
}

static void initrow(logchan *c)
{
  c->command=0;
  c->vcmd=0;
}

static void updatechan(logchan *c)
{
  physchan *p=c->pch;
  if (!p)
    return;
  p->vol=(c->vol*c->cvol)>>4;
  p->fvol=(c->fvol*c->cvol)>>4;
  p->pan=c->pan*4-128;
  p->fpan=c->fpan*4-128;
  p->cutoff=c->cutoff;
  p->fcutoff=c->fcutoff;
  p->reso=c->reso;
  p->pitch=-c->pitch;
  p->fpitch=-c->fpitch;
  p->srnd=c->srnd;
}

static int processenvelope(const itpenvelope *env, int *pos, int noteoff, int active)
{
  int i,x;

  for (i=0; i<env->len; i++)
    if (*pos<env->x[i+1])
      break;

  int x0=env->x[i];
  int x1=env->x[i+1];
  if (x0==x1 || *pos==x0)
    x=256*env->y[i];
  else
    x=256*env->y[i]+(256*(env->y[i+1]-env->y[i])*(*pos-x0))/(x1-x0);

  if (active)
    (*pos)++;

  if (!noteoff&&(env->type&itpEnvSLooped))
  {
    if (*pos==(env->x[env->sloope]+1))
      *pos=env->x[env->sloops];
  }
  else
    if (env->type&itpEnvLooped)
    {
      if (*pos==(env->x[env->loope]+1))
        *pos=env->x[env->loops];
    }
  if (*pos>env->x[env->len])
    *pos=env->x[env->len];

  return x;
}

static void processchan(physchan *p)
{
  if (p->volenvpos||p->volenv)
    p->fvol=(processenvelope(&p->inst->envs[0], &p->volenvpos, p->noteoff, p->volenv)*p->fvol)>>14;

  if (p->volenv)
  {
    const itpenvelope *env=&p->inst->envs[0];
    if (p->noteoff&&(env->type&itpEnvLooped))
      p->notefade=1;
    if ((p->volenvpos==env->x[env->len])&&!(env->type&itpEnvLooped)&&(!(env->type&itpEnvSLooped)||p->noteoff))
    {
      if (!env->y[env->len])
        p->notecut=1;
      else
        p->notefade=1;
    }
  }
  else
    if (p->noteoff)
      p->notefade=1;

  p->fvol=(p->fvol*p->fadeval)>>10;
  p->fadeval-=p->notefade?(p->fadeval>p->fadespd)?p->fadespd:p->fadeval:0;
  if (!p->fadeval)
    p->notecut=1;

  p->fvol=(gvol*p->fvol)>>7;
  p->fvol=(p->smp->gvl*p->fvol)>>6;
  p->fvol=(p->inst->gbv*p->fvol)>>7;

  if (p->panenvpos||p->panenv)
    p->fpan+=processenvelope(&p->inst->envs[1], &p->panenvpos, p->noteoff, p->panenv)>>6;

  if (p->srnd)
    p->fpan=0;

  p->fpan=(chsep*p->fpan)>>7;

  if (p->pitchenvpos||p->pitchenv)
  {
    if (linear)
      p->fpitch+=processenvelope(&p->inst->envs[2], &p->pitchenvpos, p->noteoff, p->pitchenv)>>1;
    else
    {
      int e=processenvelope(&p->inst->envs[2], &p->pitchenvpos, p->noteoff, p->pitchenv);
      int shl=0;
      int shr=0;
      while (e>6144)
      {
        e-=6144;
        shl++;
      }
      while (e<0)
      {
        e+=6144;
        shr++;
      }
      int e2=0x200-(e&0x1ff);
      e>>=9;
      int fac=(e2*arpnotetab[12-e]+(512-e2)*arpnotetab[11-e])>>9;
      fac>>=shr;
      fac<<=shl;
      if (fac)
        p->fpitch=imuldiv(p->fpitch,16384,fac);
    }
  }

  int x=0;
  switch (p->smp->vit)
  {
  case 0: x=sintab[p->avibpos&255]*2; break;
  case 1: x=128-(p->avibpos&255); break;
  case 2: x=128-(p->avibpos&128); break;
  case 3: x=(itrandom()&255)-128; break;
  }
  p->fpitch+=(x*p->avibdep)>>14;
  p->avibpos+=p->smp->vis;
  p->avibdep+=p->smp->vir;
  if (p->avibdep>(p->smp->vid*256))
    p->avibdep=p->smp->vid*256;

  if (p->filterenvpos||p->filterenv)
  {
    p->fcutoff=p->cutoff&0x7f;
    p->fcutoff*=processenvelope(&p->inst->envs[2], &p->filterenvpos, p->noteoff, p->filterenv)+8192;
    p->fcutoff>>=14;
    p->fcutoff|=0x80;
  }
}

static void putchandata(physchan *p)
{
  if (p->newsamp!=-1)
  {
    mcpSet(p->no, mcpCReset, 0);
    mcpSet(p->no, mcpCInstrument, p->newsamp);
    p->newsamp=-1;
  }
  if (p->newpos!=-1)
  {
    mcpSet(p->no, mcpCPosition, p->newpos);
    mcpSet(p->no, mcpCLoop, 1);
    mcpSet(p->no, mcpCDirect, 0);
    mcpSet(p->no, mcpCStatus, 1);
    p->newpos=-1;
    p->dead=0;
  }
  if (p->noteoff&&!p->looptype)
  {
    mcpSet(p->no, mcpCLoop, 2);
    p->looptype=1;
  }
  if (linear)
    mcpSet(p->no, mcpCPitch, p->fpitch);
  else
    mcpSet(p->no, mcpCPitch6848, -p->fpitch);

  mcpSet(p->no, mcpCVolume, p->fvol);
  mcpSet(p->no, mcpCPanning, p->fpan);
  mcpSet(p->no, mcpCSurround, p->srnd);
  mcpSet(p->no, mcpCMute, channels[p->lch].mute);
  mcpSet(p->no, mcpCFilterFreq, p->fcutoff);
  mcpSet(p->no, mcpCFilterRez, p->reso);
}

static void allocatechan(logchan *c)
{
  if (c->disabled)
  {
    c->pch=0;
    return;
  }
  int i;
  for (i=0; i<npchan; i++)
    if (pchannels[i].lch==-1)
      break;

  if (i==npchan)
    for (i=0; i<npchan; i++)
      if (pchannels[i].dead)
        break;

  // search for most silent NNAed channel
  if (i==npchan)
  {
    int bestpch=npchan;
    int bestvol=0xffffff;
    for (i=0; i<npchan; i++)
      if ((pchannels[i].notecut || pchannels[i].noteoff || pchannels[i].notefade) &&
           pchannels[i].fvol<=bestvol)
      {
        bestpch=i;
        bestvol=pchannels[i].fvol;
      }
    i=bestpch;
  }

  // when everything fails, search for channel with lowest vol
  if (i==npchan)
  {
    int bestpch=npchan;
    int bestvol=c->newchan.fvol;
    for (i=0; i<npchan; i++)
      if (pchannels[i].fvol<bestvol)
      {
        bestpch=i;
        bestvol=pchannels[i].fvol;
      }
    i=bestpch;
  }

  if (i<npchan)
  {
    if (pchannels[i].lch!=-1)
    {
      if (channels[pchannels[i].lch].pch==&pchannels[i])
        channels[pchannels[i].lch].pch=0;
    }
    pchannels[i]=c->newchan;
    pchannels[i].lchp=c;
    pchannels[i].no=i;
    c->pch=&pchannels[i];
  }
  else
    c->pch=0;
}

static void checkchan(physchan *p)
{
  if (!mcpGet(p->no, mcpCStatus))
    p->dead=1;
  if (p->dead&&(channels[p->lch].pch!=p))
    p->notecut=1;
  if (p->notecut)
  {
    if (channels[p->lch].pch==p)
      channels[p->lch].pch=0;
    p->lch=-1;
    mcpSet(p->no, mcpCReset, 0);
  }
}

static void playtick()
{
  if (!npchan)
    return;

  proctime=mcpGet(-1, mcpGCmdTimer);
  readque();

  int i;
  for (i=0; i<nchan; i++)
    inittick(&channels[i]);

  curtick++;
  if ((curtick==(speed+patdelaytick))&&patdelayrow)
  {
    curtick=0;
    patdelayrow--;
  }

  if (curtick==(speed+patdelaytick))
  {
    patdelaytick=0;
    curtick=0;
    for (i=0; i<nchan; i++)
    {
      logchan *ch=&channels[i];
      ch->fnotehit=0;
      ch->fvolslide=0;
      ch->fpitchslide=0;
      ch->fpanslide=0;
      ch->fpitchfx=0;
      ch->fvolfx=0;
      ch->fnotefx=0;
      ch->fx=0;
    }
    currow++;
    if ((gotoord==-1)&&(currow==patlens[orders[curord]]))
    {
      gotoord=curord+1;
      gotorow=0;
    }
    if (gotoord!=-1)
    {
      if (gotoord!=curord)
        for (i=0; i<nchan; i++)
        {
          channels[i].patloopcount=0;
          channels[i].patloopstart=0;
        }

      if (gotoord>=endord)
      {
        gotoord=0;
        if (!manualgoto && noloop)
          looped=1;
      }
      while (orders[gotoord]==0xFFFF)
        gotoord++;
      if (gotoord==endord)
        gotoord=0;
      if (gotorow>=patlens[orders[gotoord]])
      {
        gotoord++;
        gotorow=0;
        while (orders[gotoord]==0xFFFF)
          gotoord++;
        if (gotoord==endord)
          gotoord=0;
      }
      curord=gotoord;
      patptr=patterns[orders[curord]];
      for (currow=0; currow<gotorow; currow++)
      {
        while (*patptr)
          patptr+=6;
        patptr++;
      }
      gotoord=-1;
    }

    for (i=0; i<nchan; i++)
      initrow(&channels[i]);
    while (*patptr)
    {
      logchan *c=&channels[*patptr++-1];
      if ((patptr[3]==cmdSpecial)&&patptr[4])
      {
        c->specialcmd=patptr[4]>>4;
        c->specialdata=patptr[4]&0xF;
      }
      if ((patptr[3]==cmdSpecial)&&(c->specialcmd==cmdSNoteDelay))
        memcpy(c->delayed, patptr, sizeof(c->delayed));
      else
      {
        if (patptr[0]||patptr[1])
          playnote(c, patptr);
        if (patptr[2])
          playvcmd(c, patptr[2]);
      }
      if (patptr[3])
        playcmd(c, patptr[3], patptr[4]);
      patptr+=5;
    }
    patptr++;
  }
  else
    for (i=0; i<nchan; i++)
      processfx(&channels[i]);

  manualgoto=0;
  gvolslide=0;

  for (i=0; i<npchan; i++)
    inittickchan(&pchannels[i]);
  for (i=0; i<nchan; i++)
    updatechan(&channels[i]);
  for (i=0; i<npchan; i++)
    if (pchannels[i].lch!=-1)
      checkchan(&pchannels[i]);
  for (i=0; i<npchan; i++)
    if (pchannels[i].lch!=-1)
      processchan(&pchannels[i]);
  for (i=0; i<nchan; i++)
    if (channels[i].pch==&channels[i].newchan)
    {
      processchan(channels[i].pch);
      allocatechan(&channels[i]);
    }
  for (i=0; i<npchan; i++)
    if (pchannels[i].lch!=-1)
      putchandata(&pchannels[i]);
  mcpSet(-1, mcpGSpeed, 256*2*tempo/5);
  putque(quePos, -1, (curtick&0xFF)|(currow<<8)|(curord<<16));
}

int itpLoadSamples(itmodule *m)
{
  return mcpLoadSamples(m->sampleinfos, m->nsampi);
}

int itpPlayModule(itmodule *m, int ch)
{
  int i;

  npchan=0;
  randseed=1;
  patdelayrow=0;
  patdelaytick=0;
  gotoord=0;
  gotorow=0;
  manualgoto=0;
  looped=0;
  endord=m->endord;
  nord=m->nord;
  nchan=m->nchan;
  orders=m->orders;
  patlens=m->patlens;
  patterns=m->patterns;
  ninst=m->ninst;
  instruments=m->instruments;
  nsamp=m->nsamp;
  samples=m->samples;
  sampleinfos=m->sampleinfos;
  nsampi=m->nsampi;
  speed=m->inispeed;
  tempo=m->initempo;
  gvol=m->inigvol;
  gvolslide=0;
  chsep=m->chsep;
  linear=m->linear;
  oldfx=!!m->oldfx;
  instmode=m->instmode;
  geffect=m->geffect;
  curtick=speed-1;
  currow=0;
  realpos=0;
  pitchhigh=-0x6000;
  pitchlow=0x6000;
  realtempo=tempo;
  realspeed=speed;
  realgvol=gvol;

  curord=0;
  while ((curord<nord)&&(orders[curord]==0xFFFF))
    curord++;

  if (curord==nord)
    return 0;

  channels=malloc(sizeof(logchan)*nchan);
  pchannels=malloc(sizeof(physchan)*ch);
  quelen=500;
  que=malloc(sizeof(int)*4*quelen);
  if (!channels||!pchannels||!que)
  {
    free(channels);
    free(pchannels);
    free(que);
    channels=0; pchannels=0; que=0;
    return 0;
  }
  querpos=quewpos=0;
  memset(channels, 0, sizeof(logchan)*nchan);
  memset(pchannels, 0, sizeof(physchan)*ch);
  for (i=0; i<ch; i++)
    pchannels[i].lch=-1;
  for (i=0; i<nchan; i++)
  {
    logchan *c=&channels[i];
    c->newchan.lch=i;
    c->cvol=m->inivol[i];
    c->cpan=m->inipan[i]&127;
    c->srnd=c->cpan==100;
    c->disabled=m->inipan[i]&128;
  }

  if (!mcpOpenPlayer(ch, playtick))
  {
    free(channels);
    free(pchannels);
    free(que);
    channels=0; pchannels=0; que=0;
    return 0;
  }

  npchan=mcpNChan;
  return 1;
}

void itpStopModule()
{
  mcpClosePlayer();
  npchan=0;
  free(channels);
  free(pchannels);
  free(que);
  channels=0;
  pchannels=0;
  que=0;
}

int itpGetPos()
{
  if (manualgoto)
    return (gotorow<<8)|(gotoord<<16);
  return (curtick&0xFF)|(currow<<8)|(curord<<16);
}

int itpGetRealPos()
{
  readque();
  return realpos;
}

void itpSetPos(int ord, int row)
{
  int i;
  if (curord!=ord)
    for (i=0; i<npchan; i++)
      pchannels[i].notecut=1;
  curtick=speed-1;
  patdelaytick=0;
  patdelayrow=0;
  if ((ord==curord)&&(row>patlens[orders[curord]]))
  {
    row=0;
    ord++;
  }
  gotorow=(row>0xFF)?0xFF:(row<0)?0:row;
  gotoord=((ord>=nord)||(ord<0))?0:ord;
  manualgoto=1;
  querpos=quewpos=0;
  realpos=(gotorow<<8)|(gotoord<<16);
}

void itpMuteChan(int c, int m)
{
  if ((c>=0)&&(c<nchan))
    channels[c].mute=m;
}

void itpGetGlobInfo(int *tmp, int *bp, int *gv, int *gs)
{
  readque();
  *tmp=realspeed;
  *bp=realtempo;
  *gv=realgvol;
  *gs=gvolslide?(gvolslide>0?ifxGVSUp:ifxGVSDown):0;
}

void itpSetLoop(int s)
{
  noloop=!s;
}

int itpGetLoop()
{
  return looped;
}
