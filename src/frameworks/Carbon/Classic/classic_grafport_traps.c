/* SPDX-License-Identifier: GPL-3.0-only */
/* Sources: Inside Macintosh: Imaging With QuickDraw, ch. 2 (OpenPort 2-36, InitPort 2-38, ClosePort 2-40, SetPort,
   GetPort) and ch. 4 (OpenCPort 4-62, InitCPort 4-64, CloseCPort 4-67); Inside Macintosh
   volume V (CloseCPort V-68, its trap word in Appendix C V-603). */
#include <string.h>
#include "classic_grafport_internal.h"

static int drop_if_stale(struct classic_grafport *gp, struct classic_grafport_entry *e)
{
	if (!e || !gp->qd->is_valid_port || gp->qd->is_valid_port(gp->qd->ctx, e->carbon_port))
		return 0;
	e->owns_carbon = 0;
	classic_grafport_remove(gp, e);
	classic_grafport_update_slot(gp);
	return 1;
}

uint32_t classic_grafport_wrap(struct classic_grafport *gp, void *carbon_port, void *caller_storage,
	int is_color, int owns_carbon)
{
	struct classic_grafport_entry *e;
	struct classic_qd_rect bounds = { 0, 0, CLASSIC_GP_DEFAULT_H, CLASSIC_GP_DEFAULT_W };
	uint8_t *storage = caller_storage;
	int owns_shadow = 0;

	if (!gp || !carbon_port)
		return 0;
	if (gp->qd->is_valid_port && !gp->qd->is_valid_port(gp->qd->ctx, carbon_port)) {
		drop_if_stale(gp, classic_grafport_find_carbon(gp, carbon_port));
		return 0;
	}
	if ((e = classic_grafport_find_carbon(gp, carbon_port)) != NULL)
		return e->shadow_guest;
	if (storage && (e = classic_grafport_find_shadow(gp, storage)) != NULL)
		classic_grafport_remove(gp, e);
	if (!storage) {
		if (!gp->carbon || !gp->carbon->new_ptr)
			return 0;
		storage = gp->carbon->new_ptr(gp->carbon->ctx, CLASSIC_GRAFPORT_SIZE, 1);
		if (!storage)
			return 0;
		owns_shadow = 1;
	}
	if (gp->qd->get_pix_bounds)
		gp->qd->get_pix_bounds(gp->qd->ctx, carbon_port, &bounds);
	else if (gp->qd->get_port_bounds)
		gp->qd->get_port_bounds(gp->qd->ctx, carbon_port, &bounds);
	e = classic_grafport_add(gp, storage, carbon_port, is_color, owns_shadow, owns_carbon, bounds);
	if (!e) {
		if (owns_shadow)
			gp->carbon->dispose_ptr(gp->carbon->ctx, storage);
		return 0;
	}
	if (gp->sync_entry)
		gp->sync_entry(gp, e, 1);
	return e->shadow_guest;
}

void classic_grafport_unwrap(struct classic_grafport *gp, uint32_t shadow_guest)
{
	struct classic_grafport_entry *e;

	if (!gp || !shadow_guest)
		return;
	e = classic_grafport_find_shadow(gp, cg_host(gp->env, shadow_guest));
	if (!e)
		return;
	classic_grafport_remove(gp, e);
	classic_grafport_update_slot(gp);
}

/* The new port's pixels are the screen's: portBits is the screen's BitMap (a CGrafPort's portPixMap, the main device's pixel map) and the
   port rectangle is the screen's, so that what the program draws into the port is on the screen (Inside Macintosh: Imaging With
   QuickDraw, "OpenPort" and "OpenCPort"). The shadow shows the screen's own address, row size and bounds. */
