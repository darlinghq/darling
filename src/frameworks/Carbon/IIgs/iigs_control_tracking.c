// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The part of the Control Manager that follows the mouse: FindControl, TrackControl, DragControl and DragRect
#include "iigs_controls.h"
#include "iigs_edit.h"
#include "iigs_lists.h"

#include <string.h>

static bool can_go_on(const struct iigs_invocation *call)
{
	return call->dispatch->result.stop == IIGS_DISPATCH_NONE;
}

#pragma mark Parts

static uint16_t from_part(const struct iigs_control *control, ControlPartCode part)
{
	if (!part)
		return 0;
	switch (control->kind) {
	case IIGS_CONTROL_BUTTON: return PART_BUTTON;
	case IIGS_CONTROL_CHECK: return PART_CHECK;
	case IIGS_CONTROL_RADIO: return PART_RADIO;
	default: break;
	}
	switch (part) {
	case kControlUpButtonPart: return PART_UP;
	case kControlDownButtonPart: return PART_DOWN;
	case kControlPageUpPart: return PART_PAGE_UP;
	case kControlPageDownPart: return PART_PAGE_DOWN;
	case kControlIndicatorPart: return PART_THUMB;
	}
	return 0;
}

bool iigs_control_test(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, Point where, uint16_t *part)
{
	const uint8_t *record = iigs_control_record(managers, control);
	struct iigs_window_place place;
	uint32_t result;
	*part = 0;
	if (!record || !iigs_control_visible(record) || record[CTL_HILITE] == CTL_INACTIVE)
		return true;
	Rect rect = iigs_unpack_rect(record + CTL_RECT);
	switch (control->kind) {
	case IIGS_CONTROL_CUSTOM: {
		bool go_on = iigs_control_ask(call, managers, control, MESSAGE_TEST, (uint32_t)(uint16_t)where.h << 16 | (uint16_t)where.v, &result);
		*part = (uint16_t)result & 0xff;
		return go_on;
	}
	case IIGS_CONTROL_ITEM: *part = PtInRect(where, &rect) ? control->hooks->part : 0; return true;
	case IIGS_CONTROL_TEXT: *part = PtInRect(where, &rect) ? PART_TEXT : 0; return true;
	case IIGS_CONTROL_GROW: *part = PtInRect(where, &rect) ? PART_GROW : 0; return true;
	case IIGS_CONTROL_POP_UP: *part = PtInRect(where, &rect) ? PART_POP_UP : 0; return true;
	case IIGS_CONTROL_ICON: *part = PtInRect(where, &rect) ? PART_BUTTON : 0; return true;
	case IIGS_CONTROL_LIST:
		if (iigs_list_hit(managers, control, where))
			*part = PART_LIST;
		else {
			struct iigs_control *bar = iigs_list_bar(managers, control);
			if (bar)
				return iigs_control_test(call, managers, bar, where, part);
		}
		return true;
	case IIGS_CONTROL_LINE: *part = PtInRect(where, &rect) ? PART_LINE : 0; return true;
	case IIGS_CONTROL_EDIT: {
		if (!PtInRect(where, &rect))
			return true;
		struct iigs_control *bar = iigs_control_at(managers, iigs_read(record + 0x92, 4));
		struct iigs_control *grow = iigs_control_at(managers, control->edit_grow);
		const uint8_t *child = iigs_control_record(managers, grow);
		if (child && grow->kind == IIGS_CONTROL_GROW && grow->edit_owner == control->handle) {
			Rect box = iigs_unpack_rect(child + CTL_RECT);
			if (PtInRect(where, &box))
				*part = PART_EDIT_GROW;
		}
		child = iigs_control_record(managers, bar);
		if (!*part && child && bar->kind == IIGS_CONTROL_BAR && bar->edit_owner == control->handle && bar->window == control->window) {
			Rect box = iigs_unpack_rect(child + CTL_RECT);
			if (PtInRect(where, &box))
				*part = PART_EDIT_BAR;
		}
		if (!*part && (iigs_control_more(control, record) & CTL_CAN_BE_TARGET)) {
			*part = PART_EDIT_TEXT;
			return iigs_control_make_target(call, managers, control->window, control->handle);
		}
		return true;
	}
	default: break;
	}
	if (!PtInRect(where, &rect) || !iigs_control_mirror(managers, control, &place))
		return true;
	Rect host = iigs_control_to_host(&place, rect);
	Point point = {(short)(where.v + host.top - rect.top), (short)(where.h + host.left - rect.left)};
	/* Darling tests visible controls only. */
	HiliteControl(control->host, 0);
	SetControlVisibility(control->host, true, false);
	*part = from_part(control, TestControl(control->host, point));
	SetControlVisibility(control->host, false, false);
	return true;
}

