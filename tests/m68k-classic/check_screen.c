/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Whether a classic application gets the classic screen (classic_screen.h): the SIZE rule (no SIZE resource, or a SIZE without
   acceptSuspendResumeEvents: on; with the flag: off; ID -1 before 0), the user's defaults over it both ways (per application by
   creator code, and for every application), the size setting, the creator code, and what the launch does when the screen is
   wanted. On a fake of the host's routines (CoreFoundation's preferences, the Resource Manager and HIToolbox). */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "classic_screen.h"
#include "classic_test.h"

/* ---- the fake host ---- */

enum kind { K_STRING = 1, K_BOOL, K_NUMBER };
struct value { enum kind kind; int number; char text[40]; };

static struct pref { const char *key; struct value value; } prefs[8];
static unsigned nprefs;
static uint8_t size_m1[10], size_0[10], bndl[8];
static int have_size_m1, have_size_0, have_bndl;
static char *handle_m1, *handle_0, *handle_bndl;
static int begun, begun_aware;
static int16_t begun_width, begun_height, begun_scale;
static char begun_title[64];
static uint8_t begun_pattern[8];
static int32_t begin_result;
static int sized;
static int16_t sized_width, sized_height;
static int depth_calls, depth_set;

static void set_pref(const char *key, enum kind kind, int number, const char *text)
{
	prefs[nprefs].key = key;
	prefs[nprefs].value.kind = kind;
	prefs[nprefs].value.number = number;
	snprintf(prefs[nprefs].value.text, sizeof prefs[nprefs].value.text, "%s", text ? text : "");
	nprefs++;
}

static void reset(void)
{
	nprefs = 0;
	have_size_m1 = have_size_0 = have_bndl = 0;
	begun = 0;
	sized = 0;
	depth_calls = depth_set = 0;
	begin_result = 0;
	memset(begun_title, 0, sizeof begun_title);
}

static const void *f_string_create(const void *allocator, const char *text, uint32_t encoding)
{
	struct value *v = calloc(1, sizeof *v);

	(void)allocator; (void)encoding;
	v->kind = K_STRING;
	snprintf(v->text, sizeof v->text, "%s", text);
	return v;
}

static const void *f_copy_app_value(const void *key, const void *domain)
{
	const struct value *k = key, *d = domain;
	unsigned i;

	if (strcmp(d->text, CLASSIC_SCREEN_DOMAIN))
		return NULL;
	for (i = 0; i < nprefs; i++) {
		if (!strcmp(prefs[i].key, k->text)) {
			struct value *v = malloc(sizeof *v);

			*v = prefs[i].value;
			return v;
		}
	}
	return NULL;
}

static unsigned long f_type_id(const void *value) { return (unsigned long)((const struct value *)value)->kind; }
static unsigned long f_boolean_type(void) { return K_BOOL; }
static uint8_t f_boolean_value(const void *value) { return ((const struct value *)value)->number != 0; }
static unsigned long f_number_type(void) { return K_NUMBER; }
static uint8_t f_number_value(const void *value, long type, void *out) { (void)type; *(int *)out = ((const struct value *)value)->number; return 1; }
static unsigned long f_string_type(void) { return K_STRING; }

static uint8_t f_string_text(const void *value, char *buffer, long size, uint32_t encoding)
{
	(void)encoding;
	snprintf(buffer, (size_t)size, "%s", ((const struct value *)value)->text);
	return 1;
}

static void f_release(const void *value) { free((void *)value); }

static char **f_get1_resource(uint32_t type, int16_t id)
{
	if (type != 0x53495A45u)  /* 'SIZE' */
		return NULL;
	if (id == -1 && have_size_m1)
		return &handle_m1;
	if (id == 0 && have_size_0)
		return &handle_0;
	return NULL;
}

static char **f_get1_ind_resource(uint32_t type, int16_t index)
{
	return type == 0x424E444Cu && index == 1 && have_bndl ? &handle_bndl : NULL;  /* 'BNDL' */
}

