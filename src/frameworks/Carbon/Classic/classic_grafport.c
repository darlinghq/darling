/* SPDX-License-Identifier: GPL-3.0-only */
/* Sources: Inside Macintosh: Imaging With QuickDraw, ch. 2 (GrafPort) and ch. 4 (CGrafPort);
   Multiversal defs/QuickDraw.yaml (MIT). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "classic_grafport_internal.h"
#include "classic_internal.h"

#define RGN_BYTES 10u  /* a rectangular region: rgnSize and rgnBBox */
#define AUX_CGRAF_BYTES (CLASSIC_AUX_CGRAF_TAKEN + CLASSIC_PIXMAP_SIZE)

static struct classic_grafport *installed;

void classic_grafport_install(struct classic_grafport *gp)
{
	installed = gp;
}

struct classic_grafport *classic_grafport_active(void)
{
	if (!installed) {
		fputs("classic: a QuickDraw port trap ran with no grafport manager installed\n", stderr);
		abort();
	}
	return installed;
}

/* The grafport manager of a 68k launch, or NULL where there is none (a PowerPC application's 68K routines: its ports are Carbon's) */
struct classic_grafport *classic_grafport_installed(void)
{
	return installed;
}

struct classic_grafport_entry *classic_grafport_find_shadow(struct classic_grafport *gp, const void *shadow_host)
{
	size_t i;

	if (!shadow_host)
		return NULL;
	for (i = 0; i < gp->count; i++)
		if (gp->entries[i].shadow_host == shadow_host)
			return &gp->entries[i];
	return NULL;
}

struct classic_grafport_entry *classic_grafport_find_carbon(struct classic_grafport *gp, const void *carbon_port)
{
	size_t i;

	if (!carbon_port)
		return NULL;
	for (i = 0; i < gp->count; i++)
		if (gp->entries[i].carbon_port == carbon_port)
			return &gp->entries[i];
	return NULL;
}

int classic_grafport_is_record(struct classic_grafport *gp, void *port)
{
	return port != NULL && gp->qd->is_record != NULL && gp->qd->is_record(gp->qd->ctx, port)
		&& (!gp->qd->is_valid_port || gp->qd->is_valid_port(gp->qd->ctx, port));
}

void classic_grafport_update_slot(struct classic_grafport *gp)
{
	if (gp->the_port_slot)
		classic_put32(gp->the_port_slot, classic_grafport_current(gp));
}

static uint16_t graf_rowbytes(struct classic_qd_rect b, int is_color)
{
	int32_t w = (int32_t)b.right - (int32_t)b.left;
	uint32_t bytes = w > 0 ? (is_color ? (uint32_t)w * 4u : ((uint32_t)w + 7u) / 8u) : 0u;
	return (uint16_t)(((bytes + 1u) & ~1u) & 0x3FFEu);
}

/* The pixel map in the shadow is what the Carbon port has: only what the program changes from now on is taken over */
void classic_grafport_note_pixmap(struct classic_grafport_entry *e)
{
	if (e->is_color && e->aux)
		memcpy(e->aux + CLASSIC_AUX_CGRAF_TAKEN, e->aux + CLASSIC_AUX_CGRAF_PIXMAP, CLASSIC_PIXMAP_SIZE);
}

/* The bytes of the region a handle of the shadow holds (NULL if it has none or the handle is empty) */
uint8_t *classic_grafport_region(const struct classic_grafport *gp, const void *handle)
{
	uint32_t at;

	if (!handle)
		return NULL;
	at = classic_get32(handle);
	if (gp->env->addr_mask)
		at &= gp->env->addr_mask;
	return at ? cg_host(gp->env, at) : NULL;
}

/* Makes a region handle hold the rectangle; a region that the program grew goes back to 10 bytes */
void classic_grafport_set_region(const struct classic_grafport *gp, void *handle, struct classic_qd_rect r)
{
	uint8_t *rgn;

	if (!handle)
		return;
	gp->carbon->set_handle_size(gp->carbon->ctx, handle, RGN_BYTES);
	rgn = classic_grafport_region(gp, handle);
	if (rgn) {
		classic_put16(rgn, CLASSIC_RGN_SIZE);
		classic_gp_put_rect(rgn + 2, r);
	}
}