uint16_t iigs_control_find(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t window, Point where, uint32_t *found)
{
	struct iigs_window_place place;
	uint32_t handles[IIGS_CONTROLS_MOST];
	*found = 0;
	if (!iigs_window_place(managers, window, &place) || !place.shown || !PtInRect(where, &place.content))
		return 0;
	where.h = (short)(where.h + place.local.h);
	where.v = (short)(where.v + place.local.v);
	/* The oldest are drawn last and so are in front ("DrawControls"). */
	for (unsigned i = iigs_controls_of(managers, window, handles); i-- > 0;) {
		struct iigs_control *control = iigs_control_at(managers, handles[i]);
		uint16_t part = 0;
		if (control && control->list_owner)
			continue;
		if (control && !iigs_control_test(call, managers, control, where, &part))
			return 0;
		if (part) {
			*found = handles[i];
			return part;
		}
	}
	return 0;
}

uint16_t iigs_control_find_call(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	uint32_t found;
	uint8_t bytes[4];
	const Point where = {.v = (short)call->arguments[2], .h = (short)call->arguments[1]};
	call->value = iigs_control_find(call, managers, call->arguments[3], where, &found);
	iigs_write(bytes, 4, found);
	return iigs_guest_write(managers->memory, call->arguments[0], bytes, 4) ? 0 : iigs_bad_pointer(call);
}

uint16_t iigs_control_test_call(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	struct iigs_control *control = iigs_control_at(managers, call->arguments[2]);
	uint16_t part = 0;
	if (control)
		iigs_control_test(call, managers, control, (Point){.v = (short)call->arguments[1], .h = (short)call->arguments[0]}, &part);
	call->value = part;
	return 0;
}

#pragma mark The mouse

/* The mouse from a click to the release of its button. The click can be over before the program asks for it to be followed: the place of
 * the release is known then, and is the only other one there is.
 */
struct mouse {
	bool over;      /* The place is that of the release. */
	bool was_quick;
	Point where, release; /* on the screen */
};

static struct mouse follow(struct iigs_managers *managers, Point click)
{
	struct mouse mouse = {.where = click, .release = click};
	mouse.was_quick = iigs_event_click_over(managers, &mouse.release);
	return mouse;
}

static void next_place(struct mouse *mouse)
{
	if (mouse->was_quick) {
		mouse->over = true;
		mouse->where = mouse->release;
		return;
	}
	Delay(1, NULL);
	mouse->over = !StillDown();
	GetGlobalMouse(&mouse->where);
}

/* A place of the screen in the coordinates of the guest's current port */
static Point local_place(const struct iigs_managers *managers, Point where)
{
	uint8_t corner[4] = {0};
	iigs_guest_read(managers->memory, managers->qd->port + PORT_BOUNDS, corner, 4);
	return (Point){.v = (short)(where.v + (short)iigs_read(corner, 2)), .h = (short)(where.h + (short)iigs_read(corner + 2, 2))};
}

#pragma mark An outline that follows the mouse

