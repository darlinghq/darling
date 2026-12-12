/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Whether a classic application gets the classic screen: one window of the window system that is its screen, in which the
   Window Manager paints its windows and its menu bar over the desk (HIToolbox ClassicScreen.c). This is the one place that
   decides it, for 68K and PEF applications alike.

   The user's defaults decide first (domain org.darlinghq.classic): ClassicScreen.<creator> for the application whose creator
   code that is, then ClassicScreen for every application (booleans). Without a setting the application's SIZE resource decides
   (ID -1 if there is one, else 0, as the Process Manager reads it; Inside Macintosh: Processes, "Process Manager"; Macintosh
   Toolbox Essentials, "The Size Resource"): an application that declares acceptSuspendResumeEvents was written to share the
   screen with others (MultiFinder) and keeps the windows of the window system; one that does not, or has no SIZE resource,
   was written for a Mac that it had to itself and gets the classic screen.

   ClassicScreenSize (a string: WIDTHxHEIGHT, 512x342 by default, the screen of the Macs those applications were written for, or
   "display" for the main display's size) is the size of the screen that the application sees (screenBits, the main device,
   the low-memory globals). ClassicScreenScale (1 to 4, 2 by default) is how many pixels of the host's window each of its pixels
   takes, in either direction; a scale at which the screen does not fit the display is stepped down. */
#ifndef CLASSIC_SCREEN_H
#define CLASSIC_SCREEN_H

#include <stdint.h>

#include "cfm_file.h"
#include "cfm_host.h"

/* The acceptSuspendResumeEvents flag of the SIZE resource's flags word (Toolbox Essentials, "The Size Resource": bit 14) */
#define CLASSIC_SIZE_ACCEPT_SUSPEND_RESUME 0x4000u

#define CLASSIC_SCREEN_DOMAIN "org.darlinghq.classic"
#define CLASSIC_SCREEN_KEY "ClassicScreen"
#define CLASSIC_SCREEN_SIZE_KEY "ClassicScreenSize"
#define CLASSIC_SCREEN_SCALE_KEY "ClassicScreenScale"
#define CLASSIC_SCREEN_WIDTH 512
#define CLASSIC_SCREEN_HEIGHT 342
#define CLASSIC_SCREEN_SCALE 2
#define CLASSIC_SCREEN_MAX_SCALE 4

/* A setting the user made: unset, off or on */
enum classic_setting { CLASSIC_SETTING_UNSET = -1, CLASSIC_SETTING_OFF = 0, CLASSIC_SETTING_ON = 1 };

/* The decision: the application's setting, else the global one, else the SIZE rule. Nonzero for the classic screen. */
int classic_screen_wanted(enum classic_setting app, enum classic_setting global, int has_size, uint16_t size_flags);

/* The size of ClassicScreenSize: 1 and *width, *height (0 and 0 for "display", the main display's own size) for a size it
   names, 0 for anything else (the caller then takes the display's size). A size below 512x342, the screen of the first Macs, is
   refused. */
int classic_screen_parse_size(const char *spec, int *width, int *height);

/* The creator code of the application in path (file is what LaunchCFMApp read of it, or NULL): the MacBinary header's, else the
   Finder information of the file, else the owner of the application's BNDL resource; 0 when none is known. */
uint32_t classic_screen_creator(const char *path, const struct cfm_file *file, const struct cfm_host *host);

/* Decides for the application whose resource file is the current one, and starts the classic screen (titled name) when it is
   wanted. Before the application runs and before anything asks the display for its size. lowmem (the host address of the
   application's low memory, or NULL) gets MBarHeight and DeskPattern of the classic screen. Nonzero when the screen was started.
   Nothing happens in a host without the routines (the host tests). */
int classic_screen_choose(const char *path, const struct cfm_file *file, const struct cfm_host *host, const char *name,
	uint8_t *lowmem);

#endif
