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

   The size of the main screen that the application sees (screenBits, the main device and its pixel map, the low-memory screen
   globals, the global coordinate space) is a setting of its own, the same in both modes. ClassicScreenSize.<creator> (a string:
   WIDTHxHEIGHT, at least 512x342) for the application whose creator code that is, then ClassicScreenSize for every application,
   give it; "display" is the main display's size. A value that is not valid is ignored, and the next one down decides. Without a
   setting, the classic screen of a 68K application is 512x342, the screen of the Macs those applications were written for (a PowerPC application's
   is 640x480: PowerPC applications were written for Macs whose displays were at least 640x480, the baseline resolution in
   Apple's Power Macintosh specifications; an inference, not a documented minimum), and the screen of an
   application with windows of the window system is 640x480, the 13-inch colour Mac's. With windows of the window system the
   windows stay windows of the host (each one a toplevel window): only the screen they are placed on is of that size, centred on
   the host display, so that a window the application puts relative to the screen's bounds is on the host display; a size that
   does not fit the host display, and "display", leave the screen the size of the host display.

   ClassicScreenScale.<creator>, then ClassicScreenScale (1 to 4, 2 by default; a number, or a string of one digit) is how many
   pixels of the host's window each pixel of a classic screen takes, in either direction; a scale at which the screen does not fit
   the display is stepped down. It has no meaning with windows of the window system.

   ClassicScreenDepth.<creator>, then ClassicScreenDepth (8, 16 or 32; a number or a string) sets the main screen to that depth
   (SetDepth) when the application starts, in both modes. Without it the screen keeps the depth of the display (32). */
#ifndef CLASSIC_SCREEN_H
#define CLASSIC_SCREEN_H

#include <stdint.h>

#include "cfm_file.h"
#include "cfm_host.h"

/* The acceptSuspendResumeEvents flag of the SIZE resource's flags word (Toolbox Essentials, "The Size Resource": bit 14) */
#define CLASSIC_SIZE_ACCEPT_SUSPEND_RESUME 0x4000u

/* The isHighLevelEventAware flag of the SIZE resource's flags word (bit 6): the application takes Apple events, so the close button of the
   screen's window asks it to quit with the quit Apple event; any other gets the force-quit question (HIToolbox ClassicClose.h) */
#define CLASSIC_SIZE_HIGH_LEVEL_EVENT_AWARE 0x0040u

#define CLASSIC_SCREEN_DOMAIN "org.darlinghq.classic"
#define CLASSIC_SCREEN_KEY "ClassicScreen"
#define CLASSIC_SCREEN_SIZE_KEY "ClassicScreenSize"
#define CLASSIC_SCREEN_SCALE_KEY "ClassicScreenScale"
#define CLASSIC_SCREEN_DEPTH_KEY "ClassicScreenDepth"
#define CLASSIC_SCREEN_WIDTH 512
#define CLASSIC_SCREEN_HEIGHT 342
#define CLASSIC_WINDOWED_WIDTH 640   /* the screen of an application with windows of the window system: the 13-inch colour Mac's */
#define CLASSIC_WINDOWED_HEIGHT 480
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

/* The size of the main screen from the application's ClassicScreenSize.<creator> (app) and the global ClassicScreenSize (global), each
   a string or NULL: the first that classic_screen_parse_size accepts, else the default of the mode (512x342 for the classic screen of a 68K
   application, 640x480 otherwise: a PowerPC application's classic screen is that size too). 1 when a setting gave it. *width and *height are 0 and 0 for "display". */
int classic_screen_pick_size(const char *app, const char *global, int classic_screen, int powerpc, int *width, int *height);

/* The scale from the application's setting (app) and the global one (global), each 1 to 4, or 0 for none or an invalid one: the
   first valid one, else CLASSIC_SCREEN_SCALE. */
int classic_screen_pick_scale(int app, int global);

/* The creator code of the application in path (file is what LaunchCFMApp read of it, or NULL): the MacBinary header's, else the
   Finder information of the file, else the owner of the application's BNDL resource; 0 when none is known. */
uint32_t classic_screen_creator(const char *path, const struct cfm_file *file, const struct cfm_host *host);

/* Decides for the application whose resource file is the current one, and starts the classic screen (titled name) when it is
   wanted; otherwise gives the main screen its size (above) when that is not the host display's. Before the application runs and
   before anything asks the display for its size. lowmem (the host address of the application's low memory, or NULL) gets
   MBarHeight and DeskPattern of the classic screen. Nonzero when the classic screen was started.
   Nothing happens in a host without the routines (the host tests). */
int classic_screen_choose(const char *path, const struct cfm_file *file, const struct cfm_host *host, const char *name,
	uint8_t *lowmem, int powerpc);

#endif