struct outline {
	Point start;           /* All places are in the coordinates of the current port. */
	Rect rect, limit, slop;
	unsigned axis;         /* 0 both, 1 horizontal, 2 vertical */
	int grid;              /* the horizontal step */
	bool rubber;           /* only the lower right corner moves */
	bool deltas;           /* limit has how far the mouse may move */
	uint32_t action;       /* a routine without parameters, or 0 */
	uint32_t pattern;      /* or 0 for gray */
	uint32_t store;        /* where the rectangle goes whenever it changes, or 0 */
};

static void draw_outline(struct iigs_managers *managers, const uint8_t pattern[IIGS_PATTERN_BYTES], Rect rect)
{
	enum { FIRST = PORT_PEN, SIZE = PORT_PEN_VISIBLE + 2 - FIRST, EXCLUSIVE_OR = 2 };
	uint32_t pen = managers->qd->port + FIRST;
	uint8_t before[SIZE], own[SIZE] = {0};
	struct iigs_draw draw;
	uint16_t error;
	if (!iigs_guest_read(managers->memory, pen, before, SIZE))
		return;
	own[PORT_PEN_SIZE - FIRST] = own[PORT_PEN_SIZE + 2 - FIRST] = 1;
	own[PORT_PEN_MODE - FIRST] = EXCLUSIVE_OR;
	memcpy(own + PORT_PEN_PATTERN - FIRST, pattern, IIGS_PATTERN_BYTES);
	memset(own + PORT_PEN_MASK - FIRST, 0xff, IIGS_MASK_BYTES);
	iigs_guest_write(managers->memory, pen, own, SIZE);
	if (iigs_draw_begin(managers->qd, &draw, &error)) {
		FrameRect(&rect);
		iigs_draw_end(&draw);
	}
	iigs_guest_write(managers->memory, pen, before, SIZE);
}

static short limited(int value, int least, int most)
{
	return (short)(value < least ? least : value > most ? most : value);
}

/* How far the outline is from where it was; it is not there while the mouse is outside the slop rectangle. */
static bool moved_by(const struct outline *outline, Point where, Point *moved)
{
	const Rect *limit = &outline->limit;
	*moved = (Point){0, 0};
	if (!PtInRect(where, &outline->slop))
		return false;
	int right = where.h - outline->start.h, down = where.v - outline->start.v;
	if (outline->deltas) {
		moved->h = limited(right, limit->left, limit->right);
		moved->v = limited(down, limit->top, limit->bottom);
	} else {
		SInt32 pinned = PinRect(limit, where);
		moved->h = (short)((short)pinned - outline->start.h);
		moved->v = (short)((short)(pinned >> 16) - outline->start.v);
	}
	if (outline->axis == 1)
		moved->v = 0;
	else if (outline->axis == 2)
		moved->h = 0;
	if (outline->grid > 1)
		moved->h = (short)(moved->h / outline->grid * outline->grid);
	return true;
}

/* False when the program cannot go on, or when the button was released outside the slop rectangle. */
static bool drag_outline(struct iigs_invocation *call, struct iigs_managers *managers, struct outline *outline, Point click, Point *moved)
{
	bool wide = (managers->qd->master_scb & IIGS_SCB_640) != 0, there = false, first = true;
	uint8_t pattern[IIGS_PATTERN_BYTES];
	struct mouse mouse = follow(managers, click);
	Rect shown = outline->rect;
	if (!outline->pattern || !iigs_guest_read(managers->memory, outline->pattern, pattern, sizeof(pattern)))
		for (unsigned i = 0; i < sizeof(pattern); ++i)
			pattern[i] = i / (wide ? 2 : 4) & 1 ? (wide ? 0x33 : 0x0f) : wide ? 0xcc : 0xf0;
	for (;; next_place(&mouse)) {
		Point by;
		bool inside = moved_by(outline, local_place(managers, mouse.where), &by);
		Rect rect = outline->rect;
		if (outline->rubber) {
			rect.right = (short)(rect.right + by.h);
			rect.bottom = (short)(rect.bottom + by.v);
		} else {
			OffsetRect(&rect, by.h, by.v);
		}
		if (first || inside != there || !EqualRect(&rect, &shown)) {
			if (there)
				draw_outline(managers, pattern, shown);
			if (inside)
				draw_outline(managers, pattern, rect);
			if (outline->store)
				iigs_put_rect(managers->memory, outline->store, &rect);
			there = inside;
			shown = rect;
			first = false;
		}
		*moved = by;
		if (mouse.over)
			break;
		if (outline->action) {
			uint32_t port = managers->qd->port;
			if (!iigs_guest_run(call, outline->action, NULL, 0))
				return false;
			iigs_port_again(managers, port);
			iigs_managers_enter(call);
		}
	}
	if (there)
		draw_outline(managers, pattern, shown);
	return there;
}