static void use_screen(struct classic_grafport *gp, struct classic_grafport_entry *e, const struct classic_qd_screen *screen)
{
	const uint8_t *pm = screen->pixmap;

	if (!gp->qd->use_screen(gp->qd->ctx, e->carbon_port))
		return;
	if (e->is_color) {
		if (e->aux) {
			memcpy(e->aux + CLASSIC_AUX_CGRAF_PIXMAP, pm, CLASSIC_PIXMAP_SIZE);
			classic_grafport_note_pixmap(e);
		}
	} else {
		classic_put32(e->shadow_host + CLASSIC_GP_PORTBITS, classic_get32(pm));
		classic_put16(e->shadow_host + CLASSIC_GP_PORTBITS_ROWBYTES, (uint16_t)(classic_get16(pm + CLASSIC_PM_ROWBYTES) & 0x3FFFu));
		classic_gp_put_rect(e->shadow_host + CLASSIC_GP_PORTBITS_BOUNDS, classic_gp_get_rect(pm + CLASSIC_PM_BOUNDS));
		memcpy(e->bits_taken, e->shadow_host + CLASSIC_GP_PORTBITS, CLASSIC_BITMAP_SIZE);
	}
}

/* A color port's pixel map is a copy of the current graphics device's, its color table the handle of the device's (Inside Macintosh:
   Imaging With QuickDraw, "InitCPort": a program that wants an offscreen port with a color table of its own makes a device, sets it as the
   current device and then opens the port). For the main screen use_screen has done that; a device the program made is copied into the
   shadow's map and not noted, so that the Carbon port takes it over at the next sync, once it can hold its rows. */
static void use_device(struct classic_grafport *gp, struct classic_grafport_entry *e)
{
	const uint8_t *pm = gp->qd->device_pixmap ? gp->qd->device_pixmap(gp->qd->ctx) : NULL;

	if (pm && e->aux)
		memcpy(e->aux + CLASSIC_AUX_CGRAF_PIXMAP, pm, CLASSIC_PIXMAP_SIZE);
}

static void open_port(void *port, int is_color)
{
	struct classic_grafport *gp = classic_grafport_active();
	struct classic_qd_rect bounds = { 0, 0, CLASSIC_GP_DEFAULT_H, CLASSIC_GP_DEFAULT_W };
	struct classic_grafport_entry *old, *e;
	struct classic_qd_screen screen;
	size_t old_idx;
	void *cp;
	int on_screen = gp->qd->screen_view && gp->qd->use_screen && gp->qd->screen_view(gp->qd->ctx, &screen);

	if (!port || !cg_guest(gp->env, port))
		return;
	if (on_screen)
		bounds = screen.rect;
	cp = gp->qd->new_port(gp->qd->ctx, &bounds, is_color);
	if (!cp)
		return;
	old = classic_grafport_find_shadow(gp, port);
	old_idx = old ? (size_t)(old - gp->entries) : (size_t)-1;
	e = classic_grafport_add(gp, port, cp, is_color, 0, 1, bounds);
	if (!e) {
		if (gp->qd->dispose_port)
			gp->qd->dispose_port(gp->qd->ctx, cp);
		return;
	}
	if (old_idx != (size_t)-1) {
		classic_grafport_remove(gp, &gp->entries[old_idx]);
		e = classic_grafport_find_shadow(gp, port);
	}
	gp->qd->set_port(gp->qd->ctx, cp);
	if (on_screen && e)
		use_screen(gp, e, &screen);
	if (is_color && e)
		use_device(gp, e);
	if (gp->sync_entry && e)
		gp->sync_entry(gp, e, 1);
	classic_grafport_update_slot(gp);
}

