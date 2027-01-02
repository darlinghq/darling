/* SPDX-License-Identifier: GPL-3.0-only */
/* Shadow GrafPort and CGrafPort records in 68k guest memory (plan task T1a, section 5).
   Classic 68k apps read/write GrafPort/CGrafPort fields directly (portRect, txFont, pnLoc, ...), while Darling's
   Carbon QuickDraw ports are opaque structs. Each classic port has a 108-byte big-endian shadow record in guest
   memory paired with a live Carbon CGrafPtr. Layout provenance: Inside Macintosh: Imaging With QuickDraw, ch. 2
   (GrafPort, p. 2-27) and ch. 4 (CGrafPort, p. 4-48); Multiversal defs/QuickDraw.yaml (MIT). */
#ifndef CLASSIC_GRAFPORT_H
#define CLASSIC_GRAFPORT_H

#include <stddef.h>
#include <stdint.h>

#include "classic_be.h"
#include "classic_carbon.h"
#include "classic_glue.h"
#include "classic_image.h"

#define CLASSIC_GRAFPORT_SIZE 108u
#define CLASSIC_CGRAFPORT_SIZE 108u
#define CLASSIC_BITMAP_SIZE 14u
#define CLASSIC_PIXMAP_SIZE 50u
#define CLASSIC_RGN_SIZE 10u
#define CLASSIC_CGRAFPORT_VERSION 0xC000u
#define CLASSIC_CGRAFPORT_MASK 0xC000u

/* Offsets shared by GrafPort and CGrafPort. */
#define CLASSIC_GP_DEVICE 0u
#define CLASSIC_GP_PORTRECT 16u
#define CLASSIC_GP_VISRGN 24u
#define CLASSIC_GP_CLIPRGN 28u
#define CLASSIC_GP_PNLOC 48u
#define CLASSIC_GP_PNSIZE 52u
#define CLASSIC_GP_PNMODE 56u
#define CLASSIC_GP_PNVIS 66u
#define CLASSIC_GP_TXFONT 68u
#define CLASSIC_GP_TXFACE 70u
#define CLASSIC_GP_TXMODE 72u
#define CLASSIC_GP_TXSIZE 74u
#define CLASSIC_GP_SPEXTRA 76u
#define CLASSIC_GP_FGCOLOR 80u
#define CLASSIC_GP_BKCOLOR 84u
#define CLASSIC_GP_GRAFPROCS 104u
/* GrafPort-specific offsets (offset 6 has bit 15 clear). */
#define CLASSIC_GP_PORTBITS 2u
#define CLASSIC_GP_PORTBITS_ROWBYTES 6u
#define CLASSIC_GP_PORTBITS_BOUNDS 8u
#define CLASSIC_GP_BKPAT 32u
#define CLASSIC_GP_FILLPAT 40u
#define CLASSIC_GP_PNPAT 58u
/* CGrafPort-specific offsets (portVersion at offset 6 has bits 15..14 set). */
#define CLASSIC_CGP_PORTPIXMAP 2u
#define CLASSIC_CGP_PORTVERSION 6u
#define CLASSIC_CGP_CHEXTRA 12u
#define CLASSIC_CGP_PNLOCHFRAC 14u
#define CLASSIC_CGP_RGBFGCOLOR 36u
#define CLASSIC_CGP_RGBBKCOLOR 42u
/* PixMap offsets. */
#define CLASSIC_PM_ROWBYTES 4u
#define CLASSIC_PM_BOUNDS 6u
#define CLASSIC_PM_HRES 22u
#define CLASSIC_PM_VRES 26u
#define CLASSIC_PM_PIXELTYPE 30u
#define CLASSIC_PM_PIXELSIZE 32u
#define CLASSIC_PM_CMPCOUNT 34u
#define CLASSIC_PM_CMPSIZE 36u

struct classic_qd_rect { int16_t top, left, bottom, right; };
struct classic_qd_point { int16_t v, h; };
struct classic_qd_rgb { uint16_t red, green, blue; };