uint16_t iigs_drag_rect_call(struct iigs_invocation *call)
{
	enum { RUBBER = 4, OWN_SHAPE = 8, DELTAS = 0x10, STORE = 0x20 }; /* figure 4-25 */
	struct iigs_managers *managers = iigs_managers_enter(call);
	uint16_t flag = (uint16_t)call->arguments[7];
	struct outline outline = {.start = {.v = (short)call->arguments[3], .h = (short)call->arguments[2]}, .axis = flag & 3, .grid = flag >> 8,
		.rubber = flag & RUBBER, .deltas = flag & DELTAS, .pattern = call->arguments[1], .store = flag & STORE ? call->arguments[4] : 0,
		.action = flag & OWN_SHAPE ? 0 : call->arguments[0]};
	uint8_t corner[4];
	Point moved;
	if (!managers->windows.started)
		return CTL_NO_WINDOWS;
	if (!iigs_get_rect(managers->memory, call->arguments[4], &outline.rect) ||
		!iigs_get_rect(managers->memory, call->arguments[5], &outline.limit) ||
		!iigs_get_rect(managers->memory, call->arguments[6], &outline.slop) ||
		!iigs_guest_read(managers->memory, managers->qd->port + PORT_BOUNDS, corner, 4))
		return iigs_bad_pointer(call);
	Point click = {.v = (short)(outline.start.v - (short)iigs_read(corner, 2)), .h = (short)(outline.start.h - (short)iigs_read(corner + 2, 2))};
	/* The stack diagram has the horizontal distance in the high word, the text below figure 4-24 the vertical one. GUESS: the diagram is
	 * right, because the results of GrowWindow and the parameters of posCtl are in that order.
	 */
	if (drag_outline(call, managers, &outline, click, &moved))
		call->value = (uint32_t)(uint16_t)moved.h << 16 | (uint16_t)moved.v;
	return 0;
}

#pragma mark Tracking

/* The action procedure while the button is down ("Additional actions and the action procedure"); the part is 0 while the mouse is not in
 * the part of the click.
 */
static bool act(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, uint32_t action, uint16_t part)
{
	const uint8_t *record = iigs_control_record(managers, control);
	uint32_t port = managers->qd->port, ignored;
	uint8_t stack[6];
	if (!record)
		return true;
	if (control->hooks && control->hooks->act)
		return control->hooks->act(call, managers, control, part);
	if (control->list_owner && part && !iigs_list_bar_action(call, managers, control, part, 0))
		return false;
	if (action & 0x80000000) {
		record = iigs_control_record(managers, control);
		if (!record)
			return false;
		action = (uint32_t)iigs_read(record + CTL_ACTION, 4);
		if (!action && control->edit_owner && part)
			return iigs_edit_bar_action(call, managers, control->edit_owner, part, 0);
	}
	if (!action)
		return true;
	if (action & 0x80000000)
		return iigs_control_ask(call, managers, control, MESSAGE_TRACK, part, &ignored);
	iigs_write(stack, 4, control->handle);
	iigs_write(stack + 4, 2, part);
	managers->qd->port = control->window;
	bool bounded = control->kind == IIGS_CONTROL_ICON || control->kind == IIGS_CONTROL_LIST || control->list_owner;
	bool go_on = bounded ? iigs_guest_run_filter(call, action & 0xffffff, stack, sizeof(stack), NULL) :
		iigs_guest_run(call, action, stack, sizeof(stack));
	iigs_port_again(managers, port);
	iigs_managers_enter(call);
	return go_on;
}

