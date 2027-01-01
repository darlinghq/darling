/* SPDX-License-Identifier: GPL-3.0-only */
/* The SIZE resource, the A5 world and the stack.
   SIZE: Inside Macintosh: Macintosh Toolbox Essentials, Event Manager, "The Size Resource" (p. 2-115).
   A5 world: Inside Macintosh: Processes, Segment Manager (chapter 7), "The Jump Table" and Figure 7-2:
   'CODE' 0 is four longs (size above A5, size of globals, length of the jump table, A5 offset of the jump
   table) followed by the jump table, which is copied to that offset from A5. */
#include <limits.h>
#include <stdio.h>
#include <string.h>

#include "classic_be.h"
#include "classic_internal.h"

#define SIZE_LENGTH 10u            /* flags word, preferred size, minimum size */
#define SIZE_32BIT_COMPATIBLE 0x0080u  /* is32BitCompatible */
#define CODE0_HEADER 16u
#define JT_ENTRY 8u
#define APP_PARAMS 32u             /* application parameters, below the jump table */
#define WORLD_MAX 0x4000000u       /* a 64 MiB A5 world is a corrupt header, not an application */
#define CLASSIC_START_SR 0x2000u   /* supervisor, interrupt mask 0 */
#define STACK_MIN 0x2000u          /* the Mac Plus stack, Toolbox Essentials p. 2-32 */

/* Preferred size and flags are in SIZE 0 if the user changed them, else SIZE -1; the minimum is in SIZE 1 (System
   7.1), else in SIZE -1, else in the resource that gave the flags (Toolbox Essentials p. 2-116). No SIZE: the 512 KB
   default and every flag FALSE. */
enum classic_status classic_read_size(const struct classic_host *host, const struct classic_res *res, struct classic_image *img,
	struct classic_error *err)
{
	const uint8_t *d, *m;
	uint32_t len, mlen;

	if (!res->get(res->ctx, CLASSIC_RES_SIZE, 0, &d, &len) && !res->get(res->ctx, CLASSIC_RES_SIZE, -1, &d, &len)) {
		img->partition_size = img->partition_min = CLASSIC_DEFAULT_PARTITION;
		return CLASSIC_OK;
	}
	if (!res->get(res->ctx, CLASSIC_RES_SIZE, 1, &m, &mlen) && !res->get(res->ctx, CLASSIC_RES_SIZE, -1, &m, &mlen))
		m = d, mlen = len;
	if (len < SIZE_LENGTH || mlen < SIZE_LENGTH)
		return classic_fail(err, CLASSIC_ERR_RESOURCE, "a SIZE resource is %u bytes; it has %u (flags word and two longs)",
			len < SIZE_LENGTH ? len : mlen, SIZE_LENGTH);
	img->size_found = 1;
	img->size_flags = classic_get16(d);
	img->partition_size = classic_get32(d + 2);
	img->partition_min = classic_get32(m + 6);
	if (img->partition_size > (uint32_t)INT32_MAX || img->partition_min > (uint32_t)INT32_MAX)
		return classic_fail(err, CLASSIC_ERR_RESOURCE, "the SIZE resource asks for a partition over 2 GiB (preferred %u, minimum %u), "
			"which does not fit a signed 32-bit Size", img->partition_size, img->partition_min);
	if (img->partition_size == 0 || img->partition_size < img->partition_min)
		host->warn(host->ctx, "the SIZE resource's preferred size is 0 or below its minimum: using the sizes as given");
	return CLASSIC_OK;
}

/* Says, after the addressing mode is chosen, what the SIZE resource (or its absence) did: one warning for no SIZE resource, and one for a SIZE
   without is32BitCompatible when that made the application 24-bit; the mode is named as chosen, so an override or PowerPC code is not
   contradicted */
