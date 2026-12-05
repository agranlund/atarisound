//------------------------------------------------------------------------------
// MP3 plugin
// 2026, anders.granlund
//------------------------------------------------------------------------------
//  This library is free software; you can redistribute it and/or
//  modify it under the terms of the GNU Lesser General Public
//  License as published by the Free Software Foundation; either
//  version 2.1 of the License, or (at your option) any later version.
//
//  This library is distributed in the hope that it will be useful,
//  but WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
//  Lesser General Public License for more details.
//
//  You should have received a copy of the GNU Lesser General Public
//  License along with this library; if not, write to the Free Software
//  Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
//------------------------------------------------------------------------------
#include <stdio.h>
#include <string.h>
#include <mint/osbind.h>
#include <mint/cookie.h>
#include <mint/falcon.h>
#include "plugin.h"
#include "minimp3.h"

#ifndef C_strk
#define C_strk 0x7374726BL
#endif
#include "usound.h"

#define FRAME_SAMPLES       1152
#define PREFILL_FRAMES      4
#define DMABUF_MS           4000
#define CAL_MIN_TICKS       400

extern void     mp3_timerVec(void);
extern void     mp3_safeCall(void(*fn)(void));
extern int16_t  mp3_fpuInfo;

static const uint8_t* id3;
static const uint8_t* data;
static uint32_t dataStart;
static uint32_t dataEnd;
static uint32_t dataPos;

static uint32_t fileHz;
static uint16_t fileChannels;
static uint16_t fileKbps;
static uint32_t fileLengthMs;
static bool     fileVbr;

static mp3dec_t dec;
static int16_t  decBuf[2 + MINIMP3_MAX_SAMPLES_PER_FRAME];
static uint32_t decHz;
static uint16_t decChannels;

static USoundContext usound;
static void* dmaBufMem;
static uint32_t* dmaBuf;
static uint32_t dmaBufLen;
static uint16_t dmaBufShift;
static uint32_t wrPos;
static uint32_t rdPos;
static uint32_t outHz;
static uint32_t outMax;

static uint32_t resamplePos;
static uint32_t resampleStep;

static uint32_t rateHz;
static uint32_t rate200;
static uint32_t estTick;
static uint32_t estAcc;
static uint32_t realTick;
static uint32_t realPlayed;
static uint32_t calTick;
static uint32_t calPlayed;
static bool calValid;

static volatile uint32_t totalPlayed;
static volatile uint32_t totalWritten;

static volatile bool eof;
static volatile bool paused;
static bool looping;
static bool infoChanged;


// -----------------------------------------------------------------------
static void updatePlayPos(void) {
    long ptrs[4];
    Buffptr(ptrs);
    uint32_t now = hw_hz200;
    uint16_t sr = hw_disableInterrupts();
    uint32_t pos = ((uint32_t)ptrs[0] - (uint32_t)dmaBuf) >> dmaBufShift;
    if (pos <= dmaBufLen) {
        pos = (pos == dmaBufLen) ? 0 : pos;
        int32_t d = (int32_t)pos - (int32_t)rdPos;
        d = (d < 0) ? (d + dmaBufLen) : d;
        d = (d > (int32_t)(dmaBufLen >> 1)) ? (d - dmaBufLen) : d;
        totalPlayed += d;
        rdPos = pos;

        estTick = realTick = now;
        estAcc = 0;
        realPlayed = totalPlayed;
    }
    hw_restoreInterrupts(sr);
}

static void estimatePlayPos(void) {
    uint32_t now = hw_hz200;
    estAcc += (now - estTick) * rate200;
    estTick = now;
    uint32_t n = estAcc >> 8;
    estAcc &= 0xff;
    totalPlayed += n;
    rdPos += n;
    while (rdPos >= dmaBufLen) {
        rdPos -= dmaBufLen;
    }
}

static void calibratePlayPos(void) {
    
    if (!calValid) {
        calTick = realTick;
        calPlayed = realPlayed;
        calValid = true;
        return;
    }
    uint32_t dt = realTick - calTick;
    if (dt >= CAL_MIN_TICKS) {
        uint32_t dp = realPlayed - calPlayed;
        rate200 = ((dp / dt) << 8) + (((dp % dt) << 8) / dt);
    }
}

