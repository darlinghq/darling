/* SPDX-License-Identifier: GPL-3.0-only */
/* A screen's driver for the tests of the Device Manager calls: classic_video_driver_call of Classic/classic_video.h, linked instead of
   the "no driver" one of cfm_classic_video_none.c. It has the one unit of FAKE_VIDEO_REF, records each call it takes, answers a status
   call with noErr and a control call with controlErr. */
#ifndef FAKE_VIDEO_H
#define FAKE_VIDEO_H

#include "classic_be.h"
#include "classic_video.h"

enum { FAKE_VIDEO_REF = -6, FAKE_VIDEO_CONTROL_ERR = -17, FAKE_VIDEO_CALLS = 4 };

/* record: the first four bytes of csParam, where a program puts the address of the call's record */
static struct { int is_status; int16_t cs_code; uint32_t record; } fake_video[FAKE_VIDEO_CALLS];
static unsigned fake_video_count;

int classic_video_driver_call(int is_status, int16_t ref, int16_t cs_code, uint8_t *cs_param, int16_t *err)
{
	if (ref != FAKE_VIDEO_REF)
		return 0;
	if (fake_video_count < FAKE_VIDEO_CALLS) {
		fake_video[fake_video_count].is_status = is_status;
		fake_video[fake_video_count].cs_code = cs_code;
		fake_video[fake_video_count].record = classic_get32(cs_param);
	}
	fake_video_count++;
	*err = is_status ? 0 : FAKE_VIDEO_CONTROL_ERR;
	return 1;
}

/* Whether call i was this one */
static int fake_video_took(unsigned i, int is_status, int16_t cs_code, uint32_t record)
{
	return i < fake_video_count && i < FAKE_VIDEO_CALLS && fake_video[i].is_status == is_status && fake_video[i].cs_code == cs_code
		&& fake_video[i].record == record;
}

#endif
