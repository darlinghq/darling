/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* See classic_video.h. The records are the big-endian ones of the video driver interface; the screen is QuickDraw's. */
#include "classic_video.h"

#include <stdint.h>
#include <string.h>

#include "classic_be.h"
#include "classic_late.h"

/* QuickDraw's video driver view of a screen device (QDDevices.c); the color specifications are host-native records
   (a short and three unsigned shorts) as QuickDraw has them */
struct video_color { int16_t value; uint16_t red, green, blue; };

CLASSIC_LATE(uint8_t, _QDVideoDriverExists, (int16_t ref), (ref))
CLASSIC_LATE(int16_t, _QDVideoSetEntries, (int16_t ref, int16_t start, int16_t count, const struct video_color *table), (ref, start, count, table))
CLASSIC_LATE(int16_t, _QDVideoGetEntries, (int16_t ref, int16_t start, int16_t count, struct video_color *table), (ref, start, count, table))
CLASSIC_LATE(int16_t, _QDVideoGetMode, (int16_t ref, int16_t *depth, void **base), (ref, depth, base))
CLASSIC_LATE(int16_t, _QDVideoSetMode, (int16_t ref, int16_t depth), (ref, depth))
CLASSIC_LATE(int16_t, _QDVideoSetGamma, (int16_t ref, const uint8_t *ramp), (ref, ramp))
CLASSIC_LATE(void *, NewPtrClear, (int32_t size), (size))

enum {
	CSC_RESET = 0, CSC_KILL_IO = 1, CSC_SET_MODE = 2, CSC_SET_ENTRIES = 3, CSC_SET_GAMMA = 4, CSC_GRAY_PAGE = 5, CSC_SET_GRAY = 6,
	CSC_SET_INTERRUPT = 7, CSC_DIRECT_SET_ENTRIES = 8, CSC_SWITCH_MODE = 10,
	CSC_GET_MODE = 2, CSC_GET_ENTRIES = 3, CSC_GET_PAGE_CNT = 4, CSC_GET_PAGE_BASE = 5, CSC_GET_GRAY = 6, CSC_GET_INTERRUPT = 7,
	CSC_GET_GAMMA = 8, CSC_GET_DEFAULT_MODE = 9, CSC_GET_CUR_MODE = 10,
	CONTROL_ERR = -17, STATUS_ERR = -18,
	FIRST_VID_MODE = 128,   /* depth mode 128 is 1 bit per pixel, then 2, 4, 8, 16, 32 */
	COLOR_SPEC_SIZE = 8, MAX_ENTRIES = 256,
	GAMMA_HEADER = 12,      /* a gamma table's version, type, formula size, channel count, data count and data width, 2 bytes each */
};

/* The ColorSpec array the VDSetEntryRecord names, as QuickDraw's records; the count is the number of entries */
static int read_specs(const uint8_t *array, unsigned count, struct video_color *out)
{
	unsigned i;

	if (array == NULL || count == 0 || count > MAX_ENTRIES)
		return 0;
	for (i = 0; i < count; i++) {
		const uint8_t *p = array + (size_t)i * COLOR_SPEC_SIZE;

		out[i].value = (int16_t)classic_get16(p);
		out[i].red = classic_get16(p + 2);
		out[i].green = classic_get16(p + 4);
		out[i].blue = classic_get16(p + 6);
	}
	return 1;
}

/* The size of a gamma table: the header, the formula and the data of each channel */
static size_t gamma_size(const uint8_t *table)
{
	return (size_t)GAMMA_HEADER + classic_get16(table + 4) + (size_t)classic_get16(table + 6) * classic_get16(table + 8) * ((classic_get16(table + 10) + 7u) / 8u);
}

/* The gamma table that the status call gives: the one that was set (a copy of it), else a linear one of one channel and 256 bytes. Made on
   demand and kept for the life of the process, as the one driver of the screen's gamma. */
static uint8_t *current_gamma;

