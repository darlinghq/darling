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

   A desk accessory's own file, which the built-in desk host runs, gets windows of the window system without a setting,
   whatever its resources are: an accessory never had the Mac to itself (GUESS S4). The creator code of such a file is often
   that of the tool that made it (DMOV for Font/DA Mover's suitcases), so a setting for that code covers every accessory
   that carries it.

   The size of the main screen that the application sees (screenBits, the main device and its pixel map, the low-memory screen
   globals, the global coordinate space) is a setting of its own, the same in both modes. ClassicScreenSize.<creator> (a string:
   WIDTHxHEIGHT, at least 512x342) for the application whose creator code that is, then ClassicScreenSize for every application,
   give it; "display" is the main display's size. A value that is not valid is ignored, and the next one down decides. Without a
   setting, the classic screen of a 68K application of the time before colour (depth 1 or 2) is 512x342, the screen of the Macs those applications were written for, and 640x480 for one of the time of colour (depth 4 and more) (a PowerPC application's
   is 640x480: PowerPC applications were written for Macs whose displays were at least 640x480, the baseline resolution in
   Apple's Power Macintosh specifications; an inference, not a documented minimum), and the screen of an
   application with windows of the window system is 640x480, the 13-inch colour Mac's. With windows of the window system the
   windows stay windows of the host (each one a toplevel window): only the screen they are placed on is of that size, centred on
   the host display, so that a window the application puts relative to the screen's bounds is on the host display; a size that
   does not fit the host display, and "display", leave the screen the size of the host display.

   ClassicScreenScale.<creator>, then ClassicScreenScale (1 to 4, 2 by default; a number, or a string of one digit) is how many
   pixels of the host's window each pixel of a classic screen takes, in either direction; a scale at which the screen does not fit
   the display is stepped down. It has no meaning with windows of the window system.

   ClassicScreenDepth.<creator>, then ClassicScreenDepth (1, 2, 4, 8, 16 or 32, a number or a string; "auto" for Automatic) is the
   depth of the main screen, in both modes. A value that is none of these is ignored and the next one down decides; "auto" for an
   application stops there, and no setting at all is Automatic too. A PowerPC application's screen is set to the depth (SetDepth) when
   the application starts; with Automatic it keeps the depth of the display (32). A 68K application's screen is set to its depth when
   it starts (classic_init_screen), and Automatic gives it, by the evidence of its resource file (GUESS S1):
   - 256 colours (8 bits) when the file has a resource of a type of Color QuickDraw's time (cicn, clut, pltt, ppat, crsr, icl4, icl8,
     ics4, ics8, wctb, cctb, dctb, actb, mctb, ictb, fctb) or a PICT of the version 2 format;
   - black and white (1 bit) otherwise (a SIZE resource is no colour evidence).

   A Mac's screen keeps its depth from one program to the next, and a program that wants another one (by asking the user, or by itself)
   finds it at the next launch. Here each program has a screen of its own, so the launcher remembers the depth per program:
   ClassicRememberedDepth.<creator> is the last depth that the program itself switched the main screen to (SetDepth, the Palette Manager's
   dispatcher, DMSetDisplayMode, the video driver's mode call) other than the depth it was launched with. Automatic gives a program
   that has one this depth, for a PowerPC program too. The rules (GUESS S1):
   - The settings of the user win over it, and the launcher never writes them. "auto" for an application stops the lookup of the settings
     and leaves the remembered depth in place.
   - A change back to the depth of the launch does not replace it: programs put the old depth back when they quit. Of several other depths the
     last one is kept. A program that starts at the remembered depth and goes to another one, the original one included, has that one
     remembered from then on.
   - It is written when the screen changes, so it is kept when the program crashes or is made to quit.
   - A program without a creator code of its own (none, or '????') has nothing remembered: all such programs would share it.
   The remembered depth does not change the size of the screen: it stays the one of the launch at which the program made the switch, where it
   worked (a program that Automatic gives 1 bit and that switched to 256 colours on a 512x342 screen gets 256 colours on 512x342).
   Without a size setting, the size follows Automatic's or the setting's depth (GUESS S2): 640x480 for a 68K program that gets 4 bits or more (Automatic's 256
   colours, or a depth setting of 4 and more), 512x342 for one that gets 1 or 2 bits; ClassicScreenSize.<creator> and ClassicScreenSize win
   ("auto" for an application stops the lookup).
   The launcher then prints one line on the standard error output that says which depth the program got and why, and where the user
   chooses another (classic_screen_depth_note). It says so when the depth is the remembered one. When a setting decided the depth, the line is
   printed only if Automatic would have given another one, and names the setting.

   ClassicControlLook.<creator>, then ClassicControlLook ("auto", "classic" or "modern") is the look of the push buttons, check boxes,
   radio buttons, pop-up menus and scroll bars, in both modes. A value that is none of these is ignored and the next one down decides;
   "auto" for an application stops there, and no setting at all is Automatic too. Classic draws the classic, black and white controls at
   every depth. Automatic and Modern draw the modern ones with more colours and the classic ones in a port of 1 bit, where the modern ones
   cannot be read (their pale grays are white there). A program that embeds the launcher can ask for the classic look whatever the
   settings say (classic_screen_require_classic_controls).

   ClassicFonts.<creator>, then ClassicFonts ("all" or "classic") says which fonts a program finds in its list of fonts: every font of
   the system, or only those a classic Mac had. Some programs cannot cope with the hundreds of fonts of a system of today (their menus, or
   tables of their own with room for a fixed number). A value that is neither is ignored and the next one down decides; without a setting it
   is every font. With "classic" the fonts are the families of ClassicFontNames.<creator>, then ClassicFontNames (a string: family names
   separated by commas), or without one those that Inside Macintosh: Text names and Palatino; a family that is not installed and has no
   stand-in is left out. The font resources of the program and the system font are always there. The list is what AppendResMenu,
   InsertResMenu, CreateStandardFontMenu and the Font Manager's iterator go by; a font that is not in it is still found by name and by number
   (GetFNum, GetFontName, TextFont), so a document that uses it keeps it. _QDSetClassicFontFamilies (QuickDraw, QDFonts.c) does the work.

   The launcher records every application it starts in ClassicKnownPrograms (a dictionary: creator code to the name of the
   application's file), for System Settings to list the programs that can be given settings of their own. */
#ifndef CLASSIC_SCREEN_H
#define CLASSIC_SCREEN_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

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
#define CLASSIC_REMEMBERED_DEPTH_KEY "ClassicRememberedDepth"
#define CLASSIC_KNOWN_PROGRAMS_KEY "ClassicKnownPrograms"
#define CLASSIC_CONTROL_LOOK_KEY "ClassicControlLook"
#define CLASSIC_FONTS_KEY "ClassicFonts"
#define CLASSIC_FONT_NAMES_KEY "ClassicFontNames"
#define CLASSIC_FONT_NAMES_MAX 1024u   /* bytes of UTF-8 with the NUL; System Settings takes no more */

/* The fonts in a program's list, the values that _QDSetClassicFontFamilies takes (QDFonts.c) */
enum classic_fonts { CLASSIC_FONTS_ALL = 1, CLASSIC_FONTS_CLASSIC = 2 };

/* The look of the controls, the values that _HIClassicSetControlLook takes (HIToolboxPrivate.h) */
enum classic_control_look { CLASSIC_LOOK_AUTOMATIC = 0, CLASSIC_LOOK_CLASSIC = 1, CLASSIC_LOOK_MODERN = 2 };
#define CLASSIC_DEPTH_AUTOMATIC (-1)       /* the depth setting says Automatic */
#define CLASSIC_AUTO_COLOUR_DEPTH 8        /* Automatic's depth for a program of colour's time: 256 colours */
#define CLASSIC_DISPLAY_DEPTH 32           /* the depth of the main screen that nothing set: the display's (QuickDraw) */
#define CLASSIC_SCREEN_WIDTH 512
#define CLASSIC_SCREEN_HEIGHT 342
#define CLASSIC_WINDOWED_WIDTH 640   /* the screen of an application with windows of the window system: the 13-inch colour Mac's */
#define CLASSIC_WINDOWED_HEIGHT 480
#define CLASSIC_SCREEN_SCALE 2
#define CLASSIC_SCREEN_MAX_SCALE 4

/* A setting the user made: unset, off or on */
enum classic_setting { CLASSIC_SETTING_UNSET = -1, CLASSIC_SETTING_OFF = 0, CLASSIC_SETTING_ON = 1 };

/* The decision: the application's setting, else the global one, else not for a desk accessory's file (desk), else the SIZE
   rule. Nonzero for the classic screen. */
int classic_screen_wanted(enum classic_setting app, enum classic_setting global, int desk, int has_size, uint16_t size_flags);

/* The size of ClassicScreenSize: 1 and *width, *height (0 and 0 for "display", the main display's own size) for a size it
   names, 0 for anything else (the caller then takes the display's size). A size below 512x342, the screen of the first Macs, is
   refused. */
int classic_screen_parse_size(const char *spec, int *width, int *height);

/* The size of the main screen from the application's ClassicScreenSize.<creator> (app) and the global ClassicScreenSize (global), each
   a string or NULL: the first that classic_screen_parse_size accepts ("auto" for an application stops there), else the default of the mode (512x342
   for the classic screen of a 68K application that is not colour_era, 640x480 otherwise: a PowerPC application's classic screen is that size too;
   the display's own for the windows of a carbon program, one that imports CarbonLib: GUESS S3). 1 when a setting gave it. *width and *height are
   0 and 0 for "display". */
int classic_screen_pick_size(const char *app, const char *global, int classic_screen, int powerpc, int colour_era, int carbon, int *width,
	int *height);

/* Whether a 68K application whose screen has this depth is taken to be of the time of colour, for the default size: depth 4 and more, which
   Automatic gives by the same evidence as its depth and an explicit depth setting gives by itself (GUESS S2) */
int classic_screen_colour_era_depth(int depth);

/* The scale from the application's setting (app) and the global one (global), each 1 to 4, or 0 for none or an invalid one: the
   first valid one, else CLASSIC_SCREEN_SCALE. */
int classic_screen_pick_scale(int app, int global);

/* The creator code of the application in path (file is what LaunchCFMApp read of it, or NULL): the MacBinary header's, else the
   Finder information of the file, else the owner of the application's BNDL resource; 0 when none is known. */
uint32_t classic_screen_creator(const char *path, const struct cfm_file *file, const struct cfm_host *host);

/* A depth of ClassicScreenDepth: 1, 2, 4, 8, 16 or 32 */
int classic_screen_valid_depth(int depth);

/* The text of a ClassicScreenDepth setting: its depth when classic_screen_valid_depth takes it, CLASSIC_DEPTH_AUTOMATIC for "auto" or
   an empty string, 0 for anything else */
int classic_screen_parse_depth(const char *spec);

/* Automatic's depth of a 68K application: 8 when its resource file shows colour (colour_evidence) else 1 (a SIZE resource is no evidence) */
int classic_screen_auto_depth(int colour_evidence);

/* Whether a depth is remembered when the program changes the main screen to it: a valid one that is not the depth of the launch */
int classic_screen_keeps_depth(int launch_depth, int depth);

/* Whether the depth of programs with this creator code can be remembered: a printable code that is not '????' or blank */
int classic_screen_creator_keeps(uint32_t creator);

/* The line the launcher prints when Automatic chose the depth of a 68K application, when the depth is a remembered one, or when a setting
   (its key in setting, else NULL) gives another depth than automatic: the program's
   name, its creator code, the depth, the reason (remembered, or evidence: the colour resources found, as text, or empty) and where to
   choose another. The length snprintf gives. */
int classic_screen_depth_note(char *text, size_t size, const char *name, uint32_t creator, int depth, int remembered, const char *evidence,
	int width, int height, int size_set, const char *setting, int automatic);

/* Decides for the application whose resource file is the current one, and starts the classic screen (titled name) when it is
   wanted; otherwise gives the main screen its size (above) when that is not the host display's. Before the application runs and
   before anything asks the display for its size. lowmem (the host address of the application's low memory, or NULL) gets
   MBarHeight and DeskPattern of the classic screen. Nonzero when the classic screen was started.
   *depth_out (when not NULL) gets the depth of the main screen: for a 68K application the one it is to start with (the setting, or
   the remembered one or Automatic's, whose line goes to log when log is not NULL), for a PowerPC application the setting's or the
   remembered one, which is set here, or 0 when the screen keeps the display's depth. The depths that the program switches to from
   then on are remembered. Nothing happens in a host without the routines (the host tests), and *depth_out is 0.
   desk is nonzero for a desk accessory's file. carbon is nonzero for a PowerPC program that imports CarbonLib (classic_screen_pick_size). */
int classic_screen_choose(const char *path, const struct cfm_file *file, const struct cfm_host *host, const char *name,
	uint8_t *lowmem, int powerpc, int carbon, int desk, FILE *log, int *depth_out);

/* The text of a ClassicControlLook setting, or -1 for anything that is not one */
int classic_screen_parse_control_look(const char *spec);

/* The value of a ClassicFonts setting, or 0 for anything that is not one */
int classic_screen_parse_fonts(const char *spec);

/* The controls of the programs that this process launches from now on have the classic look, whatever the settings say. For a program that
   embeds the launcher; call it once, before the launch. */
void classic_screen_require_classic_controls(void);

#endif
