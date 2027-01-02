/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The choice of the classic screen (classic_screen.h). The defaults are read with CoreFoundation's preferences and the resources
   with the Resource Manager, both found through the host (the launcher links no framework). */
#include "classic_screen.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#ifdef __APPLE__
#include <sys/xattr.h>
#endif

#include "classic_be.h"
#include "classic_internal.h"

#define FOURCC(a, b, c, d) ((uint32_t)(a) << 24 | (uint32_t)(b) << 16 | (uint32_t)(c) << 8 | (uint32_t)(d))
#define MACBINARY_HEADER 128u
#define MACBINARY_CREATOR 69u        /* the file's creator in the MacBinary header (after the 4 bytes of its type at 65) */
#define FINDER_INFO_CREATOR 4u       /* the creator in the 32 bytes of Finder information (FileInfo: fdType, fdCreator, ...) */
#define CLASSIC_MBAR_HEIGHT 20       /* Inside Macintosh volume I, Menu Manager: the menu bar is 20 pixels high */
#define CF_UTF8 0x08000100u          /* kCFStringEncodingUTF8 */
#define CF_MAC_ROMAN 0u              /* kCFStringEncodingMacRoman */
#define CF_NUMBER_INT 9              /* kCFNumberIntType */

int classic_screen_wanted(enum classic_setting app, enum classic_setting global, int desk, int has_size, uint16_t size_flags)
{
	if (app != CLASSIC_SETTING_UNSET)
		return app == CLASSIC_SETTING_ON;
	if (global != CLASSIC_SETTING_UNSET)
		return global == CLASSIC_SETTING_ON;
	if (desk)  /* a desk accessory shares the screen with whatever else runs */
		return 0;
	return !has_size || !(size_flags & CLASSIC_SIZE_ACCEPT_SUSPEND_RESUME);
}

int classic_screen_parse_size(const char *spec, int *width, int *height)
{
	char *end;
	long w, h;

	if (!spec)
		return 0;
	if (!strcmp(spec, "display")) {
		*width = *height = 0;
		return 1;
	}
	w = strtol(spec, &end, 10);
	if (end == spec || (*end != 'x' && *end != 'X'))
		return 0;
	spec = end + 1;
	h = strtol(spec, &end, 10);
	if (end == spec || *end || w < 512 || h < 342 || w > 32767 || h > 32767)
		return 0;
	*width = (int)w;
	*height = (int)h;
	return 1;
}

/* A size setting that asks for Automatic: "auto" or an empty string */
static int size_is_auto(const char *spec)
{
	return spec && (!spec[0] || !strcmp(spec, "auto") || !strcmp(spec, "Auto") || !strcmp(spec, "AUTO"));
}

int classic_screen_colour_era_depth(int depth)
{
	return depth >= 4;
}

int classic_screen_pick_size(const char *app, const char *global, int classic_screen, int powerpc, int colour_era, int carbon, int *width,
	int *height)
{
	int w, h;

	/* "auto" for an application stops the lookup, as it does for the depth: the global size does not apply to it */
	if (classic_screen_parse_size(app, &w, &h) || (!size_is_auto(app) && classic_screen_parse_size(global, &w, &h))) {
		*width = w;
		*height = h;
		return 1;
	}
	/* a carbon program was written for Mac OS X as well, whose windows sit on the display itself: its windows get the display's
	   size (GUESS S3) */
	if (carbon && !classic_screen) {
		*width = *height = 0;
		return 0;
	}
	/* the screen of the first Macs is the default of the classic screen of a 68K application from before colour; a 68K application of
	   the time of colour and a PowerPC application were written for Macs whose screens were at least the 13-inch colour Mac's (GUESS S2) */
	*width = classic_screen && !powerpc && !colour_era ? CLASSIC_SCREEN_WIDTH : CLASSIC_WINDOWED_WIDTH;
	*height = classic_screen && !powerpc && !colour_era ? CLASSIC_SCREEN_HEIGHT : CLASSIC_WINDOWED_HEIGHT;
	return 0;
}

int classic_screen_pick_scale(int app, int global)
{
	if (app >= 1 && app <= CLASSIC_SCREEN_MAX_SCALE)
		return app;
	if (global >= 1 && global <= CLASSIC_SCREEN_MAX_SCALE)
		return global;
	return CLASSIC_SCREEN_SCALE;
}

