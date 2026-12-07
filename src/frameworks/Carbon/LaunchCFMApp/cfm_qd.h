/* SPDX-License-Identifier: GPL-3.0-only */
/* The QuickDraw global variables of a classic application, and InitGraf's fill of them. The application owns the
   block (a CodeWarrior or MPW program allocates it as its `qd` global) and passes InitGraf the address of the last
   field, thePort. Inside Macintosh: Imaging With QuickDraw, chapter 2, "InitGraf" and Table 2-1: the variables
   "are stored in reverse order, from high to low memory as listed in Table 2-1" and "are accessed using negative
   offsets" from thePort. Table 2-1 lists thePort, white, black, gray, ltGray, dkGray, arrow, screenBits, randSeed.
   Sizes: a Pattern is 8 bytes (chapter 3, "Pattern"), a Cursor 16 words of data, 16 of mask and a Point (chapter 8,
   "Cursor Utilities"), a BitMap a pointer, an integer and a Rect (chapter 2, "BitMap"). Everything is big endian, as
   a PowerPC guest stores it. The private variables that precede randSeed in the application's block are not
   documented and are not touched. */
#ifndef CFM_QD_H
#define CFM_QD_H

#include <stdint.h>

enum {
	CFM_QD_PATTERN_SIZE = 8,
	CFM_QD_CURSOR_SIZE = 68,
	CFM_QD_BITMAP_SIZE = 14,

	/* Offsets in the bytes InitGraf writes, which start at randSeed and end after thePort. Below thePort that is
	   white -8, black -16, gray -24, ltGray -32, dkGray -40, arrow -108, screenBits -122, randSeed -126. */
	CFM_QD_AT_RANDSEED = 0,
	CFM_QD_AT_SCREENBITS = 4,
	CFM_QD_AT_ARROW = 18,
	CFM_QD_AT_DKGRAY = 86,
	CFM_QD_AT_LTGRAY = 94,
	CFM_QD_AT_GRAY = 102,
	CFM_QD_AT_BLACK = 110,
	CFM_QD_AT_WHITE = 118,
	CFM_QD_AT_THEPORT = 126,
	CFM_QD_BELOW_THEPORT = CFM_QD_AT_THEPORT,  /* bytes InitGraf writes below the pointer it is given */
	CFM_QD_SPAN = CFM_QD_AT_THEPORT + 4,       /* bytes it writes in all */
};

enum cfm_qd_pattern { CFM_QD_WHITE, CFM_QD_BLACK, CFM_QD_GRAY, CFM_QD_LTGRAY, CFM_QD_DKGRAY };

/* Where the values come from: Darling's own QuickDraw state (the launcher wires the GetQDGlobals* accessors and
   GetPort), or a fake in a test. The records are in big-endian layout. */
struct cfm_qd_source {
	void *ctx;
	/* The current graphics port as a guest address (a pointer in the 32-bit PowerPC guest), 0 if there is none
	   (GetPort) */
	uint32_t (*the_port)(void *ctx);
	void (*pattern)(void *ctx, enum cfm_qd_pattern which, uint8_t out[CFM_QD_PATTERN_SIZE]);
	void (*arrow)(void *ctx, uint8_t out[CFM_QD_CURSOR_SIZE]);
	/* The main screen's bit map */
	void (*screen_bits)(void *ctx, uint8_t out[CFM_QD_BITMAP_SIZE]);
};

/* InitGraf: writes the CFM_QD_SPAN bytes at block, which are the application's QuickDraw globals from randSeed up to
   and including thePort, as Table 2-1 initializes them: randSeed 1 and the others from src. thePort is the current
   port (NIL, Table 2-1, until a port exists). block is the address that InitGraf was given minus
   CFM_QD_BELOW_THEPORT, not that address itself. Every member of src must be set. The fields follow one another
   with no padding (GUESS I1). */
void cfm_qd_init(uint8_t block[CFM_QD_SPAN], const struct cfm_qd_source *src);

#endif
