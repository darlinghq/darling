// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The controls of the Control Manager ($10), for its files: iigs_controls.c has the records and draws, iigs_control_tracking.c follows the
// mouse, and iigs_control_events.c has the identifiers, the target and the events.
#ifndef IIGS_CONTROLS_H
#define IIGS_CONTROLS_H

#include "iigs_windows.h"

/* Control record (Toolbox Reference 1, chapter 4, and 3, figure 28-18). That of a scroll bar ends with two rectangles. */
enum { CTL_NEXT = 0, CTL_OWNER = 4, CTL_RECT = 8, CTL_FLAG = 0x10, CTL_HILITE = 0x11, CTL_VALUE = 0x12, CTL_PROC = 0x14, CTL_ACTION = 0x18,
	CTL_DATA = 0x1c, CTL_REFCON = 0x20, CTL_COLOR = 0x24, CTL_SHORT_SIZE = 0x28, CTL_THUMB = 0x28, CTL_PAGE = 0x30, CTL_BAR_SIZE = 0x38,
	CTL_KEYS = 0x28, CTL_JUST = 0x2e, CTL_ID = 0x38, CTL_MORE = 0x3c, CTL_VERSION = 0x3e, CTL_LONG_SIZE = 0x40 };
/* That of a pop-up menu (figure 28-25) has these in place of the keys, and one field more. */
enum { CTL_MENU = 0x28, CTL_BOX = 0x30, CTL_TITLE_WIDTH = 0x40, CTL_POP_UP_SIZE = 0x42 };
enum { CTL_INVISIBLE = 0x80, CTL_HORIZONTAL = 0x10, CTL_CALLS_WINDOWS = 1 /* of a size box */ }; /* ctlFlag */
enum { CTL_INACTIVE = 255 }; /* ctlHilite */
/* ctlMoreFlags */
enum { CTL_IS_TARGET = 0x8000, CTL_CAN_BE_TARGET = 0x4000, CTL_WANTS_EVENTS = 0x2000, CTL_PROC_IS_KIND = 0x1000, CTL_TELL_SIZE = 0x0800,
	CTL_MULTIPART = 0x0400 };
/* Messages to a definition procedure (table 4-5 and "New control definition procedure messages") */
enum { MESSAGE_DRAW, MESSAGE_CALC_RECT, MESSAGE_TEST, MESSAGE_INIT, MESSAGE_DISPOSE, MESSAGE_POSITION, MESSAGE_THUMB, MESSAGE_DRAG,
	MESSAGE_TRACK, MESSAGE_VALUE, MESSAGE_PARAMS, MESSAGE_MOVE, MESSAGE_RECORD_SIZE, MESSAGE_EVENT, MESSAGE_TARGET, MESSAGE_BOUNDS,
	MESSAGE_WINDOW_SIZE, MESSAGE_TAB, MESSAGE_MULTIPART, MESSAGE_WINDOW_STATE };
enum { MULTIPART_HIDE, MULTIPART_ERASE, MULTIPART_SHOW };
enum { CTL_NO_WINDOWS = 0x1001, CTL_NOT_STARTED = 0x1002, CTL_NONE = 0x1004, CTL_NO_EXTENDED = 0x1005, CTL_NO_TARGET = 0x1006,
	CTL_NOT_EXTENDED = 0x1007, CTL_NOT_FOR_TARGET = 0x1008, CTL_NO_ID = 0x1009, CTL_NOTHING_FOR_TARGET = 0x100b, CTL_NO_FRONT = 0x100c };
enum { PART_BUTTON = 2, PART_CHECK, PART_RADIO, PART_UP, PART_DOWN, PART_PAGE_UP, PART_PAGE_DOWN, PART_TEXT, PART_GROW, PART_LINE,
	PART_POP_UP, /* GUESS: the next number; the manual has none for it. */
	PART_INDICATORS = 0x80, PART_THUMB = 0x81, PART_EDIT_TEXT = 130, PART_EDIT_BAR, PART_EDIT_GROW };

enum iigs_control_kind { IIGS_CONTROL_CUSTOM, IIGS_CONTROL_BUTTON, IIGS_CONTROL_CHECK, IIGS_CONTROL_RADIO, IIGS_CONTROL_BAR, IIGS_CONTROL_GROW,
	IIGS_CONTROL_TEXT, IIGS_CONTROL_LINE, IIGS_CONTROL_POP_UP, IIGS_CONTROL_ITEM /* see struct iigs_control_hooks */,
	IIGS_CONTROL_UNKNOWN, /* has only its record */
	IIGS_CONTROL_EDIT, IIGS_CONTROL_LIST, IIGS_CONTROL_ICON };

