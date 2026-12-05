//-------------------------------------------------------------------------------------
// common api and utils for plugins
//-------------------------------------------------------------------------------------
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
//-------------------------------------------------------------------------------------

#include <mint/osbind.h>
#include <mint/cookie.h>
#include <mint/falcon.h>
#define ISA_EXCLUDE_LIB_MSDOS
#include "isa.h"
#include "plugin.h"
#include "conf.h"

#define VEC_TIMERC  ((volatile uint32_t*)0x114)

#define MFP_BASE    ((volatile uint8_t*)0xfffffa00)
#define MFP_CLOCK   2457600
#define MFP_IERA    0x07
#define MFP_IPRA    0x0b
#define MFP_ISRA    0x0f
#define MFP_IMRA    0x13
#define MFP_VR      0x17
#define MFP_TACR    0x19
#define MFP_TADR    0x1f
#define MFP_BIT_TA  0x20

extern volatile uint32_t hw_timerALock;
extern volatile uint32_t hw_timerAOld;
extern int32_t hw_timerAVecLock();
extern void hw_timerAVec();
extern void(*hw_timerCFunc)(void);

extern volatile uint32_t hw_timerCOld;
extern void hw_timerCVec();

#define WEAK __attribute__((weak))

// ------------------------------------------------------------------------------------------
WEAK bool     plg_probe(const uint8_t* head, uint32_t size) { return true; }
WEAK void     plg_work(void)            { }
WEAK uint32_t plg_time(void)            { return 0; }
WEAK bool     plg_seek(uint32_t ms)     { return false; }
WEAK bool     plg_loop(bool loop)       { return false; }

// same as mxPlay internal volume control
WEAK bool plg_volume(uint8_t vol) {
    int16_t atten = (255 - vol) & 0xF0;
    Soundcmd(0, atten);
    Soundcmd(1, atten);
    return true;
}

// ------------------------------------------------------------------------------------------
static int32_t mfpParamsFromHz(int32_t hz, uint16_t* ctrl, uint16_t* data) {
    const uint32_t dividers[8] = {1, 4, 10, 16, 50, 64, 100, 200};
    int32_t mindiff = 0xFFFFFF;
    int32_t result = hz;
    *ctrl = 1; *data = 1;
    for (int32_t i=7; i!=0; i--) {
        uint32_t val0 = MFP_CLOCK / dividers[i];
        for (int32_t j=1; j<256; j++) {
            int32_t val = val0 / j;
            int32_t diff = (hz > val) ? (hz - val) : (val - hz);
            if (diff < mindiff) {
                result = val;
                mindiff = diff;
                *ctrl = i;
                *data = j;
            }
            if (val < hz) {
                break;
            }
        }
    }
    return result;
}

static struct {
    volatile uint32_t* vec;
    uint8_t iera, imra, tacr, tadr;
} timerA;

uint32_t hw_hookTimerA(void(*func)(void), uint32_t hz)
{
    hw_unhookTimerA();
    uint16_t ctrl, data;
    uint32_t real_hz = mfpParamsFromHz(hz, &ctrl, &data);
    volatile uint8_t* mfp = MFP_BASE;
    uint16_t sr = hw_disableInterrupts();
    timerA.vec  = (volatile uint32_t*)(((mfp[MFP_VR] & 0xf0) + 13) * 4);
    timerA.iera = mfp[MFP_IERA];
    timerA.imra = mfp[MFP_IMRA];
    timerA.tacr = mfp[MFP_TACR];
    timerA.tadr = mfp[MFP_TADR];
    mfp[MFP_TACR] = 0;
    mfp[MFP_IERA] &= ~MFP_BIT_TA;
    hw_timerAOld = *timerA.vec;
    hw_timerAFunc = func;
    *timerA.vec = (uint32_t)hw_timerAVec;
    mfp[MFP_IPRA] = ~MFP_BIT_TA;
    mfp[MFP_ISRA] = ~MFP_BIT_TA;
    mfp[MFP_IERA] |= MFP_BIT_TA;
    mfp[MFP_IMRA] |= MFP_BIT_TA;
    mfp[MFP_TADR] = data;
    mfp[MFP_TACR] = ctrl;
    hw_restoreInterrupts(sr);
    return real_hz;
}

