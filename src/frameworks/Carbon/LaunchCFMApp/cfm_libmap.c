/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_libmap.h"

#include <stddef.h>
#include <string.h>

#define FRAMEWORKS "/System/Library/Frameworks/"
#define NESTED(umbrella, name) \
	FRAMEWORKS umbrella ".framework/Versions/A/Frameworks/" name ".framework/Versions/A/" name

#define LIBSYSTEM "/usr/lib/libSystem.B.dylib"
#define HITOOLBOX NESTED("Carbon", "HIToolbox")
#define CARBONSOUND NESTED("Carbon", "CarbonSound")
#define SPEECHSYNTHESIS NESTED("ApplicationServices", "SpeechSynthesis")
#define QD NESTED("ApplicationServices", "QD")
#define HISERVICES NESTED("ApplicationServices", "HIServices")
#define ATS NESTED("ApplicationServices", "ATS")
#define CARBONCORE NESTED("CoreServices", "CarbonCore")
#define AE NESTED("CoreServices", "AE")
#define NAVIGATIONSERVICES NESTED("Carbon", "NavigationServices")
#define COMMONPANELS NESTED("Carbon", "CommonPanels")
#define LAUNCHSERVICES NESTED("CoreServices", "LaunchServices")
#define OSSERVICES NESTED("CoreServices", "OSServices")
#define COREFOUNDATION FRAMEWORKS "CoreFoundation.framework/Versions/A/CoreFoundation"
#define PRINTCORE FRAMEWORKS "ApplicationServices.framework/Versions/A/Frameworks/PrintCore.framework/Versions/A/PrintCore"
#define PRINT NESTED("Carbon", "Print")
#define QUICKTIME FRAMEWORKS "QuickTime.framework/Versions/A/QuickTime"
#define QUESA FRAMEWORKS "Quesa.framework/Versions/A/Quesa"
#define INPUTSPROCKET FRAMEWORKS "InputSprocket.framework/Versions/A/InputSprocket"
#define DRAWSPROCKET FRAMEWORKS "DrawSprocket.framework/Versions/A/DrawSprocket"
#define OPENGL FRAMEWORKS "OpenGL.framework/Versions/A/OpenGL"
#define AGL FRAMEWORKS "AGL.framework/Versions/A/AGL"

#define RAVE FRAMEWORKS "RAVE.framework/Versions/A/RAVE"

#define GROUP(images) { images, sizeof images / sizeof images[0] }

/* The C library of MPW and CodeWarrior: libSystem */
static const char *const libc_images[] = { LIBSYSTEM };
/* MathLib's fp.h routines (num2dec and the other decimal conversions) are in CarbonCore, the rest is libm in
   libSystem */
static const char *const math_images[] = { LIBSYSTEM, CARBONCORE };
/* The classic Toolbox and Carbon under one namespace of C symbol names. The order puts the managers a classic or Carbon
   application calls most first; dlsym of an image also reaches the images it depends on, so the order is only the order
   in which the handles are tried (GUESS L13). */
static const char *const toolbox_images[] = { HITOOLBOX, QD, HISERVICES, CARBONCORE, AE, LAUNCHSERVICES,
	OSSERVICES, CARBONSOUND, COREFOUNDATION, NAVIGATIONSERVICES, COMMONPANELS,
	SPEECHSYNTHESIS };
static const char *const carboncore_images[] = { CARBONCORE };
static const char *const hiservices_images[] = { HISERVICES };
static const char *const ats_images[] = { ATS };
static const char *const opentransport_images[] = { OSSERVICES };
static const char *const navigation_images[] = { NAVIGATIONSERVICES };
/* The ppc slice of QuickTime has the graphics importers; a QuickTime call it does not have is a missing symbol */
/* The Carbon Printing Manager, which the classic layer's Printing Manager (classic_print.c) calls; no CFM library of a program has this name. Kept apart
   from the toolbox so that a name missing from it does not load the print frameworks (and the Foundation they need). */
static const char *const printing_images[] = { PRINTCORE, PRINT };
static const char *const quicktime_images[] = { QUICKTIME };
/* QuickDraw 3D RAVE, the 3D rasterization API of the classic Mac OS (PowerPC only), on OpenGL */
static const char *const rave_images[] = { RAVE };
/* QuickDraw 3D, which Quesa implements (the QuickDraw 3D API on OpenGL), as a framework of its own */
static const char *const quickdraw3d_images[] = { QUESA };
/* InputSprocket, the input abstraction of games of the classic Mac OS (PowerPC only), as a framework of its own */
static const char *const inputsprocket_images[] = { INPUTSPROCKET };
/* DrawSprocket, the display and context abstraction of classic games, as a framework of its own. */
static const char *const drawsprocket_images[] = { DRAWSPROCKET };
/* Carbon OpenGL CFM programs keep the classic stub-library names, while Mac OS X provides their symbols in the
   OpenGL framework and AGL (Carbon OpenGL Porting Guide, "Linking with the OpenGL Framework"). */
static const char *const opengl_images[] = { AGL, OPENGL };
static const char *const opengl_memory_images[] = { AGL };
static const char *const opengl_utility_images[] = { OPENGL };

