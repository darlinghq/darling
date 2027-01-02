/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_libmap.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#define FRAMEWORKS "/System/Library/Frameworks/"
#define NESTED(umbrella, name) \
	FRAMEWORKS umbrella ".framework/Versions/A/Frameworks/" name ".framework/Versions/A/" name

#define LIBSYSTEM "/usr/lib/libSystem.B.dylib"
#define HITOOLBOX NESTED("Carbon", "HIToolbox")
#define OPENSCRIPTING NESTED("Carbon", "OpenScripting")
#define CARBONSOUND NESTED("Carbon", "CarbonSound")
#define SPEECHSYNTHESIS NESTED("ApplicationServices", "SpeechSynthesis")
#define QD NESTED("ApplicationServices", "QD")
#define HISERVICES NESTED("ApplicationServices", "HIServices")
#define ATS NESTED("ApplicationServices", "ATS")
#define CARBONCORE NESTED("CoreServices", "CarbonCore")
#define AE NESTED("CoreServices", "AE")
#define NAVIGATIONSERVICES NESTED("Carbon", "NavigationServices")
#define HTMLRENDERING NESTED("Carbon", "HTMLRendering")
#define FINDBYCONTENT NESTED("ApplicationServices", "FindByContent")
#define COLORSYNCLEGACY NESTED("ApplicationServices", "ColorSyncLegacy")
#define SECURITYHI NESTED("Carbon", "SecurityHI")
#define SPEECHRECOGNITION NESTED("Carbon", "SpeechRecognition")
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
static const char *const colorpicker_images[] = { COMMONPANELS };
/* The ColorSync Manager of Carbon and its calls on windows and pictures, which are in QD. The calls that are not implemented answer
   cmMethodNotFound (ColorSyncLegacy.c). */
static const char *const colorsync_images[] = { COLORSYNCLEGACY, QD };
static const char *const findbycontent_images[] = { FINDBYCONTENT };
static const char *const htmlrendering_images[] = { HTMLRENDERING };
/* The Keychain Manager: its dialogs are in SecurityHI, the rest in OSServices */
static const char *const keychain_images[] = { SECURITYHI, OSSERVICES };
/* The Network Services Location Manager, and the address dialog of Carbon's standard panels */
static const char *const nsl_images[] = { OSSERVICES, COMMONPANELS };
/* The Font Manager's calls are in ATS, the ones on QuickDraw's fonts in QD */
static const char *const fontmanager_images[] = { ATS, QD };
static const char *const securityhi_images[] = { SECURITYHI };
static const char *const speechrecognition_images[] = { SPEECHRECOGNITION };
static const char *const scripting_images[] = { OPENSCRIPTING };
static const char *const carboncore_images[] = { CARBONCORE };
static const char *const hiservices_images[] = { HISERVICES };
static const char *const iconservices_images[] = { HISERVICES, LAUNCHSERVICES };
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
static const struct cfm_library_group colorpicker = GROUP(colorpicker_images);
static const struct cfm_library_group colorsync = GROUP(colorsync_images);
static const struct cfm_library_group findbycontent = GROUP(findbycontent_images);
static const struct cfm_library_group htmlrendering = GROUP(htmlrendering_images);
static const struct cfm_library_group keychain = GROUP(keychain_images);
static const struct cfm_library_group nsl = GROUP(nsl_images);
static const struct cfm_library_group fontmanager = GROUP(fontmanager_images);
static const struct cfm_library_group securityhi = GROUP(securityhi_images);
static const struct cfm_library_group speechrecognition = GROUP(speechrecognition_images);
static const struct cfm_library_group scripting = GROUP(scripting_images);
static const struct cfm_library_group carboncore = GROUP(carboncore_images);
static const struct cfm_library_group hiservices = GROUP(hiservices_images);
static const struct cfm_library_group iconservices = GROUP(iconservices_images);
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
	/* Icon Services: the loading and registering calls are in LaunchServices */
	{ "IconServicesLib", &iconservices },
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
	{ "AppleScriptLib", &scripting },
	/* The libraries below are named by the availability comments of Apple's public headers ("Non-Carbon CFM: in <library>"), which name
	   the library a program links against; the name that its import table holds is taken to be the same (GUESS L15). First the
	   managers whose calls are in the Toolbox images and that CarbonLib and InterfaceLib serve too. */
	{ "DialogsLib", &toolbox },
	{ "DisplayLib68k", &toolbox },
	{ "KeyboardsLib", &toolbox },
	{ "MenusLib", &toolbox },
	{ "NQD", &toolbox },
	{ "PowerMgrLib", &toolbox },
	{ "QuickDrawText", &toolbox },
	{ "Textension", &toolbox },
	{ "Translation", &toolbox },
	{ "CFragManager", &carboncore },
	{ "CollectionsLib", &carboncore },
	{ "DebugLib", &carboncore },
	{ "FoldersLib", &carboncore },
	{ "LocalesLib", &carboncore },
	{ "MPDiagnostics", &carboncore },
	{ "MPLibrary", &carboncore },
	{ "TextEncodingConverter", &carboncore },
	{ "UTCUtils", &carboncore },
	{ "UnicodeUtilitiesCoreLib", &carboncore },
	{ "InternetConfig", &hiservices },
	{ "ColorPickerLib", &colorpicker },
	{ "ColorSyncLib", &colorsync },
	{ "CSScriptingLib", &colorsync },
	{ "FindByContent", &findbycontent },
	{ "FontManager", &fontmanager },
	{ "FontSyncLib", &ats },
	{ "HTMLRenderingLib", &htmlrendering },
	{ "KeychainLib", &keychain },
	{ "NSLPPCLib", &nsl },
	{ "URLAccessLib", &securityhi },
	/* Not implemented: every call answers the error of a machine without them (kSRNotAvailable, qtvrLibraryLoadErr). Libraries whose
	   calls report success and do nothing have no row: a program that imports them weakly must see that they are not there. */
	{ "QuickTimeVRLib", &quicktime },
	{ "SpeechRecognitionLib", &speechrecognition },
};

const struct cfm_library_group *cfm_library_group(const char *name)
{
	size_t i;

	for (i = 0; i < sizeof rows / sizeof rows[0]; i++)
		if (strcmp(name, rows[i].name) == 0)
			return rows[i].group;
	return NULL;
}

static int compare_symbol_name(const void *key, const void *entry)
{
	return strcmp(key, *(const char *const *)entry);
}

const struct cfm_library_group *cfm_symbol_group(const struct cfm_library_group *group,
	const char *library, const char *name)
{
	static const char *const scripting_names[] = {
#include "cfm_osa_names.inc"
	};

	/* The calls on Pascal strings of PLStringFuncs.h, which programs also import from StdCLib (GUESS L16). CarbonCore has them, and a
	   program that imports none of them does not load it. */
	if (group == &libc && strcmp(library, "StdCLib") == 0 && strncmp(name, "PL", 2) == 0)
		return &carboncore;
	/* CarbonLib also exported OSA. Keep it out of the Toolbox's startup image list. */
	if (group == &toolbox && (strncmp(name, "OSA", 3) == 0 || strncmp(name, "AS", 2) == 0
		|| strncmp(name, "InvokeOSA", 9) == 0))
		if (strcmp(library, "CarbonLib") == 0 && bsearch(name, scripting_names,
			sizeof scripting_names / sizeof scripting_names[0], sizeof scripting_names[0], compare_symbol_name))
			return &scripting;
	return group;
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
