/* SPDX-License-Identifier: GPL-3.0-only */
/* The table of CFM library names and the Mach-O images behind them (cfm_libmap.c): which names have a row, which
   images each row walks and in what order. The paths are typed here, not taken from the table. */
#include "cfm_libmap.h"
#include "cfm_test.h"

#define LIBSYSTEM "/usr/lib/libSystem.B.dylib"
#define FRAMEWORKS "/System/Library/Frameworks/"
#define HITOOLBOX FRAMEWORKS "Carbon.framework/Versions/A/Frameworks/HIToolbox.framework/Versions/A/HIToolbox"
#define CARBONSOUND FRAMEWORKS "Carbon.framework/Versions/A/Frameworks/CarbonSound.framework/Versions/A/CarbonSound"
#define QD FRAMEWORKS "ApplicationServices.framework/Versions/A/Frameworks/QD.framework/Versions/A/QD"
#define HISERVICES \
	FRAMEWORKS "ApplicationServices.framework/Versions/A/Frameworks/HIServices.framework/Versions/A/HIServices"
#define ATS FRAMEWORKS "ApplicationServices.framework/Versions/A/Frameworks/ATS.framework/Versions/A/ATS"
#define CARBONCORE FRAMEWORKS "CoreServices.framework/Versions/A/Frameworks/CarbonCore.framework/Versions/A/CarbonCore"
#define AE FRAMEWORKS "CoreServices.framework/Versions/A/Frameworks/AE.framework/Versions/A/AE"
#define LAUNCHSERVICES \
	FRAMEWORKS "CoreServices.framework/Versions/A/Frameworks/LaunchServices.framework/Versions/A/LaunchServices"
#define OSSERVICES FRAMEWORKS "CoreServices.framework/Versions/A/Frameworks/OSServices.framework/Versions/A/OSServices"
#define COREFOUNDATION FRAMEWORKS "CoreFoundation.framework/Versions/A/CoreFoundation"
#define NAVIGATIONSERVICES \
	FRAMEWORKS "Carbon.framework/Versions/A/Frameworks/NavigationServices.framework/Versions/A/NavigationServices"
#define COMMONPANELS FRAMEWORKS "Carbon.framework/Versions/A/Frameworks/CommonPanels.framework/Versions/A/CommonPanels"

#define SPEECHSYNTHESIS \
	FRAMEWORKS "ApplicationServices.framework/Versions/A/Frameworks/SpeechSynthesis.framework/Versions/A/SpeechSynthesis"

#define N(a) (sizeof a / sizeof a[0])

static const char *const libc[] = { LIBSYSTEM };
static const char *const math[] = { LIBSYSTEM, CARBONCORE };
static const char *const toolbox[] = { HITOOLBOX, QD, HISERVICES, CARBONCORE, AE, LAUNCHSERVICES, OSSERVICES,
	CARBONSOUND, COREFOUNDATION, NAVIGATIONSERVICES, COMMONPANELS, SPEECHSYNTHESIS };
static const char *const carboncore[] = { CARBONCORE };
static const char *const hiservices[] = { HISERVICES };
static const char *const ats[] = { ATS };
static const char *const opentransport[] = { OSSERVICES };
static const char *const navigation[] = { NAVIGATIONSERVICES };
#define CARBON(name) FRAMEWORKS "Carbon.framework/Versions/A/Frameworks/" name ".framework/Versions/A/" name
#define APPLICATIONSERVICES(name) FRAMEWORKS "ApplicationServices.framework/Versions/A/Frameworks/" name ".framework/Versions/A/" name

static const char *const iconservices[] = { HISERVICES, LAUNCHSERVICES };
static const char *const scripting[] = { CARBON("OpenScripting") };
static const char *const colorpicker[] = { COMMONPANELS };
static const char *const colorsync[] = { APPLICATIONSERVICES("ColorSyncLegacy"), QD };
static const char *const findbycontent[] = { APPLICATIONSERVICES("FindByContent") };
static const char *const fontmanager[] = { ATS, QD };
static const char *const htmlrendering[] = { CARBON("HTMLRendering") };
static const char *const keychain[] = { CARBON("SecurityHI"), OSSERVICES };
static const char *const nsl[] = { OSSERVICES, COMMONPANELS };
static const char *const securityhi[] = { CARBON("SecurityHI") };
static const char *const speechrecognition[] = { CARBON("SpeechRecognition") };
static const char *const quicktime[] = { FRAMEWORKS "QuickTime.framework/Versions/A/QuickTime" };
static const char *const quickdraw3d[] = { FRAMEWORKS "Quesa.framework/Versions/A/Quesa" };
static const char *const rave[] = { FRAMEWORKS "RAVE.framework/Versions/A/RAVE" };
static const char *const inputsprocket[] = { FRAMEWORKS "InputSprocket.framework/Versions/A/InputSprocket" };
static const char *const drawsprocket[] = { FRAMEWORKS "DrawSprocket.framework/Versions/A/DrawSprocket" };
static const char *const opengl[] = { FRAMEWORKS "AGL.framework/Versions/A/AGL",
	FRAMEWORKS "OpenGL.framework/Versions/A/OpenGL" };
