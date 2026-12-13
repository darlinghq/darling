/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* See classic_adb.h. The ADBDataBlock is 10 bytes (Inside Macintosh: Devices): the device handler ID and the original ADB address (a byte
   each), the service routine pointer and the data area pointer (4 bytes each); the routines are NIL. */
#include "classic_adb.h"

#include <stdint.h>
#include <string.h>

#define BLOCK_SIZE 10
#define NO_DEVICE (-1)

static const struct { uint8_t address, handler; } DEVICES[] = {
	{ 2, 2 },  /* the keyboard: the extended keyboard's handler ID, address 2 */
	{ 3, 1 },  /* the mouse: the 100 counts per inch handler, address 3 */
};

static void fill(uint8_t *info, unsigned i)
{
	memset(info, 0, BLOCK_SIZE);
	info[0] = DEVICES[i].handler;
	info[1] = DEVICES[i].address;
}

int16_t classic_CountADBs(void)
{
	return (int16_t)(sizeof DEVICES / sizeof DEVICES[0]);
}

int16_t classic_GetIndADB(void *info, int16_t index)
{
	if (info == NULL || index < 1 || (unsigned)index > sizeof DEVICES / sizeof DEVICES[0])
		return NO_DEVICE;
	fill(info, (unsigned)index - 1);
	return DEVICES[index - 1].address;
}

int16_t classic_GetADBInfo(void *info, int16_t address)
{
	unsigned i;

	for (i = 0; info != NULL && i < sizeof DEVICES / sizeof DEVICES[0]; i++)
		if (DEVICES[i].address == address) {
			fill(info, i);
			return 0;
		}
	return NO_DEVICE;
}

int16_t classic_SetADBInfo(void *info, int16_t address)
{
	unsigned i;

	for (i = 0; info != NULL && i < sizeof DEVICES / sizeof DEVICES[0]; i++)
		if (DEVICES[i].address == address)
			return 0;
	return NO_DEVICE;
}