static const struct cfm_library_group libc = GROUP(libc_images);
static const struct cfm_library_group math = GROUP(math_images);
static const struct cfm_library_group toolbox = GROUP(toolbox_images);
static const struct cfm_library_group carboncore = GROUP(carboncore_images);
static const struct cfm_library_group hiservices = GROUP(hiservices_images);
static const struct cfm_library_group ats = GROUP(ats_images);
static const struct cfm_library_group opentransport = GROUP(opentransport_images);
static const struct cfm_library_group navigation = GROUP(navigation_images);
static const struct cfm_library_group printing = GROUP(printing_images);
static const struct cfm_library_group quicktime = GROUP(quicktime_images);
static const struct cfm_library_group rave = GROUP(rave_images);
static const struct cfm_library_group quickdraw3d = GROUP(quickdraw3d_images);
static const struct cfm_library_group inputsprocket = GROUP(inputsprocket_images);
static const struct cfm_library_group drawsprocket = GROUP(drawsprocket_images);
static const struct cfm_library_group opengl = GROUP(opengl_images);
static const struct cfm_library_group opengl_memory = GROUP(opengl_memory_images);
static const struct cfm_library_group opengl_utility = GROUP(opengl_utility_images);

static const struct { const char *name; const struct cfm_library_group *group; } rows[] = {
	{ "StdCLib", &libc },
	{ "MathLib", &math },
	{ "CarbonLib", &toolbox },
	{ "InterfaceLib", &toolbox },
	{ "AppearanceLib", &toolbox },
	/* the Display Manager: its calls are in QD, over the devices of the screens */
	{ "DisplayLib", &toolbox },
	{ "CodeFragmentMgr", &carboncore },
	/* NetSprocket's PowerPC library: the Network Game Sprocket is not here, its calls are the bridge routines of cfm_classic_absent.c */
	{ "NetSprocketLib", &carboncore },
	/* DriverServicesLib: CarbonCore has its time and atomic calls, cfm_classic_absent.c the rest */
	{ "DriverServicesLib", &carboncore },
	/* The Name Registry and the PCI Expansion Manager: no devices, the bridge routines of cfm_classic_absent.c */
	{ "NameRegistryLib", &carboncore },
	{ "PCILib", &carboncore },
	{ "ControlsLib", &toolbox },
	{ "WindowsLib", &toolbox },
	{ "DragLib", &toolbox },
	{ "ObjectSupportLib", &toolbox },
	/* The Sound Manager calls that a program imports from SoundLib (the Sound Manager is in the toolbox group: CarbonSound) */
	{ "SoundLib", &toolbox },
	/* The Speech Manager, whose New<X>UPP functions the bridge serves for the toolbox group only */
	{ "SpeechLib", &toolbox },
	{ "ContextualMenu", &toolbox },
	{ "UnicodeConverter", &carboncore },
	{ "TextCommon", &carboncore },
	{ "UnicodeUtilitiesLib", &carboncore },
	{ "ThreadsLib", &carboncore },
	{ "IconServicesLib", &hiservices },
	/* Internet Config; the classic-only calls that Darling's HIServices has no symbol for are bridge routines (cfm_bridge.c) */
	{ "InternetConfigLib", &hiservices },
	/* The same library under the fragment name that programs linked against Internet Config's own stub library import
	   (observed in the import table of a PowerPC program, which imports it weakly) */
	{ "ICAp;InternetConfigLib", &hiservices },
	{ "ATSUnicodeLib", &ats },
	{ "OTClientLib", &opentransport },
	{ "OTClientUtilLib", &opentransport },
	{ "OTGlobalLib", &opentransport },
	{ "OTInetClientLib", &opentransport },
	{ "OTNativeClientLib", &opentransport },
	{ "OTStreamUnixLib", &opentransport },
	{ "OTUtilityLib", &opentransport },
	{ "OTXTILib", &opentransport },
	/* The Open Transport calls of a Carbon program, imported from CarbonLib under this name of their own (GUESS L6) */
	{ "Apple;Carbon;Networking", &opentransport },
	{ "NavigationLib", &navigation },
	{ "Darling;Printing", &printing },
	/* QuickTime, and the QuickTime calls of a Carbon program, which it imports from CarbonLib under a name of their own */
	{ "QuickTimeLib", &quicktime },
	{ "Apple;Carbon;Multimedia", &quicktime },
	/* The library that a program of QuickDraw 3D 1.x imports the QA* functions of RAVE from: "QuickDraw" (0xAA, the
	   MacRoman trademark sign) " 3D Accelerator" (GUESS L14: the name is a tier-4 reading of an independent
	   implementation of the API, systemless; no Apple document names the library that is linked) */
	{ "QuickDraw\xaa 3D Accelerator", &rave },
	/* QuickDraw 3D, whose library is named with the trademark sign of Mac Roman (0xAA, written in octal so that the next
	   character is not read as part of the escape), and Quesa under its own name (GUESS L6). The Viewer library of
	   QuickDraw 3D has no row: Quesa has no counterpart of it. */
	{ "QuickDraw\252 3D", &quickdraw3d },
	{ "Quesa", &quickdraw3d },
	/* InputSprocket: the name programs import it by (the import tables of PowerPC games name "InputSprocketLib") */
	{ "InputSprocketLib", &inputsprocket },
	{ "DrawSprocketLib", &drawsprocket },
	{ "OpenGLLibrary", &opengl },
	{ "OpenGLMemory", &opengl_memory },
	{ "OpenGLUtility", &opengl_utility },
};

const struct cfm_library_group *cfm_library_group(const char *name)
{
	size_t i;

	for (i = 0; i < sizeof rows / sizeof rows[0]; i++)
		if (strcmp(name, rows[i].name) == 0)
			return rows[i].group;
	return NULL;
}

int cfm_lookup_in_group(const struct cfm_host *host, const struct cfm_library_group *group, const char *name,
	uint32_t *address)
{
	unsigned i;

	for (i = 0; i < group->image_count; i++)
		if (host->lookup(host->ctx, group->images[i], name, address))
			return 1;
	return 0;
}
