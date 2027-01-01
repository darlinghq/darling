/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The Toolbox initialization calls of a classic application's start-up, for a 68k launch: InitGraf, InitFonts, InitWindows,
   InitMenus and (in classic_run.c) InitDialogs.

   InitGraf fills the application's QuickDraw globals through the pointer to thePort it is given and records that pointer at
   0(A5), where the application's code finds its globals (Inside Macintosh: Imaging With QuickDraw, chapter 2, "InitGraf" and
   Table 2-1; Processes, Segment Manager, "The A5 World": the QuickDraw globals are at negative offsets from the address in
   0(A5)). The other four have nothing to start in Darling: its managers' state is ready at process start (GUESS I4 of the
   launcher), as the same calls are served for a PowerPC application. */
#ifndef CLASSIC_INIT_H
#define CLASSIC_INIT_H

#include <stdint.h>

#include "classic_glue.h"
#include "classic_grafport.h"

/* Binds the calls to the launch: where guest memory is (env), the port manager whose thePort
   slot and randSeed slot InitGraf points at the application's globals, and the guest address A5 holds, the host address of the low-memory
   block (the screen's globals are stored there), and the depth of the main screen that the launcher chose (classic_screen_choose; 1 when it
   is not above 0). */
void classic_init_bind(const struct classic_glue_env *env, struct classic_grafport *gp, uint32_t a5, uint8_t *lowmem, int depth);

/* Sets the main screen to the bound depth (GUESS S1 in GUESS.tsv) and the screen's low-memory globals for it. The launch calls it before
   the application runs: a program finds the screen at the depth that the user chose, before InitGraf too. */
void classic_init_screen(void);

/* InitGraf leaves the depth of the main screen as it is; qd.screenBits and the screen's low-memory globals describe the screen. */
void classic_InitGraf(void *the_port_address);
void classic_InitFonts(void);
/* SetDepth; the low-memory globals ScrnBase and ScreenRow follow the main device's pixel map */
int16_t classic_SetDepth(void *device, int16_t depth, int16_t which_flags, int16_t flags);
void classic_InitWindows(void);
void classic_InitMenus(void);
void classic_dialog_font_before(void);
/* SetFontLock(lockFlag): keeps the font resources in memory; Darling does not purge them, so the call has nothing to do (Imaging With
   QuickDraw, Fonts: SetFontLock) */
void classic_SetFontLock(uint8_t lock);
/* SetFScaleDisable(fscaleDisable), SetFractEnable(enable): store the Font Manager's flag bytes FScaleDisable and FractEnable in low memory (GUESS FM1) */
void classic_SetFScaleDisable(uint8_t disable);
/* The Script Manager calls without a script argument, for the font script (GUESS SM1) */
int16_t classic_CharByte(void *text, int16_t offset);
int16_t classic_CharType(void *text, int16_t offset);
uint8_t classic_ParseTable(void *table);
/* FMSwapFont(inRec): the FMOutput record for a font request, in memory the 68k reaches (GUESS FM2) */
void *classic_FMSwapFont(const void *in_rec);
void classic_SetFractEnable(uint8_t enable);
/* CouldAlert(id), FreeAlert(id), CouldDialog(id), FreeDialog(id): the preloading of the resources of an alert or dialog, which Darling does when
   it shows one, so each returns at once */
void classic_CouldAlert(int16_t id);
void classic_FreeAlert(int16_t id);
void classic_CouldDialog(int16_t id);
void classic_FreeDialog(int16_t id);
/* DebugStr(message): hands a message to the debugger. There is none in Darling's classic environment, and a Macintosh without a debugger
   installed ignores the call, so it returns at once (GUESS C80) */
void classic_DebugStr(const uint8_t *message);
/* Debugger(): the same, with no message */
void classic_Debugger(void);

/* ParamText, with the strings also in the low-memory global DAStrings */
void classic_ParamText(const uint8_t *p0, const uint8_t *p1, const uint8_t *p2, const uint8_t *p3);

#endif
