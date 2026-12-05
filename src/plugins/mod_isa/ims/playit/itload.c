// OpenCP Module Player
// copyright (c) '94-'98 Niklas Beisert <nbeisert@physik.tu-muenchen.de>
//
// ITPlay .IT module loader
//
// revision history: (please note changes here)
//  -nb980510   Niklas Beisert <nbeisert@physik.tu-muenchen.de>
//    -first release
//  -kb980717   Tammo Hinrichs <kb@nwn.de>
//   -many many many many small memory allocation bugs fixed. the heap looked
//    more like a swiss cheese than like anything else after the player had
//    run. but now, everything's initialised, alloced and freed correctly
//    (i hope).
//   -added IT2.14 decompression. Thanks to daniel for handing me that
//    not-fully-working source which i needed to completely find out the
//    compression (see ITSEX.CPP).
//   -added MIDI command and filter setting reading. This will become use-
//    ful as soon i have a software mixing routine with filters, at the
//    moment its only use is to prevent confusion of filter and pitch
//    envelopes

// modified for c99 and Atari by agranlund 2026
//  - message, edit history and midi macros are not loaded
//  - stereo samples are loaded as mono

#include <stdlib.h>
#include <string.h>
#include "mcp.h"
#include "binfile.h"
#include "imsrtns.h"
#include "itplay.h"
#include "err.h"

static inline unsigned short rd16(const unsigned char *p)
{
  return p[0]|(p[1]<<8);
}

static inline unsigned long rd32(const unsigned char *p)
{
  return p[0]|(p[1]<<8)|((unsigned long)p[2]<<16)|((unsigned long)p[3]<<24);
}

static void copyname(char *dst, const unsigned char *src)
{
  int n;
  memcpy(dst, src, 26);
  dst[26]=0;
  for (n=25; n>=0; n--)
  {
    if (dst[n] && dst[n]!=32)
      break;
    dst[n]=0;
  }
}

