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
		bool in_menu;    /* FixFontMenu was called. */
		struct iigs_font *list;
		struct iigs_font_family *families;
	} fonts;

	struct {
		bool started;
		uint16_t owner, scrap_length;
		uint32_t scrap; /* a handle */
		struct iigs_line *list;
	} lines;

	struct {
		uint32_t definition, keyboard;
		uint64_t generation;
		bool started;
	} lists;

	struct {
		bool started;
		uint16_t owner;
		struct iigs_edit *list;
		struct iigs_edit *active;
		uint32_t definition;
		uint64_t definition_generation;
	} edits;

	struct {
		bool started;
		uint16_t owner, direct_page;
		uint32_t icons;            /* the font of SetCtlIcons */
		uint32_t strings;          /* the array of SetCtlParamPtr */
		struct iigs_control *list; /* the newest first */
	} controls;

	struct {
		bool started, hidden;
		uint16_t owner, global; /* global: of MenuGlobal */
		short next_id;          /* of Darling's menus */
		uint32_t port, colors;  /* the manager's port, and the color table of all bars */
		uint32_t handles[2];    /* the blocks of both */
		struct iigs_menu *list, *lit; /* lit: whose title is highlighted on the screen */
		struct iigs_menu_bar *bars, *system, *current;
	} menus;

	struct {
		bool started, any_alert;
		uint16_t stage, alert;    /* of the last alert: its stage from 0 to 3, and its ID */
		uint32_t font, sound;     /* of SetDAFont and ErrorSound, or 0 */
		uint8_t texts[4][256];    /* of ParamText */
		struct iigs_dialog *list;
	} dialogs;

	struct {
		bool started, unloaded; /* unloaded: UnloadScrap was the last call */
		uint16_t count;
		uint32_t path, path_block; /* of the Clipboard file, which is never made, and our block with the usual path */
		struct iigs_scrap_copy *copies;
		PasteboardRef clipboard;
	} scrap;

	struct {
		bool started, invisible; /* invisible: SFShowInvisible */
		uint16_t owner;
	} files;

	uint8_t others; /* which of the sets of iigs_others.c are started */
	bool auxiliary; /* QuickDraw II Auxiliary is started. */
};

void iigs_managers_create(struct iigs_managers *managers, struct iigs_qd *qd);
void iigs_managers_destroy(struct iigs_managers *managers);
/* Adds the tool sets; they get the managers as their context. The Event Manager needs the dispatcher's tools. */
bool iigs_managers_register(struct iigs_managers *managers, struct iigs_dispatch *dispatch);

extern const struct iigs_handler_table iigs_event_handlers, iigs_window_handlers, iigs_auxiliary_handlers, iigs_font_handlers,
	iigs_line_handlers, iigs_control_handlers, iigs_menu_handlers, iigs_dialog_handlers, iigs_scrap_handlers,
	iigs_standard_file_handlers, iigs_print_handlers, iigs_list_handlers, iigs_edit_handlers;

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
/* The tick count of the machine, which can be behind Darling's */
uint32_t iigs_event_ticks(const struct iigs_managers *managers);

/* What templates refer to: by a pointer, a handle or the ID of a resource of the type. size is what can be read there. */
enum { IIGS_BY_POINTER, IIGS_BY_HANDLE, IIGS_BY_RESOURCE };
uint16_t iigs_reference(struct iigs_invocation *call, struct iigs_managers *managers, unsigned kind, uint16_t type, uint32_t reference,
	uint32_t *address, uint32_t *size);
uint16_t iigs_checked_reference(struct iigs_invocation *call, struct iigs_managers *managers, unsigned kind, uint16_t type, uint32_t reference,
	uint32_t *address, uint32_t *size);

/* The address of the port that stands for a window of ours, or 0 */
uint32_t iigs_window_address(struct iigs_managers *managers, WindowRef ref);
/* For an activate event: whether the active window changes between one of the program and one of the system */
bool iigs_window_changes_kind(struct iigs_managers *managers, uint32_t address, bool active, bool remember);
void iigs_windows_background(struct iigs_managers *managers);
void iigs_windows_close(struct iigs_managers *managers);
/* What the Desk Manager asks for, as desk_window of struct iigs_tools_host; the context there is the embedder's. */
uint16_t iigs_managers_desk_window(struct iigs_managers *managers, struct iigs_desk_window_request *request);

