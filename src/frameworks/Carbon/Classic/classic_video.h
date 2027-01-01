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

/* The program's memory where a guest address is not a host address (a window, cfm_host_posix.h). The records that csParam names, and what they
   name, are guest addresses, and so are the addresses that a status call gives. */
enum {
	CLASSIC_VIDEO_GAMMA_SIZE = 65536,  /* the longest gamma table that the driver keeps */
	CLASSIC_VIDEO_GAMMA_BLOCK = 2 * CLASSIC_VIDEO_GAMMA_SIZE
};
struct classic_video_memory {
	void *ctx;
	/* The host address of the length bytes at the guest address, or NULL if they are not all guest memory */
	uint8_t *(*guest)(void *ctx, uint32_t address, uint32_t length);
	/* The guest address of a host address: 1, or 0 if it is not guest memory */
	int (*guest_address)(void *ctx, const void *host, uint32_t *address);
	/* CLASSIC_VIDEO_GAMMA_BLOCK bytes of guest memory for the driver's gamma table, whose address cscGetGamma gives, and the one before it: a
	   program can set the table it got again after one other, not after two. Not from the program's heap, which an allocation during a call
	   could move. */
	uint8_t *gamma;
};

/* From now on the driver works on memory, which has to stay valid until the next bind. With NULL, as at the start, a guest address is a
   host address. */
void classic_video_bind(const struct classic_video_memory *memory);

#endif
