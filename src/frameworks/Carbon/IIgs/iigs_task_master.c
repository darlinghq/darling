// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The part of the Window Manager that follows the mouse: FindWindow, the parts of the frame, the scroll bars and TaskMaster
#include "iigs_controls.h"
#include "iigs_tools_internal.h"

#include <stdlib.h>

static unsigned function(const struct iigs_invocation *call)
{
	return call->report->number >> 8;
}

#pragma mark The mouse

/* What the mouse may leave the limits by while it drags a window, when the program does not say */
enum { GRACE = 8 };

static Point point_of(uint32_t x, uint32_t y)
{
	return (Point){.v = (short)y, .h = (short)x};
}

static uint16_t find(struct iigs_managers *managers, Point where, struct iigs_window **found)
{
	WindowRef ref = NULL;
	WindowPartCode part = FindWindow(where, &ref);
	struct iigs_window *window = iigs_window_of(managers, ref);
	*found = window;
	if (part == inMenuBar)
		return MENU_BAR;
	if (!window)
		return ref ? NO_HIT : DESK;
	uint16_t code = FRAME;
	switch (part) {
	case inDrag: code = window->frame & MOVABLE ? DRAG : FRAME; break;
	case inGrow: code = window->frame & GROW_BOX ? GROW : CONTENT; break;
	case inGoAway: code = GO_AWAY; break;
	case inZoomIn:
	case inZoomOut: code = ZOOM; break;
	case inContent: {
		Rect place = iigs_window_content(window), whole = iigs_window_whole(window);
		if (PtInRect(where, &place))
			code = CONTENT;
		else if (where.v < place.top)
			code = INFO_BAR;
		else if ((window->frame & GROW_BOX) && where.h >= whole.right - iigs_window_room(window, 'r') && where.v >= whole.bottom - BAR)
			/* The size box belongs to the active window. */
			code = window->window == FrontWindow() ? GROW : FRAME;
		break;
	}
	}
	return (uint16_t)(code | (window->system ? SYSTEM_WINDOW : 0));
}

uint16_t iigs_find_window(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	struct iigs_window *window;
	uint8_t bytes[4];
	call->value = find(managers, point_of(call->arguments[1], call->arguments[2]), &window);
	iigs_write(bytes, 4, window ? window->address : 0);
	return iigs_guest_write(managers->memory, call->arguments[0], bytes, 4) ? 0 : iigs_bad_pointer(call);
}

static bool in_close_box(struct iigs_managers *managers, struct iigs_window *window, Point where)
{
	iigs_event_before_tracking(managers, where);
	return TrackGoAway(window->window, where);
}

static bool in_zoom_box(struct iigs_managers *managers, struct iigs_window *window, Point where)
{
	iigs_event_before_tracking(managers, where);
	return TrackBox(window->window, where, window->frame & ZOOMED ? inZoomIn : inZoomOut);
}

uint32_t iigs_window_grow(struct iigs_managers *managers, struct iigs_window *window, Point where, int min_width, int min_height)
{
	int width = managers->qd->master_scb & IIGS_SCB_640 ? 640 : 320;
	int max_height = window->pair[MAX_GROW][0] ? window->pair[MAX_GROW][0] : IIGS_SCREEN_ROWS;
	int max_width = window->pair[MAX_GROW][1] ? window->pair[MAX_GROW][1] : width;
	Rect limits = {(short)(min_height + iigs_window_room(window, 't') + iigs_window_room(window, 'b')),
		(short)(min_width + iigs_window_room(window, 'r')),
		(short)(max_height + iigs_window_room(window, 't') + iigs_window_room(window, 'b')), (short)(max_width + iigs_window_room(window, 'r'))};
	iigs_event_before_tracking(managers, where);
	uint32_t size = (uint32_t)GrowWindow(window->window, where, &limits);
	if (!size)
		return 0;
	return (uint32_t)(uint16_t)((size & 0xffff) - (unsigned)iigs_window_room(window, 'r')) << 16 |
		(uint16_t)((size >> 16) - (unsigned)(iigs_window_room(window, 't') + iigs_window_room(window, 'b')));
}

