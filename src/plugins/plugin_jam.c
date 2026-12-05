//-------------------------------------------------------------------------------------
// Jam plugin interface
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

#ifdef PLUGIN_JAM
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <mint/osbind.h>
#include "plugin.h"
#include "conf.h"

#define JAM_INFO                1
#define JAM_INIT                2
#define JAM_ACTIVATE            3
#define JAM_SONGSELECT          4
#define JAM_SONGINFO            5
#define JAM_PLAY                6
#define JAM_STOP                7
#define JAM_DEACTIVATE          8
#define JAM_DEINIT              9
#define JAM_NEXTSONG_HOOK       10
#define JAM_TICK                13

#define JAM_INTERFACE_VERSION   0x0100
#define JAM_MACHINES_ALL        0x1f        // ST, STE, TT, MegaSTE, Falcon
#define JAM_SONG_HEADER_SIZE    1032

typedef struct {
    uint16_t    interfaceVersion;
    uint16_t    pluginVersion;
    char        date[12];
    char        ext[8][6];
    char        name[128];
    char        coder[128];
    char        email[128];
    char        www[128];
    char        comment[128];
    uint16_t    isDsp;
    uint16_t    support;
    uint32_t    datastart;
    uint16_t    supportsNextSongHook;
    uint16_t    supportsName;
    uint16_t    supportsComposer;
    uint16_t    supportsSongCount;
    uint16_t    supportsPreselect;
    uint16_t    supportsComment;
    uint16_t    supportsFastram;
} jam_pluginfo_t;

typedef struct {
    char        title[256];
    char        composer[256];
    char        ripper[256];
    char        email[256];
    char        www[256];
    char        comments[256];
    uint16_t    songHz;
    uint16_t    songCount;
    uint16_t    songPreselect;
    uint16_t    isYMsong;
    uint32_t    dmaHz;
    char        filename[256];
    uint16_t    playtime_min[99];
    uint16_t    playtime_sec[99];
} jam_songinfo_t;

typedef struct {
    const char* ext;
    const char* name;
} jam_ext_t;

static const jam_ext_t jamExtensions[] = {
    PLG_EXTENSIONS,
    { NULL, NULL }
};

static jam_pluginfo_t jamPluginInfo = {
    .interfaceVersion       = JAM_INTERFACE_VERSION,
    .pluginVersion          = PLG_VERSION,
    .date                   = __DATE__,
    .name                   = PLG_REPLAY,
    .coder                  = PLG_AUTHOR,
    .comment                = "v" PLG_VERSION_STR ", replay by " PLG_REPLAY_AUTHOR,
    .support                = JAM_MACHINES_ALL,
    .supportsNextSongHook   = 1,
    .supportsName           = 1,
    .supportsComposer       = 1,
    .supportsSongCount      = 1,
    .supportsPreselect      = 1,
    .supportsComment        = 1,
    .supportsFastram        = 1,
};

static bool             inited;
static bool             loaded;
static bool             playing;
static bool             done;
static uint16_t         subsong;
static uint16_t         playingSong;
static volatile uint16_t* nextSongHook;
static jam_songinfo_t*  songInfo;

//-------------------------------------------------------------------------------------

static void jamStop(void) {
    if (playing) {
        plg_stop();
        playing = false;
    }
    done = false;
}

static void jamUnload(void) {
    jamStop();
    if (loaded) {
        plg_unload();
        loaded = false;
    }
}

static bool jamPlay(void) {
    jamStop();
    if (!loaded || !plg_play(subsong)) {
        return false;
    }
    playing = true;
    playingSong = subsong;
    return true;
}

static int32_t jamFileSize(const char* filename) {
    int32_t fh = Fopen(filename, 0);
    if (fh < 0) {
        return -1;
    }
    int32_t size = Fseek(0, (int16_t)fh, 2);
    Fclose((int16_t)fh);
    return size;
}

