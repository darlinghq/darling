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
#define CF_NUMBER_INT 9              /* kCFNumberIntType */

int classic_screen_wanted(enum classic_setting app, enum classic_setting global, int has_size, uint16_t size_flags)
{
	if (app != CLASSIC_SETTING_UNSET)
		return app == CLASSIC_SETTING_ON;
	if (global != CLASSIC_SETTING_UNSET)
		return global == CLASSIC_SETTING_ON;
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
	long (*handle_size)(char **handle);
	int32_t (*screen_begin)(int16_t width, int16_t height, int16_t scale, const char *title, const void *desk_pattern);
};

static int bind(struct routines *r, const struct cfm_host *host)
{
#define FIND(field, name) ((r->field = (__typeof__(r->field))host->find_routine(host->ctx, name)) != NULL)
	memset(r, 0, sizeof *r);
	return host->find_routine && FIND(string_create, "CFStringCreateWithCString") && FIND(copy_app_value, "CFPreferencesCopyAppValue")
		&& FIND(type_id, "CFGetTypeID") && FIND(boolean_type, "CFBooleanGetTypeID") && FIND(boolean_value, "CFBooleanGetValue")
		&& FIND(number_type, "CFNumberGetTypeID") && FIND(number_value, "CFNumberGetValue") && FIND(string_type, "CFStringGetTypeID")
		&& FIND(string_text, "CFStringGetCString") && FIND(release, "CFRelease") && FIND(get1_resource, "Get1Resource")
		&& FIND(get1_ind_resource, "Get1IndResource") && FIND(handle_size, "GetHandleSize")
		&& FIND(screen_begin, "_HIClassicScreenBegin");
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

/* A creator code is four characters of Mac OS Roman; one that is not printable ASCII does not make a key */
static int creator_key(uint32_t creator, char *key, size_t size)
{
	char code[5];
	int i;

	for (i = 0; i < 4; i++) {
		code[i] = (char)(creator >> (24 - 8 * i));
		if (code[i] < 0x20 || code[i] > 0x7E)
			return 0;
	}
	code[4] = 0;
	return snprintf(key, size, "%s.%s", CLASSIC_SCREEN_KEY, code) < (int)size;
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

int classic_screen_choose(const char *path, const struct cfm_file *file, const struct cfm_host *host, const char *name,
	uint8_t *lowmem)
{
	/* The desktop pattern of the classic screen: the standard gray (Inside Macintosh volume I, Window Manager: the desktop is
	   painted with DeskPattern) */
	static const uint8_t gray[8] = { 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55 };
	struct routines r;
	enum classic_setting app = CLASSIC_SETTING_UNSET, global;
	uint32_t creator;
	uint16_t flags = 0;
	int has_size, width = CLASSIC_SCREEN_WIDTH, height = CLASSIC_SCREEN_HEIGHT, scale = CLASSIC_SCREEN_SCALE, n;
	char key[32], spec[32];
	const void *v;

	if (!bind(&r, host))
		return 0;
	creator = classic_screen_creator(path, file, host);
	if (creator && creator_key(creator, key, sizeof key))
		app = read_setting(&r, key);
	global = read_setting(&r, CLASSIC_SCREEN_KEY);
	has_size = size_flags(&r, &flags);
	if (!classic_screen_wanted(app, global, has_size, flags))
		return 0;
	if ((v = copy_value(&r, CLASSIC_SCREEN_SIZE_KEY)) != NULL) {
		if (r.type_id(v) != r.string_type() || !r.string_text(v, spec, sizeof spec, CF_UTF8)
			|| !classic_screen_parse_size(spec, &width, &height)) {
			width = CLASSIC_SCREEN_WIDTH;
			height = CLASSIC_SCREEN_HEIGHT;
		}
		r.release(v);
	}
	if ((v = copy_value(&r, CLASSIC_SCREEN_SCALE_KEY)) != NULL) {
		if (r.type_id(v) == r.number_type() && r.number_value(v, CF_NUMBER_INT, &n) && n >= 1 && n <= CLASSIC_SCREEN_MAX_SCALE)
			scale = n;
		else if (r.type_id(v) == r.string_type() && r.string_text(v, spec, sizeof spec, CF_UTF8) && spec[0] >= '1'
			&& spec[0] <= '0' + CLASSIC_SCREEN_MAX_SCALE && spec[1] == 0)
			scale = spec[0] - '0';
		r.release(v);
	}
	if (r.screen_begin((int16_t)width, (int16_t)height, (int16_t)scale, name, gray) != 0)
		return 0;
	{
		uint8_t bar[2] = { 0, CLASSIC_MBAR_HEIGHT };

		put_lowmem(lowmem, "MBarHeight", bar, sizeof bar);
		put_lowmem(lowmem, "DeskPattern", gray, sizeof gray);
	}
	return 1;
}
