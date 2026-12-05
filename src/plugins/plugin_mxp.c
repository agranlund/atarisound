//-------------------------------------------------------------------------------------
// mxPlay plugin interface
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
//
//-------------------------------------------------------------------------------------
#ifdef PLUGIN_MXP
#include <stddef.h>
#include <string.h>
#include "plugin.h"
#include "plugin_mxp.h"
#include "conf.h"

#define MXP_UNKNOWN_LENGTH  (60 * 60 * 1000)

extern struct SAudioPlugin mx_plugin;

const struct SInfo mx_info = {
    PLG_AUTHOR,
    PLG_VERSION_STR,
    PLG_REPLAY,
    PLG_REPLAY_AUTHOR,
    PLG_REPLAY_VERSION,
    MXP_FLG_USER_CODE | MXP_FLG_XBIOS
};

const struct SExtension mx_extensions[] = {
    PLG_EXTENSIONS,
    { NULL, NULL }
};

static plg_info_t info;

static int32_t mxpGetTitle(void)  { mx_plugin.inBuffer.value = (int32_t)info.title; return MXP_OK; }
static int32_t mxpGetArtist(void) { mx_plugin.inBuffer.value = (int32_t)info.artist; return MXP_OK; }
static int32_t mxpGetFormat(void) { mx_plugin.inBuffer.value = (int32_t)info.format[1]; return MXP_OK; }

const struct SParameter mx_settings[] = {
    { "Track",  MXP_PAR_TYPE_CHAR | MXP_FLG_INFOLINE | MXP_FLG_MOD_PARAM, NULL, mxpGetTitle },
    { "Author", MXP_PAR_TYPE_CHAR | MXP_FLG_MOD_PARAM, NULL, mxpGetArtist },
    { "Info",   MXP_PAR_TYPE_CHAR | MXP_FLG_INFOLINE | MXP_FLG_MOD_PARAM, NULL, mxpGetFormat },
    { NULL, 0, NULL, NULL }
};
static bool inited;
static bool loaded;
static bool playing;
static bool paused;

//-------------------------------------------------------------------------------------

static void mxpStop(void) {
    if (playing) {
        plg_stop();
        playing = false;
        paused = false;
    }
}

static void mxpUnload(void) {
    mxpStop();
    if (loaded) {
        plg_unload();
        loaded = false;
    }
}

static void mxpInfo(void) {
    memset(&info, 0, sizeof(info));
    info.songs = 1;
    plg_info(&info);
}

//-------------------------------------------------------------------------------------

int32_t mx_init(void) {
    if (!inited) {
        hw_init();
        inited = plg_init();
    }
    return inited ? MXP_OK : MXP_ERROR;
}

int32_t mx_register_module(void) {
    mxpUnload();
    struct SModuleParameter* mod = mx_plugin.inBuffer.pModule;
    if (!plg_probe((const uint8_t*)mod->p, mod->size) || !plg_load((uint8_t*)mod->p, mod->size)) {
        return MXP_ERROR;
    }
    loaded = true;
    mxpInfo();
    return MXP_OK;
}

int32_t mx_unregister_module(void) {
    mxpUnload();
    return MXP_OK;
}

int32_t mx_get_playtime(void) {
    mx_plugin.inBuffer.value = info.length ? info.length : MXP_UNKNOWN_LENGTH;
    return MXP_OK;
}

int32_t mx_get_songs(void) {
    mx_plugin.inBuffer.value = info.songs;
    return MXP_OK;
}

int32_t mx_set(void) {
    mxpStop();
    if (!loaded || !plg_play(mx_plugin.inBuffer.value)) {
        return MXP_ERROR;
    }
    playing = true;
    return MXP_OK;
}

int32_t mx_unset(void) {
    mxpStop();
    return MXP_OK;
}

int32_t mx_feed(void) {
    if (!playing || paused) {
        return MXP_ERROR;
    }
    int32_t status = plg_update();
    if (status == PLG_INFO) {
        mxpInfo();
    } else if (status != PLG_PLAYING) {
        mxpStop();
        return MXP_ERROR;
    }
    return MXP_OK;
}

int32_t mx_pause(void) {
    bool pause = mx_plugin.inBuffer.value ? true : false;
    if (playing && (pause != paused)) {
        plg_pause(pause);
        paused = pause;
    }
    return MXP_OK;
}

int32_t mx_mute(void) {
    return MXP_UNIMPLEMENTED;
}

#endif // PLUGIN_MXP