/* The outline follows the mouse, which may leave the limits by grace pixels, and the window goes where it was let go, in its place of the
 * order. The flag is that of DragWindow (volume 3, 52-3): the grid, and bit 15 to bring the window to the front then.
 */
static void drag(struct iigs_managers *managers, struct iigs_window *window, Point where, uint16_t flag, int grace, const Rect *limits)
{
	bool wide = (managers->qd->master_scb & IIGS_SCB_640) != 0;
	Rect all = {(short)(GetMBarHeight() + 4), 4, IIGS_SCREEN_ROWS - 4, (short)((wide ? 640 : 320) - 4)}, slop;
	int grid = flag & 0xff ? flag & 0xff : wide ? 8 : 4;
	RgnHandle outline = NewRgn();
	if (!limits)
		limits = &all;
	slop = *limits;
	InsetRect(&slop, (short)-grace, (short)-grace);
	GetWindowRegion(window->window, kWindowStructureRgn, outline);
	iigs_event_before_tracking(managers, where);
	uint32_t moved = (uint32_t)DragGrayRgn(outline, where, limits, &slop, noConstraint, NULL);
	DisposeRgn(outline);
	if (moved == 0x80008000)
		return;
	short right = (short)moved, down = (short)(moved >> 16);
	right = (short)(right / grid * grid);
	if (right || down) {
		Rect place = iigs_window_content(window);
		OffsetRect(&place, right, down);
		iigs_window_put(window, place);
	}
	if (flag & 0x8000)
		SelectWindow(window->window);
}

uint16_t iigs_track_window(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	unsigned number = function(call);
	struct iigs_window *window = iigs_window_at(managers, call->arguments[call->report->call->parameter_count - 1]);
	if (!window)
		return 0;
	switch (number) {
	case 0x18:
		call->value = in_close_box(managers, window, point_of(call->arguments[0], call->arguments[1])) ? 0xffff : 0;
		return 0;
	case 0x26:
		call->value = in_zoom_box(managers, window, point_of(call->arguments[0], call->arguments[1])) ? 0xffff : 0;
		return 0;
	case 0x1a: {
		Rect limits;
		bool given = call->arguments[4] != 0;
		if (given && !iigs_get_rect(managers->memory, call->arguments[4], &limits))
			return iigs_bad_pointer(call);
		drag(managers, window, point_of(call->arguments[1], call->arguments[2]), (uint16_t)call->arguments[0],
			(uint16_t)call->arguments[3] ? (uint16_t)call->arguments[3] : GRACE, given ? &limits : NULL);
		iigs_windows_settle(call, managers);
		return 0;
	}
	default:
		call->value = iigs_window_grow(managers, window, point_of(call->arguments[2], call->arguments[3]), (short)call->arguments[0],
			(short)call->arguments[1]);
		return 0;
	}
}

#pragma mark Scrolling

static struct {
	struct iigs_invocation *call;
	struct iigs_window *window;
	bool failed;
} scrolling;

static void set_origin_value(struct iigs_window *window, unsigned axis, int value)
{
	Rect place = iigs_window_content(window);
	int size = axis ? place.right - place.left : place.bottom - place.top, most = window->pair[DATA_SIZE][axis] - size;
	value = value > most ? most : value;
	value = value < 0 ? 0 : value;
	if (axis)
		value &= window->origin_mask;
	if (value == window->pair[ORIGIN][axis])
		return;
	window->pair[ORIGIN][axis] = (uint16_t)value;
	iigs_window_bars(window);
}

static short page_of(const struct iigs_window *window, unsigned axis)
{
	Rect place = iigs_window_content(window);
	short size = (short)(axis ? place.right - place.left : place.bottom - place.top);
	short page = (short)window->pair[PAGE][axis];
	/* 0 means the height less 10 (volume 2, page 25-88). */
	return page ? page : (short)(size > 10 ? size - 10 : 1);
}

