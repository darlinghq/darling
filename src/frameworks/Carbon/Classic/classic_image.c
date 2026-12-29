/* SPDX-License-Identifier: GPL-3.0-only */
#include "classic_image.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "classic_addressing.h"
#include "classic_internal.h"

enum classic_status classic_fail(struct classic_error *err, enum classic_status status, const char *fmt, ...)
{
	va_list ap;

	err->status = status;
	va_start(ap, fmt);
	vsnprintf(err->message, sizeof err->message, fmt, ap);
	va_end(ap);
	return status;
}

enum classic_status classic_map(const struct classic_host *host, uint64_t limit, uint32_t length, struct classic_region *r,
	struct classic_error *err)
{
	uint64_t rounded = ((uint64_t)length + CLASSIC_PAGE_SIZE - 1) & ~(uint64_t)(CLASSIC_PAGE_SIZE - 1);

	if (rounded == 0 || rounded > UINT32_MAX - CLASSIC_PAGE_SIZE + 1)
		return classic_fail(err, CLASSIC_ERR_HOST, "a region of %u bytes does not fit the 32-bit guest", length);
	if (!host->map(host->ctx, (uint32_t)rounded, &r->host, &r->address) || !r->host)
		return classic_fail(err, CLASSIC_ERR_HOST, "the host could not map %llu bytes of guest memory",
			(unsigned long long)rounded);
	if (r->address % CLASSIC_PAGE_SIZE)
		return classic_fail(err, CLASSIC_ERR_HOST,
			"the host mapped %llu bytes at 0x%08x, which is unaligned, not a multiple of the page size",
			(unsigned long long)rounded, r->address);
	if (r->address < CLASSIC_LOWMEM_SIZE)
		return classic_fail(err, CLASSIC_ERR_HOST,
			"the host mapped %llu bytes at 0x%08x, inside the low-memory block the engine redirects accesses below 64 KiB to",
			(unsigned long long)rounded, r->address);
	if ((uint64_t)r->address + rounded > limit)
		return classic_fail(err, CLASSIC_ERR_HOST,
			"the host mapped %llu bytes at 0x%08x, ending above 0x%llx, which a CPU of this model cannot reach",
			(unsigned long long)rounded, r->address, (unsigned long long)limit);
	r->length = (uint32_t)rounded;
	return CLASSIC_OK;
}

static uint8_t *region_at(const struct classic_region *r, uint32_t address, uint32_t length)
{
	if (r->host && address >= r->address && length <= r->length && address - r->address <= r->length - length)
		return r->host + (address - r->address);
	return NULL;
}

uint8_t *classic_image_at(const struct classic_image *img, uint32_t address, uint32_t length)
{
	const struct classic_region *regions[] = { &img->support, &img->spare, &img->world, &img->stack, &img->app_files, &img->sound };
	uint8_t *p;
	size_t i;

	if (address < CLASSIC_LOWMEM_SIZE)
		return length <= CLASSIC_LOWMEM_SIZE - address && img->lowmem.host ? img->lowmem.host + address : NULL;
	for (i = 0; i < sizeof regions / sizeof regions[0]; i++)
		if ((p = region_at(regions[i], address, length)))
			return p;
	for (i = 0; i < img->nextra; i++)
		if ((p = region_at(&img->extra[i], address, length)))
			return p;
	return NULL;
}

int classic_image_add_region(struct classic_image *img, uint8_t *host, uint32_t address, uint32_t length)
{
	if (img->nextra >= CLASSIC_IMAGE_EXTRA)
		return 0;
	img->extra[img->nextra++] = (struct classic_region){ host, address, length };
	return 1;
}

void classic_image_free(struct classic_image *img)
{
	free(img->stubs);
	img->stubs = NULL;
}

enum classic_status classic_build_image(const struct classic_host *host, const struct classic_options *opt,
	struct classic_image *out, struct classic_error *err)
{
	struct classic_code0 code0;
	enum classic_kind kind;

	memset(out, 0, sizeof *out);
	memset(err, 0, sizeof *err);
	if (!host || !host->map || !host->warn || !opt || !opt->app_name || !opt->res || !opt->res->get)
		return classic_fail(err, CLASSIC_ERR_ARG, "the host seam and the options must be complete");
	if (opt->model < CLASSIC_MODEL_68000 || opt->model > CLASSIC_MODEL_68040 || opt->model % 10)
		return classic_fail(err, CLASSIC_ERR_ARG, "%d is not a 68k model the engine runs", (int)opt->model);
	if (classic_kind(opt->res, &kind, err))
		return err->status;
	if (kind == CLASSIC_KIND_PPC)
		return classic_fail(err, CLASSIC_ERR_PPC, "%s has a PowerPC fragment: run it with LaunchCFMApp", opt->app_name);
	if (kind == CLASSIC_KIND_CFM68K && opt->model < CLASSIC_MODEL_68020)
		return classic_fail(err, CLASSIC_ERR_MODEL, "%s is a CFM-68K application, which needs a 68020 or later (Mac OS Runtime "
			"Architectures, p. 3-10); the model is %d", opt->app_name, (int)opt->model);
	if (classic_read_size(host, opt->res, out, err) || classic_read_code0(opt->res, &code0, err))
		return err->status;
	if (classic_addressing_choose(opt->model, out->size_found, out->size_flags, opt->carries_powerpc, opt->addressing, &out->addr24, err))
		return err->status;
	classic_warn_addressing(host, opt, out);
	/* 24 address bits before the 68020, and for an application that is not 32-bit clean on a later one */
	out->address_limit = out->addr24 ? 1ull << 24 : 1ull << 32;
	if (host->low)  /* the guest memory of a 32-bit application is low too: the address space of the Macs of its time, see classic_launch.c */
		host->low(host->ctx);
	if (classic_map(host, out->address_limit, CLASSIC_LOWMEM_SIZE, &out->lowmem, err) || classic_build_traps(host, opt->model, out, err)
		|| classic_build_world(host, opt, &code0, out, err))
		return err->status;
	/* CODE 0 of a CFM-68K application sizes the jump table as its start-up entry only (RT Figure 9-4); the table the
	   application uses is in the data section, up to the end of the A5 world (GUESS C72). */
	if (kind == CLASSIC_KIND_CFM68K)
		out->jt_length = code0.above - code0.jt_offset;
	if (classic_lowmem_init(out, opt, err))
		return err->status;
	return classic_lowmem_sound_buffers(host, out, err);
}