static void init_port(void *port, int is_color)
{
	struct classic_grafport *gp = classic_grafport_active();
	struct classic_grafport_entry *e = classic_grafport_find_shadow(gp, port);
	struct classic_qd_rect bounds = { 0, 0, CLASSIC_GP_DEFAULT_H, CLASSIC_GP_DEFAULT_W };
	const struct classic_qd_host *q = gp->qd;

	if (!e || (int)e->is_color != is_color || drop_if_stale(gp, e))
		return;
	if (q->get_pix_bounds)
		q->get_pix_bounds(q->ctx, e->carbon_port, &bounds);
	else if (q->get_port_bounds)
		q->get_port_bounds(q->ctx, e->carbon_port, &bounds);
	if (q->set_port_bounds) q->set_port_bounds(q->ctx, e->carbon_port, &bounds);
	if (q->set_pen_location) q->set_pen_location(q->ctx, e->carbon_port, (struct classic_qd_point){ 0, 0 });
	if (q->set_pen_size) q->set_pen_size(q->ctx, e->carbon_port, (struct classic_qd_point){ 1, 1 });
	if (q->set_pen_mode) q->set_pen_mode(q->ctx, e->carbon_port, 8);
	if (q->set_pen_vis) q->set_pen_vis(q->ctx, e->carbon_port, 0);
	if (q->set_text_font) q->set_text_font(q->ctx, e->carbon_port, 0);
	if (q->set_text_face) q->set_text_face(q->ctx, e->carbon_port, 0);
	if (q->set_text_mode) q->set_text_mode(q->ctx, e->carbon_port, 1);
	if (q->set_text_size) q->set_text_size(q->ctx, e->carbon_port, 0);
	if (q->set_fore_color) q->set_fore_color(q->ctx, e->carbon_port, &(struct classic_qd_rgb){ 0, 0, 0 });
	if (q->set_back_color) q->set_back_color(q->ctx, e->carbon_port, &(struct classic_qd_rgb){ 0xFFFFu, 0xFFFFu, 0xFFFFu });
	if (is_color && q->set_frac_hpen) q->set_frac_hpen(q->ctx, e->carbon_port, (int16_t)0x8000);
	if (q->set_graf_procs) q->set_graf_procs(q->ctx, e->carbon_port, 0);
	classic_grafport_init_shadow(gp, e, bounds);
	q->set_port(q->ctx, e->carbon_port);
	classic_grafport_update_slot(gp);
}

/* ClosePort and CloseCPort are one routine: Inside Macintosh volume V lists CloseCPort under the trap word of _ClosePort (0xA87D,
   Appendix C "System Traps", V-603), and the record's own kind says what is released (V-68: a color port also gives up its pixel
   map, pixel patterns and grafVars; ClosePort, Imaging With QuickDraw 2-40: a basic port its two regions). So either call closes
   the port as the kind it was opened as. */
static void close_port(void *port)
{
	struct classic_grafport *gp = classic_grafport_active();
	struct classic_grafport_entry *e = classic_grafport_find_shadow(gp, port);

	if (!e)
		return;
	classic_grafport_remove(gp, e);
	classic_grafport_update_slot(gp);
}

void classic_OpenPort(void *port) { open_port(port, 0); }
void classic_InitPort(void *port) { init_port(port, 0); }
void classic_ClosePort(void *port) { close_port(port); }
void classic_OpenCPort(void *port) { open_port(port, 1); }
void classic_InitCPort(void *port) { init_port(port, 1); }
void classic_CloseCPort(void *port) { close_port(port); }

void classic_SetPort(void *port)
{
	struct classic_grafport *gp = classic_grafport_active();
	struct classic_grafport_entry *prev = classic_grafport_find_carbon(gp, gp->qd->get_port(gp->qd->ctx));
	struct classic_grafport_entry *next;

	if (drop_if_stale(gp, prev))
		prev = NULL;
	if (!port) {
		if (prev && gp->sync_entry)
			gp->sync_entry(gp, prev, 0);
		gp->qd->set_port(gp->qd->ctx, NULL);
		classic_grafport_update_slot(gp);
		return;
	}
	next = classic_grafport_find_shadow(gp, port);
	if (!next && classic_grafport_is_record(gp, port)) {
		/* a window or an offscreen world: the port is its own record */
		if (prev && gp->sync_entry)
			gp->sync_entry(gp, prev, 0);
		gp->qd->set_port(gp->qd->ctx, port);
		classic_grafport_update_slot(gp);
		return;
	}
	if (!next || drop_if_stale(gp, next))
		return;
	if (prev && prev != next && gp->sync_entry)
		gp->sync_entry(gp, prev, 0);
	gp->qd->set_port(gp->qd->ctx, next->carbon_port);
	if (gp->sync_entry)
		gp->sync_entry(gp, next, 1);
	classic_grafport_update_slot(gp);
}