/* The content is drawn anew at its new place. */
static void redraw_scrolled(void)
{
	struct iigs_window *window = scrolling.window;
	struct iigs_managers *managers = iigs_managers_enter(scrolling.call);
	iigs_window_stale(window);
	if (window->content_draw && !iigs_window_update(scrolling.call, managers, window))
		scrolling.failed = true;
	if (window->closed)
		scrolling.window = NULL;
}

static pascal void scroll_action(ControlRef bar, ControlPartCode part)
{
	struct iigs_window *window = scrolling.window;
	if (!window || scrolling.failed || !part)
		return;
	unsigned axis = window->bars[1] == bar;
	int step = 0;
	switch (part) {
	case kControlUpButtonPart: step = -(int)window->pair[SCROLL][axis]; break;
	case kControlDownButtonPart: step = window->pair[SCROLL][axis]; break;
	case kControlPageUpPart: step = -page_of(window, axis); break;
	case kControlPageDownPart: step = page_of(window, axis); break;
	}
	uint16_t before = window->pair[ORIGIN][axis];
	set_origin_value(window, axis, before + step);
	if (before != window->pair[ORIGIN][axis])
		redraw_scrolled();
}

/* False when the mouse is on no scroll bar */
static bool scroll(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_window *window, const Point click)
{
	Point where = click;
	Rect whole = iigs_window_whole(window);
	CGrafPtr old;
	ControlRef bar = NULL;
	GetPort(&old);
	SetPortWindowPort(window->window);
	where.v = (short)(where.v - whole.top);
	where.h = (short)(where.h - whole.left);
	ControlPartCode part = FindControl(where, window->window, &bar);
	bool found = part && bar && (bar == window->bars[0] || bar == window->bars[1]);
	if (found) {
		scrolling.call = call;
		scrolling.window = window;
		scrolling.failed = false;
		Point release = click;
		if (iigs_event_click_over(managers, &release)) {
			/* A quick click still counts once; the thumb has not moved. */
			if (part != kControlIndicatorPart)
				scroll_action(bar, part);
		} else if (part == kControlIndicatorPart) {
			unsigned axis = window->bars[1] == bar;
			uint16_t before = window->pair[ORIGIN][axis];
			if (TrackControl(bar, where, NULL)) {
				set_origin_value(window, axis, GetControlValue(bar));
				if (before != window->pair[ORIGIN][axis])
					redraw_scrolled();
			}
		} else {
			ControlActionUPP action = NewControlActionUPP(scroll_action);
			TrackControl(bar, where, action);
			DisposeControlActionUPP(action);
		}
		scrolling.call = NULL;
		scrolling.window = NULL;
	}
	SetPort(old);
	return found;
}

#pragma mark TaskMaster

struct task {
	struct iigs_event event;
	uint32_t data, mask, record;
	bool accessory; /* the call is TaskMasterDA */
};

static void set_low(struct task *task, uint16_t value)
{
	task->data = (task->data & 0xffff0000) | value;
}

/* Clicks close to each other in time and place are counted in the record. */
static void count_click(struct iigs_managers *managers, const struct task *task)
{
	uint8_t bytes[TASK_LONG];
	iigs_guest_read(managers->memory, task->record, bytes, sizeof(bytes));
	unsigned count = (unsigned)iigs_read(bytes + TASK_CLICKS, 2);
	int down = task->event.where.v - (int16_t)iigs_read(bytes + TASK_POINT, 2);
	int right = task->event.where.h - (int16_t)iigs_read(bytes + TASK_POINT + 2, 2);
	/* GUESS: near is 5 pixels in each direction; the manual gives no number. */
	bool again = count && task->event.when - iigs_read(bytes + TASK_LAST_CLICK, 4) < GetDblTime() && abs(down) <= 5 && abs(right) <= 5;
	iigs_write(bytes + TASK_CLICKS, 2, again ? count + 1 : 1);
	iigs_write(bytes + TASK_LAST_CLICK, 4, task->event.when);
	iigs_write(bytes + TASK_POINT, 2, (uint16_t)task->event.where.v);
	iigs_write(bytes + TASK_POINT + 2, 2, (uint16_t)task->event.where.h);
	iigs_guest_write(managers->memory, task->record + TASK_LAST_CLICK, bytes + TASK_LAST_CLICK, 6);
	iigs_guest_write(managers->memory, task->record + TASK_POINT, bytes + TASK_POINT, 4);
}