void classic_warn_addressing(const struct classic_host *host, const struct classic_options *opt, const struct classic_image *img)
{
	const char *mode = !img->addr24 ? (opt->addressing ? "it runs with 32-bit addressing (DARLING_M68K_ADDRESSING=32)"
		: "its file carries PowerPC code, so it runs with 32-bit addressing")
		: opt->model < CLASSIC_MODEL_68020 ? "it runs with 24-bit addressing (the CPU model has 24 address lines)"
		: opt->addressing ? "it runs with 24-bit addressing (DARLING_M68K_ADDRESSING=24)"
		: "it runs with 24-bit addressing (DARLING_M68K_ADDRESSING=32 says otherwise)";
	char text[256];

	if (!img->size_found)
		snprintf(text, sizeof text, "the application has no SIZE resource: partition 512 KB, not marked is32BitCompatible; %s", mode);
	else if (!(img->size_flags & SIZE_32BIT_COMPATIBLE))
		snprintf(text, sizeof text, "the SIZE resource does not set is32BitCompatible: %s", mode);
	else
		return;
	host->warn(host->ctx, text);
}

enum classic_status classic_read_code0(const struct classic_res *res, struct classic_code0 *c, struct classic_error *err)
{
	const uint8_t *d;
	uint32_t len;

	if (!res->get(res->ctx, CLASSIC_RES_CODE, 0, &d, &len))
		return classic_fail(err, CLASSIC_ERR_NO_CODE, "the application has no CODE 0 resource: it is not a 68k application, or a "
			"CFM-68K one without the A5 world sizes of RT Figure 9-4 (the A5 world and the jump table come from CODE 0)");
	if (len < CODE0_HEADER)
		return classic_fail(err, CLASSIC_ERR_RESOURCE, "CODE 0 is %u bytes; its header is %u", len, CODE0_HEADER);
	c->above = classic_get32(d);
	c->below = classic_get32(d + 4);
	c->jt_length = classic_get32(d + 8);
	c->jt_offset = classic_get32(d + 12);
	c->jt = d + CODE0_HEADER;
	if (c->jt_length == 0 || c->jt_length % JT_ENTRY || c->jt_length > len - CODE0_HEADER)
		return classic_fail(err, CLASSIC_ERR_RESOURCE, "CODE 0 says the jump table is %u bytes, a whole number of 8-byte entries "
			"(at least one) that fit in the %u bytes after its header", c->jt_length, len - CODE0_HEADER);
	if (c->jt_offset < APP_PARAMS || c->jt_offset > c->above || c->jt_length > c->above - c->jt_offset)
		return classic_fail(err, CLASSIC_ERR_RESOURCE, "CODE 0 puts the jump table at %u(A5), %u bytes long, in %u bytes above A5 "
			"(the application parameters take the first %u)", c->jt_offset, c->jt_length, c->above, APP_PARAMS);
	if (c->jt_offset > 0x7FFF || (c->jt_offset & 1))
		return classic_fail(err, CLASSIC_ERR_RESOURCE, "CODE 0 puts the jump table at %u(A5), but CurJTOffset is a word and "
			"the offset must be even (Segment Manager, p. 7-11)", c->jt_offset);
	if (c->above > WORLD_MAX || c->below > WORLD_MAX)
		return classic_fail(err, CLASSIC_ERR_RESOURCE, "CODE 0 asks for %u bytes above A5 and %u below, over the %u limit",
			c->above, c->below, WORLD_MAX);
	return CLASSIC_OK;
}

/* The page-rounded length of a region of length bytes, as classic_map gives it (0 when it does not fit). */
static uint32_t rounded(uint32_t length)
{
	uint64_t r = ((uint64_t)length + CLASSIC_PAGE_SIZE - 1) & ~(uint64_t)(CLASSIC_PAGE_SIZE - 1);

	return r > UINT32_MAX - CLASSIC_PAGE_SIZE + 1 ? 0 : (uint32_t)r;
}

