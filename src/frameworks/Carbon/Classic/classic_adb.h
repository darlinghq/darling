/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The Apple Desktop Bus Manager of a 68k application (Inside Macintosh: Devices, "The Apple Desktop Bus"): CountADBs, GetIndADB, GetADBInfo,
   SetADBInfo. The classic environment has the devices of every Macintosh of the era that has a bus: one keyboard (ADB address 2)
   and one mouse (address 3), which Darling's own input stands for. Nothing else is on the bus, and the data-block routines are the program's own,
   so SetADBInfo accepts and keeps nothing (GUESS C81). */
#ifndef CLASSIC_ADB_H
#define CLASSIC_ADB_H

#include <stdint.h>

/* The number of devices on the bus */
int16_t classic_CountADBs(void);
/* GetIndADB(info, index): the ADB address of the index-th device (1 up) with its ADBDataBlock in info; -1 for an index that is none */
int16_t classic_GetIndADB(void *info, int16_t index);
/* GetADBInfo(info, address): the ADBDataBlock of the device at the address; -1 if there is none */
int16_t classic_GetADBInfo(void *info, int16_t address);
int16_t classic_SetADBInfo(void *info, int16_t address);

#endif