/* The CoreFoundation and Resource Manager routines this file uses */
struct routines {
	const void *(*string_create)(const void *allocator, const char *text, uint32_t encoding);
	const void *(*copy_app_value)(const void *key, const void *domain);
	unsigned long (*type_id)(const void *value);
	unsigned long (*boolean_type)(void);
	uint8_t (*boolean_value)(const void *value);
	unsigned long (*number_type)(void);
	uint8_t (*number_value)(const void *number, long type, void *out);
	unsigned long (*string_type)(void);
	uint8_t (*string_text)(const void *string, char *buffer, long size, uint32_t encoding);
	void (*release)(const void *value);
	char **(*get1_resource)(uint32_t type, int16_t id);
	char **(*get1_ind_resource)(uint32_t type, int16_t index);
	int16_t (*count1_resources)(uint32_t type);
	void (*release_resource)(char **handle);
	long (*handle_size)(char **handle);
	int32_t (*screen_begin)(int16_t width, int16_t height, int16_t scale, const char *title, const void *desk_pattern, uint8_t apple_event_aware);
	int32_t (*display_size)(int16_t width, int16_t height);
	void **(*main_device)(void);
	int16_t (*set_depth)(void **device, int16_t depth, int16_t which_flags, int16_t flags);
};

static int bind(struct routines *r, const struct cfm_host *host)
{
#define FIND(field, name) ((r->field = (__typeof__(r->field))host->find_routine(host->ctx, name)) != NULL)
	memset(r, 0, sizeof *r);
	return host->find_routine && FIND(string_create, "CFStringCreateWithCString") && FIND(copy_app_value, "CFPreferencesCopyAppValue")
		&& FIND(type_id, "CFGetTypeID") && FIND(boolean_type, "CFBooleanGetTypeID") && FIND(boolean_value, "CFBooleanGetValue")
		&& FIND(number_type, "CFNumberGetTypeID") && FIND(number_value, "CFNumberGetValue") && FIND(string_type, "CFStringGetTypeID")
		&& FIND(string_text, "CFStringGetCString") && FIND(release, "CFRelease") && FIND(get1_resource, "Get1Resource")
		&& FIND(get1_ind_resource, "Get1IndResource") && FIND(count1_resources, "Count1Resources")
		&& FIND(release_resource, "ReleaseResource") && FIND(handle_size, "GetHandleSize")
		&& FIND(screen_begin, "_HIClassicScreenBegin") && FIND(display_size, "_HIClassicDisplaySetSize")
		&& FIND(main_device, "GetMainDevice") && FIND(set_depth, "SetDepth");
#undef FIND
}

/* The value of a key of the domain, which the caller releases, or NULL */
static const void *copy_value(const struct routines *r, const char *key)
{
	const void *k = r->string_create(NULL, key, CF_UTF8), *d = r->string_create(NULL, CLASSIC_SCREEN_DOMAIN, CF_UTF8), *v = NULL;

	if (k && d)
		v = r->copy_app_value(k, d);
	if (k)
		r->release(k);
	if (d)
		r->release(d);
	return v;
}

/* A boolean setting: a boolean, or a number (0 is off) */
static enum classic_setting read_setting(const struct routines *r, const char *key)
{
	const void *v = copy_value(r, key);
	enum classic_setting s = CLASSIC_SETTING_UNSET;
	int n;

	if (!v)
		return s;
	if (r->type_id(v) == r->boolean_type())
		s = r->boolean_value(v) ? CLASSIC_SETTING_ON : CLASSIC_SETTING_OFF;
	else if (r->type_id(v) == r->number_type() && r->number_value(v, CF_NUMBER_INT, &n))
		s = n ? CLASSIC_SETTING_ON : CLASSIC_SETTING_OFF;
	r->release(v);
	return s;
}

/* The creator code as text: four characters of Mac OS Roman, of which only printable ASCII makes a key. 0 when it is not that. */
static int creator_code(uint32_t creator, char code[5])
{
	int i;

	if (!creator)
		return 0;
	for (i = 0; i < 4; i++) {
		code[i] = (char)(creator >> (24 - 8 * i));
		if (code[i] < 0x20 || code[i] > 0x7E)
			return 0;
	}
	code[4] = 0;
	return 1;
}

/* The key of a setting for the application with this creator code, NAME.<creator>. NULL when there is none. */
static const char *app_key(uint32_t creator, const char *name, char *key, size_t size)
{
	char code[5];

	if (!creator_code(creator, code))
		return NULL;
	return snprintf(key, size, "%s.%s", name, code) < (int)size ? key : NULL;
}

static uint32_t bndl_owner(const struct routines *r)
{
	char **h = r->get1_ind_resource(FOURCC('B', 'N', 'D', 'L'), 1);

	/* Inside Macintosh volume III, Finder Interface: a bundle starts with the signature of its owner */
	return h && *h && r->handle_size(h) >= 4 ? classic_get32((const uint8_t *)*h) : 0;
}