/* The main screen as the main graphics device describes it: its pixel map record (CLASSIC_PIXMAP_SIZE bytes, with the screen's own
   baseAddr, rowBytes, bounds and depth) and its rectangle */
/* pixmap is valid until the next call of screen_view (the seam keeps one record); a caller copies or compares it at once */
struct classic_qd_screen {
	const uint8_t *pixmap;
	struct classic_qd_rect rect;
};

/* Seam to Darling's QuickDraw (ppc slice) or a mock in host tests. */
struct classic_qd_host {
	void *ctx;
	/* is_color: the port of OpenCPort (a pixel map of the screen's depth) rather than that of OpenPort (a 1-bit BitMap) */
	void *(*new_port)(void *ctx, struct classic_qd_rect *initial_bounds, int is_color);
	void (*dispose_port)(void *ctx, void *port);
	void (*set_port)(void *ctx, void *port);
	void *(*get_port)(void *ctx);
	int (*is_valid_port)(void *ctx, void *port);  /* optional: NULL treats non-NULL as valid */
	void (*get_port_bounds)(void *ctx, void *port, struct classic_qd_rect *out);
	void (*set_port_bounds)(void *ctx, void *port, const struct classic_qd_rect *r);
	void (*get_pix_bounds)(void *ctx, void *port, struct classic_qd_rect *out);  /* optional */
	void (*get_pen_location)(void *ctx, void *port, struct classic_qd_point *out);
	void (*set_pen_location)(void *ctx, void *port, struct classic_qd_point pt);
	void (*get_pen_size)(void *ctx, void *port, struct classic_qd_point *out);
	void (*set_pen_size)(void *ctx, void *port, struct classic_qd_point pt);
	int16_t (*get_pen_mode)(void *ctx, void *port);
	void (*set_pen_mode)(void *ctx, void *port, int16_t mode);
	int16_t (*get_pen_vis)(void *ctx, void *port);
	void (*set_pen_vis)(void *ctx, void *port, int16_t vis);
	int16_t (*get_text_font)(void *ctx, void *port);
	void (*set_text_font)(void *ctx, void *port, int16_t font);
	uint8_t (*get_text_face)(void *ctx, void *port);
	void (*set_text_face)(void *ctx, void *port, uint8_t face);
	int16_t (*get_text_mode)(void *ctx, void *port);
	void (*set_text_mode)(void *ctx, void *port, int16_t mode);
	int16_t (*get_text_size)(void *ctx, void *port);
	void (*set_text_size)(void *ctx, void *port, int16_t size);
	void (*get_fore_color)(void *ctx, void *port, struct classic_qd_rgb *out);
	void (*set_fore_color)(void *ctx, void *port, const struct classic_qd_rgb *c);
	void (*get_back_color)(void *ctx, void *port, struct classic_qd_rgb *out);
	void (*set_back_color)(void *ctx, void *port, const struct classic_qd_rgb *c);
	void (*set_fg_color_index)(void *ctx, void *port, int32_t color);  /* optional */
	void (*set_bk_color_index)(void *ctx, void *port, int32_t color);  /* optional */
	int16_t (*get_frac_hpen)(void *ctx, void *port);  /* optional */
	void (*set_frac_hpen)(void *ctx, void *port, int16_t frac);  /* optional */
	int16_t (*get_ch_extra)(void *ctx, void *port);  /* optional */
	uint32_t (*get_graf_procs)(void *ctx, void *port);  /* optional */
	void (*set_graf_procs)(void *ctx, void *port, uint32_t procs_guest);  /* optional */
	int32_t (*get_rand_seed)(void *ctx);  /* optional: Carbon's seed of Random, which is the global qd.randSeed (GetQDGlobalsRandomSeed) */
	void (*set_rand_seed)(void *ctx, int32_t seed);  /* optional (SetQDGlobalsRandomSeed) */
	/* optional: nonzero when the Carbon port is itself the CGrafPort record of Inside Macintosh (a window of the Window Manager, an offscreen
	   world: the 32-bit QuickDraw keeps the port's state in that record), so that the application uses the port's own address and no
	   shadow is made for it */
	int (*is_record)(void *ctx, void *port);
	/* optional: makes the port draw into the 1-bit image at base (rowBytes bytes a row, in the coordinates of bounds), which stays the
	   caller's (SetPortBits of classic QuickDraw). *cookie is what the seam keeps for the port (NULL at the first call) and is passed
	   to dispose_pixels when the port goes. Returns nonzero when the port took the image. */
	int (*set_port_pixels)(void *ctx, void *port, void **cookie, void *base, uint16_t row_bytes, const struct classic_qd_rect *bounds);
	void (*dispose_pixels)(void *ctx, void *cookie);
	/* optional: SetPortBits for a port that is a record (a window of the Window Manager): the port draws into the 1-bit image at base, or into
	   its own pixels again when base is where they are. Returns nonzero when the port took it. */
	int (*set_record_bits)(void *ctx, void *port, void *base, uint16_t row_bytes, const struct classic_qd_rect *bounds);
	/* optional: the main screen (nonzero when the main device has pixels), and the port drawing into those pixels: the portBits of a new
	   port are the screen (Inside Macintosh: Imaging With QuickDraw, "OpenPort" and "OpenCPort") */
	int (*screen_view)(void *ctx, struct classic_qd_screen *out);
	int (*use_screen)(void *ctx, void *port);
	/* optional: the program knows the port by the address of its record from now on (NULL: no longer), so that what QuickDraw and the
	   Toolbox say about the port (the current port, a TextEdit record's inPort) is that address */
	void (*set_program_address)(void *ctx, void *port, void *address);
	/* optional: the port draws into the pixel map behind the handle pm from now on, taking the map's fields as they are now (SetPortPix) */
	void (*set_port_pixmap)(void *ctx, void *port, void *pm);
	/* optional: the program has addresses of the bits of mask only, and owns says whether such an address is in its own memory
	   (QuickDraw then ignores flag bytes in the base address of a pixel map) */
	void (*set_address_mask)(void *ctx, uint32_t mask, unsigned char (*owns)(const void *));
	/* optional: the pixel map of the current graphics device when that is not the main screen (a device the program made), else NULL: a new
	   color port's pixel map is a copy of the current device's (Inside Macintosh: Imaging With QuickDraw, "InitCPort") */
	const uint8_t *(*device_pixmap)(void *ctx);
	/* optional: the record's fgColor and bkColor as QuickDraw keeps them: pixel values in a color port, color numbers in a basic one */
	int32_t (*get_fg_color_index)(void *ctx, void *port);
	int32_t (*get_bk_color_index)(void *ctx, void *port);
	/* optional: the port's visible and clip regions become a copy of the region of the handle */
	void (*set_vis_region)(void *ctx, void *port, void *region_handle);
	void (*set_clip_region)(void *ctx, void *port, void *region_handle);
};