static uint8_t *gamma_table(void)
{
	if (current_gamma == NULL && (current_gamma = NewPtrClear(GAMMA_HEADER + MAX_ENTRIES)) != NULL) {
		unsigned i;

		classic_put16(current_gamma + 6, 1);    /* gChanCnt */
		classic_put16(current_gamma + 8, MAX_ENTRIES);
		classic_put16(current_gamma + 10, 8);
		for (i = 0; i < MAX_ENTRIES; i++)
			current_gamma[GAMMA_HEADER + i] = (uint8_t)i;
	}
	return current_gamma;
}

/* Keeps a copy of the gamma table that was set (what the status call gives back), or goes back to the linear one with NULL */
static void keep_gamma(const uint8_t *table)
{
	size_t size = table != NULL ? gamma_size(table) : 0;
	uint8_t *copy = size != 0 && size <= 65536 ? NewPtrClear((int32_t)size) : NULL;

	if (table != NULL && copy == NULL)
		return;
	/* the previous copy is left to the application's heap: a program sets the gamma a few times, not in a loop of thousands */
	if (copy != NULL)
		memcpy(copy, table, size);
	current_gamma = copy;
}

/* The three channels of a gamma table (one channel serves all three), as ramps of 256 bytes, or 0 for a table that is not understood.
   A table of data (type 0) with 1 to 16 bits per value and any number of values is resampled to the 256 values of an 8-bit entry. */
static int read_gamma(const uint8_t *table, uint8_t ramp[3][MAX_ENTRIES])
{
	unsigned type = classic_get16(table + 2), formula = classic_get16(table + 4), channels = classic_get16(table + 6);
	unsigned count = classic_get16(table + 8), width = classic_get16(table + 10), bytes = (width + 7) / 8, c, i;
	const uint8_t *data;

	if (type != 0 || (channels != 1 && channels != 3) || count == 0 || width == 0 || width > 16)
		return 0;
	data = table + GAMMA_HEADER + formula;   /* the formula's bytes, then the data of each channel */
	for (c = 0; c < 3; c++) {
		const uint8_t *channel = data + (size_t)(channels == 3 ? c : 0) * count * bytes;

		for (i = 0; i < MAX_ENTRIES; i++) {
			const uint8_t *entry = channel + (size_t)((unsigned long)i * (count - 1) / (MAX_ENTRIES - 1)) * bytes;
			uint32_t v = bytes == 2 ? classic_get16(entry) : entry[0];
			uint32_t max = (1u << width) - 1;

			ramp[c][i] = (uint8_t)((v > max ? max : v) * 255u / max);
		}
	}
	return 1;
}

static int16_t depth_of_mode(int mode)
{
	static const int16_t depths[] = { 1, 2, 4, 8, 16, 32 };

	return mode >= FIRST_VID_MODE && mode < FIRST_VID_MODE + 6 ? depths[mode - FIRST_VID_MODE] : 0;
}

static int mode_of_depth(int16_t depth)
{
	int mode;

	for (mode = FIRST_VID_MODE; mode < FIRST_VID_MODE + 6; mode++)
		if (depth_of_mode(mode) == depth)
			return mode;
	return FIRST_VID_MODE;
}