uint32_t classic_screen_creator(const char *path, const struct cfm_file *file, const struct cfm_host *host)
{
	struct routines r;

	if (file && file->wrapped && file->data)
		return classic_get32(file->data - MACBINARY_HEADER + MACBINARY_CREATOR);
#ifdef __APPLE__
	{
		uint8_t info[32];

		if (path && getxattr(path, XATTR_FINDERINFO_NAME, info, sizeof info, 0, 0) == (ssize_t)sizeof info &&
			classic_get32(info + FINDER_INFO_CREATOR) != 0)
			return classic_get32(info + FINDER_INFO_CREATOR);
	}
#else
	(void)path;
#endif
	return bind(&r, host) ? bndl_owner(&r) : 0;
}

/* The SIZE resource the Process Manager reads: ID -1 if there is one, else 0 */
static int size_flags(const struct routines *r, uint16_t *flags)
{
	char **h = r->get1_resource(FOURCC('S', 'I', 'Z', 'E'), -1);

	if (!h || !*h)
		h = r->get1_resource(FOURCC('S', 'I', 'Z', 'E'), 0);
	if (!h || !*h || r->handle_size(h) < 2)
		return 0;
	*flags = classic_get16((const uint8_t *)*h);
	return 1;
}

static void put_lowmem(uint8_t *lowmem, const char *name, const uint8_t *bytes, uint32_t size)
{
	struct classic_error e;
	uint32_t at;

	if (lowmem && classic_lowmem_address(name, size, &at, &e) == CLASSIC_OK)
		memcpy(lowmem + at, bytes, size);
}

/* The text of a string setting of the key, or false when there is none or it is not a string */
static int read_text(const struct routines *r, const char *key, char *text, size_t size)
{
	const void *v = copy_value(r, key);
	int ok = 0;

	if (!v)
		return 0;
	if (r->type_id(v) == r->string_type())
		ok = r->string_text(v, text, (long)size, CF_UTF8);
	r->release(v);
	return ok;
}

/* A scale setting (a number or a one-digit string), 0 when there is none or it is out of range */
static int read_scale(const struct routines *r, const char *key)
{
	const void *v = copy_value(r, key);
	int n = 0;
	char spec[32];

	if (!v)
		return 0;
	if (r->type_id(v) == r->number_type()) {
		if (!r->number_value(v, CF_NUMBER_INT, &n))
			n = 0;
	} else if (r->type_id(v) == r->string_type() && r->string_text(v, spec, sizeof spec, CF_UTF8) && spec[0] >= '1'
		&& spec[0] <= '0' + CLASSIC_SCREEN_MAX_SCALE && spec[1] == 0) {
		n = spec[0] - '0';
	}
	r->release(v);
	return n >= 1 && n <= CLASSIC_SCREEN_MAX_SCALE ? n : 0;
}

int classic_screen_parse_depth(const char *spec)
{
	char *end;
	long n;

	if (!spec)
		return 0;
	if (!spec[0] || !strcmp(spec, "auto") || !strcmp(spec, "Auto") || !strcmp(spec, "AUTO"))
		return CLASSIC_DEPTH_AUTOMATIC;
	n = strtol(spec, &end, 10);
	if (end == spec || *end)
		return 0;
	return classic_screen_valid_depth((int)n) ? (int)n : 0;
}

int classic_screen_parse_control_look(const char *spec)
{
	if (!spec)
		return -1;
	if (!strcmp(spec, "auto") || !strcmp(spec, "Auto") || !strcmp(spec, "AUTO"))
		return CLASSIC_LOOK_AUTOMATIC;
	if (!strcmp(spec, "classic") || !strcmp(spec, "Classic"))
		return CLASSIC_LOOK_CLASSIC;
	if (!strcmp(spec, "modern") || !strcmp(spec, "Modern"))
		return CLASSIC_LOOK_MODERN;
	return -1;
}

static int classic_controls_required;

void classic_screen_require_classic_controls(void)
{
	classic_controls_required = 1;
}

/* The look of the controls: the classic one when a launcher asked for it, else ClassicControlLook.<creator>, else ClassicControlLook,
   else Automatic */