/* The part is highlighted while the mouse is in it. */
static uint16_t track_part(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, Point click,
	uint16_t part, uint32_t action)
{
	uint16_t now = 0;
	uint8_t *record;
	struct mouse mouse = follow(managers, click);
	for (unsigned ticks = 0;; ++ticks, next_place(&mouse)) {
		struct iigs_window_place place;
		uint16_t inside;
		if (!iigs_window_place(managers, control->window, &place))
			return 0;
		const Point local = {.v = (short)(mouse.where.v + place.local.v), .h = (short)(mouse.where.h + place.local.h)};
		if (!iigs_control_test(call, managers, control, local, &inside) || !(record = iigs_control_record(managers, control)))
			return 0;
		inside = inside == part ? part : 0;
		if (inside != now) {
			record[CTL_HILITE] = (uint8_t)inside;
			now = inside;
			if (!iigs_control_draw(call, managers, control, part))
				return 0;
		}
		if (mouse.over)
			break;
		if (control->kind == IIGS_CONTROL_ICON && ticks == 3600) {
			record[CTL_HILITE] = 0;
			iigs_control_draw(call, managers, control, part);
			return 0;
		}
		if (!act(call, managers, control, action, now))
			return 0;
	}
	if (now && (record = iigs_control_record(managers, control))) {
		record[CTL_HILITE] = 0;
		iigs_control_draw(call, managers, control, part);
	}
	return now;
}

/* What the action of Darling's scroll bar needs. Tracking does not nest: the mouse has one button. */
static struct {
	struct iigs_invocation *call;
	struct iigs_control *control;
	uint32_t action;
	bool failed;
} tracked;

static pascal void bar_action(ControlRef host, ControlPartCode part)
{
	(void)host;
	if (tracked.call && !tracked.failed)
		tracked.failed = !act(tracked.call, tracked.call->context, tracked.control, tracked.action, from_part(tracked.control, part));
}

static uint16_t track_bar(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, Point click, uint16_t part,
	uint32_t action)
{
	struct iigs_window_place place;
	Point release = click;
	if (iigs_event_click_over(managers, &release)) {
		/* A quick click still counts once; the thumb has not moved. */
		if (part != PART_THUMB)
			act(call, managers, control, action, part);
		return part;
	}
	if (tracked.call || !iigs_control_mirror(managers, control, &place))
		return 0;
	CGrafPtr old;
	RgnHandle clip = NewRgn();
	GetPort(&old);
	SetPortWindowPort(place.window);
	GetClip(clip);
	iigs_control_clip(managers, control, &place);
	HiliteControl(control->host, 0);
	SetControlVisibility(control->host, true, false);
	tracked.call = call;
	tracked.control = control;
	tracked.action = action;
	tracked.failed = false;
	control->tracking = true;
	const Point point = {.v = (short)(click.v - place.whole.top), .h = (short)(click.h - place.whole.left)};
	ControlActionUPP upp = (action || control->list_owner || (control->hooks && control->hooks->act)) && part != PART_THUMB ? NewControlActionUPP(bar_action) : NULL;
	uint16_t result = from_part(control, TrackControl(control->host, point, upp));
	if (upp)
		DisposeControlActionUPP(upp);
	control->tracking = false;
	tracked.call = NULL;
	uint8_t *record = iigs_control_record(managers, control);
	if (record && part == PART_THUMB && result) {
		iigs_write(record + CTL_VALUE, 2, (uint16_t)GetControl32BitValue(control->host));
		control->tracking = true; /* The page region stays. */
		iigs_control_put_parts(managers, control, &place);
		control->tracking = false;
		if (control->list_owner)
			iigs_list_bar_action(call, managers, control, PART_THUMB, (uint16_t)iigs_read(record + CTL_VALUE, 2));
		else if (control->edit_owner)
			iigs_edit_bar_action(call, managers, control->edit_owner, PART_THUMB, (uint16_t)iigs_read(record + CTL_VALUE, 2));
	}
	SetControlVisibility(control->host, false, false);
	record = iigs_control_record(managers, control);
	if (control->list_owner && record && record[CTL_HILITE] != CTL_INACTIVE) {
		record[CTL_HILITE] = 0;
		iigs_control_draw(call, managers, control, 0);
	}
	if (iigs_window_at(managers, control->window))
		QDFlushPortBuffer(GetWindowPort(place.window), NULL);
	SetClip(clip);
	SetPort(old);
	DisposeRgn(clip);
	return result;
}