uint32_t classic_grafport_region_sum(const struct classic_grafport *gp, void *handle)
{
	const uint8_t *rgn = handle ? classic_grafport_region(gp, handle) : NULL;
	uint32_t sum = 2166136261u;  /* FNV-1a */
	uint16_t size, i;

	if (!rgn)
		return 0;
	/* a region's first word is its size in bytes (Inside Macintosh: Imaging With QuickDraw, "Region") */
	size = classic_get16(rgn);
	for (i = 0; i < size; i++)
		sum = (sum ^ rgn[i]) * 16777619u;
	return sum;
}

static void write_aux(const struct classic_grafport *gp, struct classic_grafport_entry *e, struct classic_qd_rect bounds)
{
	uint32_t ag;

	classic_grafport_set_region(gp, e->vis_rgn, bounds);
	classic_grafport_set_region(gp, e->clip_rgn, (struct classic_qd_rect){ -32767, -32767, 32767, 32767 });
	e->vis_taken = classic_grafport_region_sum(gp, e->vis_rgn);
	e->clip_taken = classic_grafport_region_sum(gp, e->clip_rgn);
	if (!e->aux)
		return;
	ag = cg_guest(gp->env, e->aux);
	if (e->is_color) {
		uint8_t *pm = e->aux + 32;

		classic_put32(e->aux + 28, ag + 32u);
		memset(pm, 0, CLASSIC_PIXMAP_SIZE);
		classic_put16(pm + CLASSIC_PM_ROWBYTES, (uint16_t)(0x8000u | graf_rowbytes(bounds, 1)));
		classic_gp_put_rect(pm + CLASSIC_PM_BOUNDS, bounds);
		classic_put32(pm + CLASSIC_PM_HRES, 0x00480000u);
		classic_put32(pm + CLASSIC_PM_VRES, 0x00480000u);
		classic_put16(pm + CLASSIC_PM_PIXELTYPE, 16u);
		classic_put16(pm + CLASSIC_PM_PIXELSIZE, 32u);
		classic_put16(pm + CLASSIC_PM_CMPCOUNT, 4u);
		classic_put16(pm + CLASSIC_PM_CMPSIZE, 8u);
		classic_grafport_note_pixmap(e);
	}
}

void classic_grafport_init_shadow(const struct classic_grafport *gp, struct classic_grafport_entry *e,
	struct classic_qd_rect bounds)
{
	uint8_t *s = e->shadow_host;
	uint32_t ag = e->aux ? cg_guest(gp->env, e->aux) : 0u;

	memset(s, 0, CLASSIC_GRAFPORT_SIZE);
	write_aux(gp, e, bounds);
	classic_gp_put_rect(s + CLASSIC_GP_PORTRECT, bounds);
	if (e->vis_rgn)
		classic_put32(s + CLASSIC_GP_VISRGN, cg_guest(gp->env, e->vis_rgn));
	if (e->clip_rgn)
		classic_put32(s + CLASSIC_GP_CLIPRGN, cg_guest(gp->env, e->clip_rgn));
	classic_put16(s + CLASSIC_GP_PNSIZE, 1u);
	classic_put16(s + CLASSIC_GP_PNSIZE + 2, 1u);
	classic_put16(s + CLASSIC_GP_PNMODE, 8u);   /* patCopy */
	classic_put16(s + CLASSIC_GP_TXMODE, 1u);   /* srcOr */
	classic_put32(s + CLASSIC_GP_FGCOLOR, 33u); /* blackColor */
	classic_put32(s + CLASSIC_GP_BKCOLOR, 30u); /* whiteColor */
	if (e->is_color) {
		if (ag)
			classic_put32(s + CLASSIC_CGP_PORTPIXMAP, ag + 28u);
		classic_put16(s + CLASSIC_CGP_PORTVERSION, CLASSIC_CGRAFPORT_VERSION);
		classic_put16(s + CLASSIC_CGP_PNLOCHFRAC, 0x8000u);
		classic_put16(s + CLASSIC_CGP_RGBBKCOLOR, 0xFFFFu);
		classic_put16(s + CLASSIC_CGP_RGBBKCOLOR + 2, 0xFFFFu);
		classic_put16(s + CLASSIC_CGP_RGBBKCOLOR + 4, 0xFFFFu);
	} else {
		classic_put16(s + CLASSIC_GP_PORTBITS_ROWBYTES, graf_rowbytes(bounds, 0));
		classic_gp_put_rect(s + CLASSIC_GP_PORTBITS_BOUNDS, bounds);
		memset(s + CLASSIC_GP_FILLPAT, 0xFF, 8);
		memset(s + CLASSIC_GP_PNPAT, 0xFF, 8);
		memcpy(e->bits_taken, s + CLASSIC_GP_PORTBITS, CLASSIC_BITMAP_SIZE);
	}
	e->base = (struct classic_qd_state){
		.port_rect = bounds, .pix_bounds = bounds, .pn_size = { 1, 1 }, .pn_mode = 8, .tx_mode = 1,
		.pn_loc_h_frac = (int16_t)(e->is_color ? 0x8000 : 0),
		.bk_rgb = { 0xFFFFu, 0xFFFFu, 0xFFFFu }, .fg_index = 33, .bk_index = 30, .fg_qd = 33, .bk_qd = 30,
	};
}

