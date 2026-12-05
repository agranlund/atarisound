//-------------------------------------------------------------------------------------
// FalcAMP 1.20b plugin interface
// 2025, anders.granlund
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

#ifdef PLUGIN_FMP
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "plugin.h"
#include "plugin_fmp.h"
#include "conf.h"

#define FMP_TMPBUF_SIZE     4096
#define FMP_READ_SLACK      1024

typedef struct {
    const char* ext;
    const char* name;
} fmp_ext_t;

static const fmp_ext_t fmpExtensions[] = {
    PLG_EXTENSIONS,
    { NULL, NULL }
};

fmp_pluginfo_t fmp_PluginInfo = {
    PLG_REPLAY,
    PLG_AUTHOR,
    PLG_REPLAY_AUTHOR,
    "v" PLG_VERSION_STR
};

static bool     inited;
static bool     installed;
static bool     playing;
static bool     paused;
static bool     looping;
static uint8_t* songBuf;
static uint32_t songLengthMs;       // 0 = unknown


//-------------------------------------------------------------------------------------

static bool fmpInit(void) {
    if (!inited) {
        hw_init();
        inited = plg_init();
    }
    return inited;
}

static void fmpStop(void) {
    if (playing) {
        plg_stop();
        playing = false;
        paused = false;
    }
}

static void fmpUnload(void) {
    fmpStop();
    if (songBuf) {
        plg_unload();
        free(songBuf);
        songBuf = NULL;
    }
    songLengthMs = 0;
}

static bool fmpCheckExtension(const char* filename) {
    const char* dot = strrchr(filename, '.');
    if (!dot) {
        return false;
    }
    for (const fmp_ext_t* e = fmpExtensions; e->ext; e++) {
        const char* a = dot + 1;
        const char* b = e->ext;
        while (*a && *b) {
            char c = *a;
            c = ((c >= 'a') && (c <= 'z')) ? (c - 32) : c;
            if (c != *b) {
                break;
            }
            a++; b++;
        }
        if (!*a && !*b) {
            return true;
        }
    }
    return false;
}

static int32_t fmpReadFile(const char* filename, uint8_t* buf, int32_t size, uint8_t* tmpbuf) {
    int32_t fh = fmp_Fopen(filename, 0);
    if (fh < 0) {
        return -1;
    }
    int32_t total = 0;
    while (1) {
        int32_t want = buf ? (size - total) : FMP_TMPBUF_SIZE;
        if (want <= 0) {
            break;
        }
        int32_t got = fmp_Fread(fh, want, buf ? (buf + total) : tmpbuf);
        if (got < 0) {
            total = -1;
            break;
        }
        total += got;
        if (got < want) {
            break;
        }
    }
    fmp_Fclose(fh);
    return total;
}

static void fmpFillInfo(fmp_fileinfo_t* dst) {
    plg_info_t info;
    memset(&info, 0, sizeof(info));
    info.songs = 1;
    plg_info(&info);
    memset(dst, 0, sizeof(fmp_fileinfo_t));
    memcpy(dst->format, info.format, sizeof(dst->format));
    memcpy(dst->title, info.title, sizeof(dst->title));
    memcpy(dst->artist, info.artist, sizeof(dst->artist));
    memcpy(dst->comment, info.comment, sizeof(dst->comment));
    dst->tagmajor = (info.title[0] || info.artist[0] || info.comment[0]) ? 1 : 0;
    dst->subsongs = info.songs;
    songLengthMs = info.length;
}

//-------------------------------------------------------------------------------------

int32_t fmp_FileInfo(const char* filename, fmp_fileinfo_t* info, uint8_t* tmpbuf, int32_t full) {
    if (!fmpCheckExtension(filename)) {
        return FMP_ERR_FILEINFO_UNKNOWN;
    }
    int32_t fh = fmp_Fopen(filename, 0);
    if (fh < 0) {
        return FMP_ERR_FILEINFO;
    }
    int32_t got = fmp_Fread(fh, FMP_TMPBUF_SIZE, tmpbuf);
    fmp_Fclose(fh);
    if ((got <= 0) || !plg_probe(tmpbuf, got)) {
        return FMP_ERR_FILEINFO_KNOWN;
    }
    return FMP_OK;
}