/* Without an answer to posCtl: a record like that of a scroll bar */
static bool put_indicator(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, Point moved)
{
	const uint8_t *record = iigs_control_record(managers, control);
	uint32_t address, size;
	if (!record || !iigs_guest_block(managers->qd, control->handle, &address, &size) || size < CTL_BAR_SIZE)
		return true;
	Rect thumb = iigs_unpack_rect(record + CTL_THUMB), page = iigs_unpack_rect(record + CTL_PAGE);
	bool across = record[CTL_FLAG] & CTL_HORIZONTAL;
	int room = across ? (page.right - page.left) - (thumb.right - thumb.left) : (page.bottom - page.top) - (thumb.bottom - thumb.top);
	int most = (int)iigs_read(record + CTL_DATA + 2, 2) - (int)iigs_read(record + CTL_DATA, 2);
	if (room <= 0 || most <= 0)
		return true;
	int value = (int)iigs_read(record + CTL_VALUE, 2) + (across ? moved.h : moved.v) * most / room;
	return iigs_control_set_value(call, managers, control, (uint16_t)(value < 0 ? 0 : value > most ? most : value));
}

/* An indicator of a control with a definition procedure, in the order of "Defining your own controls": dragCtl, calcCRect, thumbCtl, the
 * outline, and posCtl. The procedure can do each of them itself.
 */
static uint16_t track_indicator(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, Point click,
	Point local, uint16_t part)
{
	enum { INDICATOR = 0x80000000u, LIMIT_SLOP = 8, LIMIT_AXIS = 16, LIMIT_PATTERN = 18, LIMIT_SIZE = 22 }; /* figure 4-22 */
	const uint32_t rect = managers->windows.room + IIGS_ROOM_RECT, limits = managers->windows.room + IIGS_ROOM_LIMITS;
	struct outline outline = {.start = local};
	uint8_t block[LIMIT_SIZE];
	uint32_t answer, own_rect, address, size;
	if (!iigs_control_ask(call, managers, control, MESSAGE_DRAG, part, &answer))
		return 0;
	if (answer & 0xffff)
		return control->extended ? (uint16_t)(answer >> 16) : part;
	if (!iigs_control_ask(call, managers, control, MESSAGE_CALC_RECT, rect | INDICATOR, &own_rect) ||
		!iigs_get_rect(managers->memory, rect, &outline.rect) ||
		!iigs_control_ask(call, managers, control, MESSAGE_THUMB, limits, &answer) ||
		!iigs_guest_read(managers->memory, limits, block, sizeof(block)))
		return 0;
	const uint8_t *record = iigs_control_record(managers, control);
	if (!record)
		return 0;
	if (!own_rect || !answer) {
		/* The defaults are those of a record like that of a scroll bar (figure 4-23). */
		if (!iigs_guest_block(managers->qd, control->handle, &address, &size) || size < CTL_BAR_SIZE)
			return 0;
		if (!own_rect)
			outline.rect = iigs_unpack_rect(record + CTL_THUMB);
	}
	if (answer) {
		outline.limit = iigs_unpack_rect(block);
		outline.slop = iigs_unpack_rect(block + LIMIT_SLOP);
		outline.axis = (unsigned)iigs_read(block + LIMIT_AXIS, 2) & 3;
		outline.pattern = (uint32_t)iigs_read(block + LIMIT_PATTERN, 4);
	} else {
		outline.limit = outline.slop = iigs_unpack_rect(record + CTL_PAGE);
		InsetRect(&outline.slop, -16, -16);
		outline.axis = record[CTL_FLAG] & CTL_HORIZONTAL ? 1 : 2;
	}
	Point moved;
	uint32_t port = managers->qd->port;
	managers->qd->port = control->window;
	bool inside = drag_outline(call, managers, &outline, click, &moved);
	iigs_port_again(managers, port);
	if (!inside)
		return 0;
	if ((moved.h || moved.v) && (!iigs_control_ask(call, managers, control, MESSAGE_POSITION,
		(uint32_t)(uint16_t)moved.h << 16 | (uint16_t)moved.v, &answer) || (!answer && !put_indicator(call, managers, control, moved))))
		return 0;
	return part;
}

