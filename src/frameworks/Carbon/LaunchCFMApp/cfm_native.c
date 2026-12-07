/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_native.h"

#include <stdio.h>
#include <string.h>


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
};

typedef void *(*fill_fn)(void *record);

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

uint32_t cfm_native_call(uint32_t (*code)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t),
	const uint32_t args[CFM_MM_REG_PARAMS])
{
	return code(args[0], args[1], args[2], args[3], args[4], args[5]);
}

/* A cfm_invoke: the guest address is a pointer, and the parameters are r3 to r8 of a Mach-O call */
static uint32_t native_invoke(void *ctx, uint32_t code, const uint32_t args[CFM_MM_REG_PARAMS])
{
	(void)ctx;
	return cfm_native_call((uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))(uintptr_t)code, args);
}

const char *cfm_native_init(struct cfm_native *n, const struct cfm_host *host, cfm_native_find find, void *find_ctx)
{
	unsigned i;

	for (i = 0; i < CFM_NATIVE_COUNT; i++) {
		n->qd_fn[i] = find(find_ctx, qd_names[i]);
		if (n->qd_fn[i] == NULL) {
			snprintf(n->message, sizeof n->message, "%s is not in the images of InterfaceLib (the QD ppc slice)",
				qd_names[i]);
			return n->message;
		}
	}
	if (!cfm_upp_init(&n->upp, host)) {
		snprintf(n->message, sizeof n->message, "no routine descriptor pool (the host has no flush, or the lock cannot be made)");
		return n->message;
	}
	n->qd = (struct cfm_qd_source){ .ctx = n, .the_port = native_the_port, .pattern = native_pattern,
		.arrow = native_arrow, .screen_bits = native_screen_bits };
	n->env = (struct cfm_bridge_env){ .ctx = n, .guest = native_guest, .qd = &n->qd, .init_cursor = native_init_cursor,
		.upp = &n->upp, .call = native_invoke };
	return NULL;
}
