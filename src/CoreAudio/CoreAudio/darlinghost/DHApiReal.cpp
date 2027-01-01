// SPDX-License-Identifier: GPL-3.0-only
#include "DHApi.h"

static int32_t dhConnect(uint32_t *conn, uint32_t *mode)
{
	uint32_t version = 0;
	return dh_connect(DH_API_VERSION, 0, conn, &version, mode);
}

const DHApi &DHGetApi()
{
	static const DHApi api = { dhConnect, dh_audio_open, dh_audio_write, dh_audio_clock, dh_audio_close, nullptr };
	return api;
}