static int choose_control_look(const struct routines *r, uint32_t creator)
{
	char key[48], spec[16];
	int look = -1;

	if (classic_controls_required)
		return CLASSIC_LOOK_CLASSIC;
	if (app_key(creator, CLASSIC_CONTROL_LOOK_KEY, key, sizeof key) && read_text(r, key, spec, sizeof spec))
		look = classic_screen_parse_control_look(spec);
	if (look < 0 && read_text(r, CLASSIC_CONTROL_LOOK_KEY, spec, sizeof spec))
		look = classic_screen_parse_control_look(spec);
	return look < 0 ? CLASSIC_LOOK_AUTOMATIC : look;
}

int classic_screen_parse_fonts(const char *spec)
{
	if (!spec)
		return 0;
	if (!strcmp(spec, "all") || !strcmp(spec, "All"))
		return CLASSIC_FONTS_ALL;
	if (!strcmp(spec, "classic") || !strcmp(spec, "Classic"))
		return CLASSIC_FONTS_CLASSIC;
	return 0;
}

/* Gives QuickDraw's Font Manager the fonts for the list of fonts: ClassicFonts.<creator>, else ClassicFonts, else all of them, and for
   the classic ones the names of ClassicFontNames.<creator>, else ClassicFontNames, else its own. A host without the routine keeps the
   Font Manager as it is. */
static void choose_fonts(const struct routines *r, const struct cfm_host *host, uint32_t creator)
{
	void (*set_fonts)(int32_t, const char *) = (void (*)(int32_t, const char *))host->find_routine(host->ctx, "_QDSetClassicFontFamilies");
	char key[48], spec[16], names[CLASSIC_FONT_NAMES_MAX];
	int fonts = 0;

	if (!set_fonts)
		return;
	names[0] = 0;
	if (app_key(creator, CLASSIC_FONTS_KEY, key, sizeof key) && read_text(r, key, spec, sizeof spec))
		fonts = classic_screen_parse_fonts(spec);
	if (!fonts && read_text(r, CLASSIC_FONTS_KEY, spec, sizeof spec))
		fonts = classic_screen_parse_fonts(spec);
	if (fonts == CLASSIC_FONTS_CLASSIC
		&& !(app_key(creator, CLASSIC_FONT_NAMES_KEY, key, sizeof key) && read_text(r, key, names, sizeof names))
		&& !read_text(r, CLASSIC_FONT_NAMES_KEY, names, sizeof names))
		names[0] = 0;
	set_fonts(fonts ? fonts : CLASSIC_FONTS_ALL, names[0] ? names : NULL);
}

int classic_screen_valid_depth(int depth)
{
	return depth == 1 || depth == 2 || depth == 4 || depth == 8 || depth == 16 || depth == 32;
}

int classic_screen_auto_depth(int colour_evidence)
{
	return colour_evidence ? CLASSIC_AUTO_COLOUR_DEPTH : 1;
}

/* A depth setting (a number, or a string: a number or "auto"): a depth of classic_screen_valid_depth, CLASSIC_DEPTH_AUTOMATIC for
   "auto", 0 when there is none or it is something else (the next setting down decides) */
static int read_depth(const struct routines *r, const char *key)
{
	const void *v = copy_value(r, key);
	int n = 0;
	char spec[16];

	if (!v)
		return 0;
	if (r->type_id(v) == r->number_type()) {
		if (!r->number_value(v, CF_NUMBER_INT, &n) || !classic_screen_valid_depth(n))
			n = 0;
	} else if (r->type_id(v) == r->string_type() && r->string_text(v, spec, sizeof spec, CF_UTF8)) {
		n = classic_screen_parse_depth(spec);
	}
	r->release(v);
	return n;
}

/* The depth the user set: ClassicScreenDepth.<creator>, else ClassicScreenDepth; CLASSIC_DEPTH_AUTOMATIC for "auto" or no setting */
static int setting_depth(const struct routines *r, uint32_t creator, char setting[48])
{
	char key[48];
	int depth = 0;

	if (app_key(creator, CLASSIC_SCREEN_DEPTH_KEY, key, sizeof key))
		depth = read_depth(r, key);
	if (depth)
		snprintf(setting, 48, "%s", key);
	else {
		depth = read_depth(r, CLASSIC_SCREEN_DEPTH_KEY);
		snprintf(setting, 48, "%s", CLASSIC_SCREEN_DEPTH_KEY);
	}
	return depth ? depth : CLASSIC_DEPTH_AUTOMATIC;
}

/* The resource types that only a program of the time of Color QuickDraw has (Imaging With QuickDraw, "Color QuickDraw" and "Color
   Manager"; Macintosh Toolbox Essentials: the color tables of windows, controls, dialogs, alerts, menus and items, the color icons of
   the Finder; Inside Macintosh volume V: color cursors, icons and patterns, palettes) */
