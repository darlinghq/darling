// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// What the tool sets of the user interface share. They are on top of QuickDraw II.
#ifndef IIGS_MANAGERS_H
#define IIGS_MANAGERS_H

#include "iigs_grafport.h"
#include "iigs_tools.h"

#define IIGS_EVENT_SIZE 16u

/* An event record; where is on the screen. */
struct iigs_event {
	uint16_t what, modifiers;
	uint32_t message, when;
	Point where;
};

struct iigs_managers {
	struct iigs_qd *qd;
	struct iigs_memory *memory;
	struct iigs_mm *mm;
	struct iigs_dispatch *dispatch;

	struct {
		bool started;
		uint16_t direct_page, mask, limit, translation;
		uint32_t size, count;
		struct iigs_event *queue; /* the oldest first */
		UInt32 last_pass;
	} events;

	struct {
		bool started, was_system; /* was_system: the window that was deactivated last belongs to the system */
		uint16_t owner, global;
		uint32_t port, room;      /* the manager's port, and memory for a rectangle that a routine of the program gets */
		uint32_t handles[2];      /* the blocks of both */
		uint32_t desk, pattern;   /* the region of the desk as a handle, and what the program gave as its pattern */
		uint32_t background;      /* a region of the program that follows the desk not covered by windows */
		uint32_t info_port;       /* the current port before StartInfoDrawing */
		uint32_t colors;          /* the color table of new windows that name none, or 0 */
		struct iigs_window *list;
	} windows;
	struct iigs_window *closed_windows; /* see iigs_windows_enter */

	struct {
		bool started;
		uint16_t owner;
		uint32_t system; /* the font ID */
		int folder;      /* of the font files, or -1 */
		struct iigs_font *list;
		struct iigs_font_family *families;
	} fonts;

	struct {
		bool started;
		uint16_t owner, scrap_length;
		uint32_t scrap; /* a handle */
		struct iigs_line *list;
	} lines;

	bool auxiliary; /* QuickDraw II Auxiliary is started. */
};

void iigs_managers_create(struct iigs_managers *managers, struct iigs_qd *qd);
void iigs_managers_destroy(struct iigs_managers *managers);
/* Adds the tool sets; they get the managers as their context. The Event Manager needs the dispatcher's tools. */
bool iigs_managers_register(struct iigs_managers *managers, struct iigs_dispatch *dispatch);

extern const struct iigs_handler_table iigs_event_handlers, iigs_window_handlers, iigs_auxiliary_handlers, iigs_font_handlers,
	iigs_line_handlers;

/* Every call of a tool set on top of the windows begins with it: what the program has drawn into the screen since the last call is no
 * damage to repair, and the background of new parts of windows is the program's.
 */
struct iigs_managers *iigs_managers_enter(struct iigs_invocation *call);

/* Before a call of Darling's that follows the mouse from a click at where; the first one only says whether the button is up again */
bool iigs_event_click_over(struct iigs_managers *managers, Point *where);
void iigs_event_before_tracking(struct iigs_managers *managers, Point where);
/* The next event of the mask, or a null event and false; windows: activate and update events too */
bool iigs_event_next(struct iigs_managers *managers, uint16_t mask, bool remove, bool windows, struct iigs_event *event);
void iigs_event_pack(uint8_t *bytes, const struct iigs_event *event);
void iigs_event_unpack(const uint8_t *bytes, struct iigs_event *event);
void iigs_events_close(struct iigs_managers *managers);
/* For the hardware registers of the machine: where the mouse is and whether its button is down, and the next key, if there is one. The key
 * is taken from the queue, or from Carbon while the Event Manager is not started.
 */
void iigs_event_mouse(struct iigs_managers *managers, uint16_t *x, uint16_t *y, bool *down);
bool iigs_event_key(struct iigs_managers *managers, uint8_t *key);

/* The address of the port that stands for a window of ours, or 0 */
uint32_t iigs_window_address(struct iigs_managers *managers, WindowRef ref);
/* For an activate event: whether the active window changes between one of the program and one of the system */
bool iigs_window_changes_kind(struct iigs_managers *managers, uint32_t address, bool active, bool remember);
void iigs_windows_background(struct iigs_managers *managers);
void iigs_windows_close(struct iigs_managers *managers);
/* What the Desk Manager asks for, as desk_window of struct iigs_tools_host; the context there is the embedder's. */
uint16_t iigs_managers_desk_window(struct iigs_managers *managers, struct iigs_desk_window_request *request);

void iigs_fonts_close(struct iigs_managers *managers);
/* InstallFont without a scaling word, for the current port */
uint16_t iigs_font_install(struct iigs_managers *managers, uint32_t id);

/* LineEdit's records; a handle that is not a record's does nothing. */
enum iigs_line_action { IIGS_LINE_IDLE, IIGS_LINE_ACTIVATE, IIGS_LINE_DEACTIVATE, IIGS_LINE_UPDATE, IIGS_LINE_KEY, IIGS_LINE_CLICK,
	IIGS_LINE_CUT, IIGS_LINE_COPY, IIGS_LINE_PASTE, IIGS_LINE_DELETE };
uint16_t iigs_line_new(struct iigs_managers *managers, const Rect *dest, const Rect *view, uint16_t most, uint32_t *handle);
void iigs_line_dispose(struct iigs_managers *managers, uint32_t handle);
uint16_t iigs_line_do(struct iigs_managers *managers, uint32_t handle, enum iigs_line_action action, const struct iigs_event *event);
void iigs_line_set_text(struct iigs_managers *managers, uint32_t handle, const uint8_t *text, uint32_t length);
void iigs_line_select(struct iigs_managers *managers, uint32_t handle, uint16_t from, uint16_t to);
void iigs_lines_close(struct iigs_managers *managers);
/* Draws text in a rectangle of the current port, with wrap as LETextBox2 does. */
uint16_t iigs_text_box(struct iigs_invocation *call, struct iigs_managers *managers, const uint8_t *text, uint32_t length, const Rect *rect,
	int just, bool wrap);

#endif
