/* SPDX-License-Identifier: GPL-3.0-only */
/* The host adapter of classic_cfm68k_load.h. */
#include <string.h>

#include "classic_be.h"
#include "classic_cfm68k.h"
#include "classic_cfm68k_load.h"
#include "classic_internal.h"
#include "classic_mm.h"

static int adapter_map(void *ctx, uint32_t length, uint8_t **host, uint32_t *address)
{
	struct classic_cfm68k_adapter *a = ctx;
	struct classic_region r;

	if (classic_map(a->ch, a->img->address_limit, length, &r, &a->map_err) != CLASSIC_OK)
		return 0;
	*host = r.host;
	*address = r.address;
	return 1;
}

static const char *adapter_map_failure(void *ctx)
{
	struct classic_cfm68k_adapter *a = ctx;

	return a->map_err.message;
}

static int adapter_protect(void *ctx, uint8_t *host, uint32_t length, unsigned prot)
{
	(void)ctx; (void)host; (void)length; (void)prot;
	return 1;
}

static void adapter_flush(void *ctx, uint32_t address, uint32_t length)
{
	(void)ctx; (void)address; (void)length;
}

void classic_cfm68k_host_init(struct classic_cfm68k_adapter *a, const struct classic_image *img, const struct classic_host *ch)
{
	memset(a, 0, sizeof *a);
	a->img = img;
	a->ch = ch;
	a->host.ctx = a;
	a->host.runs_m68k = 1;
	a->host.map = adapter_map;
	a->host.protect = adapter_protect;
	a->host.flush = adapter_flush;
	a->host.map_failure = adapter_map_failure;
}

#define VECTOR_BYTES 12u  /* an application transition vector: code, A5, third word (RT Figure 9-3) */

static int in_other_section(const struct cfm_fragment *f, uint32_t data_at, uint32_t address)
{
	uint32_t i;

	for (i = 0; i < f->section_count; i++)
		if (f->section_address[i] != 0 && f->section_address[i] != data_at && address >= f->section_address[i]
			&& address - f->section_address[i] < f->section_size[i])
			return 1;
	return 0;
}

static enum classic_status check_vector(const struct classic_image *img, const struct cfm_fragment *f, uint32_t data_at,
	const char *which, uint32_t vector, struct classic_error *err)
{
	const uint8_t *p = classic_image_at(img, vector, VECTOR_BYTES);
	uint32_t code, a5;

	if (!p)
		return classic_fail(err, CLASSIC_ERR_RESOURCE, "the CFM-68K %s vector at 0x%08x is not in the application's world", which,
			vector);
	code = classic_get32(p);
	a5 = classic_get32(p + 4);
	if (a5 != img->a5)
		return classic_fail(err, CLASSIC_ERR_RESOURCE,
			"the CFM-68K %s vector holds A5 0x%08x but the application's world has A5 at 0x%08x: the container's A5 offset and rseg 0's "
			"below-A5 size disagree", which, a5, img->a5);
	if (!in_other_section(f, data_at, code))
		return classic_fail(err, CLASSIC_ERR_RESOURCE, "the CFM-68K %s vector's code address 0x%08x is not in a section of the container other than its data section", which,
			code);
	return CLASSIC_OK;
}

enum classic_status classic_cfm68k_load(const struct classic_image *img, const struct classic_res *res, const struct cfm_host *host,
	struct classic_cfm68k_app *app, struct classic_error *err)
{
	struct classic_cfm68k_rseg r;
	struct cfm_placement pl;
	struct cfm_error cerr;
	struct cfm_fragment frag;
	char why[200];
	uint32_t below, world_end;

	memset(app, 0, sizeof *app);
	if (classic_cfm68k_find(res, &r, err) != CLASSIC_OK)
		return err->status;
	below = img->a5 - img->world.address;
	if (r.below_a5 > below)
		return classic_fail(err, CLASSIC_ERR_RESOURCE, "rseg 0 asks for %u bytes below A5, over the %u the application's world has",
			r.below_a5, below);
	world_end = img->world.address + img->world.length;
	pl.address = img->a5 - r.below_a5;
	pl.length = world_end - pl.address;
	pl.host = classic_image_at(img, pl.address, pl.length);
	if (!pl.host)
		return classic_fail(err, CLASSIC_ERR_RESOURCE, "the application's world has no region for the CFM-68K data section");
	if (cfm_prepare_placed(r.container, r.length, host, &pl, &frag, &cerr) != CFM_OK) {
		cfm_error_message(&cerr, why, sizeof why);
		return classic_fail(err, CLASSIC_ERR_RESOURCE, "the CFM-68K container cannot be prepared: %s", why);
	}
	if (!frag.entries.main.present) {
		cfm_fragment_free(&frag);
		return classic_fail(err, CLASSIC_ERR_RESOURCE, "the CFM-68K container has no main routine");
	}
	if (check_vector(img, &frag, pl.address, "main", frag.entries.main.address, err) != CLASSIC_OK
		|| (frag.entries.init.present
			&& check_vector(img, &frag, pl.address, "init", frag.entries.init.address, err) != CLASSIC_OK)) {
		cfm_fragment_free(&frag);
		return err->status;
	}
	/* Mixed Mode tells a transition vector from code by the worlds a loader registered (GUESS C84); registered last, so that a failed load leaves none */
	if (!classic_mm_register_world(pl.address, pl.length, img->a5)) {
		cfm_fragment_free(&frag);
		return classic_fail(err, CLASSIC_ERR_RESOURCE,
			"the CFM-68K data section at 0x%08x (%u bytes) cannot be registered for Mixed Mode: it overlaps a registered one or the table is full",
			pl.address, pl.length);
	}
	app->fragment = frag;
	app->last_code = r.last_code;
	app->world_start = pl.address;
	return CLASSIC_OK;
}

void classic_cfm68k_free(struct classic_cfm68k_app *app)
{
	if (app->world_start)
		classic_mm_unregister_world(app->world_start);
	cfm_fragment_free(&app->fragment);
	memset(app, 0, sizeof *app);
}
