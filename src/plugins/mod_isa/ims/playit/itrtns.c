// OpenCP Module Player
// copyright (c) '94-'98 Niklas Beisert <nbeisert@physik.tu-muenchen.de>
//
// ITPlay auxiliary routines
//
// revision history: (please note changes here)
//  -nb980510   Niklas Beisert <nbeisert@physik.tu-muenchen.de>
//    -first release

// modified for c99 and Atari by agranlund 2026

#include <stdlib.h>
#include <string.h>
#define ITPLAY_INTERNAL
#include "itplay.h"

void itpFreeModule(itmodule *m)
{
  int i;
  if (m->sampleinfos)
  {
    for (i=0; i<m->nsampi; i++)
      free(m->sampleinfos[i].ptr);
    free(m->sampleinfos);
  }
  free(m->samples);
  free(m->instruments);
  if (m->patterns)
  {
    for (i=0; i<m->npat; i++)
      free(m->patterns[i]);
    free(m->patterns);
  }
  free(m->patlens);
  free(m->orders);
  memset(m, 0, sizeof(itmodule));
}

void itpOptimizePatLens(itmodule *m)
{
  unsigned short *lastrows=malloc(m->npat*sizeof(unsigned short));
  if (!lastrows)
    return;
  memset(lastrows, 0, m->npat*sizeof(unsigned short));
  int i;
  for (i=0; i<m->nord; i++)
  {
    if (m->orders[i]==0xFFFF)
      continue;
    unsigned char *t=m->patterns[m->orders[i]];
    unsigned char first=0;
    int row=0;
    int newpat=-1;
    int newrow=0;
    while (row<m->patlens[m->orders[i]])
    {
      if (!*t++)
      {
        if (newpat!=-1)
        {
          while ((newpat<m->nord)&&(m->orders[newpat]==0xFFFF))
            newpat++;
          if (newpat>=m->nord)
          {
            newpat=0;
            newrow=0;
          }
          if ((newrow>=m->patlens[m->orders[newpat]]))
          {
            newpat++;
            newrow=0;
          }
          if (newpat>=m->nord)
            newpat=0;
          if (newrow)
            lastrows[m->orders[newpat]]=m->patlens[m->orders[newpat]]-1;
          if (!first)
          {
            first=1;
            if (!lastrows[m->orders[i]])
               lastrows[m->orders[i]]=row;
          }
        }
        row++;
        newpat=-1;
      }
      else
      {
        switch (t[3])
        {
        case cmdJump:
          newpat=t[4];
          newrow=0;
          break;
        case cmdBreak:
          if (newpat==-1)
            newpat=i+1;
          newrow=t[4];
          break;
        }
        t+=5;
      }
    }
    if (!first)
      lastrows[m->orders[i]]=m->patlens[m->orders[i]]-1;
  }

  for (i=0; i<m->npat; i++)
    m->patlens[i]=lastrows[i]+1;
  free(lastrows);
}