/* The control calls: csParam holds the address of the call's record */
static int16_t control(int16_t ref, int16_t code, const uint8_t *rec)
{
	struct video_color specs[MAX_ENTRIES];
	uint8_t ramp[3][MAX_ENTRIES];

	switch (code) {
	case CSC_RESET:
	case CSC_KILL_IO:
	case CSC_GRAY_PAGE:
	case CSC_SET_GRAY:
	case CSC_SET_INTERRUPT:
		return 0;
	case CSC_SET_ENTRIES:
	{
		int16_t start, count;

		if (rec == NULL)
			return CONTROL_ERR;
		start = (int16_t)classic_get16(rec + 4);
		count = (int16_t)classic_get16(rec + 6);
		if (count < 0 || !read_specs((const uint8_t *)(uintptr_t)classic_get32(rec), (unsigned)count + 1u, specs))
			return CONTROL_ERR;
		return _QDVideoSetEntries(ref, start, count, specs);
	}
	case CSC_SET_GAMMA:
	{
		const uint8_t *table;
		int16_t err;

		if (rec == NULL)
			return CONTROL_ERR;
		table = (const uint8_t *)(uintptr_t)classic_get32(rec);
		/* no table takes the gamma away (the linear table) */
		if (table == NULL) {
			keep_gamma(NULL);
			return _QDVideoSetGamma(ref, NULL);
		}
		if (!read_gamma(table, ramp))
			return CONTROL_ERR;
		err = _QDVideoSetGamma(ref, &ramp[0][0]);
		if (err == 0)
			keep_gamma(table);
		return err;
	}
	case CSC_SWITCH_MODE:
	{
		int16_t depth = rec != NULL ? depth_of_mode(classic_get16(rec)) : 0;

		return depth != 0 ? _QDVideoSetMode(ref, depth) : CONTROL_ERR;
	}
	default:
		return CONTROL_ERR;
	}
}

/* The status calls */
static int16_t status(int16_t ref, int16_t code, uint8_t *rec)
{
	struct video_color specs[MAX_ENTRIES];
	int16_t depth, err;
	void *base;

	if (rec == NULL)
		return STATUS_ERR;
	switch (code) {
	case CSC_GET_ENTRIES:
	{
		int16_t start = (int16_t)classic_get16(rec + 4), count = (int16_t)classic_get16(rec + 6);
		uint8_t *array = (uint8_t *)(uintptr_t)classic_get32(rec);
		unsigned i;

		/* the value fields name the entries when the start is -1 (read_specs takes them) */
		if (count < 0 || !read_specs(array, (unsigned)count + 1u, specs))
			return STATUS_ERR;
		if ((err = _QDVideoGetEntries(ref, start, count, specs)) != 0)
			return err;
		for (i = 0; i <= (unsigned)count; i++) {
			uint8_t *p = array + (size_t)i * COLOR_SPEC_SIZE;

			classic_put16(p, (uint16_t)specs[i].value);
			classic_put16(p + 2, specs[i].red);
			classic_put16(p + 4, specs[i].green);
			classic_put16(p + 6, specs[i].blue);
		}
		return 0;
	}
	case CSC_GET_GAMMA:
	{
		uint8_t *table = gamma_table();

		if (table == NULL)
			return STATUS_ERR;
		classic_put32(rec, (uint32_t)(uintptr_t)table);
		return 0;
	}
	case CSC_GET_MODE:
	case CSC_GET_DEFAULT_MODE:
	case CSC_GET_CUR_MODE:
	case CSC_GET_PAGE_BASE:
	case CSC_GET_PAGE_CNT:
		if ((err = _QDVideoGetMode(ref, &depth, &base)) != 0)
			return err;
		/* VDSwitchInfoRec and VDPageInfo: the depth mode, the mode's number (1), the page and the page's base address */
		classic_put16(rec, (uint16_t)mode_of_depth(depth));
		classic_put32(rec + 2, 1);
		classic_put16(rec + 6, code == CSC_GET_PAGE_CNT ? 1 : 0);
		classic_put32(rec + 8, (uint32_t)(uintptr_t)base);
		return 0;
	case CSC_GET_GRAY:
	case CSC_GET_INTERRUPT:
		/* VDFlagRecord: the flag is off (no gray pages, no vertical blanking interrupts) */
		rec[0] = 0;
		rec[1] = 0;
		return 0;
	default:
		return STATUS_ERR;
	}
}

int classic_video_driver_call(int is_status, int16_t ref, int16_t cs_code, uint8_t *cs_param, int16_t *err)
{
	uint8_t *rec = cs_param != NULL ? (uint8_t *)(uintptr_t)classic_get32(cs_param) : NULL;

	if (!_QDVideoDriverExists(ref))
		return 0;
	*err = is_status ? status(ref, cs_code, rec) : control(ref, cs_code, rec);
	return 1;
}