static const char *const colour_types[] = {
	"cicn", "clut", "pltt", "ppat", "crsr", "icl4", "icl8", "ics4", "ics8", "wctb", "cctb", "dctb", "actb", "mctb", "ictb", "fctb",
};

/* A PICT of the version 2 format (Imaging With QuickDraw, "Pictures", the picture format: after the size and the frame, the opcode of
   the version, $0011, and the version 2 opcode $02FF). Version 1 has $11 $01 there. */
static int pict_version2(const struct routines *r)
{
	int16_t count = r->count1_resources(FOURCC('P', 'I', 'C', 'T')), i;
	int found = 0;

	for (i = 1; i <= count && !found; i++) {
		char **h = r->get1_ind_resource(FOURCC('P', 'I', 'C', 'T'), i);

		if (!h)
			continue;
		if (*h && r->handle_size(h) >= 14) {
			const uint8_t *p = (const uint8_t *)*h;

			found = p[10] == 0x00 && p[11] == 0x11 && p[12] == 0x02 && p[13] == 0xFF;
		}
		r->release_resource(h);
	}
	return found;
}

/* The colour evidence of the application's resource file: the names of the types of colour_types it has, then "version 2 PICT", in
   text (", " between them; empty for none). Nonzero when there is any. */
static int colour_evidence(const struct routines *r, char *text, size_t size)
{
	size_t i, used = 0;
	int any = 0;

	text[0] = 0;
	for (i = 0; i < sizeof colour_types / sizeof colour_types[0]; i++) {
		const char *t = colour_types[i];

		if (r->count1_resources(FOURCC(t[0], t[1], t[2], t[3])) <= 0)
			continue;
		used += (size_t)snprintf(text + used, used < size ? size - used : 0, "%s%s", any ? ", " : "", t);
		any = 1;
	}
	if (!any && pict_version2(r)) {
		snprintf(text, size, "version 2 PICT");
		any = 1;
	}
	if (used >= size && size > 0)
		text[size - 1] = 0;
	return any;
}

static const char *depth_name(int depth)
{
	switch (depth) {
	case 1: return "black-and-white";
	case 2: return "4-colour";
	case 4: return "16-colour";
	case 8: return "256-colour";
	case 16: return "thousands-of-colours";
	default: return "millions-of-colours";
	}
}

int classic_screen_depth_note(char *text, size_t size, const char *name, uint32_t creator, int depth, int remembered, const char *evidence,
	int width, int height, int size_set, const char *setting, int automatic)
{
	char who[32], why[192], code[5], screen[64];
	int printable = creator_code(creator, code);

	if (printable)
		snprintf(who, sizeof who, "creator '%s'", code);
	else
		snprintf(who, sizeof who, "no creator code");
	if (setting)
		snprintf(why, sizeof why, "the setting %s for %s says so (Automatic would give %s)", setting,
			strchr(setting, '.') ? "this program" : "every program", depth_name(automatic));
	else if (remembered)
		snprintf(why, sizeof why, "it switched to that depth when it ran before");
	else if (depth == 1)
		snprintf(why, sizeof why, "it has no colour resources");
	else if (evidence && evidence[0])
		snprintf(why, sizeof why, "it has colour resources (%s)", evidence);
	else
		snprintf(why, sizeof why, "of its resources");
	if (size_set && width && height)
		snprintf(screen, sizeof screen, "%dx%d (as set)", width, height);
	else if (size_set)
		snprintf(screen, sizeof screen, "the display's size (as set)");
	else if (width && height)
		snprintf(screen, sizeof screen, "%dx%d", width, height);
	else
		snprintf(screen, sizeof screen, "display-sized");
	return snprintf(text, size, "classic: \"%s\" (%s) gets a %s %s screen because %s; %s for %s in System Settings > Darling > Classic.\n",
		name ? name : "", who, screen, depth_name(depth), why, remembered ? "forget that depth or choose another" : "choose another depth or size",
		printable ? "it" : "all classic programs");
}

int classic_screen_keeps_depth(int launch_depth, int depth)
{
	return classic_screen_valid_depth(depth) && depth != launch_depth;
}

int classic_screen_creator_keeps(uint32_t creator)
{
	char code[5];

	return creator_code(creator, code) && strcmp(code, "????") != 0 && strcmp(code, "    ") != 0;
}

/* The key of the remembered depth of the programs of this creator, or NULL when nothing is remembered for it */
static const char *remembered_key(uint32_t creator, char *key, size_t size)
{
	return classic_screen_creator_keeps(creator) ? app_key(creator, CLASSIC_REMEMBERED_DEPTH_KEY, key, size) : NULL;
}

