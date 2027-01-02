/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Whether a classic application gets the classic screen (classic_screen.h): the SIZE rule (no SIZE resource, or a SIZE without
   acceptSuspendResumeEvents: on; with the flag: off; ID -1 before 0), the user's defaults over it both ways (per application by
   creator code, and for every application), the size setting, the creator code, and what the launch does when the screen is
   wanted. The depth of the main screen: the setting per application, then for every application, then Automatic (GUESS S1: colour
   resources or a version 2 PICT give 8 bits, none of them 1 bit; a SIZE resource is no evidence) and its one line on the log; the depth that a
   program switched to and that is remembered for its next launch (ClassicRememberedDepth.<creator>); the list of the programs started
   (ClassicKnownPrograms). On a fake of the host's routines (CoreFoundation's preferences, the Resource Manager and
   HIToolbox). */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "classic_screen.h"
#include "classic_test.h"

/* ---- the fake host ---- */

enum kind { K_STRING = 1, K_BOOL, K_NUMBER, K_DICT };
struct value { enum kind kind; int number; char text[40]; char keys[4][8]; char names[4][40]; int count; };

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
static int look_calls, look_set;        /* _HIClassicSetControlLook */
static int fonts_calls, fonts_set;      /* _QDSetClassicFontFamilies */
static char fonts_names[64];            /* the names it got, "(none)" for NULL */
static char colour_type[5];             /* a colour resource type the file has, or "" */
static uint8_t pict[16];                /* the first bytes of the file's one PICT */
static int have_pict;
static char *handle_pict;
static int released;                    /* ReleaseResource calls */
static struct value known;              /* ClassicKnownPrograms as last written */
static int known_set, known_writes, synced;
static char kept_key[40], kept_value[40];   /* the remembered depth as last written, and its key */
static int kept_writes;
static void (*depth_notify)(int16_t depth); /* what the launcher gave _QDSetScreenDepthNotify */
static int notify_during_set_depth;         /* the launcher changed the depth itself while it was asking for the changes */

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
	colour_type[0] = 0;
	have_pict = 0;
	released = 0;
	begin_result = 0;
	memset(begun_title, 0, sizeof begun_title);
}

static int valid_utf8(const char *text)
{
	const unsigned char *p = (const unsigned char *)text;

	while (*p) {
		unsigned more = *p >= 0xF0 && *p < 0xF8 ? 3 : *p >= 0xE0 && *p < 0xF0 ? 2 : *p >= 0xC2 && *p < 0xE0 ? 1 : *p < 0x80 ? 0 : 4;

		if (more == 4)
			return 0;
		for (p++; more; more--, p++)
			if ((*p & 0xC0) != 0x80)
				return 0;
	}
	return 1;
}

static const void *f_string_create(const void *allocator, const char *text, uint32_t encoding)
{
	struct value *v;

	(void)allocator;
	/* CFStringCreateWithCString gives NULL for bytes that are not valid in the encoding asked for (UTF-8 here) */
	if (encoding == 0x08000100u && !valid_utf8(text))
		return NULL;
	v = calloc(1, sizeof *v);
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
	if (!strcmp(k->text, CLASSIC_KNOWN_PROGRAMS_KEY)) {
		struct value *v;

		if (!known_set)
			return NULL;
		v = malloc(sizeof *v);
		*v = known;
		return v;
	}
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
	if (type == 0x50494354u && index == 1 && have_pict)  /* 'PICT' */
		return &handle_pict;
	return type == 0x424E444Cu && index == 1 && have_bndl ? &handle_bndl : NULL;  /* 'BNDL' */
}

static uint32_t fourcc(const char *t)
{
	return (uint32_t)(uint8_t)t[0] << 24 | (uint32_t)(uint8_t)t[1] << 16 | (uint32_t)(uint8_t)t[2] << 8 | (uint8_t)t[3];
}

static int16_t f_count1_resources(uint32_t type)
{
	if (type == 0x50494354u)
		return have_pict ? 1 : 0;
	return colour_type[0] && type == fourcc(colour_type) ? 2 : 0;
}

static void f_release_resource(char **h)
{
	if (h == &handle_pict)
		released++;
}

static long f_handle_size(char **h)
{
	if (h == &handle_pict)
		return (long)sizeof pict;
	return h == &handle_bndl ? (long)sizeof bndl : 10;
}

/* ClassicKnownPrograms: a dictionary of up to four entries */
static void f_set_app_value(const void *key, const void *value, const void *domain)
{
	const struct value *k = key, *d = domain, *v = value;

	if (!strcmp(d->text, CLASSIC_SCREEN_DOMAIN) && !strcmp(k->text, CLASSIC_KNOWN_PROGRAMS_KEY) && v && v->kind == K_DICT) {
		known = *v;
		known_set = 1;
		known_writes++;
	}
	if (!strcmp(d->text, CLASSIC_SCREEN_DOMAIN) && !strncmp(k->text, CLASSIC_REMEMBERED_DEPTH_KEY, strlen(CLASSIC_REMEMBERED_DEPTH_KEY))
		&& v && v->kind == K_STRING) {
		snprintf(kept_key, sizeof kept_key, "%s", k->text);
		snprintf(kept_value, sizeof kept_value, "%s", v->text);
		kept_writes++;
	}
}

static void f_set_depth_notify(void (*notify)(int16_t depth)) { depth_notify = notify; }