/* What the Dialog Manager adds to a control that is an item of a dialog. Its functions are false when the program cannot go on. */
struct iigs_control_hooks {
	/* Draws an IIGS_CONTROL_ITEM, in the port of the window. */
	bool (*draw)(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control);
	/* in place of an action procedure */
	bool (*act)(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, uint16_t part);
	uint16_t part; /* of an IIGS_CONTROL_ITEM */
};

struct iigs_control {
	struct iigs_control *next;
	uint32_t handle, window;
	uint64_t generation;
	struct iigs_list_control *list;
	uint32_t list_owner;
	enum iigs_control_kind kind;
	ControlRef host; /* Darling's, invisible but while it draws or follows the mouse */
	uint32_t line;   /* LineEdit's record */
	uint32_t edit_owner, edit_bar, edit_grow, edit_external_bar; /* the TextEdit control and its parts */
	const struct iigs_control_hooks *hooks; /* NULL but for an item of a dialog */
	short beyond;    /* how far the title of a check box or radio button reaches to the right of its rectangle */
	bool extended;
	bool tracking;
	bool leaving;    /* Its definition procedure has been told that it goes. */
	bool dead;       /* It is only here for the callers that still have it, as a closed window is. */
};

enum { IIGS_CONTROLS_MOST = 512 }; /* in a window, for the calls that go through all of them */

/* What NewControl gets as parameters and NewControl2 in a template */
struct iigs_control_spec {
	uint32_t window, title, proc, refcon, color, id;
	uint32_t icon;
	uint16_t icon_mode;
	const struct iigs_list_spec *list;
	uint32_t template; /* its address, or 0 */
	Rect rect;
	uint16_t flag, value, view, data, more, just, title_width;
	uint8_t keys[6];
	const struct iigs_control_hooks *hooks;
	enum iigs_control_kind kind; /* with hooks */
};
uint16_t iigs_control_new(struct iigs_invocation *call, struct iigs_managers *managers, const struct iigs_control_spec *spec, uint32_t *handle);
bool iigs_control_remove_edit(struct iigs_managers *, uint32_t handle);
bool iigs_control_dispose(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control);

/* NULL for a handle that is no control's, and when the program has made the block of the record smaller */
struct iigs_control *iigs_control_at(struct iigs_managers *managers, uint32_t handle);
uint8_t *iigs_control_record(struct iigs_managers *managers, const struct iigs_control *control);
static inline bool iigs_control_visible(const uint8_t *record)
{
	return !(record[CTL_FLAG] & CTL_INVISIBLE);
}
static inline unsigned iigs_control_more(const struct iigs_control *control, const uint8_t *record)
{
	return control->extended ? (unsigned)iigs_read(record + CTL_MORE, 2) : 0;
}
/* The controls of a window, the newest first. They are handles because the program can dispose of any while one is worked on. */
unsigned iigs_controls_of(struct iigs_managers *managers, uint32_t window, uint32_t handles[IIGS_CONTROLS_MOST]);

/* Calls the definition procedure of a control that has one of the program; the others answer 0. The functions that can run a routine of
 * the program are false when the program cannot go on. After them the control can be dead, and its record elsewhere.
 */
bool iigs_control_ask(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, uint16_t message,
	uint32_t param, uint32_t *result);
uint16_t iigs_control_definition(struct iigs_invocation *, uint32_t *definition, uint64_t *generation, uint32_t *address);
/* How large a record is, but for that of a control with a definition procedure */
uint32_t iigs_control_size(enum iigs_control_kind kind, bool extended);
bool iigs_control_draw(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, uint16_t part);
bool iigs_control_set_value(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, uint16_t value);
/* HideControl and ShowControl */
bool iigs_control_show(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, bool shown);
/* DrawControls */
bool iigs_controls_draw(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t window);
/* Whether a button with round corners has the bold outline of a default button */
void iigs_control_bold(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, bool bold);
/* A button looks pressed for a moment, because a key stands for a click in it. */
bool iigs_control_flash(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control);
bool iigs_control_move(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, short x, short y);

