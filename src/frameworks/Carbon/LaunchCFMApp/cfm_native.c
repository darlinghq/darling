/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_native.h"

#include <stdio.h>
#include <string.h>

#include "cfm_libmap.h"
#include "cfm_toolbox.h"

static const char *const qd_names[CFM_NATIVE_COUNT] = {
	[CFM_NATIVE_GETPORT] = "GetPort",
	[CFM_NATIVE_WHITE] = "GetQDGlobalsWhite",
	[CFM_NATIVE_BLACK] = "GetQDGlobalsBlack",
	[CFM_NATIVE_GRAY] = "GetQDGlobalsGray",
	[CFM_NATIVE_LTGRAY] = "GetQDGlobalsLightGray",
	[CFM_NATIVE_DKGRAY] = "GetQDGlobalsDarkGray",
	[CFM_NATIVE_ARROW] = "GetQDGlobalsArrow",
	[CFM_NATIVE_SCREENBITS] = "GetQDGlobalsScreenBits",
	[CFM_NATIVE_INITCURSOR] = "InitCursor",
	[CFM_NATIVE_SETPORT] = "SetPort",
	[CFM_NATIVE_SETGWORLD] = "SetGWorld",
	[CFM_NATIVE_SETPORTWINDOWPORT] = "SetPortWindowPort",
	[CFM_NATIVE_SETPORTDIALOGPORT] = "SetPortDialogPort",
};

typedef void *(*fill_fn)(void *record);

/* The page of guest memory that struct cfm_toolbox_source needs from the host (GUESS N3) */
enum {
	BLOCK_ZONE = 0, ZONE_SIZE = 64,       /* the book's Zone record is 54 bytes, bkLim to heapData */
	BLOCK_NAME = ZONE_SIZE, NAME_SIZE = 32,  /* a Str31 */
	BLOCK_SCRATCH = BLOCK_NAME + NAME_SIZE, SCRATCH_SIZE = CFM_PAGE_SIZE - BLOCK_SCRATCH,
};

static uint8_t *native_guest(void *ctx, uint32_t address, uint32_t length)
{
	(void)ctx;
	if (address < CFM_PAGE_SIZE || (uint64_t)address + length > (uint64_t)UINT32_MAX + 1)
		return NULL;
	return (uint8_t *)(uintptr_t)address;
}

static uint32_t native_the_port(void *ctx)
{
	struct cfm_native *n = ctx;
	uint32_t port = 0;  /* a GrafPtr is 4 bytes in the ppc process */

	((void (*)(uint32_t *))n->qd_fn[CFM_NATIVE_GETPORT])(&port);
	return port;
}

/* The records of QD.h are packed to 2 bytes, so their sizes are those of cfm_qd.h */
static void native_pattern(void *ctx, enum cfm_qd_pattern which, uint8_t out[CFM_QD_PATTERN_SIZE])
{
	static const enum cfm_native_qd fn[] = { [CFM_QD_WHITE] = CFM_NATIVE_WHITE, [CFM_QD_BLACK] = CFM_NATIVE_BLACK,
		[CFM_QD_GRAY] = CFM_NATIVE_GRAY, [CFM_QD_LTGRAY] = CFM_NATIVE_LTGRAY, [CFM_QD_DKGRAY] = CFM_NATIVE_DKGRAY };
	struct cfm_native *n = ctx;

	((fill_fn)n->qd_fn[fn[which]])(out);
}

static void native_arrow(void *ctx, uint8_t out[CFM_QD_CURSOR_SIZE])
{
	struct cfm_native *n = ctx;

	((fill_fn)n->qd_fn[CFM_NATIVE_ARROW])(out);
}

static void native_screen_bits(void *ctx, uint8_t out[CFM_QD_BITMAP_SIZE])
{
	struct cfm_native *n = ctx;

	((fill_fn)n->qd_fn[CFM_NATIVE_SCREENBITS])(out);
}

static void native_init_cursor(void *ctx)
{
	struct cfm_native *n = ctx;

	((void (*)(void))n->qd_fn[CFM_NATIVE_INITCURSOR])();
}

uint32_t cfm_native_call(uint32_t (*code)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t),
	const uint32_t args[CFM_INVOKE_ARGS])
{
	return code(args[0], args[1], args[2], args[3], args[4], args[5], args[6], args[7]);
}

/* The pointers of the arguments are guest addresses, which are pointers in this process */
static void native_change_port(void *ctx, enum cfm_port_change how, uint32_t a, uint32_t b)
{
	struct cfm_native *n = ctx;
	void *pa = (void *)(uintptr_t)a, *pb = (void *)(uintptr_t)b;

	switch (how) {
	case CFM_PORT_SET_PORT:
		((void (*)(void *))n->qd_fn[CFM_NATIVE_SETPORT])(pa);
		break;
	case CFM_PORT_SET_GWORLD:
		((void (*)(void *, void *))n->qd_fn[CFM_NATIVE_SETGWORLD])(pa, pb);
		break;
	case CFM_PORT_SET_WINDOW_PORT:
		((void (*)(void *))n->qd_fn[CFM_NATIVE_SETPORTWINDOWPORT])(pa);
		break;
	case CFM_PORT_SET_DIALOG_PORT:
		((void (*)(void *))n->qd_fn[CFM_NATIVE_SETPORTDIALOGPORT])(pa);
		break;
	}
}