void hw_unhookTimerA()
{
    if (hw_timerAFunc == NULL) {
        return;
    }
    volatile uint8_t* mfp = MFP_BASE;
    uint16_t sr = hw_disableInterrupts();
    mfp[MFP_TACR] = 0;
    mfp[MFP_IERA] &= ~MFP_BIT_TA;
    *timerA.vec = hw_timerAOld;
    mfp[MFP_IPRA] = ~MFP_BIT_TA;
    mfp[MFP_ISRA] = ~MFP_BIT_TA;
    mfp[MFP_IMRA] = (mfp[MFP_IMRA] & ~MFP_BIT_TA) | (timerA.imra & MFP_BIT_TA);
    mfp[MFP_TADR] = timerA.tadr;
    mfp[MFP_TACR] = timerA.tacr;
    mfp[MFP_IERA] = (mfp[MFP_IERA] & ~MFP_BIT_TA) | (timerA.iera & MFP_BIT_TA);
    hw_timerAFunc = 0;
    hw_timerAOld = 0;
    hw_restoreInterrupts(sr);
}

bool hw_disableTimerA()
{
    return (hw_timerAVecLock() == 0) ? true : false;
}

void hw_restoreTimerA(bool enable)
{
    if (enable) {
        hw_timerALock = 0;
    }
}

// safe to call from inside the timer function itself
uint32_t hw_changeTimerA(uint32_t hz)
{
    volatile uint8_t* mfp = MFP_BASE;
    uint16_t ctrl, data;
    uint32_t real_hz = mfpParamsFromHz(hz, &ctrl, &data);
    bool ie = hw_disableTimerA();
    uint16_t sr = hw_disableInterrupts();
    mfp[MFP_TACR] = 0;
    mfp[MFP_TADR] = data;
    mfp[MFP_TACR] = ctrl;
    hw_restoreInterrupts(sr);
    hw_restoreTimerA(ie);
    return real_hz;
}

// ------------------------------------------------------------------------------------------
static bool timerCHooked = false;

void hw_hookTimerC(void(*func)(void))
{
    uint16_t sr = hw_disableInterrupts();
    if (!timerCHooked) {
        hw_hz200 = *(volatile uint32_t*)0x4ba;
        hw_timerCOld = *VEC_TIMERC;
        *VEC_TIMERC = (uint32_t)hw_timerCVec;
        timerCHooked = true;
    }
    hw_timerCFunc = func;
    hw_restoreInterrupts(sr);
}

void hw_unhookTimerC()
{
    if (!timerCHooked) {
        return;
    }
    uint16_t sr = hw_disableInterrupts();
    hw_timerCFunc = 0;

    volatile uint32_t* link = VEC_TIMERC;
    while (*link != (uint32_t)hw_timerCVec) {
        volatile uint32_t* xbra = (volatile uint32_t*)(*link - 12);
        if (xbra[0] != 0x58425241) {    // 'XBRA'
            link = 0;
            break;
        }
        link = &xbra[2];
    }
    if (link) {
        *link = hw_timerCOld;
        timerCHooked = false;
    }
    hw_restoreInterrupts(sr);
}

// ------------------------------------------------------------------------------------------
static volatile uint32_t* vblSlot = NULL;

bool hw_hookVbl(void(*func)(void))
{
    hw_unhookVbl();
    uint16_t sr = hw_disableInterrupts();
    volatile uint32_t* queue = *(volatile uint32_t**)0x456;
    uint16_t count = *(volatile uint16_t*)0x454;
    for (uint16_t i = 0; i < count; i++) {
        if (queue[i] == 0) {
            queue[i] = (uint32_t)func;
            vblSlot = &queue[i];
            break;
        }
    }
    hw_restoreInterrupts(sr);
    return (vblSlot != NULL);
}

void hw_unhookVbl()
{
    if (vblSlot) {
        uint16_t sr = hw_disableInterrupts();
        *vblSlot = 0;
        vblSlot = NULL;
        hw_restoreInterrupts(sr);
    }
}

// ------------------------------------------------------------------------------------------
#define DLY_TICKS       20          // 100ms
#define DLY_MAXCOUNT    1000000

static uint32_t dlyCount = DLY_MAXCOUNT;