/* Darling's control gets what the record says. False when there is none, or no window. */
bool iigs_control_mirror(struct iigs_managers *managers, struct iigs_control *control, struct iigs_window_place *place);
void iigs_control_put_parts(struct iigs_managers *managers, struct iigs_control *control, const struct iigs_window_place *place);
/* Darling's drawing in the window of a control goes where the program can draw: in the content and in the clip of the window's port. */
void iigs_control_clip(struct iigs_managers *managers, const struct iigs_control *control, const struct iigs_window_place *place);
/* A rectangle of the window in the coordinates of Darling's window */
Rect iigs_control_to_host(const struct iigs_window_place *place, Rect rect);

/* Takes every other pixel of a text that is not active away, as the classic Mac OS does. Darling's QuickDraw has no grayishTextOr. */
void iigs_control_dim(const Rect *rect);

/* The port of a window as the texts of controls are drawn: with the plain pen and colors, and the system font but for a dialog's item, which
 * has the font of the port. Afterwards the port gets its own fields back.
 */
struct iigs_look {
	uint8_t bytes[PORT_PIC_SAVE - PORT_BACK_PATTERN];
};
bool iigs_look_plain(struct iigs_managers *managers, const struct iigs_control *control, struct iigs_look *before);
void iigs_look_again(struct iigs_managers *managers, uint32_t window, const struct iigs_look *before);

/* A line of text whose rectangle is another one now */
void iigs_control_place_line(struct iigs_managers *managers, const struct iigs_control *control, Rect rect);
/* LineEdit's work for the control of a line, with the port as its text is drawn */
void iigs_control_edit(struct iigs_managers *managers, const struct iigs_control *control, enum iigs_line_action action,
	const struct iigs_event *event);
void iigs_control_select(struct iigs_managers *managers, const struct iigs_control *control, uint16_t from, uint16_t to);
/* The control of a pop-up menu. Its rectangle has the title, and the box with the chosen item, which goes to the record again. */
uint16_t iigs_pop_up_make(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control);
Rect iigs_pop_up_place(struct iigs_managers *managers, const struct iigs_control *control);
void iigs_pop_up_draw(struct iigs_managers *managers, const struct iigs_control *control, const struct iigs_window_place *place);
uint16_t iigs_pop_up_track(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control,
	const struct iigs_window_place *place, Point click);
/* Whether a key belongs to an item, which is the chosen one then */
bool iigs_pop_up_key(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, const struct iigs_event *event);
/* What the control covers has to be drawn again. */
bool iigs_control_invalidate(struct iigs_managers *managers, const struct iigs_control *control);

/* The part at a place in the local coordinates of the window */
bool iigs_control_test(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, Point where, uint16_t *part);
uint16_t iigs_control_find(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t window, Point where, uint32_t *found);
/* From a click at a place of the screen; action is the parameter of TrackControl. */
uint16_t iigs_control_track(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t handle, Point where, uint32_t action, uint16_t modifiers);

/* The control gets the keys from now on; 0 takes them from the one that had them. */
bool iigs_control_edit_menu(struct iigs_invocation *, struct iigs_managers *, uint32_t window, uint16_t item, uint32_t *target);
bool iigs_control_make_target(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t window, uint32_t handle);
/* SendEventToCtl: the handle of the control that took the event which is at the address, or 0, and what its definition procedure said */
uint32_t iigs_control_event(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t window, bool target_only, uint32_t address,
	uint32_t *said);
/* What TaskMaster does with a check box or a radio button after a click or a key */
bool iigs_control_toggle(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t handle);
/* 0 for a control that has no number */
uint32_t iigs_control_id(struct iigs_managers *managers, uint32_t handle);

uint16_t iigs_control_find_call(struct iigs_invocation *call);
uint16_t iigs_control_test_call(struct iigs_invocation *call);
uint16_t iigs_control_track_call(struct iigs_invocation *call);
uint16_t iigs_control_drag_call(struct iigs_invocation *call);
uint16_t iigs_drag_rect_call(struct iigs_invocation *call);
uint16_t iigs_control_target_call(struct iigs_invocation *call);
uint16_t iigs_control_event_call(struct iigs_invocation *call);
uint16_t iigs_control_id_call(struct iigs_invocation *call);
uint16_t iigs_control_message_call(struct iigs_invocation *call);

#endif