// -----------------------------------------------------------------------
static void writeSilence(uint32_t n) {
    if (dmaBufShift == 1) {
        int16_t* dst = (int16_t*)dmaBuf + wrPos;
        int16_t* end = (int16_t*)dmaBuf + dmaBufLen;
        while (n--) {
            *dst++ = 0;
            dst = (dst == end) ? (int16_t*)dmaBuf : dst;
        }
        wrPos = dst - (int16_t*)dmaBuf;
        return;
    }
    uint32_t* dst = &dmaBuf[wrPos];
    uint32_t* end = &dmaBuf[dmaBufLen];
    while (n--) {
        *dst++ = 0;
        dst = (dst == end) ? dmaBuf : dst;
    }
    wrPos = dst - dmaBuf;
}

static uint32_t writeFrameMono(uint32_t n) {
    int16_t* dst = (int16_t*)dmaBuf + wrPos;
    int16_t* end = (int16_t*)dmaBuf + dmaBufLen;
    uint32_t out = 0;

    if (resampleStep == 0x10000) {
        const int16_t* s = &decBuf[2];
        for (uint32_t i = 0; i < n; i++) {
            *dst++ = *s++;
            dst = (dst == end) ? (int16_t*)dmaBuf : dst;
        }
        out = n;
    } else {
        uint32_t p = resamplePos;
        uint32_t lim = n << 16;
        const int16_t* s = &decBuf[1];
        for (; p < lim; p += resampleStep, out++) {
            const int16_t* a = &s[p >> 16];
            int32_t f = (p & 0xffff) >> 1;
            *dst++ = a[0] + (((a[1] - a[0]) * f) >> 15);
            dst = (dst == end) ? (int16_t*)dmaBuf : dst;
        }
        decBuf[1] = s[n];
        resamplePos = p - lim;
    }
    wrPos = dst - (int16_t*)dmaBuf;
    return out;
}

static uint32_t writeFrame(int ch, uint32_t n) {
    if (dmaBufShift == 1) {
        return writeFrameMono(n);
    }
    uint32_t* dst = &dmaBuf[wrPos];
    uint32_t* end = &dmaBuf[dmaBufLen];
    uint32_t out = 0;

    if (resampleStep == 0x10000) {
        const int16_t* s = &decBuf[2];
        if (ch == 2) {
            const uint32_t* s32 = (const uint32_t*)s;
            for (uint32_t i = 0; i < n; i++) {
                *dst++ = *s32++;
                dst = (dst == end) ? dmaBuf : dst;
            }
        } else {
            for (uint32_t i = 0; i < n; i++) {
                uint16_t v = *s++;
                *dst++ = ((uint32_t)v << 16) | v;
                dst = (dst == end) ? dmaBuf : dst;
            }
        }
        out = n;
    } else {
        // linear interpolation, index 0 is the last sample of the previous frame
        uint32_t p = resamplePos;
        uint32_t lim = n << 16;
        if (ch == 2) {
            const int16_t* s = &decBuf[0];
            for (; p < lim; p += resampleStep, out++) {
                const int16_t* a = &s[(p >> 16) << 1];
                int32_t f = (p & 0xffff) >> 1;
                int32_t l = a[0] + (((a[2] - a[0]) * f) >> 15);
                int32_t r = a[1] + (((a[3] - a[1]) * f) >> 15);
                *dst++ = ((uint32_t)l << 16) | (r & 0xffff);
                dst = (dst == end) ? dmaBuf : dst;
            }
            decBuf[0] = s[n << 1];
            decBuf[1] = s[(n << 1) + 1];
        } else {
            const int16_t* s = &decBuf[1];
            for (; p < lim; p += resampleStep, out++) {
                const int16_t* a = &s[p >> 16];
                int32_t f = (p & 0xffff) >> 1;
                uint16_t v = a[0] + (((a[1] - a[0]) * f) >> 15);
                *dst++ = ((uint32_t)v << 16) | v;
                dst = (dst == end) ? dmaBuf : dst;
            }
            decBuf[1] = s[n];
        }
        resamplePos = p - lim;
    }
    wrPos = dst - dmaBuf;
    return out;
}

static uint32_t decodeFrame(void) {
    bool restarted = false;
    while (1) {
        if (dataPos >= dataEnd) {
            if (!looping || restarted) {
                return 0;
            }
            restarted = true;
            dataPos = dataStart;
        }

        mp3dec_frame_info_t info;
        int n = mp3dec_decode_frame(&dec, &data[dataPos], dataEnd - dataPos, &decBuf[2], &info);
        dataPos = info.frame_bytes ? (dataPos + info.frame_bytes) : dataEnd;
        if (n) {
            return writeFrame(info.channels, n);
        }
    }
}

