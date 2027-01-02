// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The windows of the Window Manager ($0E), for its two files: iigs_windows.c has the records, iigs_task_master.c follows the mouse.
#ifndef IIGS_WINDOWS_H
#define IIGS_WINDOWS_H

#include "iigs_managers.h"

/* Window record, from its start; the program's address of a window is that of the port */
enum { RECORD_PORT = 4, RECORD_STRUCTURE = 0xbe, RECORD_CONTENT = 0xc2, RECORD_UPDATE = 0xc6, RECORD_CONTROLS = 0xca,
	RECORD_FRAME = 0xd2, RECORD_SIZE = 0x145 };
/* Parameter list (table 25-9) */
enum { LIST_FRAME = 2, LIST_TITLE = 4, LIST_REFCON = 8, LIST_ZOOM = 12, LIST_COLOR = 20, LIST_ORIGIN = 24, LIST_DATA = 28, LIST_MAX = 32,
	LIST_SCROLL = 36, LIST_PAGE = 40, LIST_INFO_REFCON = 44, LIST_INFO_HEIGHT = 48, LIST_DEFINITION = 50, LIST_INFO_DRAW = 54,
	LIST_CONTENT_DRAW = 58, LIST_POSITION = 62, LIST_PLANE = 70, LIST_STORAGE = 74, LIST_SIZE = 78 };
/* The template of NewWindow2 (figure E-38) is that list with the controls in place of the storage, and the kinds of its references. */
enum { LIST_CONTROLS = 74, LIST_KINDS = 78, TEMPLATE_SIZE = 80 };
enum { HILITED = 1, ZOOMED = 2, ALLOCATED = 4, CONTROL_TIE = 8, INFO = 0x10, VISIBLE = 0x20, QUICK_CONTENT = 0x40, MOVABLE = 0x80,
	ZOOM_BOX = 0x100, FLEXIBLE = 0x200, GROW_BOX = 0x400, BOTTOM_BAR = 0x800, RIGHT_BAR = 0x1000, ALERT = 0x2000, CLOSE_BOX = 0x4000,
	TITLE = 0x8000 };
enum { NO_HIT = 0, DESK = 0x10, MENU_BAR = 0x11, CLICK_CALLED = 0x12, CONTENT = 0x13, DRAG = 0x14, GROW = 0x15, GO_AWAY = 0x16,
	ZOOM = 0x17, INFO_BAR = 0x18, SPECIAL = 0x19, DESK_ITEM = 0x1a, FRAME = 0x1b, INACTIVE_ITEM = 0x1c, CLOSED_ACCESSORY = 0x1d, EDIT_CALLED = 0x1e, TRACK_ZOOM = 0x1f,
	HIT_FRAME = 0x20, IN_CONTROL = 0x21, IN_CONTROL_MENU = 0x22, SYSTEM_WINDOW = 0x8000 };

enum { LIST_ERROR = 0x0e01, NO_MEMORY = 0x0e02, MASK_ERROR = 0x0e03 };
/* A bar is beside the content: its border is the line there, and on the other side it lies under the frame of the window. */
enum { BAR = 15, SCROLL_BAR = 16 /* scrollBarProc */ };
/* How many pixels across are as wide as a pixel is high, and the width of the room for a vertical bar (HIToolbox, ClassicScreen.c) */
extern SInt16 _HIClassicScreenPixelsAcross(void);
extern SInt16 _HIClassicScreenSizeBoxWidth(void);
/* GUESS: the width of a vertical scroll bar and of a size box that are controls; the manual has no number. 24 pixels of the 640 mode are as
 * wide as 12 lines are high.
 */
static inline short iigs_bar_width(void)
{
	return _HIClassicScreenPixelsAcross() > 1 ? 24 : 16;
}
/* wmTaskMask (Toolbox Reference 2, figure 25-7, and 3, chapter 52) */
enum { TM_MENU_KEY = 1, TM_UPDATE = 2, TM_FIND = 4, TM_MENU = 8, TM_DESK_ITEM = 0x10, TM_SYSTEM = 0x20, TM_DRAG = 0x40, TM_CONTENT = 0x80,
	TM_CLOSE = 0x100, TM_ZOOM = 0x200, TM_GROW = 0x400, TM_SCROLL = 0x800, TM_SPECIAL = 0x1000, TM_REDRAW = 0x2000, TM_INACTIVE = 0x4000, TM_INFO = 0x8000,
	TM_CONTROLS = 0x10000, TM_CONTROL_KEY = 0x20000, TM_CONTROL_MENU = 0x40000, TM_CLICKS = 0x80000, TM_IDLE = 0x100000 };
#define RESERVED_BITS 0xffe00000u /* of wmTaskMask */
/* What volume 3 adds to the task record */
enum { TASK_LAST_CLICK = 0x18, TASK_CLICKS = 0x1c, TASK_CONTROL = 0x1e, TASK_PARTS = 0x22, TASK_CONTROL_ID = 0x26, TASK_POINT = 0x2a, TASK_LONG = 0x2e };
/* What a window keeps in pairs, the vertical value first */
enum { ORIGIN, DATA_SIZE, MAX_GROW, SCROLL, PAGE, PAIRS };

