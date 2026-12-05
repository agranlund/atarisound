//------------------------------------------------------------------------------
// MIDI plugin
// 2024, anders.granlund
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
#include "md_midi.h"
#include "plugin.h"

#define TIMERA_HZ_FAST     1000
#define TIMERA_HZ_SLOW      200

static MD_MIDIFile* midi = NULL;
static int32_t (*biosMidiOut)(uint32_t d) = NULL;
static uint32_t timerTargetHz;
static uint32_t timerRealHz;
static uint32_t microsPerTick;
static uint32_t startTicks;
static uint32_t pauseTicks;
static bool paused;
static bool looping;


// -----------------------------------------------------------------------
static void midiWrite(uint8_t* buf, uint16_t size) {
    uint8_t* end = &buf[size];
    while (buf != end) {
        int16_t c = (int8_t)*buf++;
        biosMidiOut((3<<16) | c);
    }
}

static void midiEventHandler(MD_midi_event *pev) {
    midiWrite(pev->data, pev->size);
}

static void midiSysexHandler(MD_sysex_event *pev) {
    midiWrite(pev->data, pev->size);
}

static void midiTimerA(void) {
    MD_Update(midi, hw_timerATicks * microsPerTick);
}


// -----------------------------------------------------------------------
bool plg_init(void) {
    biosMidiOut = (int32_t(*)(uint32_t)) *(volatile uint32_t*)(0x57e + (3 * 4));
    uint32_t cookie = 0;
    timerTargetHz = TIMERA_HZ_SLOW;
    if ((Getcookie(C__CPU, (long*)&cookie) == C_FOUND) && (cookie >= 30)) {
        timerTargetHz = TIMERA_HZ_FAST;
    }
    return true;
}

bool plg_probe(const uint8_t* head, uint32_t size) {
    return (size >= 4) && (memcmp(head, "MThd", 4) == 0);
}

bool plg_load(uint8_t* data, uint32_t size) {
    midi = MD_OpenBuffer(data);
    if (!midi) {
        return false;
    }
    midi->_fd._size = size;
    midi->_midiHandler = midiEventHandler;
    midi->_sysexHandler = midiSysexHandler;
    return true;
}

void plg_unload(void) {
    MD_Close(midi);
    midi = NULL;
}

void plg_info(plg_info_t* info) {
    strcpy(info->format[0], "Standard MIDI file");
    snprintf(info->format[1], sizeof(info->format[1]), "Format %u, %u %s", (unsigned)midi->_format, (unsigned)midi->_trackCount, (midi->_trackCount == 1) ? "track" : "tracks");
}

bool plg_play(uint16_t song) {
    MD_Restart(midi);
    timerRealHz = hw_hookTimerA(midiTimerA, timerTargetHz);
    microsPerTick = 1000000 / timerRealHz;
    startTicks = hw_timerATicks;
    paused = false;
    return true;
}

void plg_stop(void) {
    hw_unhookTimerA();
    MD_Pause(midi, true);
}

void plg_pause(bool pause) {
    bool ie = hw_disableTimerA();
    paused = pause;
    if (pause) {
        pauseTicks = hw_timerATicks;
    } else {
        startTicks += (hw_timerATicks - pauseTicks);
    }
    MD_Pause(midi, pause);
    hw_restoreTimerA(ie);
}

int32_t plg_update(void) {
    int32_t status = PLG_PLAYING;
    bool ie = hw_disableTimerA();
    if (MD_isEOF(midi)) {
        if (looping) {
            MD_Restart(midi);
            startTicks = hw_timerATicks;
        } else {
            MD_Pause(midi, true);
            status = PLG_DONE;
        }
    }
    hw_restoreTimerA(ie);
    return status;
}

uint32_t plg_time(void) {
    uint32_t ticks = (paused ? pauseTicks : hw_timerATicks) - startTicks;
    return ((ticks / timerRealHz) * 1000) + (((ticks % timerRealHz) * 1000) / timerRealHz);
}

bool plg_loop(bool loop) {
    looping = loop;
    return true;
}