/* The Desk Manager has dealt with a click in a window of the system. */
static uint16_t click_done(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	uint8_t low[2];
	iigs_write(low, 2, CLICK_CALLED);
	iigs_guest_write(managers->memory, call->arguments[1] + IIGS_EVENT_SIZE, low, 2);
	return 0;
}

static void activate(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_window *window)
{
	SelectWindow(window->window);
	iigs_windows_settle(call, managers);
}

/* The fields of the record that say what became of an event of a control */
static void put_control(struct iigs_managers *managers, const struct task *task, uint32_t control, uint32_t parts, uint32_t id)
{
	uint8_t bytes[12];
	iigs_write(bytes, 4, control);
	iigs_write(bytes + TASK_PARTS - TASK_CONTROL, 4, parts);
	iigs_write(bytes + TASK_CONTROL_ID - TASK_CONTROL, 4, id);
	iigs_guest_write(managers->memory, task->record + TASK_CONTROL, bytes, sizeof(bytes));
}

/* TaskMasterContent, for a click in the content of the active window */
static uint16_t content_task(struct iigs_invocation *call, struct iigs_managers *managers, struct task *task)
{
	uint32_t handle;
	if (!(task->mask & TM_CONTROLS))
		return CONTENT;
	put_control(managers, task, 0, 0, 0);
	uint16_t part = iigs_control_find(call, managers, task->data, task->event.where, &handle);
	const struct iigs_control *control = iigs_control_at(managers, handle);
	if (!part || !control)
		return CONTENT;
	bool bar = control->kind == IIGS_CONTROL_BAR;
	uint32_t id = iigs_control_id(managers, handle);
	put_control(managers, task, handle, part, id);
	uint16_t released = iigs_control_track(call, managers, handle, task->event.where, 0xffffffff, task->event.modifiers);
	if (released || bar) {
		put_control(managers, task, handle, (uint32_t)released << 16 | part, id);
		iigs_control_toggle(call, managers, handle);
		return IN_CONTROL;
	}
	set_low(task, IN_CONTROL);
	return 0;
}

/* The controls of the front window get a key, or the time that goes by. */
static bool control_event(struct iigs_invocation *call, struct iigs_managers *managers, struct task *task, bool target_only)
{
	uint32_t window = iigs_front_window(managers), said;
	put_control(managers, task, 0, 0, 0);
	uint32_t handle = window ? iigs_control_event(call, managers, window, target_only, task->record, &said) : 0;
	if (!handle)
		return false;
	put_control(managers, task, handle, said, iigs_control_id(managers, handle));
	if (!target_only) {
		task->data = window;
		iigs_control_toggle(call, managers, handle);
	}
	return true;
}

/* What became of a choice from a menu (volume 3, pages 52-38 to 52-40 and 52-49 to 52-51). *done is false when there was none and the event is
 * to be looked at further. Without the Desk Manager the items that are its own are the program's.
 */