int itpLoadModule(itmodule *m, binfile *file)
{
  int i,j,k;

  memset(m, 0, sizeof(itmodule));

  unsigned char hdr[192];
  bf_read(file, hdr, 192);
  if (memcmp(hdr, "IMPM", 4))
    return errFormSig;

  unsigned short nords=rd16(hdr+32);
  unsigned short nins=rd16(hdr+34);
  unsigned short nsmps=rd16(hdr+36);
  unsigned short npats=rd16(hdr+38);
  unsigned short cmwt=rd16(hdr+42);
  unsigned short flags=rd16(hdr+44);

  if ((flags&4)&&(cmwt<0x200))
    return errFormOldVer;

  m->deltapacked=(cmwt==0x215);

  const unsigned char *ords=file->data+file->pos;
  const unsigned char *insoff=ords+nords;
  const unsigned char *sampoff=insoff+nins*4;
  const unsigned char *patoff=sampoff+nsmps*4;

  copyname(m->name, hdr+4);
  m->linearfreq=!!(flags&8);

  m->inispeed=hdr[50] ? hdr[50] : 6;
  m->initempo=(hdr[51]>=32) ? hdr[51] : 125;
  m->inigvol=hdr[48];

  m->chsep=(flags&1)?hdr[52]:0;
  m->instmode=flags&4;
  m->linear=flags&8;
  m->oldfx=flags&16;
  m->geffect=flags&32;

  memcpy(m->inipan, hdr+64, 64);
  memcpy(m->inivol, hdr+128, 64);

  m->npat=npats+1;

  m->nord=nords;
  for (i=m->nord-1; i>=0; i--)
  {
    if (ords[i]<254)
      break;
    m->nord--;
  }
  if (!m->nord)
    return errFormMiss;

  for (i=0; i<m->nord; i++)
    if (ords[i]==255)
      break;
  for (; i>0; i--)
    if (ords[i-1]!=254)
      break;
  m->endord=i;

  m->orders=malloc(m->nord*sizeof(unsigned short));
  if (!m->orders)
    return errAllocMem;

  for (i=0; i<m->nord; i++)
    m->orders[i]=(ords[i]==254)?0xFFFF:(ords[i]>=npats)?npats:ords[i];

  m->patlens=malloc(m->npat*sizeof(unsigned short));
  m->patterns=malloc(m->npat*sizeof(unsigned char*));
  if (!m->patlens||!m->patterns)
    return errAllocMem;
  memset(m->patterns, 0, m->npat*sizeof(unsigned char*));

  for (k=0; k<m->npat; k++)
  {
    unsigned long off=(k<npats)?rd32(patoff+4*k):0;
    unsigned short patlen=0, patrows=0;
    if (off)
    {
      patlen=rd16(file->data+off);
      patrows=rd16(file->data+off+2);
    }
    if (!off || !patrows)
    {
      m->patlens[k]=64;
      m->patterns[k]=malloc(64);
      if (!m->patterns[k])
        return errAllocMem;
      memset(m->patterns[k], 0, 64);
      continue;
    }

    const unsigned char *pp=file->data+off+8;
    const unsigned char *ppend=pp+patlen;

    m->patlens[k]=patrows;
    m->patterns[k]=malloc((6*64+1)*patrows);
    if (!m->patterns[k])
      return errAllocMem;

    unsigned char lastmask[64]={0};
    unsigned char lastnote[64]={0};
    unsigned char lastins[64]={0};
    unsigned char lastvolpan[64]={0};
    unsigned char lastcmd[64]={0};
    unsigned char lastdata[64]={0};
    unsigned char *wp=m->patterns[k];
    for (i=0; i<patrows; i++)
    {
      int nent=0;
      while (pp<ppend)
      {
        int chvar=*pp++;
        if (!chvar)
          break;
        int chn=(chvar-1)&63;

        if (chvar&128)
          lastmask[chn]=*pp++;
        int c=lastmask[chn];
        if (!c)
          continue;
        if (m->nchan<=chn)
          m->nchan=chn+1;
        if (c&1)
        {
          lastnote[chn]=(*pp<=120)?(*pp+1):*pp;
          pp++;
        }
        if (c&2)
          lastins[chn]=*pp++;
        if (c&4)
          lastvolpan[chn]=1+*pp++;
        if (c&8)
        {
          lastcmd[chn]=*pp++;
          lastdata[chn]=*pp++;
        }
        if (nent++>=64)
          continue;
        *wp++=chn+1;
        *wp++=(c&0x11)?lastnote[chn]:0;
        *wp++=(c&0x22)?lastins[chn]:0;
        *wp++=(c&0x44)?lastvolpan[chn]:0;
        *wp++=(c&0x88)?lastcmd[chn]:0;
        *wp++=(c&0x88)?lastdata[chn]:0;
      }
      *wp++=0;
    }
    unsigned char *shrunk=realloc(m->patterns[k], wp-m->patterns[k]);
    if (shrunk)
      m->patterns[k]=shrunk;
  }

  if (!m->nchan)
    return errFormSupp;

  m->nsamp=nsmps;
  m->nsampi=0;
  if (nsmps)
  {
    m->sampleinfos=malloc(nsmps*sizeof(sampleinfo));
    m->samples=malloc(nsmps*sizeof(itpsample));
    if (!m->sampleinfos||!m->samples)
      return errAllocMem;
    memset(m->sampleinfos, 0, nsmps*sizeof(sampleinfo));
    memset(m->samples, 0, nsmps*sizeof(itpsample));
  }

  for (i=0; i<nsmps; i++)
  {
    const unsigned char *sh=file->data+rd32(sampoff+4*i);
    itpsample *sp=&m->samples[i];
    unsigned char sflags=sh[0x12];
    unsigned char cvt=sh[0x2E];
    unsigned long c5spd=rd32(sh+0x3C);

    copyname(sp->name, sh+0x14);
    sp->handle=0xFFFF;

    if (!(sflags&1))
      continue;

    if (!c5spd)
      c5spd=8363;

    sampleinfo *sip=&m->sampleinfos[m->nsampi];
    sp->handle=m->nsampi;
    sp->gvl=sh[0x11];
    sp->vol=sh[0x13];
    sp->dfp=sh[0x2F];
    sp->vis=sh[0x4C];
    sp->vid=sh[0x4D];
    sp->vir=sh[0x4E];
    sp->vit=sh[0x4F];
    sp->normnote=-mcpGetNote8363(c5spd);
    sp->packed=(sflags&8)?1:0;

    int is16=(sflags&2)?1:0;
    sip->length=rd32(sh+0x30);
    sip->loopstart=rd32(sh+0x34);
    sip->loopend=rd32(sh+0x38);
    sip->sloopstart=rd32(sh+0x40);
    sip->sloopend=rd32(sh+0x44);
    sip->samprate=8363;
    sip->type=(is16?mcpSamp16Bit:0)|
              ((cvt&1)?0:mcpSampUnsigned)|
              ((sflags&0x10)?mcpSampLoop:0)|
              ((sflags&0x40)?mcpSampBiDi:0)|
              ((sflags&0x20)?mcpSampSLoop:0)|
              ((sflags&0x80)?mcpSampSBiDi:0);

    sip->ptr=malloc((sip->length+512)<<is16);
    if (!sip->ptr)
      return errAllocMem;
    m->nsampi++;

    bf_seek(file, rd32(sh+0x48));
    if (sp->packed)
    {
      if (is16)
        itpDecompress16(file, sip->ptr, sip->length, m->deltapacked);
      else
        itpDecompress8(file, sip->ptr, sip->length, m->deltapacked);
    }
    else
    {
      bf_read(file, sip->ptr, sip->length<<is16);
      if (is16)
        sip->type|=mcpSampBigEndian;
      if (cvt&4)
        sip->type|=mcpSampDelta;
    }
  }

  m->ninst=(flags&4)?nins:nsmps;
  if (!m->ninst)
    return errFormSupp;
  m->instruments=malloc(m->ninst*sizeof(itpinstrument));
  if (!m->instruments)
    return errAllocMem;
  memset(m->instruments, 0, m->ninst*sizeof(itpinstrument));

  for (k=0; k<m->ninst; k++)
  {
    itpinstrument *ip=&m->instruments[k];
    ip->handle=k;

    if (!(flags&4))
    {
      for (i=0; i<120; i++)
      {
        ip->keytab[i][0]=i;
        ip->keytab[i][1]=k+1;
      }
      memcpy(ip->name, m->samples[k].name, 27);
      ip->dfp=0x80;
      ip->gbv=128;
      continue;
    }

    const unsigned char *ih=file->data+rd32(insoff+4*k);
    copyname(ip->name, ih+0x20);
    ip->nna=ih[0x11];
    ip->dct=ih[0x12];
    ip->dca=ih[0x13];
    ip->fadeout=rd16(ih+0x14);
    ip->pps=ih[0x16];
    ip->ppc=ih[0x17];
    ip->gbv=ih[0x18];
    ip->dfp=ih[0x19];
    ip->rv=ih[0x1A];
    ip->rp=ih[0x1B];
    ip->ifp=ih[0x3A];
    ip->ifr=ih[0x3B];
    ip->mch=ih[0x3C];
    ip->mpr=ih[0x3D];
    ip->midibnk=rd16(ih+0x3E);
    memcpy(ip->keytab, ih+0x40, 120*2);

    for (i=0; i<3; i++)
    {
      const unsigned char *ie=ih+0x130+i*82;
      itpenvelope *e=&ip->envs[i];
      unsigned char eflags=ie[0];
      int num=ie[1];
      if (num>25)
        num=25;
      e->type=((eflags&1)?itpEnvActive:0)|
              ((eflags&2)?itpEnvLooped:0)|
              ((eflags&4)?itpEnvSLooped:0)|
              ((eflags&8)?itpEnvCarry:0)|
              ((eflags&128)?itpEnvFilter:0);
      if (!num)
        e->type&=~itpEnvActive;
      e->len=num?(num-1):0;
      e->loops=(ie[2]<=e->len)?ie[2]:e->len;
      e->loope=(ie[3]<=e->len)?ie[3]:e->len;
      e->sloops=(ie[4]<=e->len)?ie[4]:e->len;
      e->sloope=(ie[5]<=e->len)?ie[5]:e->len;

      for (j=0; j<num; j++)
      {
        e->y[j]=(signed char)ie[6+j*3];
        e->x[j]=rd16(ie+6+j*3+1);
      }
    }
  }

  return errOk;
}
