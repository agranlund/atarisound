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

#ifndef _PLUGIN_API_H_
#define _PLUGIN_API_H_

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#ifndef _ISA_H_
#define ISA_EXCLUDE_LIB
#include "isa.h"
#undef ISA_EXCLUDE_LIB
#endif

typedef struct {
    char        format[3][38];
    char        title[31];
    char        artist[31];
    char        comment[31];
    uint16_t    songs;
    uint32_t    length;
} plg_info_t;

// plg_update return codes
#define PLG_PLAYING      0
#define PLG_DONE         1
#define PLG_INFO         2          // request new call to plg_info
#define PLG_ERROR       -1

// mandatory callbacks
extern bool     plg_init(void);
extern bool     plg_load(uint8_t* data, uint32_t size);
extern void     plg_unload(void);
extern void     plg_info(plg_info_t* info);
extern bool     plg_play(uint16_t song);
extern void     plg_stop(void);
extern void     plg_pause(bool pause);
extern int32_t  plg_update(void);

// optional callbacks
extern bool     plg_probe(const uint8_t* head, uint32_t size);  // verify file header contents
extern void     plg_work(void);                                 // usermode periodic work
extern uint32_t plg_time(void);                                 // elapsed ms, default 0
extern bool     plg_seek(uint32_t ms);                          // false = unsupported
extern bool     plg_loop(bool loop);                            // false = unsupported
extern bool     plg_volume(uint8_t vol);                        // default sets XBIOS attenuation


// -----------------------------------------------------------------------
// hw functions for the most part expect to be called in super
// -----------------------------------------------------------------------

extern void hw_init();
extern void hw_delay(uint32_t us);

static inline uint16_t hw_disableInterrupts() {
    uint16_t oldsr;
    __asm__ __volatile__(
        " move.w    sr,%0\n\t"
        " or.w      #0x0700,sr\n\t"
    : "=d"(oldsr) : : "cc", "memory" );
    return oldsr & 0x0F00;
}

static inline void hw_restoreInterrupts(uint16_t oldsr) {
    __asm__ __volatile__(
        " move.w    sr,d0\n\t"
        " and.w     #0xF0FF,d0\n\t"
        " or.w      %0,d0\n\t"
        " move.w    d0,sr\n\t"
    : : "d"(oldsr) : "d0", "cc", "memory" );
}

static inline uint16_t swap16(uint16_t le) { return __builtin_bswap16(le); }
static inline uint32_t swap32(uint32_t le) { return __builtin_bswap32(le); }


// -----------------------------------------------------------------------
// timerA
// -----------------------------------------------------------------------
extern void(*hw_timerAFunc)(void);
extern volatile uint32_t hw_timerATicks;

extern uint32_t hw_hookTimerA(void(*func)(void), uint32_t hz);
extern uint32_t hw_changeTimerA(uint32_t hz);
extern void     hw_unhookTimerA();
extern bool     hw_disableTimerA();
extern void     hw_restoreTimerA(bool enable);


// -----------------------------------------------------------------------
// timerC
// -----------------------------------------------------------------------
extern volatile uint32_t hw_hz200;
extern volatile uint16_t hw_timerCSR;       // interrupted SR, valid inside func

// func runs after the original timerC handler, with SR from before interrupt
extern void     hw_hookTimerC(void(*func)(void));
extern void     hw_unhookTimerC();


// -----------------------------------------------------------------------
// vbl
// -----------------------------------------------------------------------
extern bool     hw_hookVbl(void(*func)(void));
extern void     hw_unhookVbl();


// -----------------------------------------------------------------------
// isa
// -----------------------------------------------------------------------
extern uint32_t         hw_isaBase;

extern uint32_t         hw_isaInit();
extern isa_dev_t*       hw_isaFindDev(const char* id, uint16_t idx);
extern uint16_t         hw_isaPort(const char* dev_id, uint8_t dev_idx, uint8_t port_idx, uint16_t fallback);
extern uint8_t          hw_isaIrq(const char* dev_id, uint8_t dev_idx, uint8_t irq_idx, uint8_t fallback);

extern bool             hw_hookIsaInterrupt(void(*func)(void), uint16_t inum);
extern void             hw_unhookIsaInterrupt();

static inline void      outp(uint16_t port, uint8_t data)   { *((volatile uint8_t*)(hw_isaBase + port)) = data; }
static inline void      outpw(uint16_t port, uint16_t data) { *((volatile uint16_t*)(hw_isaBase + port)) = swap16(data); }
static inline uint8_t   inp(uint16_t port)                { return *((volatile uint8_t*)(hw_isaBase + port)); }
static inline uint16_t  inpw(uint16_t port)               { return swap16(*((volatile uint16_t*)(hw_isaBase + port))); }





// -----------------------------------------------------------------------
// debug
// -----------------------------------------------------------------------
#ifdef DEBUG
    // raven uart2 when RAVN cookie was found by hw_init, otherwise printf
    extern void hw_dprint(const char* fmt, ...);
    #define dbg(...)    { hw_dprint(__VA_ARGS__); }
    #define err(...)    { hw_dprint("ERR: " __VA_ARGS__); }
    #ifdef assert
    #undef assert
    #endif
    #define assert(x, ...) { if(!(x)) { err(__VA_ARGS__); } }
#else
    #define dbg(...)    { }
    #define err(...)    { }
    #ifdef assert
    #undef assert
    #endif
    #define assert(x, ...)    { }
#endif


#endif // _PLUGIN_API_H_