static struct classic_grafport_entry *newest_of(struct classic_grafport *gp, const void *carbon_port)
{
	size_t i;

	for (i = gp->count; i > 0; i--)
		if (gp->entries[i - 1].carbon_port == carbon_port)
			return &gp->entries[i - 1];
	return NULL;
}

void classic_grafport_remove(struct classic_grafport *gp, struct classic_grafport_entry *e)
{
	size_t idx = (size_t)(e - gp->entries);

	if (gp->qd && gp->qd->get_port(gp->qd->ctx) == e->carbon_port)
		gp->qd->set_port(gp->qd->ctx, NULL);
	/* a port that has a newer record (OpenPort again) keeps that record's address */
	if (gp->qd && gp->qd->set_program_address && newest_of(gp, e->carbon_port) == e
		&& (!gp->qd->is_valid_port || gp->qd->is_valid_port(gp->qd->ctx, e->carbon_port)))
		gp->qd->set_program_address(gp->qd->ctx, e->carbon_port, NULL);
	if (e->pixels_cookie && gp->qd && gp->qd->dispose_pixels)
		gp->qd->dispose_pixels(gp->qd->ctx, e->pixels_cookie);
	if (e->owns_carbon && e->carbon_port && gp->qd && gp->qd->dispose_port
		&& (!gp->qd->is_valid_port || gp->qd->is_valid_port(gp->qd->ctx, e->carbon_port)))
		gp->qd->dispose_port(gp->qd->ctx, e->carbon_port);
	if (gp->carbon && gp->carbon->dispose_handle) {
		if (e->vis_rgn)
			gp->carbon->dispose_handle(gp->carbon->ctx, e->vis_rgn);
		if (e->clip_rgn)
			gp->carbon->dispose_handle(gp->carbon->ctx, e->clip_rgn);
	}
	if (gp->carbon && gp->carbon->dispose_ptr) {
		if (e->aux)
			gp->carbon->dispose_ptr(gp->carbon->ctx, e->aux);
		if (e->owns_shadow && e->shadow_host)
			gp->carbon->dispose_ptr(gp->carbon->ctx, e->shadow_host);
	}
	if (idx + 1 < gp->count)
		gp->entries[idx] = gp->entries[gp->count - 1];
	gp->count--;
}