/* The remembered depth, or 0 when there is none (or something else under the key) */
static int remembered_depth(const struct routines *r, uint32_t creator)
{
	char key[48];
	int depth = remembered_key(creator, key, sizeof key) ? read_depth(r, key) : 0;

	return depth > 0 ? depth : 0;
}

/* The running application, whose changes of the main screen's depth are remembered */
static struct {
	struct routines r;
	void (*set_app_value)(const void *key, const void *value, const void *domain);
	uint8_t (*app_synchronize)(const void *domain);
	int launch_depth;
	char key[48];
} keeper;

/* QuickDraw's notification: the depth of the main screen changed to depth. Written at once, so that it is kept however the program ends. */
static void screen_depth_changed(int16_t depth)
{
	char text[8];
	const void *k, *v, *d;

	if (!keeper.key[0] || !classic_screen_keeps_depth(keeper.launch_depth, depth))
		return;
	snprintf(text, sizeof text, "%d", depth);
	k = keeper.r.string_create(NULL, keeper.key, CF_UTF8);
	v = keeper.r.string_create(NULL, text, CF_UTF8);
	d = keeper.r.string_create(NULL, CLASSIC_SCREEN_DOMAIN, CF_UTF8);
	if (k && v && d) {
		keeper.set_app_value(k, v, d);
		keeper.app_synchronize(d);
	}
	if (k)
		keeper.r.release(k);
	if (v)
		keeper.r.release(v);
	if (d)
		keeper.r.release(d);
}

/* Asks QuickDraw for the changes of the main screen's depth (creator and launch_depth are the application's), or no longer (r NULL: the
   launcher is about to change the depth itself). A host without the routines keeps nothing. */
static void keep_depths(const struct routines *r, const struct cfm_host *host, uint32_t creator, int launch_depth)
{
	void (*set_notify)(void (*)(int16_t)) = host->find_routine
		? (void (*)(void (*)(int16_t)))host->find_routine(host->ctx, "_QDSetScreenDepthNotify") : NULL;

	memset(&keeper, 0, sizeof keeper);
	if (!set_notify)
		return;
	if (r) {
		keeper.set_app_value = (__typeof__(keeper.set_app_value))host->find_routine(host->ctx, "CFPreferencesSetAppValue");
		keeper.app_synchronize = (__typeof__(keeper.app_synchronize))host->find_routine(host->ctx, "CFPreferencesAppSynchronize");
	}
	if (!keeper.set_app_value || !keeper.app_synchronize || !remembered_key(creator, keeper.key, sizeof keeper.key)) {
		keeper.key[0] = 0;
		set_notify(NULL);
		return;
	}
	keeper.r = *r;
	keeper.launch_depth = launch_depth;
	set_notify(screen_depth_changed);
}

/* Where the depth of an application came from */
enum depth_source { DEPTH_SETTING, DEPTH_REMEMBERED, DEPTH_AUTOMATIC };

/* The depth of a 68K application: the setting (setting_depth) or, when it says automatic, the remembered one, or the rule of
   classic_screen_auto_depth. *source says which; evidence gets the colour resources found for the rule (the line of
   classic_screen_depth_note is printed by the caller, once the size is known). *size_depth is the depth that decides the size of the
   screen: the setting's or the rule's, not the remembered one, since the program made its switch on a screen of that size.
   When a setting decided, setting gets its key and *automatic the depth that Automatic would have given. */
static int choose_68k_depth(const struct routines *r, uint32_t creator, char *evidence, size_t evidence_size, enum depth_source *source,
	int *size_depth, char setting[48], int *automatic)
{
	int depth = setting_depth(r, creator, setting);

	*source = DEPTH_SETTING;
	if (depth != CLASSIC_DEPTH_AUTOMATIC) {
		*automatic = remembered_depth(r, creator);
		if (!*automatic)
			*automatic = classic_screen_auto_depth(colour_evidence(r, evidence, evidence_size));
	} else {
		*source = DEPTH_AUTOMATIC;
		depth = classic_screen_auto_depth(colour_evidence(r, evidence, evidence_size));
	}
	*size_depth = depth;
	if (*source == DEPTH_AUTOMATIC && remembered_depth(r, creator)) {
		*source = DEPTH_REMEMBERED;
		depth = remembered_depth(r, creator);
	}
	return depth;
}

/* The depth of a PowerPC application: ClassicScreenDepth.<creator>, else ClassicScreenDepth, else the remembered one; 0 with none of them
   (Automatic leaves the screen at the display's depth) */