static const char *const opengl_memory[] = { FRAMEWORKS "AGL.framework/Versions/A/AGL" };
static const char *const opengl_utility[] = { FRAMEWORKS "OpenGL.framework/Versions/A/OpenGL" };

static const struct { const char *name; const char *const *images; size_t count; } expected[] = {
	{ "StdCLib", libc, N(libc) },
	{ "MathLib", math, N(math) },
	{ "CarbonLib", toolbox, N(toolbox) },
	{ "InterfaceLib", toolbox, N(toolbox) },
	{ "AppearanceLib", toolbox, N(toolbox) },
	{ "DisplayLib", toolbox, N(toolbox) },
	{ "CodeFragmentMgr", carboncore, N(carboncore) },
	{ "NetSprocketLib", carboncore, N(carboncore) },
	{ "DriverServicesLib", carboncore, N(carboncore) },
	{ "NameRegistryLib", carboncore, N(carboncore) },
	{ "PCILib", carboncore, N(carboncore) },
	{ "ControlsLib", toolbox, N(toolbox) },
	{ "WindowsLib", toolbox, N(toolbox) },
	{ "DragLib", toolbox, N(toolbox) },
	{ "SoundLib", toolbox, N(toolbox) },
	{ "SpeechLib", toolbox, N(toolbox) },
	{ "ContextualMenu", toolbox, N(toolbox) },
	{ "UnicodeConverter", carboncore, N(carboncore) },
	{ "TextCommon", carboncore, N(carboncore) },
	{ "UnicodeUtilitiesLib", carboncore, N(carboncore) },
	{ "ThreadsLib", carboncore, N(carboncore) },
	{ "IconServicesLib", iconservices, N(iconservices) },
	{ "InternetConfigLib", hiservices, N(hiservices) },
	{ "ICAp;InternetConfigLib", hiservices, N(hiservices) },
	{ "ATSUnicodeLib", ats, N(ats) },
	{ "OTClientLib", opentransport, N(opentransport) },
	{ "OTClientUtilLib", opentransport, N(opentransport) },
	{ "OTGlobalLib", opentransport, N(opentransport) },
	{ "OTInetClientLib", opentransport, N(opentransport) },
	{ "OTNativeClientLib", opentransport, N(opentransport) },
	{ "OTStreamUnixLib", opentransport, N(opentransport) },
	{ "OTUtilityLib", opentransport, N(opentransport) },
	{ "OTXTILib", opentransport, N(opentransport) },
	{ "Apple;Carbon;Networking", opentransport, N(opentransport) },
	{ "NavigationLib", navigation, N(navigation) },
	{ "QuickTimeLib", quicktime, N(quicktime) },
	{ "Apple;Carbon;Multimedia", quicktime, N(quicktime) },
	{ "QuickDraw\252 3D", quickdraw3d, N(quickdraw3d) },
	{ "Quesa", quickdraw3d, N(quickdraw3d) },
	{ "QuickDraw\252 3D Accelerator", rave, N(rave) },
	{ "InputSprocketLib", inputsprocket, N(inputsprocket) },
	{ "DrawSprocketLib", drawsprocket, N(drawsprocket) },
	{ "OpenGLLibrary", opengl, N(opengl) },
	{ "OpenGLMemory", opengl_memory, N(opengl_memory) },
	{ "OpenGLUtility", opengl_utility, N(opengl_utility) },
	{ "AppleScriptLib", scripting, N(scripting) },
	{ "DialogsLib", toolbox, N(toolbox) },
	{ "DisplayLib68k", toolbox, N(toolbox) },
	{ "KeyboardsLib", toolbox, N(toolbox) },
	{ "MenusLib", toolbox, N(toolbox) },
	{ "NQD", toolbox, N(toolbox) },
	{ "PowerMgrLib", toolbox, N(toolbox) },
	{ "QuickDrawText", toolbox, N(toolbox) },
	{ "Textension", toolbox, N(toolbox) },
	{ "Translation", toolbox, N(toolbox) },
	{ "CFragManager", carboncore, N(carboncore) },
	{ "CollectionsLib", carboncore, N(carboncore) },
	{ "DebugLib", carboncore, N(carboncore) },
	{ "FoldersLib", carboncore, N(carboncore) },
	{ "LocalesLib", carboncore, N(carboncore) },
	{ "MPDiagnostics", carboncore, N(carboncore) },
	{ "MPLibrary", carboncore, N(carboncore) },
	{ "TextEncodingConverter", carboncore, N(carboncore) },
	{ "UTCUtils", carboncore, N(carboncore) },
	{ "UnicodeUtilitiesCoreLib", carboncore, N(carboncore) },
	{ "InternetConfig", hiservices, N(hiservices) },
	{ "ColorPickerLib", colorpicker, N(colorpicker) },
	{ "ColorSyncLib", colorsync, N(colorsync) },
	{ "CSScriptingLib", colorsync, N(colorsync) },
	{ "FindByContent", findbycontent, N(findbycontent) },
	{ "FontManager", fontmanager, N(fontmanager) },
	{ "FontSyncLib", ats, N(ats) },
	{ "HTMLRenderingLib", htmlrendering, N(htmlrendering) },
	{ "KeychainLib", keychain, N(keychain) },
	{ "NSLPPCLib", nsl, N(nsl) },
	{ "URLAccessLib", securityhi, N(securityhi) },
	{ "QuickTimeVRLib", quicktime, N(quicktime) },
	{ "SpeechRecognitionLib", speechrecognition, N(speechrecognition) },
};