/* Maps the stack and, directly above it, the A5 world: below-A5 globals, then above-A5 (application parameters, then the jump table,
   copied). The stack lies under the application's globals and grows down from there, away from them (Inside Macintosh: Memory,
   "Organization of Memory"), so the low-memory global CurStackBase is where the globals begin, the stack lying under them: a
   program that walks its globals from CurStackBase up to A5, as the data initialisation code of some development systems does, finds
   them there. The application heap lies under the stack in the same figure, from ApplZone up to ApplLimit, so the room of the zone
   (img->heap) is mapped directly under the stack, in one region with it, where the zone must be (below 16 MiB for 24-bit addressing,
   below 2 GiB for 32-bit, classic_launch.c): a program that measures its heap as ApplLimit minus ApplZone finds its partition. Where the
   three do not fit there together, the stack and the world are mapped alone and the zone finds its own room. */
static enum classic_status build_stack_and_world(const struct classic_host *host, const struct classic_options *opt,
	const struct classic_code0 *c, struct classic_image *img, struct classic_error *err)
{
	uint32_t a5_at = (c->below + 3) & ~3u;  /* A5 is long aligned; below is whatever the linker said */
	uint32_t size = opt->stack_size ? opt->stack_size : CLASSIC_DEFAULT_STACK;
	uint32_t stack_len, world_len, heap_len;
	uint64_t room;
	struct classic_region all;

	if (size < STACK_MIN)
		return classic_fail(err, CLASSIC_ERR_ARG, "a stack of %u bytes is under the %u of a Mac Plus", size, STACK_MIN);
	stack_len = rounded(size);
	world_len = rounded(a5_at + c->above);
	if (!stack_len || !world_len || stack_len > UINT32_MAX - world_len)
		return classic_fail(err, CLASSIC_ERR_HOST, "a stack of %u bytes and an A5 world of %u bytes do not fit the 32-bit guest", size,
			a5_at + c->above);
	heap_len = rounded(img->partition_size);
	room = (uint64_t)heap_len + CLASSIC_ZONE_HEADROOM;
	img->heap = (struct classic_region){ 0 };
	if (heap_len && room + stack_len + world_len <= UINT32_MAX - CLASSIC_PAGE_SIZE + 1
		&& !classic_map(host, img->addr24 ? img->address_limit : CLASSIC_RAM_LIMIT, (uint32_t)(room + stack_len + world_len), &all, err)) {
		img->heap = (struct classic_region){ all.host, all.address, (uint32_t)room };
		all.host += room;
		all.address += (uint32_t)room;
	} else if (classic_map(host, img->address_limit, stack_len + world_len, &all, err))
		return err->status;
	img->stack = (struct classic_region){ all.host, all.address, stack_len };
	img->world = (struct classic_region){ all.host + stack_len, all.address + stack_len, world_len };
	if ((uint64_t)img->world.address + img->world.length > 0xFFFFFFF0u)
		return classic_fail(err, CLASSIC_ERR_HOST, "the host put the A5 world at the very top of the 32-bit guest");
	img->a5 = img->world.address + a5_at;
	img->jt_offset = c->jt_offset;
	img->jt_length = c->jt_length;
	memcpy(img->world.host + a5_at + c->jt_offset, c->jt, c->jt_length);
	img->pc = img->a5 + c->jt_offset + 2;  /* the first entry; its last 6 bytes always run (Segment Manager, "The Jump Table") */
	img->a7 = img->world.address;
	/* CurStackBase is where the globals below A5 begin: A5 minus their length, which is not the start of the region when the length is not a
	   multiple of 4 (A5 stays long aligned). The data initialisation of some development systems expands the initial values from
	   CurStackBase and stops when its pointer reaches A5 exactly, so a base 2 bytes too low lets it run on past A5. */
	img->stack_base = img->a5 - c->below;
	/* the heap may not grow into the stack: StackSpace is SP - ApplLimit. With the heap under the stack, ApplLimit is the end of its
	   partition, and the headroom above it is free for the stack until SetApplLimit gives it to the heap. */
	img->appl_limit = img->heap.length ? img->heap.address + heap_len : img->stack.address;
	return CLASSIC_OK;
}

enum classic_status classic_build_world(const struct classic_host *host, const struct classic_options *opt,
	const struct classic_code0 *c, struct classic_image *img, struct classic_error *err)
{
	img->sr = CLASSIC_START_SR;
	return build_stack_and_world(host, opt, c, img, err);
}