static void updateDmaBuf(void) {

    int32_t free = (int32_t)rdPos - (int32_t)wrPos;
    free = (free <= 0) ? (free + dmaBufLen) : free;
    int32_t guard = dmaBufLen >> 1;
    uint32_t avail = (free > guard) ? (free - guard) : 0;

    if (avail < outMax) {
        return;
    }
    if (!eof) {
        uint32_t n = decodeFrame();
        if (n) {
            totalWritten += n;
            return;
        }
        eof = true;
    }
    writeSilence(outMax);
}

static void fillDmaBuf(void) {
    for (int i = 0; i < PREFILL_FRAMES; i++) {
        updateDmaBuf();
    }
}

static void reverseDmaBuf(uint32_t* a, uint32_t* b) {
    while (a < --b) {
        uint32_t t = *a; *a++ = *b; *b = t;
    }
}

static void reverseDmaBuf16(int16_t* a, int16_t* b) {
    while (a < --b) {
        int16_t t = *a; *a++ = *b; *b = t;
    }
}

// -----------------------------------------------------------------------
void mp3_tick(void) {
    if (paused) {
        return;
    }
    // called from interrupt avoid bios/xbios calls
    estimatePlayPos();
    updateDmaBuf();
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
    long cpu = 0;
    long fpu = 0;

    if ((Getcookie(C__CPU, &cpu) != C_FOUND) || (cpu < 40)) {
        return false;
    }

    if (Getcookie(C__FPU, &fpu) != C_FOUND) {
        return false;
    }

    fpu >>= 16;
    if (fpu & 0x10) {
        mp3_fpuInfo = 2;
    } else if (fpu & 0x08) {
        mp3_fpuInfo = 0;
    } else {
        mp3_fpuInfo = -1;
        return false;
    }
    return true;
}

bool plg_probe(const uint8_t* head, uint32_t size) {
    if (size < 4) {
        return false;
    }
    return (memcmp(head, "ID3", 3) == 0) || ((head[0] == 0xff) && ((head[1] & 0xe0) == 0xe0));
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
    if (dataStart >= dataEnd) {
        return false;
    }

    mp3dec_frame_info_t info;
    mp3dec_init(&dec);
    int samples = mp3dec_decode_frame(&dec, &data[dataStart], dataEnd - dataStart, NULL, &info);
    if (!samples) {
        return false;
    }
    dataStart += info.frame_offset;
    decHz = info.hz;
    fileHz = decHz << MINIMP3_RATE_SHIFT;
    fileKbps = info.bitrate_kbps;
    fileVbr = false;

    const uint8_t* hdr = &data[dataStart];
    bool mpeg1 = (hdr[1] & 0x08) != 0;
    bool mono = (hdr[3] & 0xc0) == 0xc0;
    fileChannels = mono ? 1 : 2;
    decChannels = info.channels;
    const uint8_t* xing = &hdr[4 + (mpeg1 ? (mono ? 17 : 32) : (mono ? 9 : 17))];
    if (((xing + 12) <= &data[dataEnd]) && ((memcmp(xing, "Xing", 4) == 0) || (memcmp(xing, "Info", 4) == 0)) && (be32(&xing[4]) & 1)) {
        fileVbr = (xing[0] == 'X');
        fileLengthMs = samplesToMs(be32(&xing[8]) * samples, decHz);
    } else {
        fileLengthMs = fileKbps ? (((dataEnd - dataStart) * 8) / fileKbps) : 0;
    }
    return true;
}

void plg_unload(void) {
    data = NULL;
}

void plg_info(plg_info_t* info) {
    strcpy(info->format[0], (fileHz >= 32000) ? "MPEG-1 Layer 3" : (fileHz >= 16000) ? "MPEG-2 Layer 3" : "MPEG-2.5 Layer 3");
    const char* ch = (fileChannels == 1) ? "mono" : "stereo";
    if (fileVbr) {
        snprintf(info->format[1], sizeof(info->format[1]), "VBR, %u Hz, %s", fileHz, ch);
    } else {
        snprintf(info->format[1], sizeof(info->format[1]), "%u kbps, %u Hz, %s", fileKbps, fileHz, ch);
    }
    if (dmaBuf) {
        snprintf(info->format[2], sizeof(info->format[2]), "Output %u Hz", outHz);
    }
    if (id3) {
        strTag(info->title, &id3[3]);
        strTag(info->artist, &id3[33]);
        strTag(info->comment, &id3[97]);
    }
    info->songs = 1;
    info->length = fileLengthMs;
}

