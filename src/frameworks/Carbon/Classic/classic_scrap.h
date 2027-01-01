/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The old Scrap Manager of a 68k application (Inside Macintosh: More Macintosh Toolbox, "Scrap Manager"): ZeroScrap, PutScrap,
   GetScrap, InfoScrap, LoadScrap and UnloadScrap over the scrap of Darling's Scrap and Pasteboard Managers (HIToolbox), which is
   the clipboard. The ScrapStuff record that InfoScrap returns is the one in low memory (ScrapSize, ScrapHandle, ScrapCount,
   ScrapState, ScrapName at $960): the functions keep it in step with the scrap, so a program that reads it directly sees the same.
   The rows are the classic layer's own (trap-status.tsv, fn=classic_scrap_*).

   Layering: the Carbon scrap stays the one object (a Carbon program, a PowerPC caller and a 68k one see the same clipboard); a PowerPC
   program's ZeroScrap, PutScrap and GetScrap are the same calls (LaunchCFMApp, cfm_toolbox.c). */
#ifndef CLASSIC_SCRAP_H
#define CLASSIC_SCRAP_H

#include <stdint.h>

/* The host address of the low-memory block (the ScrapStuff record is in it) */
void classic_scrap_bind(uint8_t *lowmem);
enum classic_scrap_refresh_point {
	CLASSIC_SCRAP_POLL,
	CLASSIC_SCRAP_INPUT,
	CLASSIC_SCRAP_INFO
};
void classic_scrap_refresh(int point);
void classic_scrap_note_put(int32_t length);

int32_t classic_scrap_ZeroScrap(void);
int32_t classic_scrap_PutScrap(int32_t length, uint32_t type, void *source);
/* The length of the data of the flavor, or the error (noTypeErr when the scrap has none); with a NIL handle nothing is copied */
int32_t classic_scrap_GetScrap(void *h, uint32_t type, int32_t *offset);
/* The address of the ScrapStuff record (low memory $960) after bringing its scrapSize up to date */
void *classic_scrap_InfoScrap(void);
int32_t classic_scrap_LoadScrap(void);
int32_t classic_scrap_UnloadScrap(void);

#endif