int32_t fmp_FileOpen(const char* filename, fmp_fileinfo_t* info, uint8_t* tmpbuf) {
    fmpUnload();
    if (!fmpInit()) {
        return FMP_ERR_FILEOPEN;
    }
    int32_t size = fmpReadFile(filename, NULL, 0, tmpbuf);
    if (size <= 0) {
        return FMP_ERR_FILEOPEN;
    }
    // same slack as PureC hosts allocate, in case the disk driver writes whole sectors past the end
    songBuf = malloc(size + FMP_READ_SLACK);
    if (!songBuf) {
        return FMP_ERR_FILEOPEN;
    }
    if ((fmpReadFile(filename, songBuf, size, tmpbuf) != size) || !plg_load(songBuf, size)) {
        free(songBuf);
        songBuf = NULL;
        return FMP_ERR_FILEOPEN;
    }
    fmpFillInfo(info);
    return FMP_OK;
}

int32_t fmp_FileClose(void) {
    fmpUnload();
    return FMP_OK;
}

int32_t fmp_Install(void) {
    installed = fmpInit();
    return installed ? FMP_OK : FMP_ERR_INSTALL_INTERNAL;
}

int32_t fmp_Remove(void) {
    fmpStop();
    installed = false;
    return FMP_OK;
}

int32_t fmp_Check(void) {
    return installed ? FMP_CHECK_INSTALLED : FMP_CHECK_NOT_INSTALLED;
}

int32_t fmp_Play(int32_t subsong) {
    fmpStop();
    if (!songBuf || !plg_play(subsong)) {
        return FMP_ERR;
    }
    playing = true;
    return FMP_OK;
}

int32_t fmp_Stop(void) {
    fmpStop();
    return FMP_OK;
}

int32_t fmp_Pause(void) {
    if (!playing) {
        return FMP_ERR;
    }
    paused = !paused;
    plg_pause(paused);
    return FMP_OK;
}

int32_t fmp_FastFwd(void) {
    return FMP_ERR;
}

int32_t fmp_Seek(int32_t pos, int32_t range) {
    uint32_t len = songLengthMs / 1000;
    if (!playing || !len || (range <= 0)) {
        return FMP_ERR;
    }
    return plg_seek(((pos * len) / range) * 1000) ? FMP_OK : FMP_ERR;
}

int32_t fmp_Status(void) {
    if (!playing) {
        return FMP_STATUS_DONE;
    }
    if (paused) {
        return FMP_STATUS_PLAYING;
    }
    int32_t status = plg_update();
    if (status == PLG_PLAYING) {
        return FMP_STATUS_PLAYING;
    }
    if (status == PLG_INFO) {
        return FMP_STATUS_INFO;
    }
    fmpStop();
    return (status == PLG_DONE) ? FMP_STATUS_DONE : FMP_STATUS_ERR_UNKNOWN;
}

void fmp_Work(int32_t status) {
    if (playing && !paused && ((status == FMP_STATUS_PLAYING) || (status == FMP_STATUS_INFO))) {
        plg_work();
    }
}

int32_t fmp_Time(void) {
    if (!playing) {
        return 0;
    }
    uint32_t ms = plg_time();
    return ((looping && songLengthMs) ? (ms % songLengthMs) : ms) / 1000;
}

int32_t fmp_Pos(int32_t range) {
    uint32_t len = songLengthMs / 1000;
    if (!playing || !len) {
        return 0;
    }
    int32_t pos = (fmp_Time() * range) / len;
    return (pos < range) ? pos : range;
}

int32_t fmp_Setup(int32_t code, int32_t a, int32_t b) {
    switch (code) {
        case FMP_SETUP_LOOP:
            if (!inited || !plg_loop(a ? true : false)) {
                return FMP_ERR;
            }
            looping = a ? true : false;
            return FMP_OK;
        case FMP_SETUP_VOLUME: {
            if (!inited || (b <= 0)) {
                return FMP_ERR;
            }
            // a = b * sqrt(log256(slider))
            uint32_t v = (a <= 0) ? 0 : (a >= b) ? 256 : (a << 8) / b;
            uint32_t e = (v * v) >> 5;
            uint32_t slider = ((256 + (e & 255)) << (e >> 8)) >> 8;
            return plg_volume((slider * 255) >> 8) ? FMP_OK : FMP_ERR;
        }
        case FMP_SETUP_INFO:
            if (!songBuf) {
                return FMP_ERR;
            }
            fmpFillInfo((fmp_fileinfo_t*)a);
            return FMP_OK;
    }
    return FMP_ERR;
}

#endif // PLUGIN_FMP
