/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The video driver of the screens, for the Device Manager calls of a classic application: PBControl and PBStatus on the driver
   that a screen device's gdRefNum names (Designing Cards and Drivers for the Macintosh Family, "Video Drivers"). The calls
   that games and other programs that draw into the screen use are served: the hardware color table (set and read), the
   gamma table (set and read), the depth mode (set and read), and the calls that need nothing from a screen that is a
   window (reset, interrupts, gray pages). The screen itself is QuickDraw's (ApplicationServices QD, the screen devices). */
#ifndef CLASSIC_VIDEO_H
#define CLASSIC_VIDEO_H

#include <stdint.h>

/* The answer of a control (status is 0) or status (status is 1) call csCode of the driver ref with the call's csParam (the
   host address of the 68k record): 1 and *err when the driver is a screen's, 0 when it is none. */
int classic_video_driver_call(int status, int16_t ref, int16_t cs_code, uint8_t *cs_param, int16_t *err);

#endif