static uint8_t f_app_synchronize(const void *domain) { (void)domain; synced++; return 1; }

static void *f_dictionary_create(const void *allocator, long capacity, const void *kc, const void *vc)
{
	struct value *v = calloc(1, sizeof *v);

	(void)allocator; (void)capacity; (void)kc; (void)vc;
	v->kind = K_DICT;
	return v;
}

static void *f_dictionary_copy(const void *allocator, long capacity, const void *dictionary)
{
	struct value *v = malloc(sizeof *v);

	(void)allocator; (void)capacity;
	*v = *(const struct value *)dictionary;
	return v;
}

static unsigned long f_dictionary_type(void) { return K_DICT; }

static const void *f_dictionary_value(const void *dictionary, const void *key)
{
	const struct value *d = dictionary, *k = key;
	static struct value found;
	int i;

	for (i = 0; i < d->count; i++) {
		if (!strcmp(d->keys[i], k->text)) {
			memset(&found, 0, sizeof found);
			found.kind = K_STRING;
			snprintf(found.text, sizeof found.text, "%s", d->names[i]);
			return &found;
		}
	}
	return NULL;
}

static void f_dictionary_set(void *dictionary, const void *key, const void *value)
{
	struct value *d = dictionary;
	const struct value *k = key, *v = value;
	int i;

	for (i = 0; i < d->count && strcmp(d->keys[i], k->text); i++)
		;
	if (i == 4)
		return;
	if (i == d->count)
		d->count++;
	snprintf(d->keys[i], sizeof d->keys[i], "%s", k->text);
	snprintf(d->names[i], sizeof d->names[i], "%s", v->text);
}

static uint8_t f_equal(const void *a, const void *b)
{
	const struct value *x = a, *y = b;

	return x->kind == y->kind && !strcmp(x->text, y->text);
}

static const char *known_name(const char *code)
{
	int i;

	for (i = 0; known_set && i < known.count; i++)
		if (!strcmp(known.keys[i], code))
			return known.names[i];
	return NULL;
}

static const int callbacks_dummy[2];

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
		notify_during_set_depth |= depth_notify != NULL;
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

static void f_set_control_look(int32_t look)
{
	look_calls++;
	look_set = look;
}

