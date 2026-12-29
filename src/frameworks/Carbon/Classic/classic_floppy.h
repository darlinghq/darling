/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The Disk Driver ('.Sony'): the calls a program makes to it, over disks given track by track. */
#ifndef CLASSIC_FLOPPY_H
#define CLASSIC_FLOPPY_H

#include <stdint.h>

#include "classic_driver.h"

/* What the drives read from. Disks and tracks have the form of darling-dmg/floppy_tracks.h. */
struct classic_floppy_source {
	/* 1 with the disk in the drive and a number of its own, 0 if the drive is empty, -1 if there is no such drive */
	int (*disk)(int16_t drive, uint8_t *disk, int16_t *identity);
	/* one side of a cylinder: the bytes stored, -1 if the image cannot be read */
	int32_t (*track)(int16_t drive, uint32_t cylinder, uint32_t side, void *buffer, uint32_t size);
	/* takes the disk out; 0 if it cannot be taken out */
	uint8_t (*eject)(int16_t drive);
};

enum { CLASSIC_FLOPPY_REF_NUM = -5 };

/* Forgets the drives' state. lowmem is the program's low memory; pointer gives the memory at an address of the program. */
void classic_floppy_bind(const struct classic_floppy_source *source, uint8_t *lowmem, void *(*pointer)(uint32_t address));
/* Serves the call of the parameter block pb (ioBuffer holds a pointer of ours, as the File Manager's glue leaves it) with the driver's DCE,
   and returns its result code. */
int16_t classic_floppy_call(uint8_t *pb, uint8_t *dce, enum classic_driver_call call);
/* Whether this is the number of a drive without a disk */
int classic_floppy_empty_drive(int16_t drive);

#endif