bool plg_play(uint16_t song) {
    USoundSpec have;
    USoundSpec want = { decHz, decChannels, USoundFormatSigned16MSB, 1024, 0 };
    if (!USoundInitXbios(&want, &have, &usound)) {
        return false;
    }
    if ((have.format != USoundFormatSigned16MSB) || (have.channels < decChannels)) {
        USoundDeinitXbios(&usound);
        return false;
    }

    outHz = have.frequency;
    dmaBufShift = (have.channels == 1) ? 1 : 2;
    dmaBufLen = ((outHz * DMABUF_MS) / 1000 + 3) & ~3;
    dmaBufMem = (void*)Mxalloc((dmaBufLen << dmaBufShift) + 16, MX_STRAM);
    if ((long)dmaBufMem == -ENOSYS) {
        dmaBufMem = (void*)Malloc((dmaBufLen << dmaBufShift) + 16);
    }
    if ((long)dmaBufMem <= 0) {
        dmaBufMem = NULL;
        USoundDeinitXbios(&usound);
        return false;
    }
    dmaBuf = (uint32_t*)(((uint32_t)dmaBufMem + 15) & ~15);
    memset(dmaBuf, 0, dmaBufLen << dmaBufShift);
    if (rateHz != outHz) {
        rateHz = outHz;
        rate200 = (outHz << 8) / 200;
    }
    calValid = false;
    estAcc = 0;

    resampleStep = (decHz << 16) / outHz;
    resamplePos = 0;
    outMax = (FRAME_SAMPLES << 16) / resampleStep + 2;
    decBuf[0] = decBuf[1] = 0;
    wrPos = rdPos = 0;
    totalPlayed = totalWritten = 0;
    eof = paused = false;
    dataPos = dataStart;
    mp3dec_init(&dec);
    mp3_safeCall(fillDmaBuf);

    Setbuffer(SR_PLAY, dmaBuf, (uint8_t*)dmaBuf + (dmaBufLen << dmaBufShift));
    Buffoper(SB_PLA_ENA | SB_PLA_RPT);
    estTick = hw_hz200;
    hw_hookTimerC(mp3_timerVec);
    infoChanged = true;
    return true;
}

void plg_stop(void) {
    hw_unhookTimerC();
    USoundDeinitXbios(&usound);
    if (dmaBufMem) {
        Mfree(dmaBufMem);
        dmaBufMem = NULL;
        dmaBuf = NULL;
    }
}

void plg_pause(bool pause) {
    if (pause == paused) {
        return;
    }
    if (pause) {
        paused = true;
        updatePlayPos();
        Buffoper(0);
        if (dmaBufShift == 1) {
            int16_t* r = (int16_t*)dmaBuf;
            reverseDmaBuf16(r, &r[rdPos]);
            reverseDmaBuf16(&r[rdPos], &r[dmaBufLen]);
            reverseDmaBuf16(r, &r[dmaBufLen]);
        } else {
            reverseDmaBuf(dmaBuf, &dmaBuf[rdPos]);
            reverseDmaBuf(&dmaBuf[rdPos], &dmaBuf[dmaBufLen]);
            reverseDmaBuf(dmaBuf, &dmaBuf[dmaBufLen]);
        }
        wrPos = (wrPos >= rdPos) ? (wrPos - rdPos) : (wrPos + dmaBufLen - rdPos);
        rdPos = 0;
    } else {
        Buffoper(SB_PLA_ENA | SB_PLA_RPT);
        calValid = false;
        estTick = hw_hz200;
        estAcc = 0;
        paused = false;
    }
}

int32_t plg_update(void) {
    if (dmaBuf && !paused) {
        updatePlayPos();
        calibratePlayPos();
    }
    if (eof && (totalPlayed >= totalWritten)) {
        return PLG_DONE;
    }
    if (infoChanged) {
        infoChanged = false;
        return PLG_INFO;
    }
    return PLG_PLAYING;
}

uint32_t plg_time(void) {
    return outHz ? samplesToMs(totalPlayed, outHz) : 0;
}

bool plg_loop(bool loop) {
    looping = loop;
    return true;
}