static uint16_t menu_task(struct iigs_invocation *call, struct iigs_managers *managers, struct task *task, bool *done)
{
	enum { LAST_ACCESSORY = 249, FIRST_EDIT = 250, CLOSE_ITEM = 255 };
	uint32_t choice = iigs_menu_task(managers, &task->event), value;
	const uint16_t item = (uint16_t)choice, menu = (uint16_t)(choice >> 16);
	const bool special = item > LAST_ACCESSORY && item <= CLOSE_ITEM, desk = iigs_tool_present(call->dispatch, 5);
	uint16_t code = item > CLOSE_ITEM ? MENU_BAR : SPECIAL, did, error;
	uint8_t bytes[4];
	*done = item || (menu && task->mask & TM_INACTIVE);
	if (!item) {
		if (*done)
			task->data = choice;
		else if (task->event.what == mouseDown)
			set_low(task, MENU_BAR);
		return *done ? INACTIVE_ITEM : 0;
	}
	task->data = choice;
	if (item <= LAST_ACCESSORY) {
		const struct iigs_tool_argument number = {2, item};
		if (!(task->mask & TM_DESK_ITEM) || !desk)
			return DESK_ITEM;
		if (!iigs_tool_run(call, 0x1505, &number, 1, 2, &value, &error)) /* OpenNDA */
			return 0;
		did = DESK_ITEM;
	} else {
		if (special && !(task->mask & TM_SPECIAL))
			return SPECIAL;
		const uint32_t front = iigs_front_window(managers);
		const struct iigs_window *window = iigs_window_at(managers, front);
		if (!special || !window || !window->system || !desk) {
			/* The routines that are called may look at the record. */
			iigs_write(bytes, 4, choice);
			iigs_guest_write(managers->memory, task->record + IIGS_EVENT_SIZE, bytes, 4);
			if (!(task->mask & TM_CONTROL_MENU))
				return code;
			uint32_t target;
			if (special && iigs_control_edit_menu(call, managers, front, item, &target))
				put_control(managers, task, target, 0, iigs_control_id(managers, target));
			else if (!control_event(call, managers, task, true))
				return code;
			did = IN_CONTROL_MENU;
		} else if (item == CLOSE_ITEM) {
			const struct iigs_tool_argument accessory = {4, front};
			if (!iigs_tool_run(call, 0x1c05, &accessory, 1, 0, &value, &error)) /* CloseNDAByWinPtr */
				return 0;
			did = CLOSED_ACCESSORY;
		} else {
			/* The pseudocode passes the ID of the item, but the edit types of SystemEdit are 1 to 5 in the order of the items. */
			const struct iigs_tool_argument edit = {2, item - FIRST_EDIT + 1u};
			if (!iigs_tool_run(call, 0x1805, &edit, 1, 2, &value, &error)) /* SystemEdit */
				return 0;
			if (error || !(uint16_t)value)
				return SPECIAL;
			did = EDIT_CALLED;
		}
	}
	iigs_menu_unlight(managers, menu);
	set_low(task, did);
	return 0;
}

