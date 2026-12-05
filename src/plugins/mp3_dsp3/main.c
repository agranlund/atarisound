//------------------------------------------------------------------------------
// MP3 plugin, for Raven with DSP56303
// 2026, anders.granlund
//------------------------------------------------------------------------------
//  This program is free software; you can redistribute it and/or modify
//  it under the terms of the GNU General Public License as published by
//  the Free Software Foundation; either version 2 of the License, or
//  (at your option) any later version.
//
//  This program is distributed in the hope that it will be useful,
//  but WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//  GNU General Public License for more details.
//
//  You should have received a copy of the GNU General Public License
//  along with this program; if not, write to the Free Software
//  Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
//------------------------------------------------------------------------------
#include <stdio.h>
#include <string.h>
#include <mint/osbind.h>
#include <mint/cookie.h>
#include <mint/falcon.h>
#include "plugin.h"

#define C_RAVN          0x5241564EL

#define DSP_REG(o)      (*(volatile uint8_t*)(0x20000200UL + (o)))
#define DSP_ISR         DSP_REG(0x08)
#define DSP_TXH         DSP_REG(0x14)
#define DSP_TXM         DSP_REG(0x18)
#define DSP_TXL         DSP_REG(0x1c)
#define ISR_TXDE        0x02
#define ISR_HF2         0x08
#define ISR_HF3         0x10

#define CMD_INIT        1
#define CMD_DECODE      2
#define CMD_PAUSE       3
#define CMD_RESUME      4
#define CMD_VOLUME      5

#define FRAME_SAMPLES   1152
#define INBUF_WORDS     662
#define BITRES_MAX      4096
#define SCAN_BUDGET     4096

extern const uint8_t mp3_dspProg[];
extern const uint8_t mp3_dspProgEnd[];

static const uint16_t kbpsTab[16] = { 0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0 };
static const uint16_t hzTab[4] = { 44100, 48000, 32000, 0 };

// 1.5dB steps, same as XBIOS attenuation
static const uint32_t volTab[16] = {
    0x7FFFFF, 0x6BB2D6, 0x5A9DF8, 0x4C3EA8, 0x4026E7, 0x35FA27, 0x2D6A86, 0x263680,
    0x2026F3, 0x1B0D7B, 0x16C311, 0x1326DD, 0x101D3F, 0x0D8EF6, 0x0B6873, 0x099941
};

static const uint8_t* id3;
static const uint8_t* data;
static uint32_t dataStart;
static uint32_t dataEnd;
static uint32_t dataPos;

static uint8_t  freqBits;
static uint32_t fileHz;
static uint16_t fileChannels;
static uint16_t fileKbps;
static uint32_t fileLengthMs;
static bool     fileVbr;

static uint8_t  bitres[33 + BITRES_MAX + 3];
static uint32_t resLen;

static bool     dspLocked;
static int16_t  dspAbility;
static uint8_t  dspVol;
static bool     dspPaused;

static volatile uint8_t vol = 255;
static volatile bool paused;
static volatile bool eof;
static bool     looping;

static volatile uint32_t framesSent;
static uint32_t clockTicks;
static uint32_t clockStart;


// -----------------------------------------------------------------------
static inline void dspPut(uint32_t w) {
    while (!(DSP_ISR & ISR_TXDE)) { }
    DSP_TXH = w >> 16;
    DSP_TXM = w >> 8;
    DSP_TXL = w;
}

static void dspPutBytes(const uint8_t* p, uint32_t words) {
    while (words--) {
        while (!(DSP_ISR & ISR_TXDE)) { }
        DSP_TXH = p[0];
        DSP_TXM = p[1];
        DSP_TXL = p[2];
        p += 3;
    }
}

// -----------------------------------------------------------------------
static uint32_t frameSize(const uint8_t* h) {
    // DelfMPEG supports MPEG-1 layer III only
    if ((h[0] != 0xff) || ((h[1] & 0xfe) != 0xfa)) {
        return 0;
    }
    uint32_t kbps = kbpsTab[h[2] >> 4];
    uint32_t hz = hzTab[(h[2] >> 2) & 3];
    if (!kbps || !hz) {
        return 0;
    }
    return (144000UL * kbps) / hz + ((h[2] >> 1) & 1);
}

static uint32_t bits12(const uint8_t* p, uint32_t pos) {
    const uint8_t* b = &p[pos >> 3];
    uint32_t v = ((uint32_t)b[0] << 16) | ((uint32_t)b[1] << 8) | b[2];
    return ((v << (pos & 7)) & 0xffffff) >> 12;
}

