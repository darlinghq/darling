/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The host tests of the launcher have no screens, so no driver of a screen: the Device Manager calls go to the units of the classic layer
   (classic_tb_pb_control). LaunchCFMApp itself links the real classic_video.c instead of this file. */
#include "classic_video.h"

int classic_video_driver_call(int status, int16_t ref, int16_t cs_code, uint8_t *cs_param, int16_t *err)
{
	(void)status; (void)ref; (void)cs_code; (void)cs_param; (void)err;
	return 0;
}