static long f_handle_size(char **h)
{
	return h == &handle_bndl ? (long)sizeof bndl : 10;
}

static int32_t f_screen_begin(int16_t width, int16_t height, int16_t scale, const char *title, const void *pattern, uint8_t aware)
{
	begun_aware = aware;
	begun++;
	begun_scale = scale;
	begun_width = width;
	begun_height = height;
	snprintf(begun_title, sizeof begun_title, "%s", title ? title : "");
	memcpy(begun_pattern, pattern, sizeof begun_pattern);
	return begin_result;
}

static void *fake_device[1];
static void **f_main_device(void) { return fake_device; }
static int16_t f_set_depth(void **device, int16_t depth, int16_t which_flags, int16_t flags)
{
	(void)which_flags; (void)flags;
	if (device == fake_device) {
		depth_calls++;
		depth_set = depth;
	}
	return 0;
}

static int32_t f_display_size(int16_t width, int16_t height)
{
	sized++;
	sized_width = width;
	sized_height = height;
	return 0;
}

static cfm_routine find(void *ctx, const char *name)
{
	static const struct { const char *name; void *fn; } table[] = {
		{ "CFStringCreateWithCString", (void *)f_string_create }, { "CFPreferencesCopyAppValue", (void *)f_copy_app_value },
		{ "CFGetTypeID", (void *)f_type_id }, { "CFBooleanGetTypeID", (void *)f_boolean_type },
		{ "CFBooleanGetValue", (void *)f_boolean_value }, { "CFNumberGetTypeID", (void *)f_number_type },
		{ "CFNumberGetValue", (void *)f_number_value }, { "CFStringGetTypeID", (void *)f_string_type },
		{ "CFStringGetCString", (void *)f_string_text }, { "CFRelease", (void *)f_release },
		{ "Get1Resource", (void *)f_get1_resource }, { "Get1IndResource", (void *)f_get1_ind_resource },
		{ "GetHandleSize", (void *)f_handle_size }, { "_HIClassicScreenBegin", (void *)f_screen_begin }, { "_HIClassicDisplaySetSize", (void *)f_display_size },
		{ "GetMainDevice", (void *)f_main_device }, { "SetDepth", (void *)f_set_depth },
	};
	size_t i;

	(void)ctx;
	for (i = 0; i < sizeof table / sizeof table[0]; i++)
		if (!strcmp(table[i].name, name))
			return (cfm_routine)(uintptr_t)table[i].fn;
	return NULL;
}

static void size_resource(uint8_t *r, int *have, uint16_t flags)
{
	memset(r, 0, 10);
	classic_put16(r, flags);
	*have = 1;
}

static int powerpc_app;   /* choose() as a PowerPC application */

static int choose(void)
{
	struct cfm_host host;

	memset(&host, 0, sizeof host);
	host.find_routine = find;
	return classic_screen_choose("/nonexistent/App", NULL, &host, "App", NULL, powerpc_app);
}