static uint16_t track_line(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, Point click)
{
	const struct iigs_event event = {.what = mouseDown, .when = iigs_event_ticks(managers), .where = click,
		.modifiers = (uint16_t)GetCurrentKeyModifiers()};
	if (!iigs_control_make_target(call, managers, control->window, control->handle))
		return 0;
	if (control->kind == IIGS_CONTROL_EDIT) {
		uint16_t error = iigs_edit_control_do(call, managers, control->handle, IIGS_LINE_CLICK, &event);
		return error ? 0 : PART_EDIT_TEXT;
	}
	iigs_control_edit(managers, control, IIGS_LINE_CLICK, &event);
	return PART_LINE;
}

/* A size box with fCallWindowMgr. GUESS: the box stays where it is in the window; the program moves it. */
static uint16_t track_size(struct iigs_invocation *call, struct iigs_managers *managers, const struct iigs_control *control, Point click)
{
	struct iigs_window *window = iigs_window_at(managers, control->window);
	uint32_t size = iigs_window_grow(managers, window, click, IIGS_LEAST_WIDTH, IIGS_LEAST_HEIGHT);
	if (!size)
		return 0;
	iigs_window_resize(window, (short)(size >> 16), (short)size);
	iigs_windows_settle(call, managers);
	return PART_GROW;
}

static uint16_t track_list(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, Point click,
	uint16_t modifiers, uint32_t action)
{
	enum iigs_list_mode mode = iigs_list_click_mode(control, modifiers);
	unsigned previous = 0;
	struct mouse mouse = follow(managers, click);
	for (unsigned ticks = 0; ticks < 3600; ++ticks, next_place(&mouse)) {
		struct iigs_window_place place;
		if (!iigs_window_place(managers, control->window, &place))
			return 0;
		Point local = {(short)(mouse.where.v + place.local.v), (short)(mouse.where.h + place.local.h)};
		bool drag = ticks != 0 && (!mouse.over || iigs_list_hit(managers, control, local));
		if (!iigs_list_click(call, managers, control, local, mode, drag, &previous) && !mouse.over)
			return 0;
		if (mouse.over)
			return previous ? PART_LIST : 0;
		if (!act(call, managers, control, action, PART_LIST) || !can_go_on(call))
			return 0;
	}
	return 0;
}

