// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The front end's side of QuickDraw II ($04): the guest's port records, the Darling worlds that draw into guest memory
// for them, and what the files of the tool set share. The guest's records are the state; a call reads them, lets Darling's
// QuickDraw draw and writes back what changed (the shape of Classic's classic_grafport_sync.c).
#ifndef IIGS_GRAFPORT_H
#define IIGS_GRAFPORT_H

#include <Carbon/Carbon.h>

#include "iigs_handlers.h"

#define IIGS_SCREEN 0xe12000u
#define IIGS_SCREEN_BLOCK 0x8000u /* with the control bytes and the palettes */
#define IIGS_SCREEN_ROW 160u
#define IIGS_SCREEN_ROWS 200u
#define IIGS_SCREEN_BYTES (IIGS_SCREEN_ROW * IIGS_SCREEN_ROWS)
#define IIGS_SCBS 0xe19d00u
#define IIGS_PALETTES 0xe19e00u
#define IIGS_SCB_640 0x80u
#define IIGS_PATTERN_BYTES 32u
#define IIGS_MASK_BYTES 8u

/* GrafPort (Toolbox Reference 2, Table 16-12) */
enum {
	PORT_SCB = 0x00, PORT_IMAGE = 0x02, PORT_WIDTH = 0x06, PORT_BOUNDS = 0x08, PORT_RECT = 0x10,
	PORT_CLIP = 0x18, PORT_VIS = 0x1c, PORT_BACK_PATTERN = 0x20, PORT_PEN = 0x40, PORT_PEN_SIZE = 0x44,
	PORT_PEN_MODE = 0x48, PORT_PEN_PATTERN = 0x4a, PORT_PEN_MASK = 0x6a, PORT_PEN_VISIBLE = 0x72,
	PORT_FONT = 0x74, PORT_FONT_ID = 0x78, PORT_FONT_FLAGS = 0x7c, PORT_TEXT_SIZE = 0x7e,
	PORT_TEXT_FACE = 0x80, PORT_TEXT_MODE = 0x82, PORT_SPACE_EXTRA = 0x84, PORT_CHAR_EXTRA = 0x88,
	PORT_FORE = 0x8c, PORT_BACK = 0x8e, PORT_PIC_SAVE = 0x90, PORT_RGN_SAVE = 0x94, PORT_POLY_SAVE = 0x98,
	PORT_PROCS = 0x9c, PORT_ARC_ROT = 0xa0, PORT_USER = 0xa2, PORT_SYSTEM = 0xa6, PORT_SIZE = 0xaa
};

/* LocInfo, which is also the start of a port */
struct iigs_loc {
	uint16_t scb, width;
	uint32_t image;
	Rect bounds;
};

#define IIGS_WORLDS 16u

/* A Darling world over a pixel image in guest memory */
struct iigs_world {
	struct iigs_loc loc;
	GWorldPtr world;
	unsigned bits;   /* of a pixel: 4 or 2 */
	unsigned rows;   /* that lie in plain guest memory */
	PixPatHandle pen, back, fill;
	int visible;     /* Darling's pen level */
	uint64_t used;
};

struct iigs_qd {
	struct iigs_memory *memory;
	struct iigs_mm *mm;
	bool started, shown;
	uint16_t owner, master_scb;
	uint32_t port, standard_port, system_font, port_block, screen_block;
	uint32_t rom_font;        /* the system font that QDStartUp made */
	uint16_t buffer_dims[4];  /* the record of SaveBufDims */
	CTabHandle bit_colors[2];   /* for 4 and for 2 bits */
	struct iigs_world worlds[IIGS_WORLDS];
	uint64_t clock;
	RgnHandle clip, scratch[3];
	RgnHandle drawn; /* of the call that draws: where it writes every pixel, also with the value it has */
	struct iigs_world *open_region, *open_polygon;
	uint32_t open_region_port, open_polygon_port, polygon_handle;
	PolyHandle polygon;
	uint32_t seed;
	int16_t cursor_level;
	bool cursor_obscured; /* until the mouse moves */
	uint32_t cursor;
	/* The embedder's screen takes the size of the mode that QDStartUp chooses. */
	void (*screen_mode)(void *context, bool mode640);
	void *screen_context;
	/* text: the font that was used last, as a resource */
	short resource_file; /* or -1 */
	uint32_t font_check;
	Handle font_resource;
};

