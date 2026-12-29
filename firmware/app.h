/* Music Box v3.0.1 - the app's half of the contract with fm1-base (SPDX-License-Identifier: MPL-2.0) */
#pragma once
#include <stdint.h>
#include "plat.h"
#include "mb.h"

#define APP_NAME "MUSIC BOX"
#ifndef APP_VERSION                      /* (a release build passes its own) */
#define APP_VERSION MB_VERSION
#endif
/* mixed into the USB serial number (fm1.toml usb_serial; device/usb_serial_mix.h): Music Box's alone, so a computer never takes it
 * for another firmware on the same FM-1 (they share a USB ID, and a Mac keeps the first name it saw). Never change it */
#ifndef FM1B_USB_SERIAL_MIX
#define FM1B_USB_SERIAL_MIX "6CF9CB1FBEC927B3C273D05F"
#endif
#define APP_SPLASH_RGB RGB(236, 184, 84)
#define APP_BLOCK 256u                   /* 5.8 ms */
#define APP_CANVAS_PX (240u * 48u)       /* the core keeps a whole frame; the platform's own screens fit in strips */
#define APP_BLE_AT_BOOT (app_ble_wanted())
int app_ble_wanted(void);

/* saved: settings, the panel's calibration, Bluetooth's pairing, and 24 tunes of yours (two 4 KiB sectors each) */
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_BLE, OBJ_SONG0, OBJ_NOBJ = OBJ_SONG0 + MB_NUSER };
#define SG(i) (0x97000u + 0x2000u * (i))
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xDE000u, \
    SG(0), SG(1), SG(2), SG(3), SG(4), SG(5), SG(6), SG(7), SG(8), SG(9), SG(10), SG(11), \
    SG(12), SG(13), SG(14), SG(15), SG(16), SG(17), SG(18), SG(19), SG(20), SG(21), SG(22), SG(23)}

void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);

#define APP_SYSEX                        /* tunes to and from the web page (core/mb_song.c) */
int app_sysex(const uint8_t *p, uint32_t n);