static bool sendFrame(void) {
    for (uint32_t budget = SCAN_BUDGET; budget; budget--) {
        if (dataPos + 4 > dataEnd) {
            if (!looping) {
                return false;
            }
            dataPos = dataStart;
        }
        const uint8_t* h = &data[dataPos];
        uint32_t size = frameSize(h);
        if (!size || ((h[2] & 0x0c) != freqBits) || (dataPos + size > dataEnd)) {
            dataPos++;
            continue;
        }
        dataPos += size;

        bool mono = (h[3] & 0xc0) == 0xc0;
        uint32_t hdrLen = (h[1] & 1) ? 4 : 6;
        uint32_t siLen = mono ? 17 : 32;
        if (size < hdrLen + siLen + 32) {
            continue;
        }
        const uint8_t* si = &h[hdrLen];
        uint32_t slots = size - hdrLen - siLen;
        uint32_t mdb = ((uint32_t)si[0] << 1) | (si[1] >> 7);
        uint32_t md = mono ?
            (bits12(si, 18) + bits12(si, 77)) :
            (bits12(si, 20) + bits12(si, 79) + bits12(si, 138) + bits12(si, 197));

        // decoder input: side info at 0, main_data at 33
        memcpy(bitres, si, 32);
        uint8_t* res = &bitres[33];
        bool ok = (resLen >= mdb);
        if (ok) {
            memmove(res, &res[resLen - mdb], mdb);
            resLen = mdb;
        } else if (resLen + slots > BITRES_MAX) {
            resLen = 0;
        }
        memcpy(&res[resLen], &si[siLen], slots);
        resLen += slots;
        if (!ok) {
            continue;
        }

        uint32_t words = (33 + ((md + 7) >> 3) + 2) / 3;
        words = (words > INBUF_WORDS) ? INBUF_WORDS : words;
        uint32_t modext = ((h[3] & 0xc0) == 0x40) ? ((h[3] >> 4) & 3) : 0;
        dspPut(CMD_DECODE);
        dspPut(modext | (mono ? 4 : 0));
        dspPut(words);
        dspPutBytes(bitres, words);
        framesSent++;
        return true;
    }
    return true;
}

// -----------------------------------------------------------------------
static void mp3_tick(void) {
    if (dspPaused != paused) {
        dspPaused = paused;
        dspPut(dspPaused ? CMD_PAUSE : CMD_RESUME);
    }
    if (dspVol != vol) {
        dspVol = vol;
        dspPut(CMD_VOLUME);
        dspPut(volTab[(255 - dspVol) >> 4]);
    }
    if (dspPaused || eof || !(DSP_ISR & ISR_HF2)) {
        return;
    }
    if (!sendFrame()) {
        eof = true;
    }
}

// -----------------------------------------------------------------------
static void strTag(char* dst, const uint8_t* src) {
    int n = 30;
    memcpy(dst, src, n);
    while (n && (dst[n-1] == ' ' || dst[n-1] == 0)) { n--; }
    dst[n] = 0;
}