uint16_t iigs_control_track(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t handle, Point where, uint32_t action, uint16_t modifiers)
{
	struct iigs_control *control = iigs_control_at(managers, handle);
	struct iigs_window_place place;
	uint16_t part, result;
	if (!control || !iigs_window_place(managers, control->window, &place))
		return 0;
	const Point local = {.v = (short)(where.v + place.local.v), .h = (short)(where.h + place.local.h)};
	if (!iigs_control_test(call, managers, control, local, &part) || !part)
		return 0;
	const uint8_t *record = iigs_control_record(managers, control);
	if (!record)
		return 0;
	if (control->kind == IIGS_CONTROL_LIST) {
		/* GUESS: arrows follow the last list clicked in the front window if there is no editor target. */
		managers->lists.keyboard = handle;
		if (part == PART_LIST)
			result = track_list(call, managers, control, where, modifiers, action);
		else {
			struct iigs_control *bar = iigs_list_bar(managers, control);
			result = bar ? track_bar(call, managers, bar, where, part, action) : 0;
		}
	} else if (control->kind == IIGS_CONTROL_BAR)
		result = track_bar(call, managers, control, where, part, action);
	else if (control->kind == IIGS_CONTROL_EDIT && part == PART_EDIT_BAR) {
		struct iigs_control *bar = iigs_control_at(managers, iigs_read(record + 0x92, 4));
		uint16_t subpart;
		result = bar && bar->kind == IIGS_CONTROL_BAR && bar->host && bar->edit_owner == control->handle &&
			iigs_control_test(call, managers, bar, local, &subpart) && subpart &&
			track_bar(call, managers, bar, where, subpart, action) ? PART_EDIT_BAR : 0;
	} else if (control->kind == IIGS_CONTROL_EDIT && part == PART_EDIT_GROW)
		result = track_size(call, managers, control, where) ? PART_EDIT_GROW : 0;
	else if (control->kind == IIGS_CONTROL_LINE || control->kind == IIGS_CONTROL_EDIT)
		result = track_line(call, managers, control, where);
	else if (control->kind == IIGS_CONTROL_POP_UP)
		result = iigs_pop_up_track(call, managers, control, &place, where);
	else if (control->kind == IIGS_CONTROL_GROW && record[CTL_FLAG] & CTL_CALLS_WINDOWS)
		result = track_size(call, managers, control, where);
	else if (control->kind == IIGS_CONTROL_ITEM)
		result = part;
	else if (part >= PART_INDICATORS)
		result = track_indicator(call, managers, control, where, local, part);
	else
		result = track_part(call, managers, control, where, part, action);
	return control->dead || !can_go_on(call) ? 0 : result;
}

uint16_t iigs_control_track_call(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_windows_enter(call);
	const Point where = {.v = (short)call->arguments[1], .h = (short)call->arguments[0]};
	call->value = iigs_control_track(call, managers, call->arguments[3], where, call->arguments[2], (uint16_t)GetCurrentKeyModifiers());
	return 0;
}

uint16_t iigs_control_drag_call(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_windows_enter(call);
	struct iigs_control *control = iigs_control_at(managers, call->arguments[5]);
	const uint32_t room = managers->windows.room + IIGS_ROOM_RECT;
	struct outline outline = {.start = {.v = (short)call->arguments[1], .h = (short)call->arguments[0]}, .axis = call->arguments[4] & 3};
	struct iigs_window_place place;
	uint32_t answer;
	Point moved;
	if (!iigs_get_rect(managers->memory, call->arguments[2], &outline.limit) ||
		!iigs_get_rect(managers->memory, call->arguments[3], &outline.slop))
		return iigs_bad_pointer(call);
	const uint8_t *record = iigs_control_record(managers, control);
	if (!record || !iigs_control_visible(record) || !iigs_control_ask(call, managers, control, MESSAGE_DRAG, 0, &answer) || answer & 0xffff ||
		!iigs_control_ask(call, managers, control, MESSAGE_CALC_RECT, room, &answer) ||
		!(record = iigs_control_record(managers, control)) || !iigs_window_place(managers, control->window, &place))
		return 0;
	Rect rect = iigs_unpack_rect(record + CTL_RECT);
	if (!answer || !iigs_get_rect(managers->memory, room, &outline.rect))
		outline.rect = rect;
	const Point click = {.v = (short)(outline.start.v - place.local.v), .h = (short)(outline.start.h - place.local.h)};
	uint32_t port = managers->qd->port;
	managers->qd->port = control->window;
	bool inside = drag_outline(call, managers, &outline, click, &moved);
	iigs_port_again(managers, port);
	if (inside && (moved.h || moved.v))
		iigs_control_move(call, managers, control, (short)(rect.left + moved.h), (short)(rect.top + moved.v));
	return 0;
}
