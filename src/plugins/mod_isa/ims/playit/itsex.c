// OpenCP Module Player
// copyright (c) '94-'98 Niklas Beisert <nbeisert@physik.tu-muenchen.de>
//
// IT 2.14/2.15 sample decompression routines.
//
// revision history: (please note changes here)
//  -kb980717    Tammo Hinrichs <kb@nwn.de>
//    -first release
//
// the algorithm is (C) Jeffrey Lim aka Pulse.
// see the original OpenCP itsex.cpp for a full description.

// modified for c99 and Atari by agranlund 2026

#include <stdlib.h>
#include <string.h>
#include "imsrtns.h"
#include "binfile.h"
#include "itplay.h"

typedef unsigned char  byte;
typedef signed char    sbyte;
typedef unsigned short word;
typedef signed short   sword;
typedef unsigned long  dword;

static dword *sourcebuffer = NULL;
static dword *srcpos       = NULL;
static byte  srcrembits    = 0;

static dword readbits(byte b)
{
  dword value;
  if (b<=srcrembits)
  {
    value=*srcpos & ((1<<b)-1);
    *srcpos >>= b;
    srcrembits-=b;
  }
  else
  {
    dword nbits=b-srcrembits;
    value  =  *srcpos++;
    value |= ((*srcpos & ((1<<nbits)-1)) << srcrembits);
    *srcpos >>= nbits;
    srcrembits= 32-nbits;
  }
  return value;
}

static int readblock(binfile *f)
{
  unsigned char sz[2];
  bf_read(f, sz, 2);
  word size=sz[0]|(sz[1]<<8);
  int ndwords=(size>>2)+2;
  sourcebuffer=malloc(ndwords*sizeof(dword));
  if (!sourcebuffer)
    return 0;
  memset(sourcebuffer, 0, ndwords*sizeof(dword));
  bf_read(f, sourcebuffer, size);
  // bitstream is consumed as little-endian dwords
  int i;
  for (i=0; i<ndwords; i++)
    ims_swap32(&sourcebuffer[i]);
  srcpos=sourcebuffer;
  srcrembits=32;
  return 1;
}

static void freeblock()
{
  free(sourcebuffer);
  sourcebuffer=NULL;
}

int itpDecompress8(binfile *f, void *dst, int len, char it215)
{
  sbyte *destbuf;
  word blklen;
  word blkpos;
  byte width;
  word value;
  sbyte d1, d2;

  destbuf = (sbyte *)dst;
  if (!destbuf)
    return 0;

  memset(destbuf,0,len);
  sbyte *destpos=destbuf;

  while (len)
  {
    if (!readblock(f))
      return 0;
    blklen=(len<0x8000)?len:0x8000;
    blkpos=0;

    width=9;
    d1=d2=0;

    while (blkpos<blklen)
    {
      value = readbits(width);

      if (width<7)
      {
        if (value==(1<<(width-1)))
        {
          value = readbits(3)+1;
          width = (value<width)?value:value+1;
          continue;
        }
      }
      else if (width<9)
      {
        byte border = (0xFF>>(9-width)) - 4;

        if (value>border && value <=(border+8))
        {
          value-=border;
          width = (value<width)?value:value+1;
          continue;
        }
      }
      else if (width==9)
      {
        if (value & 0x100)
        {
          width=(value+1)&0xff;
          continue;
        }
      }
      else
      {
        freeblock();
        return 0;
      }

      sbyte v;
      if (width<8)
      {
        byte shift=8-width;
        v = (value<<shift);
        v>>=shift;
      }
      else
        v = (sbyte)value;

      d1+=v;
      d2+=d1;

      *(destpos++)=it215?d2:d1;
      blkpos++;
    }

    freeblock();
    len-=blklen;
  }

  return 1;
}

int itpDecompress16(binfile *f, void *dst, int len, char it215)
{
  sword *destbuf;
  word blklen;
  word blkpos;
  byte width;
  dword value;
  sword d1, d2;

  destbuf = (sword *)dst;
  if (!destbuf)
    return 0;

  memset(destbuf,0,len*2);
  sword *destpos=destbuf;

  while (len)
  {
    if (!readblock(f))
      return 0;
    blklen=(len<0x4000)?len:0x4000;
    blkpos=0;

    width=17;
    d1=d2=0;

    while (blkpos<blklen)
    {
      value = readbits(width);

      if (width<7)
      {
        if (value==(1<<(width-1)))
        {
          value = readbits(4)+1;
          width = (value<width)?value:value+1;
          continue;
        }
      }
      else if (width<17)
      {
        word border = (0xFFFF>>(17-width)) - 8;

        if (value>border && value <=(border+16))
        {
          value-=border;
          width = (value<width)?value:value+1;
          continue;
        }
      }
      else if (width==17)
      {
        if (value&0x10000)
        {
          width=(value+1)&0xff;
          continue;
        }
      }
      else
      {
        freeblock();
        return 0;
      }

      sword v;
      if (width<16)
      {
        byte shift=16-width;
        v = (value<<shift);
        v>>=shift;
      }
      else
        v = (sword)value;

      d1+=v;
      d2+=d1;

      *(destpos++)=it215?d2:d1;
      blkpos++;
    }

    freeblock();
    len-=blklen;
  }

  return 1;
}