int main(void)
{
	int w, h;
	uint8_t lowmem[CLASSIC_LOWMEM_SIZE];
	struct cfm_host host;
	struct cfm_file file;
	uint8_t macbinary[256];

	handle_m1 = (char *)size_m1;
	handle_0 = (char *)size_0;
	handle_bndl = (char *)bndl;

	/* the rule */
	CHECK("no SIZE resource: the classic screen", classic_screen_wanted(CLASSIC_SETTING_UNSET, CLASSIC_SETTING_UNSET, 0, 0));
	CHECK("a SIZE without acceptSuspendResumeEvents: the classic screen",
		classic_screen_wanted(CLASSIC_SETTING_UNSET, CLASSIC_SETTING_UNSET, 1, 0xBFFF));
	CHECK("a SIZE with acceptSuspendResumeEvents: the windows of the window system",
		!classic_screen_wanted(CLASSIC_SETTING_UNSET, CLASSIC_SETTING_UNSET, 1, 0x4000));
	CHECK("the global setting turns it off", !classic_screen_wanted(CLASSIC_SETTING_UNSET, CLASSIC_SETTING_OFF, 0, 0));
	CHECK("the global setting turns it on", classic_screen_wanted(CLASSIC_SETTING_UNSET, CLASSIC_SETTING_ON, 1, 0x4000));
	CHECK("the application's setting beats the global one (on)", classic_screen_wanted(CLASSIC_SETTING_ON, CLASSIC_SETTING_OFF, 1, 0x4000));
	CHECK("the application's setting beats the global one (off)", !classic_screen_wanted(CLASSIC_SETTING_OFF, CLASSIC_SETTING_ON, 0, 0));

	/* the size */
	CHECK("display", classic_screen_parse_size("display", &w, &h) && w == 0 && h == 0);
	CHECK("640x480", classic_screen_parse_size("640x480", &w, &h) && w == 640 && h == 480);
	CHECK("512x342", classic_screen_parse_size("512x342", &w, &h) && w == 512 && h == 342);
	CHECK("below 512x342 is refused", !classic_screen_parse_size("320x200", &w, &h));
	CHECK("junk is refused", !classic_screen_parse_size("640x", &w, &h) && !classic_screen_parse_size("big", &w, &h)
		&& !classic_screen_parse_size("640x480x8", &w, &h) && !classic_screen_parse_size(NULL, &w, &h));

	/* the creator code: the MacBinary header, else the owner of the BNDL resource */
	memset(macbinary, 0, sizeof macbinary);
	memcpy(macbinary + 65, "APPLMPNT", 8);
	memset(&file, 0, sizeof file);
	file.data = macbinary + 128;
	file.wrapped = 1;
	memset(&host, 0, sizeof host);
	host.find_routine = find;
	reset();
	CHECK("the creator of a MacBinary file is its header's", classic_screen_creator("/x", &file, &host) == 0x4D504E54u);
	memcpy(bndl, "TEST\0\0\0\0", 8);
	have_bndl = 1;
	CHECK("the creator of a bare application is the owner of its bundle", classic_screen_creator("/nonexistent/x", NULL, &host) == 0x54455354u);
	have_bndl = 0;
	CHECK("no creator", classic_screen_creator("/nonexistent/x", NULL, &host) == 0);

	/* the launch */
	reset();
	CHECK("no SIZE resource: started", choose() == 1 && begun == 1 && !strcmp(begun_title, "App"));
	CHECK("by default the screen is 512x342 at scale 2", begun_width == 512 && begun_height == 342 && begun_scale == 2);
	CHECK("the desk is the standard gray", begun_pattern[0] == 0xAA && begun_pattern[1] == 0x55 && begun_pattern[7] == 0x55);
	CHECK("no SIZE resource: the application takes no Apple events", begun_aware == 0);
	reset();
	powerpc_app = 1;
	CHECK("a PowerPC application: started", choose() == 1 && begun == 1);
	CHECK("a PowerPC application's screen is 640x480", begun_width == 640 && begun_height == 480);
	powerpc_app = 0;
	reset();
	size_resource(size_0, &have_size_0, 0x0080);
	CHECK("SIZE 0 without the flag: started", choose() == 1 && begun == 1);
	CHECK("SIZE without isHighLevelEventAware: no Apple events", begun_aware == 0);
	reset();
	size_resource(size_0, &have_size_0, 0x00C0);
	CHECK("SIZE with isHighLevelEventAware: started, takes Apple events", choose() == 1 && begun == 1 && begun_aware == 1);
	reset();
	size_resource(size_0, &have_size_0, 0x4080);
	CHECK("SIZE 0 with the flag: not started", choose() == 0 && begun == 0);
	reset();
	size_resource(size_0, &have_size_0, 0x0080);
	size_resource(size_m1, &have_size_m1, 0x4000);
	CHECK("SIZE -1 is read before SIZE 0", choose() == 0 && begun == 0);
	reset();
	size_resource(size_0, &have_size_0, 0x4000);
	size_resource(size_m1, &have_size_m1, 0x0000);
	CHECK("SIZE -1 without the flag decides over SIZE 0", choose() == 1);

	/* the user's settings, both ways */
	reset();
	size_resource(size_0, &have_size_0, 0x4000);
	set_pref(CLASSIC_SCREEN_KEY, K_BOOL, 1, NULL);
	CHECK("ClassicScreen YES turns it on for a MultiFinder-aware application", choose() == 1);
	reset();
	set_pref(CLASSIC_SCREEN_KEY, K_NUMBER, 0, NULL);
	CHECK("ClassicScreen 0 turns it off for an application with no SIZE", choose() == 0 && begun == 0);
	reset();
	memcpy(bndl, "TEST", 4);
	have_bndl = 1;
	set_pref(CLASSIC_SCREEN_KEY, K_BOOL, 0, NULL);
	set_pref("ClassicScreen.TEST", K_BOOL, 1, NULL);
	CHECK("ClassicScreen.<creator> YES beats ClassicScreen NO", choose() == 1);
	reset();
	memcpy(bndl, "TEST", 4);
	have_bndl = 1;
	set_pref("ClassicScreen.TEST", K_BOOL, 0, NULL);
	CHECK("ClassicScreen.<creator> NO turns it off", choose() == 0);
	reset();
	memcpy(bndl, "TEST", 4);
	have_bndl = 1;
	set_pref("ClassicScreen.OTHR", K_BOOL, 0, NULL);
	CHECK("another application's setting does not count", choose() == 1);

	/* the size setting */
	reset();
	set_pref(CLASSIC_SCREEN_SIZE_KEY, K_STRING, 0, "512x342");
	CHECK("ClassicScreenSize 512x342", choose() == 1 && begun_width == 512 && begun_height == 342);
	reset();
	set_pref(CLASSIC_SCREEN_SIZE_KEY, K_STRING, 0, "tiny");
	CHECK("a size that is not one is the default", choose() == 1 && begun_width == 512 && begun_height == 342);
	reset();
	set_pref(CLASSIC_SCREEN_SIZE_KEY, K_STRING, 0, "display");
	CHECK("ClassicScreenSize display", choose() == 1 && begun_width == 0 && begun_height == 0);
	reset();
	set_pref(CLASSIC_SCREEN_SCALE_KEY, K_NUMBER, 3, NULL);
	CHECK("ClassicScreenScale 3", choose() == 1 && begun_scale == 3);
	reset();
	set_pref(CLASSIC_SCREEN_SCALE_KEY, K_STRING, 0, "1");
	CHECK("ClassicScreenScale \"1\"", choose() == 1 && begun_scale == 1);
	reset();
	set_pref(CLASSIC_SCREEN_SCALE_KEY, K_NUMBER, 9, NULL);
	CHECK("a scale out of range is the default", choose() == 1 && begun_scale == 2);
	reset();
	begin_result = -50;
	CHECK("a screen that cannot be made: not started", choose() == 0 && begun == 1);

	/* the size of the screen of an application with windows of the window system: 640x480 unless a setting says otherwise */
	reset();
	size_resource(size_0, &have_size_0, 0x4000);
	CHECK("windows of the window system: not started, the screen is 640x480", choose() == 0 && begun == 0 && sized == 1
		&& sized_width == 640 && sized_height == 480);
	reset();
	size_resource(size_0, &have_size_0, 0x4000);
	set_pref(CLASSIC_SCREEN_SIZE_KEY, K_STRING, 0, "800x600");
	CHECK("ClassicScreenSize 800x600 is the windowed screen", choose() == 0 && sized == 1 && sized_width == 800 && sized_height == 600);
	reset();
	size_resource(size_0, &have_size_0, 0x4000);
	set_pref(CLASSIC_SCREEN_SIZE_KEY, K_STRING, 0, "display");
	CHECK("ClassicScreenSize display: the host display's size", choose() == 0 && sized == 0);
	reset();
	size_resource(size_0, &have_size_0, 0x4000);
	set_pref(CLASSIC_SCREEN_SIZE_KEY, K_STRING, 0, "tiny");
	CHECK("a size that is not one is 640x480 in the windowed mode", choose() == 0 && sized == 1 && sized_width == 640 && sized_height == 480);
	reset();
	size_resource(size_0, &have_size_0, 0x4000);
	memcpy(bndl, "TEST", 4);
	have_bndl = 1;
	set_pref(CLASSIC_SCREEN_SIZE_KEY, K_STRING, 0, "800x600");
	set_pref("ClassicScreenSize.TEST", K_STRING, 0, "1024x768");
	CHECK("ClassicScreenSize.<creator> beats ClassicScreenSize", choose() == 0 && sized == 1 && sized_width == 1024 && sized_height == 768);
	reset();
	size_resource(size_0, &have_size_0, 0x4000);
	memcpy(bndl, "TEST", 4);
	have_bndl = 1;
	set_pref(CLASSIC_SCREEN_SIZE_KEY, K_STRING, 0, "800x600");
	set_pref("ClassicScreenSize.TEST", K_STRING, 0, "display");
	CHECK("ClassicScreenSize.<creator> display beats a size", choose() == 0 && sized == 0);
	reset();
	size_resource(size_0, &have_size_0, 0x4000);
	memcpy(bndl, "TEST", 4);
	have_bndl = 1;
	set_pref(CLASSIC_SCREEN_SIZE_KEY, K_STRING, 0, "800x600");
	set_pref("ClassicScreenSize.TEST", K_STRING, 0, "tiny");
	CHECK("an invalid ClassicScreenSize.<creator> is ignored", choose() == 0 && sized == 1 && sized_width == 800 && sized_height == 600);
	reset();
	size_resource(size_0, &have_size_0, 0x4000);
	memcpy(bndl, "TEST", 4);
	have_bndl = 1;
	set_pref("ClassicScreenSize.OTHR", K_STRING, 0, "1024x768");
	CHECK("another application's size does not count", choose() == 0 && sized == 1 && sized_width == 640 && sized_height == 480);
	reset();
	memcpy(bndl, "TEST", 4);
	have_bndl = 1;
	set_pref(CLASSIC_SCREEN_SIZE_KEY, K_STRING, 0, "800x600");
	set_pref("ClassicScreenSize.TEST", K_STRING, 0, "640x480");
	CHECK("ClassicScreenSize.<creator> on the classic screen", choose() == 1 && sized == 0 && begun_width == 640 && begun_height == 480);
	reset();
	memcpy(bndl, "TEST", 4);
	have_bndl = 1;
	set_pref(CLASSIC_SCREEN_SCALE_KEY, K_NUMBER, 3, NULL);
	set_pref("ClassicScreenScale.TEST", K_NUMBER, 1, NULL);
	CHECK("ClassicScreenScale.<creator> beats ClassicScreenScale", choose() == 1 && begun_scale == 1);
	reset();
	memcpy(bndl, "TEST", 4);
	have_bndl = 1;
	set_pref(CLASSIC_SCREEN_SCALE_KEY, K_NUMBER, 3, NULL);
	set_pref("ClassicScreenScale.TEST", K_NUMBER, 9, NULL);
	CHECK("an invalid ClassicScreenScale.<creator> is ignored", choose() == 1 && begun_scale == 3);
	have_bndl = 0;

	/* the decision helpers */
	CHECK("pick: the application's size first", classic_screen_pick_size("640x480", "800x600", 0, 0, &w, &h) == 1 && w == 640 && h == 480);
	CHECK("pick: then the global one", classic_screen_pick_size(NULL, "800x600", 0, 0, &w, &h) == 1 && w == 800 && h == 600);
	CHECK("pick: an invalid one is passed over", classic_screen_pick_size("1x1", "800x600", 1, 0, &w, &h) == 1 && w == 800 && h == 600);
	CHECK("pick: display", classic_screen_pick_size("display", "800x600", 1, 0, &w, &h) == 1 && w == 0 && h == 0);
	CHECK("pick: the windowed default", classic_screen_pick_size(NULL, NULL, 0, 0, &w, &h) == 0 && w == 640 && h == 480);
	CHECK("pick: the classic screen default", classic_screen_pick_size(NULL, NULL, 1, 0, &w, &h) == 0 && w == 512 && h == 342);
	CHECK("pick: the classic screen default of a PowerPC application", classic_screen_pick_size(NULL, NULL, 1, 1, &w, &h) == 0 && w == 640 && h == 480);
	CHECK("pick: a setting still wins for a PowerPC application", classic_screen_pick_size("800x600", NULL, 1, 1, &w, &h) == 1 && w == 800 && h == 600);
	/* ClassicScreenDepth: the main screen is set to the depth in both modes; no setting leaves it alone */
	reset();
	CHECK("no depth setting: SetDepth is not called", choose() == 1 && depth_calls == 0);
	reset();
	set_pref(CLASSIC_SCREEN_DEPTH_KEY, K_NUMBER, 16, NULL);
	CHECK("ClassicScreenDepth 16 on the classic screen", choose() == 1 && depth_calls == 1 && depth_set == 16);
	reset();
	size_resource(size_0, &have_size_0, 0x4000);
	set_pref(CLASSIC_SCREEN_DEPTH_KEY, K_STRING, 0, "8");
	CHECK("ClassicScreenDepth \"8\" with windows of the window system", choose() == 0 && depth_calls == 1 && depth_set == 8);
	reset();
	set_pref(CLASSIC_SCREEN_DEPTH_KEY, K_NUMBER, 24, NULL);
	CHECK("a depth that is none of 8, 16, 32 is ignored", choose() == 1 && depth_calls == 0);
	reset();
	memcpy(bndl, "TEST", 4);
	have_bndl = 1;
	set_pref(CLASSIC_SCREEN_DEPTH_KEY, K_NUMBER, 8, NULL);
	set_pref("ClassicScreenDepth.TEST", K_NUMBER, 16, NULL);
	CHECK("ClassicScreenDepth.<creator> beats ClassicScreenDepth", choose() == 1 && depth_calls == 1 && depth_set == 16);
	reset();
	memcpy(bndl, "TEST", 4);
	have_bndl = 1;
	set_pref("ClassicScreenDepth.OTHR", K_NUMBER, 16, NULL);
	CHECK("another application's depth does not count", choose() == 1 && depth_calls == 0);
	CHECK("pick scale: the application's first", classic_screen_pick_scale(1, 4) == 1);
	CHECK("pick scale: then the global one", classic_screen_pick_scale(0, 4) == 4);
	CHECK("pick scale: the default", classic_screen_pick_scale(0, 0) == 2 && classic_screen_pick_scale(5, -1) == 2);

	/* low memory: the menu bar height and the desk pattern of the classic screen */
	reset();
	memset(lowmem, 0, sizeof lowmem);
	CHECK("started with low memory", classic_screen_choose("/nonexistent/App", NULL, &host, "App", lowmem, 0) == 1);
	CHECK("MBarHeight is 20", classic_get16(lowmem + 0xBAA) == 20);
	CHECK("DeskPattern is gray", lowmem[0xA3C] == 0xAA && lowmem[0xA3D] == 0x55);

	/* a host without the routines */
	memset(&host, 0, sizeof host);
	CHECK("no routines: nothing", classic_screen_choose("/x", NULL, &host, "App", NULL, 0) == 0);

	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