struct classic_qd_state {
	struct classic_qd_rect port_rect, pix_bounds;
	struct classic_qd_point pn_loc, pn_size;
	int16_t pn_mode, pn_vis, tx_font, tx_mode, tx_size, pn_loc_h_frac, ch_extra;
	uint8_t tx_face;
	struct classic_qd_rgb fg_rgb, bk_rgb;
	int32_t fg_index, bk_index;    /* what the 68k's record was last seen or made to hold */
	int32_t fg_qd, bk_qd;          /* what QuickDraw's record last held */
	uint32_t graf_procs;
};

struct classic_grafport_entry {
	uint32_t shadow_guest;
	uint8_t *shadow_host, *aux;
	void *carbon_port;
	/* The shadow's visRgn and clipRgn: region handles of the application's heap, as OpenPort makes them (Inside Macintosh: Imaging With
	   QuickDraw, "OpenPort"), so that the program can give them to the region routines and they can be resized */
	void *vis_rgn, *clip_rgn;
	uint32_t vis_taken, clip_taken;  /* classic_grafport_region_sum of what the program left in them */
	uint8_t is_color, owns_shadow, owns_carbon;
	void *pixels_cookie;  /* set_port_pixels */
	struct classic_qd_state base;
	uint8_t bits_taken[CLASSIC_BITMAP_SIZE]; /* a GrafPort: the portBits that the Carbon port was last given */
};

