//---------------------------------------------------------------------
// OPL plugin
// 2024, anders.granlund
//---------------------------------------------------------------------
//
// This plugin is based on vgmslap (c) MrKsoft
// https://github.com/MrKsoft/vgmslap
//
// This plugin uses the em_inflate decompression library (c) Emmanuel Marty.
// https://github.com/emmanuel-marty
//
// See README.MD for licenses of the above mentioned softwares
//
//---------------------------------------------------------------------
#include <stdlib.h>
#include <string.h>
#include "em_inflate.h"
#include "plugin.h"

#define VGM_MAGIC       0x56676d20      // 'Vgm '
#define VGM_LOOPS       1               // times the loop section is repeated when not looping

extern uint8_t  vgmslap_init(uint32_t isa_base, uint16_t opl_base);
extern uint8_t  vgmslap_load(uint8_t* buf);
extern void     vgmslap_pause(uint8_t paused);
extern void     vgmslap_stop(void);
extern void     vgmslap_play(void);
extern void     vgmslap_loop(uint8_t loops);
extern uint8_t  vgmslap_done(void);
extern uint32_t vgmslap_length(void);
extern uint32_t vgmslap_position(void);
extern void     vgmslap_info(uint8_t* chipType, int16_t** songName, int16_t** songAuthor, int16_t** gameName);

static const char* chipNames[] = { "Unknown", "OPL1", "OPL2", "OPL3", "OPL1x2", "OPL2x2", "OPL1+2", "OPL3x2" };
static uint8_t* unpacked = NULL;


// -----------------------------------------------------------------------
static void wstrCopy(char* dst, const int16_t* src, uint16_t len) {
    uint16_t i = 0;
    while (src && src[i] && (i < (len - 1))) {
        dst[i] = (char)src[i];
        i++;
    }
    dst[i] = 0;
}

static uint32_t samplesToMs(uint32_t samples) {
    return (samples / 441) * 10;
}

static uint8_t* unpack(const uint8_t* data, uint32_t size) {
    const uint8_t* t = &data[size - 4];
    uint32_t outsize = t[0] | (t[1] << 8) | (t[2] << 16) | ((uint32_t)t[3] << 24);
    if (outsize < 4) {
        return NULL;
    }
    uint8_t* out = malloc(outsize);
    if (!out) {
        return NULL;
    }
    if ((em_inflate(data, size, out, outsize) != outsize) || (*(uint32_t*)out != VGM_MAGIC)) {
        free(out);
        return NULL;
    }
    return out;
}


// -----------------------------------------------------------------------
bool plg_init(void) {
    uint32_t iobase = hw_isaInit();
    if (iobase == 0) {
        return false;
    }
    uint16_t ioport = 0;
    ioport = ioport ? ioport : hw_isaPort("PNPB020", 0, 0, 0);    // opl3 compatible
    ioport = ioport ? ioport : hw_isaPort("PNPB005", 0, 0, 0);    // opl2 compatible
    ioport = ioport ? ioport : 0x388;                             // default oplx port
    if (vgmslap_init(iobase, ioport) != 0) {
        return false;
    }
    vgmslap_loop(VGM_LOOPS);
    return true;
}

bool plg_probe(const uint8_t* head, uint32_t size) {
    if (size < 4) {
        return false;
    }
    return (*(const uint32_t*)head == VGM_MAGIC) || ((head[0] == 0x1F) && (head[1] == 0x8B));
}

bool plg_load(uint8_t* data, uint32_t size) {
    if ((data[0] == 0x1F) && (data[1] == 0x8B)) {
        unpacked = unpack(data, size);
        if (!unpacked) {
            return false;
        }
        data = unpacked;
    }
    if (vgmslap_load(data) != 0) {
        plg_unload();
        return false;
    }
    return true;
}

void plg_unload(void) {
    vgmslap_load(NULL);
    free(unpacked);
    unpacked = NULL;
}

void plg_info(plg_info_t* info) {
    uint8_t chip = 0;
    int16_t* name = NULL;
    int16_t* author = NULL;
    int16_t* game = NULL;
    vgmslap_info(&chip, &name, &author, &game);
    strcpy(info->format[0], "Video Game Music");
    strcpy(info->format[1], chipNames[(chip < 8) ? chip : 0]);
    wstrCopy(info->title, name, sizeof(info->title));
    wstrCopy(info->artist, author, sizeof(info->artist));
    wstrCopy(info->comment, game, sizeof(info->comment));
    info->length = samplesToMs(vgmslap_length());
}

bool plg_play(uint16_t song) {
    vgmslap_stop();
    vgmslap_play();
    return true;
}

void plg_stop(void) {
    vgmslap_stop();
}

void plg_pause(bool pause) {
    vgmslap_pause(pause);
}

int32_t plg_update(void) {
    return vgmslap_done() ? PLG_DONE : PLG_PLAYING;
}

uint32_t plg_time(void) {
    return samplesToMs(vgmslap_position());
}

bool plg_loop(bool loop) {
    vgmslap_loop(loop ? 255 : VGM_LOOPS);
    return true;
}