static uint32_t be32(const uint8_t* p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static uint32_t samplesToMs(uint32_t samples, uint32_t hz) {
    return ((samples / hz) * 1000) + (((samples % hz) * 1000) / hz);
}

// -----------------------------------------------------------------------
bool plg_init(void) {
    long cookie;
    if (Getcookie(C_RAVN, &cookie) != C_FOUND) {
        return false;
    }
    if (Dsp_GetWordSize() != 3) {
        return false;
    }
    dspAbility = Dsp_RequestUniqueAbility();
    return true;
}

bool plg_probe(const uint8_t* head, uint32_t size) {
    if (size < 4) {
        return false;
    }
    return (memcmp(head, "ID3", 3) == 0) || frameSize(head);
}

bool plg_load(uint8_t* d, uint32_t size) {
    data = d;
    dataStart = 0;
    dataEnd = size;
    id3 = NULL;
    if ((size > 10) && (memcmp(d, "ID3", 3) == 0)) {
        dataStart = 10 + (((d[6] & 0x7f) << 21) | ((d[7] & 0x7f) << 14) | ((d[8] & 0x7f) << 7) | (d[9] & 0x7f));
        dataStart += (d[5] & 0x10) ? 10 : 0;
    }
    if ((dataEnd >= dataStart + 128) && (memcmp(&d[dataEnd - 128], "TAG", 3) == 0)) {
        dataEnd -= 128;
        id3 = &d[dataEnd];
    }

    // first header followed by a matching one
    uint32_t fsize = 0;
    for (; dataStart + 4 <= dataEnd; dataStart++) {
        const uint8_t* h = &d[dataStart];
        fsize = frameSize(h);
        if (fsize) {
            uint32_t next = dataStart + fsize;
            if ((next + 4 > dataEnd) || (frameSize(&d[next]) && ((d[next + 2] & 0x0c) == (h[2] & 0x0c)))) {
                break;
            }
        }
    }
    if (dataStart + 4 > dataEnd) {
        return false;
    }

    const uint8_t* hdr = &d[dataStart];
    freqBits = hdr[2] & 0x0c;
    fileHz = hzTab[freqBits >> 2];
    fileKbps = kbpsTab[hdr[2] >> 4];
    fileChannels = ((hdr[3] & 0xc0) == 0xc0) ? 1 : 2;
    fileVbr = false;

    const uint8_t* xing = &hdr[4 + ((fileChannels == 1) ? 17 : 32)];
    if (((xing + 12) <= &d[dataEnd]) && ((memcmp(xing, "Xing", 4) == 0) || (memcmp(xing, "Info", 4) == 0))) {
        fileVbr = (xing[0] == 'X');
        fileLengthMs = (be32(&xing[4]) & 1) ? samplesToMs(be32(&xing[8]) * FRAME_SAMPLES, fileHz) : 0;
        dataStart += fsize;
    } else {
        fileLengthMs = ((dataEnd - dataStart) * 8) / fileKbps;
    }
    return true;
}

void plg_unload(void) {
    data = NULL;
}

void plg_info(plg_info_t* info) {
    strcpy(info->format[0], "MPEG-1 Layer 3");
    const char* ch = (fileChannels == 1) ? "mono" : "stereo";
    if (fileVbr) {
        snprintf(info->format[1], sizeof(info->format[1]), "VBR, %u Hz, %s", fileHz, ch);
    } else {
        snprintf(info->format[1], sizeof(info->format[1]), "%u kbps, %u Hz, %s", fileKbps, fileHz, ch);
    }
    strcpy(info->format[2], "DSP56303, output 44100 Hz");
    if (id3) {
        strTag(info->title, &id3[3]);
        strTag(info->artist, &id3[33]);
        strTag(info->comment, &id3[97]);
    }
    info->songs = 1;
    info->length = fileLengthMs;
}

bool plg_play(uint16_t song) {
    if (Dsp_Lock() != 0) {
        return false;
    }
    dspLocked = true;
    Dsp_ExecProg(mp3_dspProg, (mp3_dspProgEnd - mp3_dspProg) / 3, dspAbility);

    dspPaused = paused = false;
    dspVol = vol;
    dspPut(CMD_INIT);
    dspPut(freqBits >> 2);
    dspPut(CMD_VOLUME);
    dspPut(volTab[(255 - dspVol) >> 4]);

    dataPos = dataStart;
    resLen = 0;
    eof = false;
    framesSent = 0;
    clockTicks = 0;
    hw_hookTimerC(mp3_tick);
    clockStart = hw_hz200;
    return true;
}

void plg_stop(void) {
    hw_unhookTimerC();
    if (dspLocked) {
        dspPut(CMD_PAUSE);
        Dsp_Unlock();
        dspLocked = false;
    }
}

void plg_pause(bool pause) {
    if (pause == paused) {
        return;
    }
    if (pause) {
        clockTicks += hw_hz200 - clockStart;
    } else {
        clockStart = hw_hz200;
    }
    paused = pause;
}

int32_t plg_update(void) {
    if (eof && ((DSP_ISR & (ISR_HF2 | ISR_HF3)) == (ISR_HF2 | ISR_HF3))) {
        return PLG_DONE;
    }
    return PLG_PLAYING;
}

uint32_t plg_time(void) {
    uint32_t ms = (clockTicks + (paused ? 0 : (hw_hz200 - clockStart))) * 5;
    uint32_t sent = fileHz ? samplesToMs(framesSent * FRAME_SAMPLES, fileHz) : 0;
    return (ms < sent) ? ms : sent;
}

bool plg_loop(bool loop) {
    looping = loop;
    return true;
}

bool plg_volume(uint8_t v) {
    vol = v;
    return true;
}