static void jamLoad(const uint8_t* song) {
    jamUnload();

    // warning for hacks!
    // Jam doesnt pass the filesize, but we know the buffer is allocated by Jam using PureC,
    // so we can grab the buffersize which is: (malloc header) + (filesize) + (1024)
    uint32_t size = ((const uint32_t*)song)[-1];
    if ((size <= JAM_SONG_HEADER_SIZE) || (size > 0x10000000UL)) {
        return;
    }
    size -= JAM_SONG_HEADER_SIZE;

    // PureC rounds the allocation up to even, so odd sized files come out one byte too large.
    // ICE packed files are depacked by Jam and the size on disk does not apply.
    if ((size & 1) == 0) {
        int32_t fsize = jamFileSize(songInfo->filename);
        if ((fsize >= 0) && ((uint32_t)fsize + 1 == size)) {
            size = fsize;
        }
    }

    // Jam owns this buffer and frees it itself before the next SONGINFO
    // plg_stop/plg_unload must not touch song data
    loaded = plg_probe(song, size) && plg_load((uint8_t*)song, size);
}

static void jamCopy(char* dst, const char* src, size_t len) {
    memcpy(dst, src, len);
    dst[len - 1] = 0;
}

static void jamFillInfo(void) {
    if (!songInfo || !loaded) {
        return;
    }
    plg_info_t info;
    memset(&info, 0, sizeof(info));
    info.songs = 1;
    plg_info(&info);
    jamCopy(songInfo->title, info.title, sizeof(info.title));
    jamCopy(songInfo->composer, info.artist, sizeof(info.artist));
    jamCopy(songInfo->comments, info.comment, sizeof(info.comment));
    songInfo->songCount = info.songs;
    songInfo->songPreselect = 1;
    uint16_t idx = subsong ? (subsong - 1) : 0;
    if (info.length && (idx < 99)) {
        uint32_t secs = info.length / 1000;
        songInfo->playtime_min[idx] = secs / 60;
        songInfo->playtime_sec[idx] = secs % 60;
    }
}

static void jamFillPluginInfo(void) {
    const jam_ext_t* e = jamExtensions;
    for (int16_t i = 0; i < 8; i++) {
        char* dst = jamPluginInfo.ext[i];
        memset(dst, 0, 6);
        if (i < 6 && e->ext) {
            dst[0] = '.';
            strncpy(dst + 1, e->ext, 4);
            e++;
        } else {
            dst[0] = ' ';
        }
    }
}


static void jamTick(void) {
    if (playing) {
        int32_t status = plg_update();
        if (status == PLG_INFO) {
            jamFillInfo();
        } else if (status != PLG_PLAYING) {
            jamStop();
            done = true;
        }
        if (playing) {
            plg_work();
        }
    }
    if (done && nextSongHook) {
        *nextSongHook = 1;
    }
}

uint32_t jam_Message(int32_t msg, int32_t param, void* data1, void* data2) {
    switch (msg) {
        case JAM_INFO:
            jamFillPluginInfo();
            return (uint32_t)&jamPluginInfo;

        case JAM_INIT:
            if (!inited) {
                hw_init();
                inited = plg_init();
            }
            break;

        case JAM_SONGSELECT:
            subsong = (uint16_t)param;
            if (playing && (subsong != playingSong)) {
                jamPlay();
            }
            break;

        case JAM_SONGINFO:
            if (!inited) {
                break;
            }
            songInfo = (jam_songinfo_t*)data1;
            if (data2) {
                jamLoad((const uint8_t*)data2);
            }
            jamFillInfo();
            break;

        case JAM_PLAY:
            jamPlay();
            break;

        case JAM_STOP:
            jamStop();
            break;

        case JAM_DEACTIVATE:
        case JAM_DEINIT:
            jamUnload();
            break;

        case JAM_NEXTSONG_HOOK:
            nextSongHook = (volatile uint16_t*)data1;
            break;

        case JAM_TICK:
            jamTick();
            break;
    }
    return 0;
}

#endif // PLUGIN_JAM