static int choose_powerpc_depth(const struct routines *r, uint32_t creator, enum depth_source *source, char setting[48], int *automatic)
{
	int depth = setting_depth(r, creator, setting);

	*source = DEPTH_SETTING;
	if (depth != CLASSIC_DEPTH_AUTOMATIC) {
		*automatic = remembered_depth(r, creator);
		if (!*automatic)
			*automatic = CLASSIC_DISPLAY_DEPTH;
		return depth;
	}
	depth = remembered_depth(r, creator);
	*source = depth ? DEPTH_REMEMBERED : DEPTH_AUTOMATIC;
	return depth;
}

/* The optional routines of the list of programs (record_program); a host without them keeps no list */
struct list_routines {
	void (*set_app_value)(const void *key, const void *value, const void *domain);
	uint8_t (*app_synchronize)(const void *domain);
	void *(*dictionary_create)(const void *allocator, long capacity, const void *key_callbacks, const void *value_callbacks);
	void *(*dictionary_copy)(const void *allocator, long capacity, const void *dictionary);
	unsigned long (*dictionary_type)(void);
	const void *(*dictionary_value)(const void *dictionary, const void *key);
	void (*dictionary_set)(void *dictionary, const void *key, const void *value);
	uint8_t (*equal)(const void *a, const void *b);
	const void *key_callbacks, *value_callbacks;
};

/* Records the application in ClassicKnownPrograms (a dictionary of creator code to name in the domain of the settings), where System
   Settings finds the programs that can be given a depth of their own. Written only when the name it has for the creator differs.
   The name that is kept is the file's name as the host has it (UTF-8), from the path. The name given to the launcher is in Mac OS
   Roman for a 68K program (CurApName), where a character like the trademark sign is one byte that is no UTF-8; it is read as Mac OS
   Roman when the path has no UTF-8 name, so that such a program is recorded too. */
static void record_program(const struct routines *r, const struct cfm_host *host, uint32_t creator, const char *path, const char *name)
{
	struct list_routines l;
	char code[5];
	const void *list, *k, *v, *d, *key, *known;
	void *copy = NULL;

	const char *host_name = path && strrchr(path, '/') ? strrchr(path, '/') + 1 : path;

	if (!name || !name[0] || !creator_code(creator, code))
		return;
#define FIND(field, sym) ((l.field = (__typeof__(l.field))host->find_routine(host->ctx, sym)) != NULL)
	if (!(FIND(set_app_value, "CFPreferencesSetAppValue") && FIND(app_synchronize, "CFPreferencesAppSynchronize")
		&& FIND(dictionary_create, "CFDictionaryCreateMutable") && FIND(dictionary_copy, "CFDictionaryCreateMutableCopy")
		&& FIND(dictionary_type, "CFDictionaryGetTypeID") && FIND(dictionary_value, "CFDictionaryGetValue")
		&& FIND(dictionary_set, "CFDictionarySetValue") && FIND(equal, "CFEqual")
		&& FIND(key_callbacks, "kCFTypeDictionaryKeyCallBacks") && FIND(value_callbacks, "kCFTypeDictionaryValueCallBacks")))
		return;
#undef FIND
	list = copy_value(r, CLASSIC_KNOWN_PROGRAMS_KEY);
	k = r->string_create(NULL, code, CF_UTF8);
	v = host_name && host_name[0] ? r->string_create(NULL, host_name, CF_UTF8) : NULL;
	if (!v)
		v = r->string_create(NULL, name, CF_MAC_ROMAN);
	d = r->string_create(NULL, CLASSIC_SCREEN_DOMAIN, CF_UTF8);
	key = r->string_create(NULL, CLASSIC_KNOWN_PROGRAMS_KEY, CF_UTF8);
	if (k && v && d && key) {
		int is_dictionary = list && r->type_id(list) == l.dictionary_type();

		known = is_dictionary ? l.dictionary_value(list, k) : NULL;
		if (!known || !l.equal(known, v)) {
			copy = is_dictionary ? l.dictionary_copy(NULL, 0, list) : l.dictionary_create(NULL, 0, l.key_callbacks, l.value_callbacks);
			if (copy) {
				l.dictionary_set(copy, k, v);
				l.set_app_value(key, copy, d);
				l.app_synchronize(d);
			}
		}
	}
	if (copy)
		r->release(copy);
	if (list)
		r->release(list);
	if (k)
		r->release(k);
	if (v)
		r->release(v);
	if (d)
		r->release(d);
	if (key)
		r->release(key);
}

