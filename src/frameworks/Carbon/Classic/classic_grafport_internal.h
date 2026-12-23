/* SPDX-License-Identifier: GPL-3.0-only */
/* Shared internals of the shadow GrafPort/CGrafPort files; not a public interface. */
#ifndef CLASSIC_GRAFPORT_INTERNAL_H
#define CLASSIC_GRAFPORT_INTERNAL_H

#include "classic_grafport.h"

#define CLASSIC_GP_DEFAULT_W 640
#define CLASSIC_GP_DEFAULT_H 480

/* The block a shadow CGrafPort's aux pointer names (a GrafPort has none): the portPixMap handle's master pointer (28), the pixel map (32),
   and for the Carbon port a second master pointer with the copy of the map that it was last given */
#define CLASSIC_AUX_CGRAF_PIXMAP 32u
#define CLASSIC_AUX_CGRAF_HANDLE (CLASSIC_AUX_CGRAF_PIXMAP + CLASSIC_PIXMAP_SIZE + 2u)
#define CLASSIC_AUX_CGRAF_TAKEN (CLASSIC_AUX_CGRAF_HANDLE + 4u)

struct classic_grafport *classic_grafport_active(void);
struct classic_grafport *classic_grafport_installed(void);
struct classic_grafport_entry *classic_grafport_find_shadow(struct classic_grafport *gp, const void *shadow_host);
struct classic_grafport_entry *classic_grafport_find_carbon(struct classic_grafport *gp, const void *carbon_port);
struct classic_grafport_entry *classic_grafport_add(struct classic_grafport *gp, uint8_t *shadow_host,
	void *carbon_port, int is_color, int owns_shadow, int owns_carbon, struct classic_qd_rect bounds);
void classic_grafport_init_shadow(const struct classic_grafport *gp, struct classic_grafport_entry *e,
	struct classic_qd_rect bounds);
void classic_grafport_remove(struct classic_grafport *gp, struct classic_grafport_entry *e);
void classic_grafport_note_pixmap(struct classic_grafport_entry *e);
uint8_t *classic_grafport_region(const struct classic_grafport *gp, const void *handle);
void classic_grafport_set_region(const struct classic_grafport *gp, void *handle, struct classic_qd_rect r);
/* The port's Carbon port takes over the portBits of a GrafPort's shadow if it has changed since it was last given */
void classic_grafport_take_bits(struct classic_grafport *gp, struct classic_grafport_entry *e);
void classic_grafport_update_slot(struct classic_grafport *gp);
void classic_grafport_sync_entry(struct classic_grafport *gp, struct classic_grafport_entry *e, int pull);

static inline void classic_gp_put_rect(uint8_t *p, struct classic_qd_rect r)
{
	classic_put16(p, (uint16_t)r.top);
	classic_put16(p + 2, (uint16_t)r.left);
	classic_put16(p + 4, (uint16_t)r.bottom);
	classic_put16(p + 6, (uint16_t)r.right);
}

static inline struct classic_qd_rect classic_gp_get_rect(const uint8_t *p)
{
	return (struct classic_qd_rect){
		(int16_t)classic_get16(p), (int16_t)classic_get16(p + 2),
		(int16_t)classic_get16(p + 4), (int16_t)classic_get16(p + 6),
	};
}

/* A Carbon port that is its own CGrafPort record for the application (classic_qd_host.is_record), and valid */
int classic_grafport_is_record(struct classic_grafport *gp, void *port);

/* The record of the current port and thePort brought up to date with the port (pull), or the program's writes into the record taken
   over (not pull), outside a trap: around a routine of the program that QuickDraw calls */
void classic_grafport_sync_current(struct classic_grafport *gp, int pull);

#endif