/* The pseudocode of volume 3, pages 52-37 to 52-44, for a press of the button */
static uint16_t mouse_task(struct iigs_invocation *call, struct iigs_managers *managers, struct task *task)
{
	struct iigs_window *window;
	Point where = task->event.where;
	uint16_t code = find(managers, where, &window);
	if (code == MENU_BAR) {
		bool done;
		if (task->mask & TM_MENU && managers->menus.started)
			return menu_task(call, managers, task, &done);
		set_low(task, 0);
		return MENU_BAR;
	}
	if (!window) {
		task->data = code;
		return code;
	}
	task->data = window->address;
	/* GUESS: TaskMasterDA is called by the accessory whose window it is, so the window is like one of a program to it. */
	if (code & SYSTEM_WINDOW && task->accessory) {
		code &= SYSTEM_WINDOW - 1;
	} else if (code & SYSTEM_WINDOW) {
		if (task->mask & TM_SYSTEM && iigs_tool_present(call->dispatch, 5)) {
			const struct iigs_tool_argument arguments[] = {{4, task->record}, {4, window->address}, {2, code}};
			iigs_tool_invoke(call, 0x1705, arguments, 3, 0, click_done);
			return 0;
		}
		return code;
	}
	bool active = window->window == FrontWindow();
	switch (code) {
	case DRAG: {
		if (!(task->mask & TM_DRAG))
			return DRAG;
		/* With the Apple key the window stays behind the others; without it, it comes to the front after dragging (page 52-2). */
		uint16_t select = !active && !(task->event.modifiers & cmdKey) ? 0x8000 : 0;
		drag(managers, window, where, select, GRACE, NULL);
		iigs_windows_settle(call, managers);
		task->data = DRAG;
		return 0;
	}
	case CONTENT:
		if (active)
			return content_task(call, managers, task);
		if (!(task->mask & TM_CONTENT))
			return CONTENT;
		activate(call, managers, window);
		if (!window->closed && window->frame & QUICK_CONTENT)
			return content_task(call, managers, task);
		break;
	case GO_AWAY:
		if (!(task->mask & TM_CLOSE) || in_close_box(managers, window, where))
			return GO_AWAY;
		break;
	case ZOOM:
		if (!(task->mask & TM_ZOOM))
			return ZOOM;
		if (!in_zoom_box(managers, window, where)) {
			code = TRACK_ZOOM;
			break;
		}
		iigs_window_zoom(managers, window);
		iigs_windows_settle(call, managers);
		break;
	case GROW: {
		if (!(task->mask & TM_GROW))
			return GROW;
		uint32_t size = iigs_window_grow(managers, window, where, IIGS_LEAST_WIDTH, IIGS_LEAST_HEIGHT);
		if (size)
			iigs_window_resize(window, (short)(size >> 16), (short)size);
		iigs_windows_settle(call, managers);
		break;
	}
	case INFO_BAR:
		if (task->mask & TM_INFO || active)
			return INFO_BAR;
		activate(call, managers, window);
		break;
	case FRAME:
		if (!(task->mask & TM_SCROLL))
			return FRAME;
		if (!active) {
			activate(call, managers, window);
			code = HIT_FRAME;
		} else if (!scroll(call, managers, window, where)) {
			code = HIT_FRAME;
		}
		break;
	default:
		return code;
	}
	set_low(task, code);
	return 0;
}

/* What TaskMaster does with the event that is in the record. The bits of the mask for menus need the Menu Manager: while it is not started
 * the event is the program's, as if the bit were clear.
 */
static uint16_t do_task(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_windows_enter(call);
	uint8_t bytes[IIGS_EVENT_SIZE + 8];
	struct task task = {.record = call->arguments[1], .accessory = call->report->number >> 8 == 0x5f};
	uint16_t code = 0;
	if (!iigs_guest_read(managers->memory, task.record, bytes, sizeof(bytes)))
		return iigs_bad_pointer(call);
	iigs_event_unpack(bytes, &task.event);
	task.mask = iigs_read(bytes + IIGS_EVENT_SIZE + 4, 4);
	task.data = task.event.message;
	if (task.mask & RESERVED_BITS) {
		set_low(&task, 0);
		iigs_write(bytes, 4, task.data);
		iigs_guest_write(managers->memory, task.record + IIGS_EVENT_SIZE, bytes, 4);
		return MASK_ERROR;
	}
	/* The longer record is there when the program asks for something that is in it. */
	if (task.mask & (TM_CLICKS | TM_CONTROLS | TM_CONTROL_KEY | TM_CONTROL_MENU | TM_IDLE) &&
		!iigs_guest_range(managers->memory, task.record, task.mask & TM_CLICKS ? TASK_LONG : TASK_POINT, true))
		return iigs_bad_pointer(call);
	/* The routines that are called below may look at the record. */
	iigs_write(bytes, 4, task.data);
	iigs_guest_write(managers->memory, task.record + IIGS_EVENT_SIZE, bytes, 4);
	struct iigs_window *window = iigs_window_at(managers, task.event.message);
	switch (task.event.what) {
	case nullEvent:
		/* The BeginUpdate and EndUpdate around this in the manual are left out: they would drop an update that nobody has drawn. */
		if (task.mask & TM_IDLE)
			control_event(call, managers, &task, true);
		set_low(&task, 0);
		break;
	case updateEvt:
		if (!(task.mask & TM_UPDATE) || !window || !window->content_draw) {
			code = updateEvt;
			break;
		}
		iigs_window_update(call, managers, window);
		set_low(&task, updateEvt);
		break;
	case activateEvt:
		code = activateEvt;
		iigs_windows_follow(managers);
		if (window)
			iigs_window_frame(call, managers, window);
		if (window && !window->closed && task.mask & TM_REDRAW && !(window->frame & CONTROL_TIE))
			iigs_controls_activated(call, managers, window->address, (task.event.modifiers & activeFlag) != 0);
		break;
	case keyDown:
	case autoKey:
		code = task.event.what;
		if (task.mask & TM_MENU_KEY && managers->menus.started) {
			bool done;
			uint16_t chosen = menu_task(call, managers, &task, &done);
			if (done) {
				code = chosen;
				break;
			}
		}
		if (task.mask & TM_CONTROL_KEY && control_event(call, managers, &task, false))
			code = IN_CONTROL;
		break;
	case mouseDown:
		code = mouseDown;
		if (task.mask & TM_CLICKS)
			count_click(managers, &task);
		if (task.mask & TM_FIND)
			code = mouse_task(call, managers, &task);
		break;
	default:
		code = task.event.what;
	}
	iigs_write(bytes, 4, task.data);
	iigs_guest_write(managers->memory, task.record + IIGS_EVENT_SIZE, bytes, 4);
	call->value = code;
	return 0;
}