/* The menu bar takes its place from the region of the desk, or gives it back. */
void iigs_windows_menu_bar(struct iigs_managers *managers, bool shown);

/* For TaskMaster: what the user has chosen with a click in the bar or with a key, as MenuSelect and MenuKey leave it in TaskData */
uint32_t iigs_menu_task(struct iigs_managers *managers, const struct iigs_event *event);
void iigs_menu_unlight(struct iigs_managers *managers, uint16_t id);
/* An item at the end of a menu of the current bar. False when there is none, or there is an error. */
bool iigs_menu_append(struct iigs_managers *managers, uint16_t id, const uint8_t *name, uint16_t item_id, uint16_t *error);
void iigs_menus_close(struct iigs_managers *managers);
/* What the Desk Manager asks for, as desk_menu of struct iigs_tools_host */
uint16_t iigs_managers_desk_menu(struct iigs_managers *managers, uint16_t id, const struct iigs_desk_menu_entry *entries, size_t count);

void iigs_fonts_close(struct iigs_managers *managers);
/* InstallFont without a scaling word, for the current port */
uint16_t iigs_font_install(struct iigs_managers *managers, uint32_t id);

/* LineEdit's records; a handle that is not a record's does nothing. */
enum iigs_line_action { IIGS_LINE_IDLE, IIGS_LINE_ACTIVATE, IIGS_LINE_DEACTIVATE, IIGS_LINE_UPDATE, IIGS_LINE_KEY, IIGS_LINE_CLICK,
	IIGS_LINE_SELECT_ALL, IIGS_LINE_CUT, IIGS_LINE_COPY, IIGS_LINE_PASTE, IIGS_LINE_DELETE };
uint16_t iigs_line_new(struct iigs_managers *managers, const Rect *dest, const Rect *view, uint16_t most, uint32_t *handle);
void iigs_line_dispose(struct iigs_managers *managers, uint32_t handle);
uint16_t iigs_line_do(struct iigs_managers *managers, uint32_t handle, enum iigs_line_action action, const struct iigs_event *event);
void iigs_line_set_text(struct iigs_managers *managers, uint32_t handle, const uint8_t *text, uint32_t length);
/* The rectangles of the record move by h and v. */
void iigs_line_move(struct iigs_managers *managers, uint32_t handle, short h, short v);
void iigs_line_place(struct iigs_managers *managers, uint32_t handle, const Rect *rect);
/* The text as a Pascal string */
void iigs_line_text(struct iigs_managers *managers, uint32_t handle, uint8_t string[256]);
void iigs_line_select(struct iigs_managers *managers, uint32_t handle, uint16_t from, uint16_t to);
void iigs_lines_close(struct iigs_managers *managers);
/* Draws text in a rectangle of the current port, with wrap as LETextBox2 does. */
uint16_t iigs_text_box(struct iigs_invocation *call, struct iigs_managers *managers, const uint8_t *text, uint32_t length, const Rect *rect,
	int just, bool wrap);

/* NewControl2: the controls of a template or of a list of them; handle is that of a single one, or 0. */
uint16_t iigs_controls_new(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t window, unsigned form, uint32_t reference,
	uint32_t *handle);
/* KillControls. This one and the two at the end are false when the program cannot go on. */
bool iigs_controls_dispose(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t window);
/* The controls of a window that goes, without a word to the program; those that a call may still have stay until iigs_controls_release. */
void iigs_controls_kill(struct iigs_managers *managers, uint32_t window);
void iigs_controls_release(struct iigs_managers *managers);
void iigs_controls_close(struct iigs_managers *managers);
/* The content of a window has another size, or the window has been activated or deactivated (tmCRedraw). */
bool iigs_controls_sized(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t window);
bool iigs_controls_activated(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t window, bool active);

/* A window goes, and with it the dialog that it may be. */
void iigs_dialog_gone(struct iigs_managers *managers, uint32_t window);

void iigs_scrap_close(struct iigs_managers *managers);

#endif