/* A call that draws, between iigs_draw_begin and iigs_draw_end */
struct iigs_draw {
	struct iigs_qd *qd;
	struct iigs_world *world;
	uint8_t port[PORT_SIZE];
	CGrafPtr old_port;
	GDHandle old_device;
	uint8_t *before;    /* the pixels, for the pen mask and for the copy in the other bank */
	uint32_t before_address, before_size;
	bool masked;
};

bool iigs_qd_create(struct iigs_qd *qd, struct iigs_memory *memory, struct iigs_mm *mm);
void iigs_qd_destroy(struct iigs_qd *qd);
bool iigs_qd_register(struct iigs_qd *qd, struct iigs_dispatch *dispatch);

/* A bad address in a record or parameter: the program is stopped with its name, as for an unreadable stack frame. */
uint16_t iigs_bad_pointer(struct iigs_invocation *call);
bool iigs_get_rect(const struct iigs_memory *memory, uint32_t address, Rect *rect);
bool iigs_put_rect(struct iigs_memory *memory, uint32_t address, const Rect *rect);
bool iigs_get_point(const struct iigs_memory *memory, uint32_t address, Point *point);
bool iigs_put_point(struct iigs_memory *memory, uint32_t address, Point point);
Rect iigs_unpack_rect(const uint8_t *bytes);
void iigs_pack_rect(uint8_t *bytes, const Rect *rect);
void iigs_unpack_loc(const uint8_t *bytes, struct iigs_loc *loc);
void iigs_pack_loc(uint8_t *bytes, const struct iigs_loc *loc);

/* A guest region or polygon to Darling's, and back into its handle, which gets the size it needs */
bool iigs_get_region(struct iigs_qd *qd, uint32_t handle, RgnHandle region);
uint16_t iigs_put_region(struct iigs_qd *qd, uint32_t handle, RgnHandle region);
uint16_t iigs_new_region(struct iigs_qd *qd, uint32_t *handle);
bool iigs_guest_block(struct iigs_qd *qd, uint32_t handle, uint32_t *address, uint32_t *size);
uint16_t iigs_resize(struct iigs_qd *qd, uint32_t handle, uint32_t size);

/* A new port with its two regions; it does not become the current one. */
uint16_t iigs_open_port(struct iigs_qd *qd, uint32_t address);
uint16_t iigs_set_origin(struct iigs_invocation *call, struct iigs_qd *qd, uint32_t address, short h, short v);
struct iigs_world *iigs_world_for(struct iigs_qd *qd, const struct iigs_loc *loc);
void iigs_world_forget(struct iigs_qd *qd);
void iigs_set_pattern(PixPatHandle pattern, const uint8_t *bytes, unsigned bits, bool wide);
/* False with *error set when there is no port to draw into; the pen, the patterns and the clip are the guest's. */
bool iigs_draw_begin(struct iigs_qd *qd, struct iigs_draw *draw, uint16_t *error);
void iigs_draw_end(struct iigs_draw *draw);
/* PPToPort and PaintPixels: the source pixels, whose place in the target is at, go through the region of the handle mask when it is not 0 */
uint16_t iigs_pixels_to_port(struct iigs_invocation *call, struct iigs_qd *qd, const struct iigs_loc *source, const Rect *from, Point at,
	uint16_t mode, uint32_t mask);
uint16_t iigs_pixels_to_image(struct iigs_qd *qd, const struct iigs_loc *source, const struct iigs_loc *target, const Rect *from, Point at,
	uint16_t mode, uint32_t mask);
/* Darling draws into guest memory without going through its writer. The copy in the other bank follows for the bytes that the call
 * writes, not for those around them: a program may have something else in the copy. Those are the bytes that changed since
 * iigs_keep_pixels and those with a pixel in qd->drawn.
 */