/* SetPortBits stores the BitMap in the portBits field of the current port (Inside Macintosh: Imaging With QuickDraw, "SetPortBits"), so the
   program reads it back from its record, also while the BitMap has no base address yet: a program may set the row size and bounds first
   and put the address of its pixels into portBits afterwards. */
void classic_SetPortBits(void *bitmap)
{
	struct classic_grafport *gp = classic_grafport_active();
	const struct classic_qd_host *q = gp->qd;
	struct classic_grafport_entry *e = classic_grafport_find_carbon(gp, q->get_port(q->ctx));
	const uint8_t *bm = bitmap;
	struct classic_qd_rect bounds;
	uint32_t base;
	uint16_t row_bytes;

	if (!bm)
		return;
	if (e) {
		/* the high bit of rowBytes marks a PixMap, which is not a BitMap of this trap */
		if (e->is_color || drop_if_stale(gp, e) || (classic_get16(bm + 4) & 0xC000u) != 0)
			return;
		memcpy(e->shadow_host + CLASSIC_GP_PORTBITS, bm, CLASSIC_BITMAP_SIZE);
		classic_grafport_take_bits(gp, e);
		return;
	}
	base = classic_get32(bm);
	/* a program of 24-bit addressing may pass the baseAddr of a locked handle's dereference: the flag bits of its high byte are not an address */
	if (gp->env->addr_mask)
		base &= gp->env->addr_mask;
	row_bytes = classic_get16(bm + 4);
	bounds = classic_gp_get_rect(bm + 6);
	/* the high bit of rowBytes marks a PixMap; the BitMap of this trap has it clear, and 0x7FFF is the most a row can hold */
	if (base == 0 || (row_bytes & 0xC000u) != 0 || row_bytes == 0)
		return;
	/* a window of the Window Manager is its own record: its port takes the BitMap (or goes back to its own pixels) */
	void *cur = q->get_port(q->ctx);

	if (q->set_record_bits && classic_grafport_is_record(gp, cur))
		q->set_record_bits(q->ctx, cur, cg_host(gp->env, base), row_bytes, &bounds);
}

/* SetPortPix stores the handle in the portPixMap field of the current CGrafPort (Inside Macintosh: Imaging With QuickDraw, "SetPortPix"): the
   program passes the port's portBits to CopyBits, which finds the pixel map through that field, and reads the field back. The port
   takes the map over by the field (classic_grafport_sync_entry), at once or, when the program has not filled it in yet, later. */
void classic_SetPortPix(void *pm)
{
	struct classic_grafport *gp = classic_grafport_active();
	const struct classic_qd_host *q = gp->qd;
	void *cur = q->get_port(q->ctx);
	struct classic_grafport_entry *e = classic_grafport_find_carbon(gp, cur);

	if (!pm)
		return;
	if (e) {
		if (!e->is_color || drop_if_stale(gp, e))
			return;
		classic_put32(e->shadow_host + CLASSIC_CGP_PORTPIXMAP, cg_guest(gp->env, pm));
		classic_grafport_sync_entry(gp, e, 0);
		return;
	}
	/* a window or an offscreen world is its own record */
	if (q->set_port_pixmap && classic_grafport_is_record(gp, cur))
		q->set_port_pixmap(q->ctx, cur, pm);
}

void classic_GetPort(void *port_out)
{
	struct classic_grafport *gp = classic_grafport_active();
	void *cur;
	struct classic_grafport_entry *e;
	uint32_t guest = 0;

	if (!port_out)
		return;
	cur = gp->qd->get_port(gp->qd->ctx);
	if (cur) {
		e = classic_grafport_find_carbon(gp, cur);
		if (e && !drop_if_stale(gp, e))
			guest = e->shadow_guest;
		else if (!e && classic_grafport_is_record(gp, cur))
			guest = classic_grafport_record_guest(gp, cur);
		else if (!e && (!gp->qd->is_valid_port || gp->qd->is_valid_port(gp->qd->ctx, cur)))
			guest = classic_grafport_wrap(gp, cur, NULL, 1, 0);
	}
	classic_put32((uint8_t *)port_out, guest);
}
