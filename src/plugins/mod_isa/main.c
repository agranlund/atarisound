//---------------------------------------------------------------------
// MOD plugin for ISA (GUS), using OpenCP routines
// 2024, anders.granlund
//---------------------------------------------------------------------
#include <string.h>
#include "binfile.h"
#include "mcp.h"
#include "ims.h"
#include "xmplay.h"
#include "gmdplay.h"
#include "itplay.h"
#include "plugin.h"

#define PLAYTYPE_XMP        0
#define PLAYTYPE_GMD        1
#define PLAYTYPE_ITP        2

#define ITP_VOICES          16

static const char* modTypeNames[] = { "ProTracker", "FastTrackerII", "ScreamTracker", "ImpulseTracker" };
static uint8_t modType;
static uint8_t playType;
static bool looping;
static xmodule modxm;
static gmdmodule modgmd;
static itmodule modit;


// -----------------------------------------------------------------------
bool plg_init(void) {
    if (hw_isaInit() == 0) {
        return false;
    }
    imsinitstruct is;
    imsFillDefaults(&is);
    is.bufsize = 65536;
    is.pollmin = 61440;
    dbg("IMS Init");
    if (!imsInit(&is)) {
        err("IMS Init");
        return false;
    }
    return true;
}

bool plg_load(uint8_t* data, uint32_t size) {
    if (size < 48) {
        return false;
    }
    binfile fil;
    bf_initref(&fil, data, size);

    if (memcmp(&data[0], "Extended Module: ", 17) == 0) {
        modType = 1;
        playType = PLAYTYPE_XMP;
    } else if (memcmp(&data[44], "SCRM", 4) == 0) {
        modType = 2;
        playType = PLAYTYPE_GMD;
    } else if (memcmp(&data[0], "IMPM", 4) == 0) {
        modType = 3;
        playType = PLAYTYPE_ITP;
    } else {
        modType = 0;
        playType = PLAYTYPE_XMP;
    }

    if (playType == PLAYTYPE_XMP) {
        memset(&modxm, 0, sizeof(modxm));
        int res = (modType == 1) ? xmpLoadModule(&modxm, &fil) : xmpLoadMOD(&modxm, &fil);
        if ((res < 0) || !xmpLoadSamples(&modxm)) {
            err("xmp load");
            xmpFreeModule(&modxm);
            return false;
        }
    } else if (playType == PLAYTYPE_GMD) {
        memset(&modgmd, 0, sizeof(modgmd));
        if ((mpLoadS3M(&modgmd, &fil) < 0) || !mpLoadSamples(&modgmd)) {
            err("gmd load");
            mpFree(&modgmd);
            return false;
        }
    } else {
        memset(&modit, 0, sizeof(modit));
        if ((itpLoadModule(&modit, &fil) < 0) || !itpLoadSamples(&modit)) {
            err("itp load");
            itpFreeModule(&modit);
            return false;
        }
        itpOptimizePatLens(&modit);
    }
    dbg("load: OK");
    return true;
}

void plg_unload(void) {
    if (playType == PLAYTYPE_XMP) {
        xmpFreeModule(&modxm);
    } else if (playType == PLAYTYPE_GMD) {
        mpFree(&modgmd);
    } else {
        itpFreeModule(&modit);
    }
}

void plg_info(plg_info_t* info) {
    const char* name = (playType == PLAYTYPE_GMD) ? modgmd.name : (playType == PLAYTYPE_ITP) ? modit.name : modxm.name;
    strcpy(info->format[0], modTypeNames[modType]);
    memcpy(info->title, name, sizeof(info->title) - 1);
}

static void setLoop(void) {
    if (playType == PLAYTYPE_XMP) {
        xmpSetLoop(looping);
    } else if (playType == PLAYTYPE_GMD) {
        mpSetLoop(looping);
    } else {
        itpSetLoop(looping);
    }
}

bool plg_play(uint16_t song) {
    bool ok;
    if (playType == PLAYTYPE_XMP) {
        ok = xmpPlayModule(&modxm);
    } else if (playType == PLAYTYPE_GMD) {
        ok = mpPlayModule(&modgmd);
    } else {
        ok = itpPlayModule(&modit, ITP_VOICES);
    }
    setLoop();
    return ok;
}

void plg_stop(void) {
    if (playType == PLAYTYPE_XMP) {
        xmpStopModule();
    } else if (playType == PLAYTYPE_GMD) {
        mpStopModule();
    } else {
        itpStopModule();
    }
}

void plg_pause(bool pause) {
    mcpSet(-1, mcpMasterPause, pause);
}

int32_t plg_update(void) {
    bool looped;
    if (playType == PLAYTYPE_XMP) {
        looped = xmpLoop();
    } else if (playType == PLAYTYPE_GMD) {
        looped = mpLooped();
    } else {
        looped = itpGetLoop();
    }
    return (looped && !looping) ? PLG_DONE : PLG_PLAYING;
}

// mcpGTimer counts 65536 per second
uint32_t plg_time(void) {
    uint32_t t = mcpGet(-1, mcpGTimer);
    return ((t >> 16) * 1000) + (((t & 0xffff) * 1000) >> 16);
}

bool plg_loop(bool loop) {
    looping = loop;
    setLoop();
    return true;
}