static void f_set_fonts(int32_t fonts, const char *names)
{
	fonts_calls++;
	fonts_set = fonts;
	snprintf(fonts_names, sizeof fonts_names, "%s", names ? names : "(none)");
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
		{ "_QDSetScreenDepthNotify", (void *)f_set_depth_notify }, { "_HIClassicSetControlLook", (void *)f_set_control_look },
		{ "_QDSetClassicFontFamilies", (void *)f_set_fonts },
		{ "Count1Resources", (void *)f_count1_resources }, { "ReleaseResource", (void *)f_release_resource },
		{ "CFPreferencesSetAppValue", (void *)f_set_app_value }, { "CFPreferencesAppSynchronize", (void *)f_app_synchronize },
		{ "CFDictionaryCreateMutable", (void *)f_dictionary_create }, { "CFDictionaryCreateMutableCopy", (void *)f_dictionary_copy },
		{ "CFDictionaryGetTypeID", (void *)f_dictionary_type }, { "CFDictionaryGetValue", (void *)f_dictionary_value },
		{ "CFDictionarySetValue", (void *)f_dictionary_set }, { "CFEqual", (void *)f_equal },
		{ "kCFTypeDictionaryKeyCallBacks", (void *)&callbacks_dummy[0] }, { "kCFTypeDictionaryValueCallBacks", (void *)&callbacks_dummy[1] },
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
static int carbon_app;    /* choose() as a PowerPC program that imports CarbonLib */
static int chosen_depth;  /* the depth choose() gave */
static char logged[1024]; /* what it wrote on the log */

static int choose(void)
{
	struct cfm_host host;
	FILE *log = tmpfile();
	size_t n = 0;
	int result;

	memset(&host, 0, sizeof host);
	host.find_routine = find;
	chosen_depth = -99;
	result = classic_screen_choose("/nonexistent/App", NULL, &host, "App", NULL, powerpc_app, carbon_app, 0, log, &chosen_depth);
	logged[0] = 0;
	if (log) {
		rewind(log);
		n = fread(logged, 1, sizeof logged - 1, log);
		logged[n] = 0;
		fclose(log);
	}
	return result;
}

/* The program changes the main screen's depth: QuickDraw tells whoever asked */
static void program_sets(int16_t depth)
{
	if (depth_notify)
		depth_notify(depth);
}

static void forget_writes(void)
{
	kept_key[0] = kept_value[0] = 0;
	kept_writes = 0;
}

/* choose() for an application with the creator TEST */
static int choose_test(void)
{
	memcpy(bndl, "TEST", 4);
	have_bndl = 1;
	return choose();
}

/* The look that a launch of the program with creator 'TEST' asks for with these settings (NULL: not set) */
static int look_with(const char *global, const char *app)
{
	reset();
	if (global)
		set_pref(CLASSIC_CONTROL_LOOK_KEY, K_STRING, 0, global);
	if (app)
		set_pref(CLASSIC_CONTROL_LOOK_KEY ".TEST", K_STRING, 0, app);
	look_calls = 0;
	look_set = -1;
	choose_test();
	return look_calls == 1 ? look_set : -1;
}

static void check_control_look(void)
{
	static const char *const names[] = { "auto", "classic", "modern" };
	int global, app, powerpc;

	CHECK("parse control look", classic_screen_parse_control_look("auto") == CLASSIC_LOOK_AUTOMATIC
		&& classic_screen_parse_control_look("classic") == CLASSIC_LOOK_CLASSIC
		&& classic_screen_parse_control_look("Modern") == CLASSIC_LOOK_MODERN && classic_screen_parse_control_look("") == -1
		&& classic_screen_parse_control_look("platinum") == -1 && classic_screen_parse_control_look(NULL) == -1);
	for (powerpc = 0; powerpc < 2; powerpc++) {
		powerpc_app = powerpc;
		CHECK("control look: no setting is Automatic", look_with(NULL, NULL) == CLASSIC_LOOK_AUTOMATIC);
		for (global = 0; global < 3; global++) {
			CHECK("control look: the setting for every program", look_with(names[global], NULL) == global);
			CHECK("control look: an invalid setting of the program is ignored", look_with(names[global], "other") == global);
			for (app = 0; app < 3; app++)
				CHECK("control look: the program's own setting wins", look_with(names[global], names[app]) == app);
		}
		CHECK("control look: an invalid setting is Automatic", look_with("other", NULL) == CLASSIC_LOOK_AUTOMATIC);
	}
	powerpc_app = 0;
	/* the last check: the request holds for the rest of the process */
	classic_screen_require_classic_controls();
	CHECK("control look: a launcher that asks for Classic wins over the settings", look_with("modern", "modern") == CLASSIC_LOOK_CLASSIC
		&& look_with(NULL, "auto") == CLASSIC_LOOK_CLASSIC);
}

/* The fonts that a launch of the program with creator 'TEST' asks for with these settings (NULL: not set); the names are in fonts_names */
static int fonts_with(const char *global, const char *app, const char *global_names, const char *app_names)
{
	reset();
	if (global)
		set_pref(CLASSIC_FONTS_KEY, K_STRING, 0, global);
	if (app)
		set_pref(CLASSIC_FONTS_KEY ".TEST", K_STRING, 0, app);
	if (global_names)
		set_pref(CLASSIC_FONT_NAMES_KEY, K_STRING, 0, global_names);
	if (app_names)
		set_pref(CLASSIC_FONT_NAMES_KEY ".TEST", K_STRING, 0, app_names);
	fonts_calls = 0;
	choose_test();
	return fonts_calls == 1 ? fonts_set : -1;
}

static void check_fonts(void)
{
	int powerpc;

	CHECK("parse fonts", classic_screen_parse_fonts("all") == CLASSIC_FONTS_ALL && classic_screen_parse_fonts("Classic") == CLASSIC_FONTS_CLASSIC
		&& classic_screen_parse_fonts("some") == 0 && classic_screen_parse_fonts("") == 0 && classic_screen_parse_fonts(NULL) == 0);
	for (powerpc = 0; powerpc < 2; powerpc++) {
		powerpc_app = powerpc;
		CHECK("fonts: no setting is all of them", fonts_with(NULL, NULL, NULL, NULL) == CLASSIC_FONTS_ALL);
		CHECK("fonts: the setting for every program", fonts_with("classic", NULL, NULL, NULL) == CLASSIC_FONTS_CLASSIC
			&& !strcmp(fonts_names, "(none)"));
		CHECK("fonts: the program's own setting wins", fonts_with("classic", "all", NULL, NULL) == CLASSIC_FONTS_ALL
			&& fonts_with("all", "classic", NULL, NULL) == CLASSIC_FONTS_CLASSIC);
		CHECK("fonts: an invalid setting is ignored", fonts_with("classic", "few", NULL, NULL) == CLASSIC_FONTS_CLASSIC
			&& fonts_with("few", NULL, NULL, NULL) == CLASSIC_FONTS_ALL);
		CHECK("fonts: the names for every program", fonts_with("classic", NULL, "Times, Geneva", NULL) == CLASSIC_FONTS_CLASSIC
			&& !strcmp(fonts_names, "Times, Geneva"));
		CHECK("fonts: the program's own names win", fonts_with("classic", NULL, "Times, Geneva", "Monaco") == CLASSIC_FONTS_CLASSIC
			&& !strcmp(fonts_names, "Monaco"));
		CHECK("fonts: names alone hide nothing", fonts_with(NULL, NULL, "Times", "Monaco") == CLASSIC_FONTS_ALL && !strcmp(fonts_names, "(none)"));
	}
	powerpc_app = 0;
}

static int one_line(void)
{
	char *nl = strchr(logged, '\n');

	return nl != NULL && nl[1] == 0;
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
	handle_pict = (char *)pict;

	/* the rule */
	CHECK("no SIZE resource: the classic screen", classic_screen_wanted(CLASSIC_SETTING_UNSET, CLASSIC_SETTING_UNSET, 0, 0, 0));
	CHECK("a SIZE without acceptSuspendResumeEvents: the classic screen",
		classic_screen_wanted(CLASSIC_SETTING_UNSET, CLASSIC_SETTING_UNSET, 0, 1, 0xBFFF));
	CHECK("a SIZE with acceptSuspendResumeEvents: the windows of the window system",
		!classic_screen_wanted(CLASSIC_SETTING_UNSET, CLASSIC_SETTING_UNSET, 0, 1, 0x4000));
	CHECK("the global setting turns it off", !classic_screen_wanted(CLASSIC_SETTING_UNSET, CLASSIC_SETTING_OFF, 0, 0, 0));
	CHECK("the global setting turns it on", classic_screen_wanted(CLASSIC_SETTING_UNSET, CLASSIC_SETTING_ON, 0, 1, 0x4000));
	CHECK("the application's setting beats the global one (on)", classic_screen_wanted(CLASSIC_SETTING_ON, CLASSIC_SETTING_OFF, 0, 1, 0x4000));
	CHECK("the application's setting beats the global one (off)", !classic_screen_wanted(CLASSIC_SETTING_OFF, CLASSIC_SETTING_ON, 0, 0, 0));
	CHECK("a desk accessory's file without a SIZE resource: windows",
		!classic_screen_wanted(CLASSIC_SETTING_UNSET, CLASSIC_SETTING_UNSET, 1, 0, 0));
	CHECK("a desk accessory's file whatever its SIZE says: windows",
		!classic_screen_wanted(CLASSIC_SETTING_UNSET, CLASSIC_SETTING_UNSET, 1, 1, 0));
	CHECK("the global setting turns it on for a desk accessory",
		classic_screen_wanted(CLASSIC_SETTING_UNSET, CLASSIC_SETTING_ON, 1, 0, 0));
	CHECK("the creator's setting turns it on for a desk accessory",
		classic_screen_wanted(CLASSIC_SETTING_ON, CLASSIC_SETTING_OFF, 1, 0, 0));
	CHECK("the creator's setting turns it off for a desk accessory",
		!classic_screen_wanted(CLASSIC_SETTING_OFF, CLASSIC_SETTING_ON, 1, 0, 0));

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
	reset();
	size_resource(size_0, &have_size_0, 0x4000);
	CHECK("a PowerPC application's windows: a 640x480 screen", choose() == 0 && sized == 1 && sized_width == 640 && sized_height == 480);
	reset();
	size_resource(size_0, &have_size_0, 0x4000);
	carbon_app = 1;
	CHECK("a carbon program's windows: the display's own size", choose() == 0 && sized == 0);
	reset();
	size_resource(size_0, &have_size_0, 0x4000);
	set_pref(CLASSIC_SCREEN_SIZE_KEY, K_STRING, 0, "800x600");
	CHECK("a carbon program's windows: ClassicScreenSize wins", choose() == 0 && sized == 1 && sized_width == 800 && sized_height == 600);
	carbon_app = 0;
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
	CHECK("pick: the application's size first", classic_screen_pick_size("640x480", "800x600", 0, 0, 0, 0, &w, &h) == 1 && w == 640 && h == 480);
	CHECK("pick: then the global one", classic_screen_pick_size(NULL, "800x600", 0, 0, 0, 0, &w, &h) == 1 && w == 800 && h == 600);
	CHECK("pick: an invalid one is passed over", classic_screen_pick_size("1x1", "800x600", 1, 0, 0, 0, &w, &h) == 1 && w == 800 && h == 600);
	CHECK("pick: display", classic_screen_pick_size("display", "800x600", 1, 0, 0, 0, &w, &h) == 1 && w == 0 && h == 0);
	CHECK("pick: the windowed default", classic_screen_pick_size(NULL, NULL, 0, 0, 0, 0, &w, &h) == 0 && w == 640 && h == 480);
	CHECK("pick: the classic screen default", classic_screen_pick_size(NULL, NULL, 1, 0, 0, 0, &w, &h) == 0 && w == 512 && h == 342);
	CHECK("pick: the classic screen default of a PowerPC application", classic_screen_pick_size(NULL, NULL, 1, 1, 0, 0, &w, &h) == 0 && w == 640 && h == 480);
	CHECK("pick: a setting still wins for a PowerPC application", classic_screen_pick_size("800x600", NULL, 1, 1, 0, 0, &w, &h) == 1 && w == 800 && h == 600);
	CHECK("pick: the classic screen default of a colour-era 68K application", classic_screen_pick_size(NULL, NULL, 1, 0, 1, 0, &w, &h) == 0 && w == 640 && h == 480);
	CHECK("pick: a setting wins over colour-era", classic_screen_pick_size(NULL, "800x600", 1, 0, 1, 0, &w, &h) == 1 && w == 800 && h == 600);
	CHECK("pick: auto for the application stops the lookup", classic_screen_pick_size("auto", "800x600", 1, 0, 0, 0, &w, &h) == 0 && w == 512 && h == 342);
	CHECK("pick: the windows of a carbon program get the display", classic_screen_pick_size(NULL, NULL, 0, 1, 0, 1, &w, &h) == 0 && w == 0 && h == 0);
	CHECK("pick: a setting wins for a carbon program", classic_screen_pick_size(NULL, "800x600", 0, 1, 0, 1, &w, &h) == 1 && w == 800 && h == 600);
	CHECK("pick: the classic screen of a carbon program keeps its default", classic_screen_pick_size(NULL, NULL, 1, 1, 0, 1, &w, &h) == 0 && w == 640 && h == 480);
	CHECK("colour era: depths 4 and more", !classic_screen_colour_era_depth(1) && !classic_screen_colour_era_depth(2) && classic_screen_colour_era_depth(4)
		&& classic_screen_colour_era_depth(8) && classic_screen_colour_era_depth(32));
	/* the depth of a 68K application: the setting, else Automatic; InitGraf sets it, so the launch does not call SetDepth */
	reset();
	CHECK("Automatic, no colour resource: 1 bit", choose() == 1 && chosen_depth == 1 && depth_calls == 0);
	CHECK("Automatic says so in one line on the log", one_line()
		&& !strcmp(logged, "classic: \"App\" (no creator code) gets a 512x342 black-and-white screen because it has no colour resources; "
			"choose another depth or size for all classic programs in System Settings > Darling > Classic.\n"));
	reset();
	size_resource(size_0, &have_size_0, 0x0080);
	CHECK("Automatic, a SIZE resource, no colour resource: 1 bit (a SIZE resource is no colour evidence)", choose() == 1 && chosen_depth == 1 && depth_calls == 0);
	CHECK("the line does not name the SIZE resource", one_line() && strstr(logged, "512x342 black-and-white screen because it has no colour resources;") != NULL
		&& strstr(logged, "SIZE") == NULL);
	CHECK("Automatic, a SIZE resource, no colour resource: a 512x342 screen", begun_width == 512 && begun_height == 342);
	reset();
	size_resource(size_0, &have_size_0, 0x0080);
	strcpy(colour_type, "icl8");
	CHECK("Automatic, a SIZE resource and a colour resource: 8 bits, 640x480", choose() == 1 && chosen_depth == 8 && begun_width == 640 && begun_height == 480);
	reset();
	strcpy(colour_type, "ppat");
	CHECK("Automatic, a ppat, no SIZE: 8 bits", choose() == 1 && chosen_depth == 8 && begun_width == 640 && begun_height == 480);
	CHECK("the line names the colour resources", one_line() && strstr(logged, "because it has colour resources (ppat)") != NULL);
	{
		static const char *const types[] = { "cicn", "clut", "pltt", "crsr", "icl4", "icl8", "ics4", "ics8", "wctb", "cctb", "dctb",
			"actb", "mctb", "ictb", "fctb" };
		unsigned i, eight = 0;

		for (i = 0; i < sizeof types / sizeof types[0]; i++) {
			reset();
			strcpy(colour_type, types[i]);
			eight += choose() == 1 && chosen_depth == 8;
		}
		CHECK("each colour resource type gives 8 bits", eight == sizeof types / sizeof types[0]);
	}
	reset();
	strcpy(colour_type, "ICN#");
	CHECK("a black-and-white icon is no colour evidence", choose() == 1 && chosen_depth == 1);
	reset();
	memset(pict, 0, sizeof pict);
	pict[10] = 0x00; pict[11] = 0x11; pict[12] = 0x02; pict[13] = 0xFF;
	have_pict = 1;
	CHECK("Automatic, a version 2 PICT, no SIZE: 8 bits", choose() == 1 && chosen_depth == 8 && released == 1);
	CHECK("the line names the version 2 PICT", one_line() && strstr(logged, "(version 2 PICT)") != NULL);
	reset();
	memset(pict, 0, sizeof pict);
	pict[10] = 0x11; pict[11] = 0x01;
	have_pict = 1;
	CHECK("Automatic, a version 1 PICT, no SIZE: 1 bit", choose() == 1 && chosen_depth == 1 && released == 1);
	reset();
	CHECK("the line names the creator", choose_test() == 1 && strstr(logged, "(creator 'TEST') gets a 512x342 black-and-white screen") != NULL
		&& strstr(logged, "choose another depth or size for it in System Settings") != NULL);
	{
		static const int depths[] = { 1, 2, 4, 8, 16, 32 };
		unsigned i, number = 0, text = 0;
		char spec[8];

		for (i = 0; i < sizeof depths / sizeof depths[0]; i++) {
			reset();
			set_pref(CLASSIC_SCREEN_DEPTH_KEY, K_NUMBER, depths[i], NULL);
			number += choose() == 1 && chosen_depth == depths[i] && depth_calls == 0 && (depths[i] == 1 ? logged[0] == 0 : one_line());
			reset();
			snprintf(spec, sizeof spec, "%d", depths[i]);
			set_pref(CLASSIC_SCREEN_DEPTH_KEY, K_STRING, 0, spec);
			text += choose() == 1 && chosen_depth == depths[i] && (depths[i] == 1 ? logged[0] == 0 : one_line());
		}
		CHECK("ClassicScreenDepth 1, 2, 4, 8, 16, 32 (numbers): that depth, a line when it is not Automatic's", number == 6);
		CHECK("ClassicScreenDepth \"1\" ... \"32\" (strings): that depth, a line when it is not Automatic's", text == 6);
	}
	reset();
	strcpy(colour_type, "clut");
	set_pref(CLASSIC_SCREEN_DEPTH_KEY, K_NUMBER, 1, NULL);
	CHECK("ClassicScreenDepth 1 beats colour resources, and keeps 512x342", choose() == 1 && chosen_depth == 1
		&& strstr(logged, "(Automatic would give 256-colour)") != NULL
		&& begun_width == 512 && begun_height == 342);
	reset();
	set_pref(CLASSIC_SCREEN_DEPTH_KEY, K_NUMBER, 4, NULL);
	CHECK("an explicit depth of 4 gives 640x480", choose() == 1 && chosen_depth == 4 && begun_width == 640 && begun_height == 480);
	reset();
	set_pref(CLASSIC_SCREEN_DEPTH_KEY, K_NUMBER, 2, NULL);
	CHECK("an explicit depth of 2 keeps 512x342", choose() == 1 && chosen_depth == 2 && begun_width == 512 && begun_height == 342);
	reset();
	strcpy(colour_type, "clut");
	set_pref(CLASSIC_SCREEN_SIZE_KEY, K_STRING, 0, "512x342");
	CHECK("ClassicScreenSize 512x342 beats a colour-era program", choose() == 1 && chosen_depth == 8 && begun_width == 512 && begun_height == 342
		&& strstr(logged, "512x342 (as set) 256-colour") != NULL);
	reset();
	strcpy(colour_type, "clut");
	memcpy(bndl, "TEST", 4);
	have_bndl = 1;
	set_pref(CLASSIC_SCREEN_SIZE_KEY, K_STRING, 0, "800x600");
	set_pref("ClassicScreenSize.TEST", K_STRING, 0, "auto");
	CHECK("ClassicScreenSize.<creator> auto beats ClassicScreenSize: Automatic's 640x480", choose() == 1 && begun_width == 640 && begun_height == 480);
	have_bndl = 0;
	reset();
	set_pref(CLASSIC_SCREEN_DEPTH_KEY, K_NUMBER, 24, NULL);
	CHECK("a depth that is not one is Automatic", choose() == 1 && chosen_depth == 1 && one_line());
	reset();
	set_pref(CLASSIC_SCREEN_DEPTH_KEY, K_STRING, 0, "auto");
	CHECK("ClassicScreenDepth auto is Automatic", choose() == 1 && chosen_depth == 1 && one_line());
	reset();
	set_pref(CLASSIC_SCREEN_DEPTH_KEY, K_NUMBER, 8, NULL);
	set_pref("ClassicScreenDepth.TEST", K_NUMBER, 16, NULL);
	CHECK("ClassicScreenDepth.<creator> beats ClassicScreenDepth", choose_test() == 1 && chosen_depth == 16
		&& strstr(logged, "the setting ClassicScreenDepth.TEST for this program") != NULL);
	reset();
	strcpy(colour_type, "icl8");
	set_pref("ClassicScreenDepth.TEST", K_NUMBER, 4, NULL);
	CHECK("ClassicScreenDepth.<creator> beats Automatic", choose_test() == 1 && chosen_depth == 4 && one_line());
	reset();
	set_pref(CLASSIC_SCREEN_DEPTH_KEY, K_NUMBER, 32, NULL);
	set_pref("ClassicScreenDepth.TEST", K_STRING, 0, "auto");
	CHECK("ClassicScreenDepth.<creator> auto beats ClassicScreenDepth", choose_test() == 1 && chosen_depth == 1 && one_line());
	reset();
	set_pref(CLASSIC_SCREEN_DEPTH_KEY, K_NUMBER, 2, NULL);
	set_pref("ClassicScreenDepth.TEST", K_NUMBER, 3, NULL);
	CHECK("an invalid ClassicScreenDepth.<creator> is passed over", choose_test() == 1 && chosen_depth == 2);
	reset();
	set_pref("ClassicScreenDepth.OTHR", K_NUMBER, 16, NULL);
	CHECK("another application's depth does not count", choose_test() == 1 && chosen_depth == 1);
	reset();
	size_resource(size_0, &have_size_0, 0x4000);
	set_pref(CLASSIC_SCREEN_DEPTH_KEY, K_STRING, 0, "16");
	CHECK("the depth with windows of the window system", choose() == 0 && chosen_depth == 16 && depth_calls == 0);
	/* a PowerPC application: the setting is set at launch, Automatic keeps the display's depth and says nothing */
	powerpc_app = 1;
	reset();
	CHECK("PowerPC, no setting: SetDepth is not called", choose() == 1 && chosen_depth == 0 && depth_calls == 0 && logged[0] == 0);
	reset();
	strcpy(colour_type, "clut");
	CHECK("PowerPC, colour resources: still the display's depth", choose() == 1 && chosen_depth == 0 && depth_calls == 0);
	reset();
	set_pref(CLASSIC_SCREEN_DEPTH_KEY, K_NUMBER, 16, NULL);
	CHECK("PowerPC, ClassicScreenDepth 16 on the classic screen", choose() == 1 && depth_calls == 1 && depth_set == 16 && chosen_depth == 16);
	reset();
	size_resource(size_0, &have_size_0, 0x4000);
	set_pref(CLASSIC_SCREEN_DEPTH_KEY, K_STRING, 0, "8");
	CHECK("PowerPC, ClassicScreenDepth \"8\" with windows of the window system", choose() == 0 && depth_calls == 1 && depth_set == 8);
	reset();
	set_pref(CLASSIC_SCREEN_DEPTH_KEY, K_NUMBER, 4, NULL);
	CHECK("PowerPC, ClassicScreenDepth 4", choose() == 1 && depth_calls == 1 && depth_set == 4);
	reset();
	set_pref(CLASSIC_SCREEN_DEPTH_KEY, K_NUMBER, 8, NULL);
	set_pref("ClassicScreenDepth.TEST", K_STRING, 0, "auto");
	CHECK("PowerPC, ClassicScreenDepth.<creator> auto keeps the display's depth", choose_test() == 1 && depth_calls == 0);
	powerpc_app = 0;
	have_bndl = 0;

	/* the remembered depth: after the settings, before Automatic's rule */
	reset();
	set_pref("ClassicRememberedDepth.TEST", K_STRING, 0, "8");
	CHECK("a remembered depth beats Automatic's rule, and the size stays that rule's", choose_test() == 1 && chosen_depth == 8 && begun_width == 512
		&& begun_height == 342);
	CHECK("the line says that the depth is a remembered one", !strcmp(logged, "classic: \"App\" (creator 'TEST') gets a 512x342 256-colour screen because "
		"it switched to that depth when it ran before; forget that depth or choose another for it in System Settings > Darling > Classic.\n"));
	reset();
	strcpy(colour_type, "clut");
	set_pref("ClassicRememberedDepth.TEST", K_NUMBER, 1, NULL);
	CHECK("a remembered depth of 1 of a colour program: 640x480 still", choose_test() == 1 && chosen_depth == 1 && begun_width == 640
		&& strstr(logged, "640x480 black-and-white screen because it switched") != NULL);
	reset();
	set_pref(CLASSIC_SCREEN_DEPTH_KEY, K_NUMBER, 16, NULL);
	set_pref("ClassicRememberedDepth.TEST", K_STRING, 0, "8");
	CHECK("ClassicScreenDepth beats a remembered depth", choose_test() == 1 && chosen_depth == 16 && begun_width == 640);
	CHECK("the line names the setting of every program and what Automatic would give", one_line()
		&& !strcmp(logged, "classic: \"App\" (creator 'TEST') gets a 640x480 thousands-of-colours screen because the setting ClassicScreenDepth for "
			"every program says so (Automatic would give 256-colour); choose another depth or size for it in System Settings > Darling > Classic.\n"));
	reset();
	set_pref(CLASSIC_SCREEN_DEPTH_KEY, K_NUMBER, 8, NULL);
	set_pref("ClassicRememberedDepth.TEST", K_STRING, 0, "8");
	CHECK("a setting of the depth Automatic would give: no line", choose_test() == 1 && chosen_depth == 8 && logged[0] == 0);
	reset();
	set_pref("ClassicScreenDepth.TEST", K_STRING, 0, "2");
	set_pref("ClassicRememberedDepth.TEST", K_STRING, 0, "8");
	CHECK("ClassicScreenDepth.<creator> beats a remembered depth", choose_test() == 1 && chosen_depth == 2);
	CHECK("the line names the setting of the program", one_line()
		&& strstr(logged, "because the setting ClassicScreenDepth.TEST for this program says so (Automatic would give 256-colour);") != NULL);
	reset();
	set_pref(CLASSIC_SCREEN_DEPTH_KEY, K_NUMBER, 16, NULL);
	set_pref("ClassicScreenDepth.TEST", K_STRING, 0, "auto");
	set_pref("ClassicRememberedDepth.TEST", K_STRING, 0, "4");
	CHECK("ClassicScreenDepth.<creator> auto: the remembered depth, not ClassicScreenDepth", choose_test() == 1 && chosen_depth == 4 && one_line()
		&& strstr(logged, "16-colour screen because it switched") != NULL);
	reset();
	set_pref("ClassicRememberedDepth.TEST", K_STRING, 0, "24");
	CHECK("a remembered depth that is not one is passed over", choose_test() == 1 && chosen_depth == 1 && strstr(logged, "switched") == NULL);
	reset();
	set_pref("ClassicRememberedDepth.TEST", K_STRING, 0, "auto");
	CHECK("so is \"auto\"", choose_test() == 1 && chosen_depth == 1);
	reset();
	set_pref("ClassicRememberedDepth.OTHR", K_STRING, 0, "8");
	CHECK("another application's remembered depth does not count", choose_test() == 1 && chosen_depth == 1);
	reset();
	set_pref("ClassicRememberedDepth.????", K_STRING, 0, "8");
	memcpy(bndl, "????", 4);
	have_bndl = 1;
	CHECK("no remembered depth for the creator ????", choose() == 1 && chosen_depth == 1);
	powerpc_app = 1;
	reset();
	set_pref("ClassicRememberedDepth.TEST", K_STRING, 0, "8");
	notify_during_set_depth = 0;
	CHECK("PowerPC: a remembered depth is set at launch, with the line", choose_test() == 1 && depth_calls == 1 && depth_set == 8 && chosen_depth == 8
		&& strstr(logged, "it switched to that depth when it ran before") != NULL);
	CHECK("the launcher's own SetDepth is not the program's", !notify_during_set_depth && depth_notify != NULL);
	reset();
	set_pref(CLASSIC_SCREEN_DEPTH_KEY, K_NUMBER, 16, NULL);
	set_pref("ClassicRememberedDepth.TEST", K_STRING, 0, "8");
	CHECK("PowerPC: ClassicScreenDepth beats it", choose_test() == 1 && depth_calls == 1 && depth_set == 16
		&& strstr(logged, "(Automatic would give 256-colour)") != NULL);
	/* what is remembered: the program was launched at the display's 32 bits */
	reset();
	choose_test();
	forget_writes();
	program_sets(8);
	CHECK("PowerPC: the depth it switches to is written at once", kept_writes == 1 && !strcmp(kept_key, "ClassicRememberedDepth.TEST") && !strcmp(kept_value, "8"));
	program_sets(32);
	CHECK("PowerPC: the way back to the display's depth does not replace it", kept_writes == 1);
	powerpc_app = 0;
	reset();
	choose_test();
	forget_writes();
	program_sets(1);
	CHECK("a 68K program launched at 1 bit: InitGraf's 1 bit is not remembered", kept_writes == 0);
	program_sets(4);
	program_sets(8);
	program_sets(1);
	CHECK("of several depths the last one that is not the launch's is remembered", kept_writes == 2 && !strcmp(kept_value, "8"));
	program_sets(24);
	CHECK("a depth that is not one is not remembered", kept_writes == 2);
	reset();
	set_pref("ClassicRememberedDepth.TEST", K_STRING, 0, "8");
	choose_test();
	forget_writes();
	program_sets(8);
	CHECK("a program at its remembered depth: nothing to write", kept_writes == 0);
	program_sets(1);
	CHECK("a program at its remembered depth that goes to the original one: that one is remembered", kept_writes == 1 && !strcmp(kept_value, "1"));
	reset();
	set_pref("ClassicScreenDepth.TEST", K_STRING, 0, "2");
	choose_test();
	forget_writes();
	program_sets(8);
	CHECK("a setting of the user is not written over", kept_writes == 1 && !strcmp(kept_key, "ClassicRememberedDepth.TEST"));
	reset();
	forget_writes();
	choose();
	program_sets(8);
	memcpy(bndl, "????", 4);
	have_bndl = 1;
	choose();
	program_sets(8);
	memcpy(bndl, "    ", 4);
	choose();
	program_sets(8);
	CHECK("no creator code, ???? and blanks: nothing is remembered", kept_writes == 0 && depth_notify == NULL);
	CHECK("the save rule", classic_screen_keeps_depth(1, 8) && classic_screen_keeps_depth(8, 1) && !classic_screen_keeps_depth(8, 8)
		&& !classic_screen_keeps_depth(1, 0) && !classic_screen_keeps_depth(1, 24));
	have_bndl = 0;
	/* the decision helpers of the depth */
	CHECK("parse depth", classic_screen_parse_depth("8") == 8 && classic_screen_parse_depth("2") == 2
		&& classic_screen_parse_depth("auto") == CLASSIC_DEPTH_AUTOMATIC && classic_screen_parse_depth("") == CLASSIC_DEPTH_AUTOMATIC
		&& classic_screen_parse_depth("24") == 0 && classic_screen_parse_depth("8x") == 0 && classic_screen_parse_depth(NULL) == 0);
	CHECK("auto depth", classic_screen_auto_depth(0) == 1 && classic_screen_auto_depth(1) == 8);

	/* the list of the programs started */
	known_set = known_writes = synced = 0;
	reset();
	choose_test();
	CHECK("the program is recorded by its creator code", known_writes == 1 && synced == 1 && known_name("TEST") != NULL
		&& !strcmp(known_name("TEST"), "App"));
	reset();
	choose_test();
	CHECK("a program recorded already is not written again", known_writes == 1);
	reset();
	memcpy(bndl, "OTHR", 4);
	have_bndl = 1;
	choose();
	CHECK("a second program joins the first", known_writes == 2 && known_name("TEST") != NULL && known_name("OTHR") != NULL);
	reset();
	choose();
	CHECK("a program with no creator code is not recorded", known_writes == 2);
	/* a program whose file name has a character that is more than one byte in UTF-8 (the trademark sign): the launcher's own name for
	   a 68K program is in Mac OS Roman, where it is one byte that is no UTF-8, and the program is still recorded under the file's name */
	{
		struct cfm_host host;

		reset();
		memcpy(bndl, "INDY", 4);
		have_bndl = 1;
		memset(&host, 0, sizeof host);
		host.find_routine = find;
		classic_screen_choose("/games/Indy 3/Indy\xE2\x84\xA2", NULL, &host, "Indy\xAA", NULL, 0, 0, 0, NULL, NULL);
		CHECK("a program with a trademark sign in its name is recorded under the file's name",
			known_writes == 3 && known_name("INDY") != NULL && !strcmp(known_name("INDY"), "Indy\xE2\x84\xA2"));
		reset();
		memcpy(bndl, "INDY", 4);
		have_bndl = 1;
		classic_screen_choose("", NULL, &host, "Odd\xAA", NULL, 0, 0, 0, NULL, NULL);
		CHECK("a program with no path is recorded under the name it was given",
			known_writes == 4 && known_name("INDY") != NULL && !strcmp(known_name("INDY"), "Odd\xAA"));
	}
	CHECK("pick scale: the application's first", classic_screen_pick_scale(1, 4) == 1);
	CHECK("pick scale: then the global one", classic_screen_pick_scale(0, 4) == 4);
	CHECK("pick scale: the default", classic_screen_pick_scale(0, 0) == 2 && classic_screen_pick_scale(5, -1) == 2);

	/* low memory: the menu bar height and the desk pattern of the classic screen */
	reset();
	memset(lowmem, 0, sizeof lowmem);
	CHECK("started with low memory", classic_screen_choose("/nonexistent/App", NULL, &host, "App", lowmem, 0, 0, 0, NULL, NULL) == 1);
	CHECK("MBarHeight is 20", classic_get16(lowmem + 0xBAA) == 20);
	CHECK("DeskPattern is gray", lowmem[0xA3C] == 0xAA && lowmem[0xA3D] == 0x55);

	/* a host without the routines */
	memset(&host, 0, sizeof host);
	{
		int depth = 5;

		CHECK("no routines: nothing", classic_screen_choose("/x", NULL, &host, "App", NULL, 0, 0, 0, NULL, &depth) == 0 && depth == 0);
	}

	check_fonts();
	check_control_look();

	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