static int same_images(const struct cfm_library_group *g, const char *const *images, size_t count)
{
	size_t i;

	if (g == NULL || g->image_count != count)
		return 0;
	for (i = 0; i < count; i++)
		if (strcmp(g->images[i], images[i]) != 0)
			return 0;
	return 1;
}

static void test_rows(void)
{
	size_t i;

	for (i = 0; i < N(expected); i++)
		CHECK(expected[i].name, same_images(cfm_library_group(expected[i].name), expected[i].images,
			expected[i].count));
}

/* no image twice in a row (a second visit finds nothing new), every path absolute */
static void test_shape(void)
{
	size_t i;
	unsigned j, k;
	int ok = 1;

	for (i = 0; i < N(expected); i++) {
		const struct cfm_library_group *g = cfm_library_group(expected[i].name);

		for (j = 0; g != NULL && j < g->image_count; j++) {
			ok = ok && g->images[j][0] == '/';
			for (k = j + 1; k < g->image_count; k++)
				ok = ok && strcmp(g->images[j], g->images[k]) != 0;
		}
	}
	CHECK("every image path is absolute and none is listed twice in a row", ok);
	for (i = 0; i < N(expected); i++)
		CHECK(expected[i].name, cfm_library_group(expected[i].name) != NULL
			&& cfm_library_group(expected[i].name)->image_count >= 1);
}

static void test_missing(void)
{
	static const char *const names[] = { "Vdmc;NoSuchLib", "NoSuchLib",
		/* the library of QuickDraw 3D with the trademark sign as UTF-8 or as plain text, its Viewer library and names that RAVE is not imported by */
		"QuickDraw\342\204\242 3D", "QuickDraw(TM) 3D", "QuickDraw\252 3D Viewer", "QuickDraw\252 3D RAVE", "RAVE", "QuickDraw 3D Accelerator",
		/* libraries of the public headers whose calls do nothing here and would report success (cfm_libmap.c) */
		"ImageCaptureLib", "QTStreamLib", "DictionaryMgrLib", "LanguageAnalysisLib" };
	size_t i;

	for (i = 0; i < N(names); i++)
		CHECK(names[i], cfm_library_group(names[i]) == NULL);
}

static void test_exact(void)
{
	CHECK("the match is case sensitive", cfm_library_group("stdclib") == NULL && cfm_library_group("STDCLIB") == NULL
		&& cfm_library_group("carbonlib") == NULL && cfm_library_group("interfacelib") == NULL);
	CHECK("and exact: no prefix, no suffix, no padding", cfm_library_group("StdCLi") == NULL
		&& cfm_library_group("StdCLibX") == NULL && cfm_library_group("StdCLib ") == NULL
		&& cfm_library_group(" StdCLib") == NULL && cfm_library_group("CarbonLib\n") == NULL
		&& cfm_library_group("") == NULL);
}

static void test_stdclib_pascal_strings(void)
{
	const struct cfm_library_group *c = cfm_library_group("StdCLib"), *math_library = cfm_library_group("MathLib");

	CHECK("PLstrcpy of StdCLib is looked up in CarbonCore only", cfm_symbol_group(c, "StdCLib", "PLstrcpy")->image_count == 1
		&& strcmp(cfm_symbol_group(c, "StdCLib", "PLstrcpy")->images[0], CARBONCORE) == 0);
	CHECK("the other names of StdCLib and PLstrcpy of another library are not", cfm_symbol_group(c, "StdCLib", "strcpy") == c
		&& cfm_symbol_group(math_library, "MathLib", "PLstrcpy") == math_library);
}

int main(void)
{
	test_stdclib_pascal_strings();
	test_rows();
	test_shape();
	test_missing();
	test_exact();
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