struct classic_grafport {
	const struct classic_qd_host *qd;
	const struct classic_carbon *carbon;
	const struct classic_glue_env *env;
	struct classic_grafport_entry *entries;
	size_t count, cap;
	uint8_t *the_port_slot;  /* optional guest slot for qd.thePort */
	uint8_t *rand_seed_slot;  /* optional guest slot for qd.randSeed, in step with Carbon's seed around every trap */
	int32_t rand_seed_base;   /* what the slot and Carbon agreed on at the last sync: a different value in the slot is the 68k's write */
	void (*sync_entry)(struct classic_grafport *gp, struct classic_grafport_entry *e, int pull);
};

static inline int classic_grafport_is_color_bits(const uint8_t *shadow)
{
	return (classic_get16(shadow + CLASSIC_CGP_PORTVERSION) & CLASSIC_CGRAFPORT_MASK) == CLASSIC_CGRAFPORT_MASK;
}

/* A number that changes when the data of the region of a handle do */
uint32_t classic_grafport_region_sum(const struct classic_grafport *gp, void *handle);
enum classic_status classic_grafport_init(struct classic_grafport *gp, const struct classic_qd_host *qd,
	const struct classic_carbon *carbon, const struct classic_glue_env *env, struct classic_error *err);
void classic_grafport_install(struct classic_grafport *gp);
void classic_grafport_free(struct classic_grafport *gp);
void classic_grafport_set_the_port_slot(struct classic_grafport *gp, uint8_t *slot);
/* qd.randSeed: Random is Carbon's, and a 68k program reads and stores the global (usually `randSeed := TickCount`), so the slot and
   Carbon's seed are kept equal around every trap: a value the 68k stored is pushed before the call and Carbon's is written back after. */
void classic_grafport_set_rand_seed_slot(struct classic_grafport *gp, uint8_t *slot);
void *classic_grafport_to_carbon(struct classic_grafport *gp, const void *shadow_host);
uint32_t classic_grafport_from_carbon(struct classic_grafport *gp, const void *carbon_port);
uint32_t classic_grafport_current(struct classic_grafport *gp);
/* The address the program knows a window record by: its own storage for a window it made in its storage, the record otherwise */
uint32_t classic_grafport_record_guest(struct classic_grafport *gp, void *record);
uint32_t classic_grafport_wrap(struct classic_grafport *gp, void *carbon_port, void *caller_storage,
	int is_color, int owns_carbon);
void classic_grafport_unwrap(struct classic_grafport *gp, uint32_t shadow_guest);

void classic_grafport_before(struct classic_grafport *gp);
void classic_grafport_after(struct classic_grafport *gp);

/* Trap entry points called by the generated glue (trap-status.tsv fn= hints). */
void classic_OpenPort(void *port);
void classic_InitPort(void *port);
void classic_ClosePort(void *port);
void classic_OpenCPort(void *port);
void classic_InitCPort(void *port);
void classic_CloseCPort(void *port);
void classic_SetPort(void *port);
/* SetPortBits(bm): the current GrafPort draws into the BitMap bm (guest address): its portBits becomes bm. The port rectangle does not change
   (Imaging With QuickDraw, "SetPortBits"). A window or an offscreen world, which is a CGrafPort, keeps its own pixels (Darling's QuickDraw). */
void classic_SetPortBits(void *bitmap);
/* SetPortPix(pm): the portPixMap field of the current CGrafPort becomes the handle pm, whose pixel map the port draws into and CopyBits
   finds through the record. Nothing changes when the current port is a GrafPort (Imaging With QuickDraw, "SetPortPix"). */
void classic_SetPortPix(void *pm);
void classic_GetPort(void *port);

#endif