/* A cfm_invoke: the guest address is a pointer, and the parameters are r3 to r10 of a Mach-O call */
static uint32_t native_invoke(void *ctx, uint32_t code, const uint32_t args[CFM_INVOKE_ARGS])
{
	(void)ctx;
	return cfm_native_call((uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
		uint32_t))(uintptr_t)code, args);
}

static int native_carbon(void *ctx, const char *name, uint32_t *address)
{
	const struct cfm_native *n = ctx;
	unsigned i;

	for (i = 0; i < CFM_TOOLBOX_CARBON_COUNT; i++)
		if (strcmp(name, cfm_toolbox_carbon_names[i]) == 0) {
			*address = (uint32_t)(uintptr_t)n->tb_fn[i];
			return 1;
		}
	return 0;
}

static uint32_t native_scratch(void *ctx, uint32_t length)
{
	const struct cfm_native *n = ctx;

	return length <= SCRATCH_SIZE ? n->block_at + BLOCK_SCRATCH : 0;
}

static uint32_t native_application_zone(void *ctx)
{
	return ((const struct cfm_native *)ctx)->block_at + BLOCK_ZONE;
}

static uint32_t native_application_name(void *ctx)
{
	const struct cfm_native *n = ctx;

	return n->has_name ? n->block_at + BLOCK_NAME : 0;
}

/* The Pascal string of the base name of path at p, cut at the 31 bytes of a Str31 */
static void set_pascal_name(uint8_t *p, const char *path)
{
	const char *base = strrchr(path, '/');
	size_t length;

	base = base != NULL ? base + 1 : path;
	length = strlen(base);
	if (length > NAME_SIZE - 1)
		length = NAME_SIZE - 1;
	p[0] = (uint8_t)length;
	memcpy(p + 1, base, length);
}

const char *cfm_native_init(struct cfm_native *n, const struct cfm_host *host, cfm_native_find find, void *find_ctx,
	const char *app_path)
{
	const struct cfm_library_group *group = cfm_library_group("InterfaceLib");
	unsigned i;

	for (i = 0; group != NULL && i < group->image_count; i++)
		if (!host->open_library(host->ctx, group->images[i])) {
			snprintf(n->message, sizeof n->message, "cannot load %s, an image of InterfaceLib's group", group->images[i]);
			return n->message;
		}
	for (i = 0; i < CFM_NATIVE_COUNT; i++) {
		n->qd_fn[i] = find(find_ctx, qd_names[i]);
		if (n->qd_fn[i] == NULL) {
			snprintf(n->message, sizeof n->message, "%s is not in the images of InterfaceLib (the QD ppc slice)",
				qd_names[i]);
			return n->message;
		}
	}
	for (i = 0; i < CFM_TOOLBOX_CARBON_COUNT; i++) {
		n->tb_fn[i] = find(find_ctx, cfm_toolbox_carbon_names[i]);
		if (n->tb_fn[i] == NULL) {
			snprintf(n->message, sizeof n->message, "%s is not in the images of InterfaceLib (the Carbon routine of a classic Toolbox call)",
				cfm_toolbox_carbon_names[i]);
			return n->message;
		}
	}
	if (!cfm_upp_init(&n->upp, host)) {
		snprintf(n->message, sizeof n->message, "no routine descriptor pool (the host has no flush, or the lock cannot be made)");
		return n->message;
	}
	if (!host->map(host->ctx, CFM_PAGE_SIZE, &n->block, &n->block_at)) {
		cfm_upp_destroy(&n->upp);
		snprintf(n->message, sizeof n->message, "no guest memory for the zone, the application name and the scratch of the Toolbox calls");
		return n->message;
	}
	n->has_name = app_path != NULL;
	if (n->has_name)
		set_pascal_name(n->block + BLOCK_NAME, app_path);
	n->qd = (struct cfm_qd_source){ .ctx = n, .the_port = native_the_port, .pattern = native_pattern,
		.arrow = native_arrow, .screen_bits = native_screen_bits };
	n->tb = (struct cfm_toolbox_source){ .ctx = n, .carbon = native_carbon, .scratch = native_scratch,
		.application_zone = native_application_zone, .application_name = native_application_name };
	n->env = (struct cfm_bridge_env){ .ctx = n, .guest = native_guest, .qd = &n->qd, .init_cursor = native_init_cursor,
		.upp = &n->upp, .call = native_invoke, .change_port = native_change_port, .the_port_at = &n->the_port_at,
		.tb = &n->tb, .host = host };
	n->the_port_at = 0;
	return NULL;
}

cfm_native_fn cfm_native_find_in_toolbox(void *ctx, const char *name)
{
	const struct cfm_host *host = ctx;
	const struct cfm_library_group *group = cfm_library_group("InterfaceLib");
	unsigned i;
	uint32_t address;

	for (i = 0; group != NULL && i < group->image_count; i++)
		if (host->lookup(host->ctx, group->images[i], name, &address))
			return (cfm_native_fn)(uintptr_t)address;
	return NULL;
}