struct classic_grafport_entry *classic_grafport_add(struct classic_grafport *gp, uint8_t *shadow_host,
	void *carbon_port, int is_color, int owns_shadow, int owns_carbon, struct classic_qd_rect bounds)
{
	struct classic_grafport_entry *e;
	uint8_t *aux = NULL;
	void *vis_rgn = NULL, *clip_rgn = NULL;

	if (gp->count == gp->cap) {
		size_t ncap = gp->cap ? gp->cap * 2u : 16u;
		struct classic_grafport_entry *n = realloc(gp->entries, ncap * sizeof *n);

		if (!n)
			return NULL;
		gp->entries = n;
		gp->cap = ncap;
	}
	if (gp->carbon && gp->carbon->new_handle) {
		vis_rgn = gp->carbon->new_handle(gp->carbon->ctx, RGN_BYTES, 1);
		clip_rgn = gp->carbon->new_handle(gp->carbon->ctx, RGN_BYTES, 1);
		if (!vis_rgn || !clip_rgn)
			goto fail;
	}
	if (is_color && gp->carbon && gp->carbon->new_ptr) {
		aux = gp->carbon->new_ptr(gp->carbon->ctx, (int32_t)AUX_CGRAF_BYTES, 1);
		if (!aux)
			goto fail;
	}
	e = &gp->entries[gp->count++];
	*e = (struct classic_grafport_entry){
		.shadow_guest = cg_guest(gp->env, shadow_host), .shadow_host = shadow_host, .aux = aux,
		.vis_rgn = vis_rgn, .clip_rgn = clip_rgn,
		.carbon_port = carbon_port, .is_color = (uint8_t)is_color,
		.owns_shadow = (uint8_t)owns_shadow, .owns_carbon = (uint8_t)owns_carbon,
	};
	classic_grafport_init_shadow(gp, e, bounds);
	if (gp->qd && gp->qd->set_program_address)
		gp->qd->set_program_address(gp->qd->ctx, carbon_port, shadow_host);
	return e;
fail:
	if (vis_rgn && gp->carbon->dispose_handle)
		gp->carbon->dispose_handle(gp->carbon->ctx, vis_rgn);
	if (clip_rgn && gp->carbon->dispose_handle)
		gp->carbon->dispose_handle(gp->carbon->ctx, clip_rgn);
	return NULL;
}

enum classic_status classic_grafport_init(struct classic_grafport *gp, const struct classic_qd_host *qd,
	const struct classic_carbon *carbon, const struct classic_glue_env *env, struct classic_error *err)
{
	if (!qd || !env)
		return classic_fail(err, CLASSIC_ERR_ARG, "classic_grafport_init requires qd and env");
	*gp = (struct classic_grafport){
		.qd = qd, .carbon = carbon, .env = env, .sync_entry = classic_grafport_sync_entry,
	};
	return CLASSIC_OK;
}

void classic_grafport_free(struct classic_grafport *gp)
{
	while (gp->count)
		classic_grafport_remove(gp, &gp->entries[gp->count - 1]);
	free(gp->entries);
	memset(gp, 0, sizeof *gp);
}

void classic_grafport_set_the_port_slot(struct classic_grafport *gp, uint8_t *slot)
{
	gp->the_port_slot = slot;
	classic_grafport_update_slot(gp);
}

void classic_grafport_set_rand_seed_slot(struct classic_grafport *gp, uint8_t *slot)
{
	gp->rand_seed_slot = slot;
	if (slot && gp->qd && gp->qd->get_rand_seed) {
		gp->rand_seed_base = gp->qd->get_rand_seed(gp->qd->ctx);
		classic_put32(slot, (uint32_t)gp->rand_seed_base);
	}
}

void *classic_grafport_to_carbon(struct classic_grafport *gp, const void *shadow_host)
{
	struct classic_grafport_entry *e = gp ? classic_grafport_find_shadow(gp, shadow_host) : NULL;

	return e ? e->carbon_port : NULL;
}

uint32_t classic_grafport_from_carbon(struct classic_grafport *gp, const void *carbon_port)
{
	struct classic_grafport_entry *e = gp ? classic_grafport_find_carbon(gp, carbon_port) : NULL;

	return e ? e->shadow_guest : 0;
}

/* A window that the program made in its own storage is that storage to the program: the port it set is the port it gets back (Inside
   Macintosh: Imaging With QuickDraw, "GetPort"; Macintosh Toolbox Essentials, "NewWindow": the window record is the storage) */
uint32_t classic_grafport_record_guest(struct classic_grafport *gp, void *record)
{
	void *storage = classic_alias_count ? classic_alias_storage(record) : NULL;

	return cg_guest(gp->env, storage ? storage : record);
}

uint32_t classic_grafport_current(struct classic_grafport *gp)
{
	struct classic_grafport_entry *e;

	if (!gp || !gp->qd)
		return 0;
	void *cur = gp->qd->get_port(gp->qd->ctx);

	e = classic_grafport_find_carbon(gp, cur);
	if (e == NULL && classic_grafport_is_record(gp, cur))
		return classic_grafport_record_guest(gp, cur);
	return e && (!gp->qd->is_valid_port || gp->qd->is_valid_port(gp->qd->ctx, e->carbon_port)) ? e->shadow_guest : 0;
}