static uint16_t got_event(struct iigs_invocation *call)
{
	const struct iigs_guest_registers *registers = &call->returned->registers;
	return registers->p & IIGS_P_C ? registers->a : do_task(call);
}

/* The calls go through the vector, so that a tool set that the program has put in place of one of ours is asked. */
static uint16_t get_event(struct iigs_invocation *call)
{
	const struct iigs_tool_argument arguments[] = {{2, call->arguments[0]}, {4, call->arguments[1]}};
	iigs_tool_invoke(call, 0x0a06, arguments, 2, 2, got_event);
	return 0;
}

uint16_t iigs_task_master(struct iigs_invocation *call)
{
	const struct iigs_managers *managers = call->context;
	if (!iigs_guest_range(managers->memory, call->arguments[1], IIGS_EVENT_SIZE + 8, true))
		return iigs_bad_pointer(call);
	if (call->report->number >> 8 == 0x5f)
		return do_task(call);
	if (!iigs_tool_present(call->dispatch, 5))
		return get_event(call);
	iigs_tool_invoke(call, 0x1905, NULL, 0, 0, get_event); /* SystemTask */
	return 0;
}

#pragma mark The Desk Manager's windows

uint16_t iigs_managers_desk_window(struct iigs_managers *managers, struct iigs_desk_window_request *request)
{
	struct iigs_window *window = iigs_window_at(managers, request->window);
	Point where = {(short)request->where, (short)(request->where >> 16)};
	switch (request->action) {
	case IIGS_DESK_FRONT:
		request->window = managers->windows.started ? iigs_window_address(managers, FrontWindow()) : 0;
		return 0;
	case IIGS_DESK_SELECT:
		if (window)
			SelectWindow(window->window);
		break;
	case IIGS_DESK_CLICK:
		if (!window)
			return 0;
		switch (request->part) {
		case DRAG:
			drag(managers, window, where, request->modifiers & cmdKey ? 0 : 0x8000, GRACE, NULL);
			break;
		case GO_AWAY:
			request->close = in_close_box(managers, window, where);
			break;
		case ZOOM:
			if (in_zoom_box(managers, window, where))
				iigs_window_zoom(managers, window);
			break;
		case GROW: {
			uint32_t size = iigs_window_grow(managers, window, where, IIGS_LEAST_WIDTH, IIGS_LEAST_HEIGHT);
			if (size)
				iigs_window_resize(window, (short)(size >> 16), (short)size);
			break;
		}
		}
		break;
	}
	iigs_windows_settle(NULL, managers);
	return 0;
}