struct iigs_window {
	struct iigs_window *next;
	uint32_t address, handle;  /* the port, and the block of a record that was allocated here */
	uint32_t regions[3];       /* structure, content, update: handles */
	WindowRef window;
	uint16_t frame, pair[PAIRS][2], info_height, origin_mask;
	bool owns_title;           /* title is a handle, which goes with the window */
	uint32_t title, refcon, color, info_refcon, definition, info_draw, content_draw;
	Rect other_place;          /* the content when zoomed, or before it was */
	bool system, updating;
	Point size;                /* of the content when the controls last heard of it */
	bool closed;               /* It is only here for the callers that still have it: see iigs_windows_enter. */
	RgnHandle update;          /* what BeginUpdate took, in screen coordinates */
	ControlRef bars[2];        /* the right one and the bottom one */
	PixPatHandle back;         /* the background of the program's port, from these bytes; NULL while it is white */
	uint8_t back_bytes[IIGS_PATTERN_BYTES];
	RgnHandle erased;          /* the part of the update region that needs no erasing with it any more */
};

/* iigs_managers_enter for a call that opens or closes windows or follows the mouse. A routine of the program that runs inside such a call
 * can close the window that the call works with, and Darling may be tracking the mouse in it. So its struct and its window stay, hidden
 * and with closed set, until the next such call that is not inside a routine.
 */
struct iigs_managers *iigs_windows_enter(struct iigs_invocation *call);

/* The window whose port is at the address, or NULL */
struct iigs_window *iigs_window_at(struct iigs_managers *managers, uint32_t address);
struct iigs_window *iigs_window_of(struct iigs_managers *managers, WindowRef ref);

/* NewWindow with a parameter list that is not in the guest's memory; the address is 0 when there is an error. */
uint16_t iigs_window_new(struct iigs_invocation *call, struct iigs_managers *managers, uint8_t list[LIST_SIZE], uint32_t *address);

/* On the screen: the content of Darling's window, and the part of it that the program has */
Rect iigs_window_whole(const struct iigs_window *window);
Rect iigs_window_content(const struct iigs_window *window);
/* What the information bar takes at the top, and the bars of the frame at the right and at the bottom */
short iigs_window_room(const struct iigs_window *window, char side);
/* The program's content gets this place, or this size at the place that it has. A zoomed window is not zoomed after that. */
void iigs_window_put(struct iigs_window *window, Rect place);
void iigs_window_resize(struct iigs_window *window, short width, short height);
void iigs_window_zoom(struct iigs_managers *managers, struct iigs_window *window);
void iigs_window_bars(struct iigs_window *window);
/* The content is drawn anew, by the update event that comes of it. */
void iigs_window_stale(struct iigs_window *window);

/* After a call that moved windows or uncovered some. call may be NULL where no routine of the program can run. */
void iigs_windows_settle(struct iigs_invocation *call, struct iigs_managers *managers);
/* The records follow Darling's windows. */
void iigs_windows_follow(struct iigs_managers *managers);
/* False when the program cannot go on */
bool iigs_window_frame(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_window *window);
bool iigs_window_update(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_window *window);

/* Where a control of the window is, and Darling's window with it */
struct iigs_window_place {
	WindowRef window;
	Rect whole, content;  /* as above */
	Point local;          /* the program's coordinates of the corner of the screen */
	bool shown;
};
bool iigs_window_place(struct iigs_managers *managers, uint32_t address, struct iigs_window_place *place);
/* A rectangle in the program's coordinates of the window has to be drawn again. */
void iigs_window_invalid(struct iigs_managers *managers, uint32_t address, const Rect *rect);
/* The record of the window gets its first control. */
void iigs_window_controls(struct iigs_managers *managers, uint32_t address, uint32_t handle);
uint32_t iigs_front_window(struct iigs_managers *managers);
/* The port that was current before a routine of the program ran, which may have closed the window that it belongs to */
void iigs_port_again(struct iigs_managers *managers, uint32_t port);
/* The size box follows the mouse: the new width in the high word and the height in the low one, 0 when nothing changed. */
uint32_t iigs_window_grow(struct iigs_managers *managers, struct iigs_window *window, Point where, int min_width, int min_height);
enum { IIGS_LEAST_WIDTH = 40, IIGS_LEAST_HEIGHT = 20 }; /* GUESS: of a window when TaskMaster or a control follows its size box */
/* The parts of windows.room, the memory for what definition procedures get */
enum { IIGS_ROOM_RECT = 0, IIGS_ROOM_LIMITS = 8, IIGS_ROOM_SIZE = 32 };

uint16_t iigs_find_window(struct iigs_invocation *call);
uint16_t iigs_track_window(struct iigs_invocation *call);
uint16_t iigs_task_master(struct iigs_invocation *call);
uint16_t iigs_alert_window(struct iigs_invocation *call); /* and CompileText and ErrorWindow */

#endif
