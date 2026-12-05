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

#ifndef _PLUGIN_FMP_H_
#define _PLUGIN_FMP_H_

typedef struct {
    char infoline0[20];
    char infoline1[20];
    char infoline2[20];
    char infoline3[20];
} fmp_pluginfo_t;

typedef struct {
    char    format[3][38];  //   0: "file format" lines in the file info window
    int32_t   datalen;        // 114: unused by host
    int32_t   dataofs;        // 118: unused by host
    int32_t   samplerate;     // 122: unused by host
    int16_t   subsongs;       // 126: >= 1, limits prev/next
    uint8_t   tagmajor;       // 128: 0 = no tag, the fields below are not shown
    uint8_t   tagminor;       // 129
    char      title[31];      // 130: replaces filename in main window if non empty
    char      artist[31];     // 161
    char      album[31];      // 192
    char      comment[31];    // 223
    char      genre[31];      // 254
    char      year[5];        // 285
    uint8_t   track;          // 290
    uint8_t   tracks;         // 291
} fmp_fileinfo_t;

extern fmp_pluginfo_t fmp_PluginInfo;


//-------------------------------------------------------------------------------------
extern int32_t fmp_FileInfo(const char* filename, fmp_fileinfo_t* info, uint8_t* tmpbuf, int32_t full);
extern int32_t fmp_FileOpen(const char* filename, fmp_fileinfo_t* info, uint8_t* tmpbuf);
extern int32_t fmp_FileClose(void);

extern int32_t fmp_Install(void);           // 0 or FMP_ERR_INSTALL_xxx
extern int32_t fmp_Remove(void);            // only called if fmp_Check returned 1
extern int32_t fmp_Check(void);             // FMP_CHECK_xxx

extern int32_t fmp_Play(int32_t subsong);   // <0 = err
extern int32_t fmp_Stop(void);              // host calls fmp_Seek(0,1) afterwards
extern int32_t fmp_Status(void);            // periodic poll, FMP_STATUS_xxx. Only called while playing.
extern void    fmp_Work(int32_t status);
extern int32_t fmp_Pause(void);             // toggle. 0 = toggled, otherwise unsupported
extern int32_t fmp_FastFwd(void);           // toggle. 0 = toggled, otherwise unsupported
extern int32_t fmp_Seek(int32_t pos, int32_t range);  // seek to pos/range of the song
extern int32_t fmp_Time(void);              // elapsed seconds
extern int32_t fmp_Pos(int32_t range);      // position scaled to 0..range

extern int32_t fmp_Setup(int32_t code, int32_t a, int32_t b);


//-------------------------------------------------------------------------------------
// direct GEMDOS file access, never call with irq disabled or while inside one.
//-------------------------------------------------------------------------------------
extern int32_t fmp_Fopen(const char* name, int32_t mode);
extern int32_t fmp_Fclose(int32_t handle);
extern int32_t fmp_Fread(int32_t handle, int32_t count, void* buf);


//-------------------------------------------------------------------------------------
#define FMP_OK  0
#define FMP_ERR -1

// fmp_FileInfo
#define FMP_ERR_FILEINFO_KNOWN      -1      /* known fileformat but cannot be played */
#define FMP_ERR_FILEINFO_UNKNOWN    -2      /* unknown fileformat, cannot be played */
#define FMP_ERR_FILEINFO            -3      /* file open error, cannot be played */

// fmp_FileOpen
#define FMP_ERR_FILEOPEN            -3

// fmp_Install
#define FMP_ERR_INSTALL_SNDLOCKED   -1
#define FMP_ERR_INSTALL_DSPLOCKED   -2
#define FMP_ERR_INSTALL_INTERNAL    -3
#define FMP_ERR_INSTALL_NOSTRAM     -4
#define FMP_ERR_INSTALL_NOMEM       -5
#define FMP_ERR_INSTALL_INUSE       -6

// fmp_Check
#define FMP_CHECK_INUSE             -1
#define FMP_CHECK_NOT_INSTALLED     0
#define FMP_CHECK_INSTALLED         1

// fmp_Status
#define FMP_STATUS_PLAYING          0
#define FMP_STATUS_DONE             1
#define FMP_STATUS_INFO             0x100
#define FMP_STATUS_ERR              -1      /* "DSP Timeout..." */
#define FMP_STATUS_ERR_EOF          -2      /* "Early end of file ?" */
#define FMP_STATUS_ERR_READ         -3      /* "File read error" */
#define FMP_STATUS_ERR_UNKNOWN      -4      /* "Unknown" */

// fmp_Setup codes
#define FMP_SETUP_SERVICES          0x5049
#define FMP_SETUP_LOOP              1
#define FMP_SETUP_MONO              2
#define FMP_SETUP_VOLUME            3
#define FMP_SETUP_INFO              4

#endif // _PLUGIN_FMP_H_