static void dlyCalibrate(void)
{
    volatile uint32_t* hz200 = (volatile uint32_t*)0x4ba;
    uint32_t count = 0;
    uint32_t start = *hz200;
    while ((*hz200 == start) && (count < DLY_MAXCOUNT)) {
        count++;
    }
    count = 0;
    start = *hz200;
    do {
        __asm__ volatile ( "nop\n\tnop\n\tnop\n\tnop\n\tnop\n\tnop\n\tnop\n\tnop\n\tnop\n\tnop\n\t" : : : );
        __asm__ volatile ( "nop\n\tnop\n\tnop\n\tnop\n\tnop\n\tnop\n\tnop\n\tnop\n\tnop\n\tnop\n\t" : : : );
        count++;
    } while (((*hz200 - start) < DLY_TICKS) && (count < DLY_MAXCOUNT));
    dlyCount = count;
}

// busy loop, safe from interrupts
void hw_delay(uint32_t us)
{
    while (us) {
        uint32_t part = (us > 1000) ? 1000 : us;
        us -= part;
        for (uint32_t loops = 1 + ((dlyCount * part) / (DLY_TICKS * 5000)); loops; loops--) {
            __asm__ volatile ( "nop\n\tnop\n\tnop\n\tnop\n\tnop\n\tnop\n\tnop\n\tnop\n\tnop\n\tnop\n\t" : : : );
            __asm__ volatile ( "nop\n\tnop\n\tnop\n\tnop\n\tnop\n\tnop\n\tnop\n\tnop\n\tnop\n\tnop\n\t" : : : );
        }
    }
}


// ------------------------------------------------------------------------------------------
#ifdef DEBUG
#include <stdio.h>
#include <stdarg.h>
#define RV_PADDR_UART2  0x20000020UL

static bool dbg_raven = false;

static void raven_puts(const char* s) {
    while (*s) {
        while ((*((volatile uint8_t*)(RV_PADDR_UART2 + 0x14)) & (1 << 5)) == 0);
        *((volatile char*)(RV_PADDR_UART2 + 0x00)) = *s++;
    }
}

void hw_dprint(const char* fmt, ...) {
    static char buf[256];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    if (dbg_raven) {
        raven_puts(buf);
        raven_puts("\r\n");
    } else {
        printf("%s\r\n", buf);
    }
}
#endif

// libcmini Malloc chunk size
#ifndef PLG_HEAP_CHUNK
#define PLG_HEAP_CHUNK  (64 * 1024UL)
#endif
extern void __mallocChunkSize(size_t siz);

void hw_init() {
    __mallocChunkSize(PLG_HEAP_CHUNK);
    dlyCalibrate();
#ifdef DEBUG
    uint32_t cookie = 0;
    dbg_raven = (Getcookie(0x5241564EL, (long*)&cookie) == C_FOUND);
#endif
}

// ------------------------------------------------------------------------------------------
uint32_t hw_isaBase = 0;
isa_t* hw_isabus = NULL;

uint32_t hw_isaInit() {
    hw_isabus = isa_init();
    hw_isaBase = (hw_isabus && (hw_isabus->endian == ISA_ENDIAN_LELS)) ? hw_isabus->iobase : 0;
    return hw_isaBase;
}

isa_dev_t* hw_isaFindDev(const char* id, uint16_t idx) {
    return (id && hw_isabus) ? hw_isabus->find_dev(id, idx) : NULL;
}

uint16_t hw_isaPort(const char* dev_id, uint8_t dev_idx, uint8_t port_idx, uint16_t fallback) {
    isa_dev_t* dev = hw_isaFindDev(dev_id, dev_idx);
    return dev ? dev->port[port_idx] : fallback;
}

uint8_t hw_isaIrq(const char* dev_id, uint8_t dev_idx, uint8_t irq_idx, uint8_t fallback) {
    isa_dev_t* dev = hw_isaFindDev(dev_id, dev_idx);
    return dev ? dev->irq[irq_idx] : fallback;
}

static void (*isaIrqFunc)(void);
static uint8_t isaIrqNum;

bool hw_hookIsaInterrupt(void(*func)(void), uint16_t inum) {
    hw_unhookIsaInterrupt();
    isa_t* isa = isa_get();
    if (!hw_isabus || !func || !hw_isabus->irq_attach(inum, func)) {
        return false;
    }
    isaIrqFunc = func;
    isaIrqNum = inum;
    return true;
}

void hw_unhookIsaInterrupt() {
    if (isaIrqFunc) {
        hw_isabus->irq_remove(isaIrqNum, isaIrqFunc);
        isaIrqFunc = NULL;
    }
}