void iigs_keep_pixels(struct iigs_draw *draw, const Rect *box);
void iigs_shadow_pixels(struct iigs_draw *draw);
void iigs_solid_pattern(uint8_t *bytes, uint16_t color, bool mode640);

/* The standard color tables of the two modes, the 320 mode first */
extern const uint16_t iigs_standard_colors[2][16];

/* A line of the screen, count pixels wide (a multiple of 640), from its row and the 0x300 bytes from the first control byte on */
void iigs_screen_line(const uint8_t *controls, const uint8_t *row, unsigned y, uint32_t *pixels, size_t count);
/* The picture of the screen, made from guest memory with the palette and mode of each line: 640 by 400 pixels, x8r8g8b8 */
void iigs_screen_picture(const struct iigs_memory *memory, uint32_t *pixels, size_t row_pixels);

/* Four bits for each pixel in 320 mode and two in 640 mode, from a word of the image, which is in memory with its low byte first */
void iigs_word_pattern(uint8_t *bytes, uint16_t color);
void iigs_draw_word_pattern(struct iigs_draw *draw, uint16_t pattern);
void iigs_port_word(struct iigs_qd *qd, unsigned offset, uint16_t value);
uint16_t iigs_icon_size(struct iigs_memory *, uint32_t, uint32_t, unsigned *, unsigned *);
uint16_t iigs_draw_icon(struct iigs_invocation *, uint32_t, uint32_t, unsigned, Point);
/* SpecialRect of QuickDraw II Auxiliary */
uint16_t iigs_filled_frame(struct iigs_invocation *call, struct iigs_qd *qd);

/* The system font: the font in the ROM is "Shaston 8" (Toolbox Reference 1, tables 8-2 and 8-6, corrected in volume 3, chapter 32) */
enum { IIGS_SYSTEM_FAMILY = 0xfffe, IIGS_SYSTEM_SIZE = 8 };

/* Text (iigs_text.c) */
uint16_t iigs_text_draw(struct iigs_qd *qd, const uint8_t *text, uint32_t length);
uint16_t iigs_text_draw_shaded(struct iigs_qd *qd, const uint8_t *text, uint32_t length, const Rect *clip, bool dim);
uint16_t iigs_text_draw_clipped(struct iigs_qd *qd, const uint8_t *text, uint32_t length, const Rect *clip);
bool iigs_text_metrics(struct iigs_qd *qd, uint16_t widths[256], uint16_t *ascent, uint16_t *descent);
uint16_t iigs_text_width(struct iigs_qd *qd, const uint8_t *text, uint32_t length, int16_t *width);
uint16_t iigs_text_bounds(struct iigs_qd *qd, const uint8_t *text, uint32_t length, Rect *bounds);
uint16_t iigs_text_info(struct iigs_qd *qd, int16_t info[4]);
/* For a manager of Darling's that draws text itself, between iigs_draw_begin and iigs_draw_end: the font, the style and the colors of the
 * port in its world. iigs_text_used gets what it returns.
 */
short iigs_text_use(struct iigs_qd *qd, struct iigs_draw *draw);
void iigs_text_used(short old_file);
/* The system font in a new block of the program */
uint16_t iigs_system_font(struct iigs_qd *qd, uint32_t *handle);
/* For the launcher, before its screen begins: Darling's managers draw their texts with family 0 of the open resource files, which becomes
 * the font that the program draws with.
 */
bool iigs_system_font_install(void);
/* The width of a Pascal string in the plain system font, whatever the current port has; 0 without memory */
short iigs_system_width(const uint8_t *string);
void iigs_system_font_dispose(struct iigs_qd *qd);
/* Darling's font of the family number, plain, as a font of the guest in a new block */
uint16_t iigs_make_font(struct iigs_qd *qd, uint16_t family, uint8_t size, uint16_t owner, uint32_t *handle);
void iigs_text_close(struct iigs_qd *qd);
/* The size of a font from the header of its Macintosh part, which is head bytes behind its start. False if no font can be so. */
enum { IIGS_FONT_MF_HEADER = 26 };
bool iigs_font_size(const uint8_t bytes[IIGS_FONT_MF_HEADER], uint32_t head, uint32_t *size);

#endif