int classic_screen_choose(const char *path, const struct cfm_file *file, const struct cfm_host *host, const char *name,
	uint8_t *lowmem, int powerpc, int carbon, int desk, FILE *log, int *depth_out)
{
	/* The desktop pattern of the classic screen: the standard gray (Inside Macintosh volume I, Window Manager: the desktop is
	   painted with DeskPattern) */
	static const uint8_t gray[8] = { 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55 };
	struct routines r;
	enum classic_setting app = CLASSIC_SETTING_UNSET, global;
	uint32_t creator;
	uint16_t flags = 0;
	enum depth_source source;
	int has_size, wanted, width, height, scale, depth, size_depth = 0, size_set, started;
	char key[48], app_spec[32], global_spec[32], evidence[128], setting[48];
	int automatic = 0;
	const char *size_app = NULL, *size_global = NULL;

	if (depth_out)
		*depth_out = 0;
	keep_depths(NULL, host, 0, 0);
	if (!bind(&r, host))
		return 0;
	creator = classic_screen_creator(path, file, host);
	record_program(&r, host, creator, path, name);
	{
		/* a host without the routine keeps the Automatic look */
		void (*set_look)(int32_t) = (void (*)(int32_t))host->find_routine(host->ctx, "_HIClassicSetControlLook");

		if (set_look)
			set_look(choose_control_look(&r, creator));
	}
	choose_fonts(&r, host, creator);
	if (app_key(creator, CLASSIC_SCREEN_KEY, key, sizeof key))
		app = read_setting(&r, key);
	global = read_setting(&r, CLASSIC_SCREEN_KEY);
	has_size = size_flags(&r, &flags);
	wanted = classic_screen_wanted(app, global, desk, has_size, flags);
	/* the depth: a 68K application's is set by the launch (classic_init_screen), a PowerPC application's here */
	evidence[0] = 0;
	depth = powerpc ? choose_powerpc_depth(&r, creator, &source, setting, &automatic)
		: choose_68k_depth(&r, creator, evidence, sizeof evidence, &source, &size_depth, setting, &automatic);
	if (depth_out)
		*depth_out = depth;
	/* the size and the scale: the application's own setting, then the one for every application */
	if (app_key(creator, CLASSIC_SCREEN_SIZE_KEY, key, sizeof key) && read_text(&r, key, app_spec, sizeof app_spec))
		size_app = app_spec;
	if (read_text(&r, CLASSIC_SCREEN_SIZE_KEY, global_spec, sizeof global_spec))
		size_global = global_spec;
	size_set = classic_screen_pick_size(size_app, size_global, wanted, powerpc, !powerpc && classic_screen_colour_era_depth(size_depth), carbon,
		&width, &height);
	if (log && (source == DEPTH_REMEMBERED || (source == DEPTH_AUTOMATIC && !powerpc) || (source == DEPTH_SETTING && depth != automatic))) {
		char note[512];

		classic_screen_depth_note(note, sizeof note, name, creator, depth, source == DEPTH_REMEMBERED, evidence, width, height, size_set,
			source == DEPTH_SETTING ? setting : NULL, automatic);
		fputs(note, log);
	}
	/* MBarHeight is the height of the menu bar (Inside Macintosh volume I, Menu Manager: 20 pixels). A program reads it to
	   stay below the bar, which it does in either mode: with windows of the window system the bar is at the top of a window. */
	{
		uint8_t bar[2] = { 0, CLASSIC_MBAR_HEIGHT };

		put_lowmem(lowmem, "MBarHeight", bar, sizeof bar);
	}
	if (!wanted) {
		/* windows of the window system: the screen they sit in is of the size, not of the host display (0: the display's own) */
		if (width && height)
			r.display_size((int16_t)width, (int16_t)height);
		started = 0;
	} else {
		scale = classic_screen_pick_scale(app_key(creator, CLASSIC_SCREEN_SCALE_KEY, key, sizeof key) ? read_scale(&r, key) : 0,
			read_scale(&r, CLASSIC_SCREEN_SCALE_KEY));
		started = r.screen_begin((int16_t)width, (int16_t)height, (int16_t)scale, name, gray,
			(uint8_t)(has_size && (flags & CLASSIC_SIZE_HIGH_LEVEL_EVENT_AWARE) != 0)) == 0;
	}
	if (powerpc && depth)
		r.set_depth(r.main_device(), (int16_t)depth, 0, 0);
	if (started)
		put_lowmem(lowmem, "DeskPattern", gray, sizeof gray);
	/* from now on the changes are the application's */
	keep_depths(&r, host, creator, depth ? depth : CLASSIC_DISPLAY_DEPTH);
	return started;
}
