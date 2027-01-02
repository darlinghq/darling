// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Control Manager (Toolbox Reference 1, chapter 4, and 3, chapter 28). The record in guest memory is the state. Buttons, check boxes,
// radio buttons and scroll bars are drawn by a control of Darling's, which gets the fields of the record before each use and is invisible
// between them, so that nothing but a call of the program draws it. Texts are drawn by LineEdit, and controls with a definition procedure
// by the program.
#include "iigs_controls.h"
#include "iigs_edit.h"
#include "iigs_lists.h"
#include "iigs_menus.h"
#include "iigs_tools_internal.h"

#include <stdlib.h>
#include <string.h>

/* Where the title of a check box and of a radio button begins on a low screen (HITheme.c), in pixels of 320 mode */
enum { TITLE_LEFT = 12 };

enum { TEXT_SUBSTITUTES = 2, TEXT_PASCAL_STRINGS = 1 }; /* ctlFlag of a static text */
enum { TYPE_TEMPLATE = 0x8004, TYPE_TEMPLATE_LIST = 0x8003, TYPE_STRING = 0x8006, TYPE_TEXT = 0x800b }; /* of resources */
enum { TEMPLATE_HEADER = 0x1a };
enum { SIZE_BOX = 16 }; /* its height */

static unsigned function(const struct iigs_invocation *call)
{
	return call->report->number >> 8;
}

static uint16_t resolve_reference(struct iigs_invocation *call, struct iigs_managers *managers, unsigned kind, uint16_t type, uint32_t reference,
	uint32_t *address, uint32_t *size, bool bounded)
{
	*address = *size = 0;
	if (kind == IIGS_BY_POINTER) {
		/* As much as there is up to the size of a bank. */
		reference &= 0xffffff;
		/* Not across the I/O space, which begins at $C000 in bank 0. */
		uint32_t reach = 0;
		while (reach < 0x10000) {
			uint32_t next = ((reference + reach) | 0xff) + 1 - reference;
			if (next > 0x10000)
				next = 0x10000;
			if (!iigs_guest_range(managers->memory, reference + reach, next - reach, false))
				break;
			reach = next;
		}
		*address = reference;
		if (bounded) {
			struct iigs_mm_block block;
			uint32_t handle = iigs_mm_find_handle(managers->mm, reference);
			if (handle && iigs_mm_info(managers->mm, handle, &block)) {
				uint32_t remaining = block.size - (reference - block.address);
				if (reach > remaining)
					reach = remaining;
			}
		}
		*size = reach;
		return reach ? 0 : IIGS_MM_HANDLE;
	}
	if (kind == IIGS_BY_RESOURCE) {
		const struct iigs_tool_argument arguments[] = {{2, type}, {4, reference}};
		uint16_t error = 0;
		bool loaded = bounded ? iigs_tool_run_filter(call, 0x0e1e, arguments, 2, 4, &reference, &error) :
			iigs_tool_run(call, 0x0e1e, arguments, 2, 4, &reference, &error);
		if (!loaded)
			return IIGS_MM_HANDLE;
		if (error)
			return error;
	}
	return kind <= IIGS_BY_RESOURCE && iigs_guest_block(managers->qd, reference, address, size) ? 0 : IIGS_MM_HANDLE;
}

uint16_t iigs_reference(struct iigs_invocation *call, struct iigs_managers *managers, unsigned kind, uint16_t type, uint32_t reference,
	uint32_t *address, uint32_t *size)
{
	return resolve_reference(call, managers, kind, type, reference, address, size, false);
}

uint16_t iigs_checked_reference(struct iigs_invocation *call, struct iigs_managers *managers, unsigned kind, uint16_t type, uint32_t reference,
	uint32_t *address, uint32_t *size)
{
	return resolve_reference(call, managers, kind, type, reference, address, size, true);
}

#pragma mark Records

struct iigs_control *iigs_control_at(struct iigs_managers *managers, uint32_t handle)
{
	struct iigs_control *control = managers->controls.list;
	while (control && (control->handle != handle || control->dead))
		control = control->next;
	return control;
}

uint8_t *iigs_control_record(struct iigs_managers *managers, const struct iigs_control *control)
{
	uint32_t address, size;
	struct iigs_mm_block block;
	if (!control || control->dead ||
		(control->generation && (!iigs_mm_info(managers->mm, control->handle, &block) || block.generation != control->generation)) ||
		!iigs_guest_block(managers->qd, control->handle, &address, &size) ||
		size < iigs_control_size(control->kind, control->extended) ||
		(control->kind == IIGS_CONTROL_EDIT && !iigs_edit_record_live(managers, control->handle)))
		return NULL;
	return managers->memory->ram + address;
}

unsigned iigs_controls_of(struct iigs_managers *managers, uint32_t window, uint32_t handles[IIGS_CONTROLS_MOST])
{
	unsigned count = 0;
	for (struct iigs_control *control = managers->controls.list; control && count < IIGS_CONTROLS_MOST; control = control->next)
		if (control->window == window && !control->dead)
			handles[count++] = control->handle;
	return count;
}

/* The handles of the records form the list that the window's record begins. */
static void chain(struct iigs_managers *managers, uint32_t window)
{
	uint8_t *before = NULL;
	bool first = true;
	for (struct iigs_control *control = managers->controls.list; control; control = control->next) {
		uint8_t *record = control->window == window ? iigs_control_record(managers, control) : NULL;
		if (!record)
			continue;
		if (first)
			iigs_window_controls(managers, window, control->handle);
		else
			iigs_write(before + CTL_NEXT, 4, control->handle);
		first = false;
		before = record;
	}
	if (first)
		iigs_window_controls(managers, window, 0);
	else
		iigs_write(before + CTL_NEXT, 4, 0);
}

#pragma mark Definition procedures

/* The procedure takes its parameters off the stack and leaves its answer in the space above them, which ends at the stack pointer of the
 * call that is being answered.
 */
static bool send(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t procedure, uint32_t handle, uint32_t window,
	uint16_t message, uint32_t param, uint32_t *result)
{
	uint8_t stack[14] = {0}, left[4];
	uint32_t port = managers->qd->port, space = (uint16_t)(call->cpu->s - 3u);
	iigs_write(stack, 4, handle);
	iigs_write(stack + 4, 4, param);
	iigs_write(stack + 8, 2, message);
	managers->qd->port = window;
	bool go_on = iigs_guest_run(call, procedure, stack, sizeof(stack));
	iigs_port_again(managers, port);
	*result = go_on && iigs_guest_read(managers->memory, space, left, 4) ? iigs_read(left, 4) : 0;
	iigs_managers_enter(call);
	return go_on;
}

bool iigs_control_ask(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, uint16_t message,
	uint32_t param, uint32_t *result)
{
	const uint8_t *record = iigs_control_record(managers, control);
	*result = 0;
	if (!record || control->kind != IIGS_CONTROL_CUSTOM)
		return true;
	return send(call, managers, (uint32_t)iigs_read(record + CTL_PROC, 4) & 0xffffff, control->handle, control->window, message, param, result);
}

#pragma mark Darling's control

Rect iigs_control_to_host(const struct iigs_window_place *place, Rect rect)
{
	OffsetRect(&rect, (short)(-place->local.h - place->whole.left), (short)(-place->local.v - place->whole.top));
	return rect;
}

static Rect from_host(const struct iigs_window_place *place, Rect rect)
{
	OffsetRect(&rect, (short)(place->local.h + place->whole.left), (short)(place->local.v + place->whole.top));
	return rect;
}

static bool is_text(const struct iigs_control *control)
{
	return control->kind == IIGS_CONTROL_TEXT || control->kind == IIGS_CONTROL_LINE;
}

/* The title of a button; loading one that is a resource runs a call of the program's tool sets. */
static void get_title(struct iigs_invocation *call, struct iigs_managers *managers, const struct iigs_control *control, uint8_t title[256])
{
	const uint8_t *record = iigs_control_record(managers, control);
	uint32_t address, size, reference = record ? (uint32_t)iigs_read(record + CTL_DATA, 4) : 0;
	title[0] = 0;
	if (!reference || iigs_reference(call, managers, control->extended ? iigs_control_more(control, record) & 3 : IIGS_BY_POINTER, TYPE_STRING,
		reference, &address, &size) || !size)
		return;
	uint32_t length = managers->memory->ram[address];
	length = length > size - 1 ? size - 1 : length;
	memcpy(title + 1, managers->memory->ram + address + 1, length);
	title[0] = (uint8_t)length;
}

bool iigs_control_mirror(struct iigs_managers *managers, struct iigs_control *control, struct iigs_window_place *place)
{
	const uint8_t *record = iigs_control_record(managers, control);
	if (!record || !control->host || !iigs_window_place(managers, control->window, place))
		return false;
	Rect rect = iigs_control_to_host(place, iigs_unpack_rect(record + CTL_RECT));
	SetControlBounds(control->host, &rect);
	uint16_t value = (uint16_t)iigs_read(record + CTL_VALUE, 2);
	if (control->kind == IIGS_CONTROL_BAR) {
		uint16_t view = (uint16_t)iigs_read(record + CTL_DATA, 2), all = (uint16_t)iigs_read(record + CTL_DATA + 2, 2);
		SetControl32BitMinimum(control->host, 0);
		SetControl32BitMaximum(control->host, all > view ? all - view : 0);
		SetControlViewSize(control->host, view);
		SetControl32BitValue(control->host, value);
	} else {
		SetControl32BitMaximum(control->host, 1);
		SetControl32BitValue(control->host, value != 0);
	}
	return true;
}

/* The rectangle of the thumb. The indicator is the only part of a scroll bar that has a region. */
static Rect thumb_of(const struct iigs_control *control)
{
	Rect rect = {0, 0, 0, 0};
	RgnHandle region = NewRgn();
	if (region && GetControlRegion(control->host, kControlIndicatorPart, region) == noErr)
		rect = (**region).rgnBBox;
	if (region)
		DisposeRgn(region);
	return rect;
}

/* The rectangles of the thumb and of the page region in the record of a scroll bar */
void iigs_control_put_parts(struct iigs_managers *managers, struct iigs_control *control, const struct iigs_window_place *place)
{
	uint8_t *record = iigs_control_record(managers, control);
	if (control->kind != IIGS_CONTROL_BAR || !record)
		return;
	const Rect empty = {0, 0, 0, 0};
	bool range = GetControl32BitMaximum(control->host) > 0;
	Rect thumb = range ? from_host(place, thumb_of(control)) : empty;
	iigs_pack_rect(record + CTL_THUMB, &thumb);
	/* The page region goes from where the thumb begins at the least value to where it ends at the greatest one. While the mouse is followed
	 * the bar is visible, and its page region stays as it is.
	 */
	if (control->tracking)
		return;
	SInt32 most = GetControl32BitMaximum(control->host), value = GetControl32BitValue(control->host);
	/* (the length of the thumb depends on the range) */
	SetControl32BitMaximum(control->host, range ? most : 1);
	SetControl32BitValue(control->host, 0);
	Rect page = thumb_of(control);
	SetControl32BitValue(control->host, range ? most : 1);
	Rect last = thumb_of(control);
	page.right = last.right;
	page.bottom = last.bottom;
	SetControl32BitMaximum(control->host, most);
	SetControl32BitValue(control->host, value);
	page = EmptyRect(&page) ? empty : from_host(place, page);
	iigs_pack_rect(record + CTL_PAGE, &page);
}

void iigs_control_clip(struct iigs_managers *managers, const struct iigs_control *control, const struct iigs_window_place *place)
{
	RgnHandle clip = NewRgn(), content = NewRgn();
	uint8_t handle[4];
	Rect inside = place->content;
	OffsetRect(&inside, (short)-place->whole.left, (short)-place->whole.top);
	RectRgn(content, &inside);
	if (iigs_guest_read(managers->memory, control->window + PORT_CLIP, handle, 4) &&
		iigs_get_region(managers->qd, (uint32_t)iigs_read(handle, 4), clip)) {
		/* A clip of the whole plane would wrap when it is moved. */
		Rect local = from_host(place, inside);
		RgnHandle limit = NewRgn();
		RectRgn(limit, &local);
		SectRgn(clip, limit, clip);
		OffsetRgn(clip, (short)(inside.left - local.left), (short)(inside.top - local.top));
		SectRgn(clip, content, content);
		DisposeRgn(limit);
	}
	SetClip(content);
	DisposeRgn(clip);
	DisposeRgn(content);
}

static bool narrow_pixels(const struct iigs_managers *managers)
{
	return (managers->qd->master_scb & IIGS_SCB_640) != 0;
}

/* The frame of a line of text.
 * QUIRK: it is on the edge of the rectangle, though the manual has it outside the display rectangle of a dialog's item (Toolbox Reference 1,
 * "Display rectangles"). Evidence: black-box observation (tier 2), a picture of a dialog in 640 mode on an emulated Apple IIgs: the frames of
 * items 15 pixels high have the height of the item, and controls that begin 2 pixels below the item are whole.
 * Test: frames_of_lines in tests/iigs/check_dialogs.c
 * GUESS: where a frame on the edge would leave less than the 8 lines of the system font, it is outside, as documented.
 */
static Rect frame_of_line(const struct iigs_managers *managers, Rect rect)
{
	if (rect.bottom - rect.top < 10)
		InsetRect(&rect, narrow_pixels(managers) ? -2 : -1, -1);
	return rect;
}

/* What a control covers: only the bold outline and the shadow of a button are outside its rectangle ("Simple button control records").
 * GUESS: the shadow is 1 pixel; the manual shows no numbers. All of it is twice as many pixels across in 640 mode, whose pixels are half as
 * wide.
 * QUIRK: the bold outline is a line of 1 pixel after a gap of 1. Not documented, the manual has only a picture. Evidence: black-box
 * observation (tier 2), a picture of a dialog in 640 mode on an emulated Apple IIgs: the outline of its default button.
 * Test: default_outline in tests/iigs/check_controls.c
 */
static Rect covered(const struct iigs_managers *managers, const struct iigs_control *control, const uint8_t *record)
{
	Rect rect = iigs_unpack_rect(record + CTL_RECT);
	unsigned shape = control->kind == IIGS_CONTROL_BUTTON ? record[CTL_FLAG] & 3 : 0;
	short across = narrow_pixels(managers) ? 2 : 1;
	if (shape == 1) {
		InsetRect(&rect, (short)(-2 * across), -2);
	} else if (shape == 3) {
		rect.right = (short)(rect.right + across);
		++rect.bottom;
	}
	rect.right = (short)(rect.right + control->beyond);
	return control->kind == IIGS_CONTROL_LINE ? frame_of_line(managers, rect) : rect;
}

void iigs_control_dim(const Rect *rect)
{
	static const Pattern half = {{0xaa, 0x55, 0xaa, 0x55, 0xaa, 0x55, 0xaa, 0x55}};
	PenNormal();
	PenPat(&half);
	PenMode(patBic);
	PaintRect(rect);
	PenNormal();
}

/* The title of a check box or a radio button is whole, also where the control's rectangle is too narrow for it.
 * GUESS: the manual does not say that the rectangle cuts the title off. Programs have rectangles that are as wide as the title alone,
 * without the mark before it, so a title that was cut off would have been seen.
 */
static void make_room(struct iigs_managers *managers, struct iigs_control *control, const uint8_t *title)
{
	const int across = narrow_pixels(managers) ? 2 : 1, needed = TITLE_LEFT * across + iigs_system_width(title);
	Rect rect;
	GetControlBounds(control->host, &rect);
	const int beyond = needed - (rect.right - rect.left);
	control->beyond = (short)(beyond > 0 && title[0] ? beyond : 0);
	rect.right = (short)(rect.right + control->beyond);
	SetControlBounds(control->host, &rect);
}

/* The shapes of a button that Darling's does not have: the bold outline, and square corners with or without a shadow */
static void draw_shape(struct iigs_managers *managers, const struct iigs_control *control, const struct iigs_window_place *place,
	const uint8_t *record, const uint8_t *title)
{
	unsigned shape = record[CTL_FLAG] & 3;
	short across = narrow_pixels(managers) ? 2 : 1;
	Rect rect = iigs_control_to_host(place, iigs_unpack_rect(record + CTL_RECT));
	Rect outer = iigs_control_to_host(place, covered(managers, control, record));
	PenNormal();
	if (shape == 1) {
		/* its corners go around those of the button, which have a radius of 4 lines (HITheme.c) */
		PenSize(across, 1);
		FrameRoundRect(&outer, (short)(12 * across), 12);
		PenNormal();
		return;
	}
	Rect inside = rect;
	EraseRect(&rect);
	PenSize(across, 1);
	FrameRect(&rect);
	if (shape == 3) {
		MoveTo((short)(rect.left + across), rect.bottom);
		LineTo(rect.right, rect.bottom);
		LineTo(rect.right, (short)(rect.top + 1));
	}
	InsetRect(&inside, across, 1);
	FontInfo font;
	TextFont(0); /* the system font */
	TextSize(0);
	TextFace(normal);
	TextMode(srcOr);
	GetFontInfo(&font);
	MoveTo((short)((inside.left + inside.right - StringWidth(title)) / 2),
		(short)((inside.top + inside.bottom + font.ascent - font.descent) / 2));
	RgnHandle clip = NewRgn(), small = NewRgn();
	GetClip(clip);
	RectRgn(small, &inside);
	SectRgn(clip, small, small);
	SetClip(small);
	DrawString(title);
	if (record[CTL_HILITE] == CTL_INACTIVE)
		iigs_control_dim(&inside);
	else if (record[CTL_HILITE])
		InvertRect(&inside);
	SetClip(clip);
	DisposeRgn(clip);
	DisposeRgn(small);
	PenNormal();
}

/* GUESS: the size box is two overlapping squares, as on the Macintosh; the manual has only a picture of it. */
static void draw_size_box(const uint8_t *record, Rect rect)
{
	const short across = _HIClassicScreenPixelsAcross();
	short width = (short)(rect.right - rect.left), height = (short)(rect.bottom - rect.top);
	Rect small = {(short)(rect.top + height / 5), (short)(rect.left + width / 5), (short)(rect.top + height * 3 / 5),
		(short)(rect.left + width * 3 / 5)};
	Rect large = {(short)(rect.top + height * 2 / 5), (short)(rect.left + width * 2 / 5), (short)(rect.bottom - height / 6),
		(short)(rect.right - width / 6)};
	PenNormal();
	PenSize(across, 1);
	EraseRect(&rect);
	FrameRect(&rect);
	if (record[CTL_HILITE] == CTL_INACTIVE) {
		PenNormal();
		return;
	}
	FrameRect(&large);
	EraseRect(&small);
	FrameRect(&small);
	if (record[CTL_HILITE]) {
		InsetRect(&rect, across, 1);
		InvertRect(&rect);
	}
	PenNormal();
}

static ControlPartCode to_part(uint8_t part)
{
	switch (part) {
	case PART_BUTTON: return kControlButtonPart;
	case PART_CHECK:
	case PART_RADIO: return kControlCheckBoxPart;
	case PART_UP: return kControlUpButtonPart;
	case PART_DOWN: return kControlDownButtonPart;
	case PART_PAGE_UP: return kControlPageUpPart;
	case PART_PAGE_DOWN: return kControlPageDownPart;
	case PART_THUMB: return kControlIndicatorPart;
	case CTL_INACTIVE: return kControlInactivePart;
	}
	return kControlNoPart;
}

/* Darling draws in the window. The part that is pressed while the mouse is followed is the business of the one who follows it. */
extern void _HIClassicScreenAcceptBlock(void);

static void draw_host(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control)
{
	struct iigs_window_place place;
	CGrafPtr old;
	uint8_t title[256] = {0};
	bool bar = control->kind == IIGS_CONTROL_BAR, pop_up = control->kind == IIGS_CONTROL_POP_UP;
	bool own = pop_up || control->kind == IIGS_CONTROL_GROW; /* Darling has no control for it. */
	if (!bar && !own)
		get_title(call, managers, control, title);
	const uint8_t *record = iigs_control_record(managers, control);
	if (!record || !(own ? iigs_window_place(managers, control->window, &place) : iigs_control_mirror(managers, control, &place)))
		return;
	iigs_control_put_parts(managers, control, &place);
	if (!iigs_control_visible(record) || !place.shown)
		return;
	/* What this call has painted on the screen with QuickDraw II is taken into the windows first: a control that the host drew
	   there before would otherwise be painted only where it differs from what the host last saw. */
	_HIClassicScreenAcceptBlock();
	if (bar && control->list_owner && iigs_read(record + CTL_COLOR, 4)) {
		iigs_list_draw_bar(managers, control);
		return;
	}
	const RGBColor black = {0, 0, 0}, white = {0xffff, 0xffff, 0xffff};
	RGBColor old_front, old_back;
	RgnHandle old_clip = NewRgn();
	unsigned shape = control->kind == IIGS_CONTROL_BUTTON ? record[CTL_FLAG] & 3 : 0;
	GetPort(&old);
	SetPortWindowPort(place.window);
	GetForeColor(&old_front);
	GetBackColor(&old_back);
	GetClip(old_clip);
	RGBForeColor(&black);
	RGBBackColor(&white);
	iigs_control_clip(managers, control, &place);
	if (pop_up) {
		iigs_pop_up_draw(managers, control, &place);
	} else if (own) {
		draw_size_box(record, iigs_control_to_host(&place, iigs_unpack_rect(record + CTL_RECT)));
	} else {
		if (!bar)
			SetControlTitle(control->host, title);
		if (control->kind == IIGS_CONTROL_CHECK || control->kind == IIGS_CONTROL_RADIO)
			make_room(managers, control, title);
		if (!control->tracking || !bar)
			HiliteControl(control->host, to_part(record[CTL_HILITE]));
		SetControlVisibility(control->host, true, false);
		if (shape < 2)
			Draw1Control(control->host);
		if (shape)
			draw_shape(managers, control, &place, record, title);
		if (!control->tracking || !bar)
			SetControlVisibility(control->host, false, false);
	}
	QDFlushPortBuffer(GetWindowPort(place.window), NULL);
	SetClip(old_clip);
	DisposeRgn(old_clip);
	RGBForeColor(&old_front);
	RGBBackColor(&old_back);
	SetPort(old);
}

#pragma mark Texts

/* With the strings that the text asks for put in ("Static text control"): #0 to #6 are the standard ones, and *0 to *9 those of the array
 * that SetCtlParamPtr has set. The caller frees it.
 */
static uint8_t *substituted(struct iigs_managers *managers, unsigned flag, const uint8_t *text, uint32_t length, uint32_t *size)
{
	enum { MOST = 0xffff };
	static const char *const standard[] = {"OK", "Cancel", "Yes", "No", "Try again", "Quit", "Continue"};
	uint8_t *result = malloc(MOST);
	uint32_t at = 0;
	if (!result)
		return NULL;
	for (uint32_t i = 0; i < length && at < MOST; ++i) {
		const uint8_t *with = text + i;
		uint32_t count = 1;
		unsigned digit = i + 1 < length ? text[i + 1] - (unsigned)'0' : 10;
		if (text[i] == '#' && digit < sizeof(standard) / sizeof(*standard)) {
			with = (const uint8_t *)standard[digit];
			count = (uint32_t)strlen(standard[digit]);
			++i;
		} else if (text[i] == '*' && digit < 10) {
			uint8_t pointer[4];
			uint32_t address = 0;
			count = 0;
			if (managers->controls.strings && iigs_guest_read(managers->memory, managers->controls.strings + 4 * digit, pointer, 4))
				address = (uint32_t)iigs_read(pointer, 4) & 0xffffff;
			if (address && flag & TEXT_PASCAL_STRINGS) {
				if (iigs_guest_range(managers->memory, address, 1, false))
					count = managers->memory->ram[address];
				with = managers->memory->ram + address + 1;
				if (!iigs_guest_range(managers->memory, address, count + 1, false))
					count = 0;
			} else if (address) {
				with = managers->memory->ram + address;
				while (count < MOST && iigs_guest_range(managers->memory, address + count, 1, false) && with[count])
					++count;
			}
			++i;
		}
		count = count > MOST - at ? MOST - at : count;
		memcpy(result + at, with, count);
		at += count;
	}
	*size = at;
	return result;
}

static void draw_static(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control)
{
	const uint8_t *record = iigs_control_record(managers, control);
	uint32_t address, size, reference = (uint32_t)iigs_read(record + CTL_DATA, 4);
	unsigned kind = iigs_control_more(control, record) & 3;
	if (!reference || iigs_reference(call, managers, kind, TYPE_TEXT, reference, &address, &size) ||
		!(record = iigs_control_record(managers, control)))
		return;
	/* The size is the program's only for a pointer. */
	uint32_t length = kind == IIGS_BY_POINTER ? (uint32_t)iigs_read(record + CTL_VALUE, 2) : size;
	length = length > size ? size : length;
	Rect rect = iigs_unpack_rect(record + CTL_RECT);
	int just = (int16_t)iigs_read(record + CTL_JUST, 2);
	uint8_t flag = record[CTL_FLAG], *text = NULL;
	if (flag & TEXT_SUBSTITUTES && !(text = substituted(managers, flag, managers->memory->ram + address, length, &length)))
		return;
	iigs_text_box(call, managers, text ? text : managers->memory->ram + address, length, &rect, just, true);
	free(text);
}

static void draw_line(struct iigs_managers *managers, const struct iigs_control *control)
{
	Rect rect = iigs_unpack_rect(iigs_control_record(managers, control) + CTL_RECT);
	struct iigs_draw draw;
	uint16_t error;
	rect = frame_of_line(managers, rect);
	if (iigs_draw_begin(managers->qd, &draw, &error)) {
		RectRgn(managers->qd->drawn, &rect);
		EraseRect(&rect);
		/* (volume 3, SpecialRect: the pen of a frame in 640 mode is 2 pixels wide and 1 high) */
		PenSize(narrow_pixels(managers) ? 2 : 1, 1);
		FrameRect(&rect);
		iigs_draw_end(&draw);
	}
	iigs_line_do(managers, control->line, IIGS_LINE_UPDATE, NULL);
}

/* GUESS: the texts of controls are black on white in the system font whatever the port has. */
bool iigs_look_plain(struct iigs_managers *managers, const struct iigs_control *control, struct iigs_look *before)
{
	enum { FIRST = PORT_BACK_PATTERN, SIZE = sizeof(before->bytes) };
	uint8_t plain[SIZE] = {0};
	if (!iigs_window_at(managers, control->window) || !iigs_guest_read(managers->memory, control->window + FIRST, before->bytes, SIZE))
		return false;
	memset(plain, 0xff, IIGS_PATTERN_BYTES);
	memset(plain + PORT_PEN_MASK - FIRST, 0xff, IIGS_MASK_BYTES);
	plain[PORT_PEN_SIZE - FIRST] = plain[PORT_PEN_SIZE + 2 - FIRST] = 1;
	iigs_write(plain + PORT_FONT - FIRST, 4, managers->qd->system_font);
	if (control->hooks)
		memcpy(plain + PORT_FONT - FIRST, before->bytes + PORT_FONT - FIRST, 4);
	iigs_write(plain + PORT_BACK - FIRST, 2, 0xffff);
	iigs_guest_write(managers->memory, control->window + FIRST, plain, SIZE);
	return true;
}

void iigs_look_again(struct iigs_managers *managers, uint32_t window, const struct iigs_look *before)
{
	if (iigs_window_at(managers, window))
		iigs_guest_write(managers->memory, window + PORT_BACK_PATTERN, before->bytes, sizeof(before->bytes));
}

void iigs_control_edit(struct iigs_managers *managers, const struct iigs_control *control, enum iigs_line_action action,
	const struct iigs_event *event)
{
	struct iigs_look before;
	if (!control->line || !iigs_look_plain(managers, control, &before))
		return;
	iigs_line_do(managers, control->line, action, event);
	iigs_look_again(managers, control->window, &before);
}

void iigs_control_select(struct iigs_managers *managers, const struct iigs_control *control, uint16_t from, uint16_t to)
{
	struct iigs_look before;
	if (!control->line || !iigs_look_plain(managers, control, &before))
		return;
	iigs_line_select(managers, control->line, from, to);
	iigs_look_again(managers, control->window, &before);
}

static void draw_text(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control)
{
	struct iigs_window_place place;
	uint32_t window = control->window, port = managers->qd->port;
	struct iigs_look before;
	if (!iigs_window_place(managers, window, &place) || !place.shown || !iigs_look_plain(managers, control, &before))
		return;
	managers->qd->port = window;
	if (control->kind == IIGS_CONTROL_LINE)
		draw_line(managers, control);
	else
		draw_static(call, managers, control);
	iigs_port_again(managers, port);
	iigs_look_again(managers, window, &before);
	iigs_managers_enter(call);
}

#pragma mark Drawing

bool iigs_control_draw(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, uint16_t part)
{
	const uint8_t *record = iigs_control_record(managers, control);
	uint32_t ignored;
	if (!record)
		return true;
	if (control->kind == IIGS_CONTROL_CUSTOM)
		return !iigs_control_visible(record) || iigs_control_ask(call, managers, control, MESSAGE_DRAW, part, &ignored);
	if (control->kind == IIGS_CONTROL_ITEM)
		return !iigs_control_visible(record) || control->hooks->draw(call, managers, control);
	if (control->kind == IIGS_CONTROL_LIST)
		return !iigs_list_draw(call, managers, control, 0, true);
	if (control->kind == IIGS_CONTROL_ICON)
		return !iigs_control_visible(record) || iigs_icon_draw(call, managers, control);
	if (control->kind == IIGS_CONTROL_EDIT) {
		iigs_edit_control_do(call, managers, control->handle, IIGS_LINE_UPDATE, NULL);
		return call->dispatch->result.stop == IIGS_DISPATCH_NONE;
	}
	if (!is_text(control))
		draw_host(call, managers, control);
	else if (iigs_control_visible(record))
		draw_text(call, managers, control);
	return call->dispatch->result.stop == IIGS_DISPATCH_NONE;
}

static bool hide(struct iigs_invocation *, struct iigs_managers *, struct iigs_control *, bool update);

/* A control of several parts that are not all in its rectangle hides, erases and shows itself. */
static bool multipart(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, uint32_t what)
{
	const uint8_t *record = iigs_control_record(managers, control);
	uint32_t ignored;
	if (record && control->kind == IIGS_CONTROL_LIST) {
		struct iigs_control *bar = iigs_list_bar(managers, control);
		if (!bar)
			return true;
		return what == MULTIPART_SHOW ? iigs_control_show(call, managers, bar, true) :
			hide(call, managers, bar, what == MULTIPART_HIDE);
	}
	if (record && control->kind == IIGS_CONTROL_EDIT) {
		uint32_t children[] = {control->edit_bar, control->edit_grow};
		for (unsigned i = 0; i < sizeof(children) / sizeof(*children); ++i) {
			struct iigs_control *child = iigs_control_at(managers, children[i]);
			uint8_t *part = iigs_control_record(managers, child);
			if (part && child->edit_owner == control->handle) {
				if (what == MULTIPART_SHOW)
					part[CTL_FLAG] &= (uint8_t)~CTL_INVISIBLE;
				else
					part[CTL_FLAG] |= CTL_INVISIBLE;
			}
		}
		if (what == MULTIPART_SHOW)
			return iigs_control_draw(call, managers, control, 0);
	}
	return !record || !(iigs_control_more(control, record) & CTL_MULTIPART) ||
		iigs_control_ask(call, managers, control, MESSAGE_MULTIPART, what, &ignored);
}

static void erase(struct iigs_invocation *call, struct iigs_managers *managers, const struct iigs_control *control)
{
	struct iigs_draw drawing;
	uint32_t port = managers->qd->port;
	uint16_t error;
	Rect rect = covered(managers, control, iigs_control_record(managers, control));
	managers->qd->port = control->window;
	if (iigs_draw_begin(managers->qd, &drawing, &error)) {
		RectRgn(managers->qd->drawn, &rect);
		EraseRect(&rect);
		iigs_draw_end(&drawing);
	}
	managers->qd->port = port;
	iigs_managers_enter(call);
}

static bool hide(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, bool update)
{
	uint8_t *record = iigs_control_record(managers, control);
	if (!record || !iigs_control_visible(record))
		return true;
	erase(call, managers, control);
	Rect rect = covered(managers, control, record);
	record[CTL_FLAG] |= CTL_INVISIBLE;
	if (update)
		iigs_window_invalid(managers, control->window, &rect);
	return multipart(call, managers, control, update ? MULTIPART_HIDE : MULTIPART_ERASE);
}

static bool show(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control)
{
	uint8_t *record = iigs_control_record(managers, control);
	if (!record || iigs_control_visible(record))
		return true;
	record[CTL_FLAG] &= (uint8_t)~CTL_INVISIBLE;
	if (control->kind == IIGS_CONTROL_EDIT)
		return multipart(call, managers, control, MULTIPART_SHOW);
	return iigs_control_draw(call, managers, control, 0) && multipart(call, managers, control, MULTIPART_SHOW);
}

bool iigs_control_show(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, bool shown)
{
	return shown ? show(call, managers, control) : hide(call, managers, control, true);
}

void iigs_control_bold(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, bool bold)
{
	uint8_t *record = iigs_control_record(managers, control);
	/* The shapes with square corners have no bold form. */
	if (!record || control->kind != IIGS_CONTROL_BUTTON || (record[CTL_FLAG] & 3) > 1 || (record[CTL_FLAG] & 1) == bold)
		return;
	if (!bold && iigs_control_visible(record)) {
		Rect rect = covered(managers, control, record);
		erase(call, managers, control);
		iigs_window_invalid(managers, control->window, &rect);
	}
	record[CTL_FLAG] = (uint8_t)((record[CTL_FLAG] & ~3) | bold);
}

bool iigs_control_flash(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control)
{
	for (unsigned pressed = PART_BUTTON;; pressed = 0) {
		uint8_t *record = iigs_control_record(managers, control);
		if (!record)
			return true;
		record[CTL_HILITE] = (uint8_t)pressed;
		if (!iigs_control_draw(call, managers, control, PART_BUTTON))
			return false;
		if (!pressed)
			return true;
		Delay(8, NULL); /* as in Darling's own dialogs */
	}
}

#pragma mark Controls come and go

void iigs_controls_release(struct iigs_managers *managers)
{
	struct iigs_control **link = &managers->controls.list;
	while (*link) {
		struct iigs_control *control = *link;
		if (!control->dead) {
			link = &control->next;
			continue;
		}
		*link = control->next;
		if (control->host)
			DisposeControl(control->host);
		free(control->list);
		free(control);
	}
}

static void retire(struct iigs_managers *managers, struct iigs_control *control)
{
	control->dead = true;
	if (control->kind == IIGS_CONTROL_LIST && managers->lists.keyboard == control->handle)
		managers->lists.keyboard = 0;
	if (control->line)
		iigs_line_dispose(managers, control->line);
	if (control->kind == IIGS_CONTROL_EDIT)
		iigs_edit_dispose(managers, control->handle);
	else {
		iigs_menu_of_control_close(managers, control->handle);
		struct iigs_mm_block block;
		if (!control->generation || (iigs_mm_info(managers->mm, control->handle, &block) && block.generation == control->generation))
			iigs_mm_dispose(managers->mm, control->handle);
	}
	if (control->host)
		SetControlVisibility(control->host, false, false);
}

/* Keep native controls until calls that may hold their pointers have returned. */
static void drop(struct iigs_managers *managers, struct iigs_control *control)
{
	if (control->kind == IIGS_CONTROL_LIST) {
		struct iigs_control *bar = iigs_list_bar(managers, control);
		if (bar)
			retire(managers, bar);
	}
	if (control->kind == IIGS_CONTROL_EDIT) {
		struct iigs_control *bar = iigs_control_at(managers, control->edit_bar);
		struct iigs_control *grow = iigs_control_at(managers, control->edit_grow);
		if (bar && bar->kind == IIGS_CONTROL_BAR && bar->edit_owner == control->handle)
			retire(managers, bar);
		else {
			struct iigs_control *external = iigs_control_at(managers, control->edit_external_bar);
			if (external && external->edit_owner == control->handle)
				external->edit_owner = 0;
		}
		if (grow && grow->kind == IIGS_CONTROL_GROW && grow->edit_owner == control->handle)
			retire(managers, grow);
	}
	retire(managers, control);
	chain(managers, control->window);
}

bool iigs_control_remove_edit(struct iigs_managers *managers, uint32_t handle)
{
	for (struct iigs_control *control = managers->controls.list; control; control = control->next) {
		if (!control->dead && control->kind == IIGS_CONTROL_EDIT && control->handle == handle) {
			drop(managers, control);
			return true;
		}
	}
	return false;
}

static struct iigs_managers *enter(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	if (!managers->dispatch->runs)
		iigs_controls_release(managers);
	return managers;
}

void iigs_controls_kill(struct iigs_managers *managers, uint32_t window)
{
	for (struct iigs_control *control = managers->controls.list; control; control = control->next)
		if (control->window == window && !control->dead)
			drop(managers, control);
}

void iigs_controls_close(struct iigs_managers *managers)
{
	for (struct iigs_control *control = managers->controls.list; control; control = control->next)
		if (!control->dead)
			drop(managers, control);
	iigs_controls_release(managers);
	memset(&managers->controls, 0, sizeof(managers->controls));
}

static enum iigs_control_kind kind_of(uint32_t proc, bool extended, unsigned more)
{
	if (extended && !(more & CTL_PROC_IS_KIND))
		return IIGS_CONTROL_CUSTOM;
	if (extended && proc == ICON_CONTROL)
		return IIGS_CONTROL_ICON;
	if (extended && proc == LIST_CONTROL)
		return IIGS_CONTROL_LIST;
	if (!(proc & 0xffffff))
		switch (proc >> 24 & 0x7f) {
		case 0: return IIGS_CONTROL_BUTTON;
		case 1: return extended ? IIGS_CONTROL_TEXT : IIGS_CONTROL_UNKNOWN;
		case 2: return IIGS_CONTROL_CHECK;
		case 3: return extended ? IIGS_CONTROL_LINE : IIGS_CONTROL_UNKNOWN;
		case 4: return IIGS_CONTROL_RADIO;
		case 6: return IIGS_CONTROL_BAR;
		case 7: return extended ? IIGS_CONTROL_POP_UP : IIGS_CONTROL_UNKNOWN;
		case 8: return IIGS_CONTROL_GROW;
		default: return IIGS_CONTROL_UNKNOWN;
		}
	return extended ? IIGS_CONTROL_UNKNOWN : IIGS_CONTROL_CUSTOM;
}

static ControlRef make_host(enum iigs_control_kind kind, uint8_t flag, const struct iigs_window_place *place)
{
	/* pushButProc, checkBoxProc, radioButProc and scrollBarProc of the Control Manager of Mac OS */
	static const short procs[] = {[IIGS_CONTROL_BUTTON] = 0, [IIGS_CONTROL_CHECK] = 1, [IIGS_CONTROL_RADIO] = 2, [IIGS_CONTROL_BAR] = SCROLL_BAR};
	Rect rect = {0, 0, 16, 16};
	if (kind == IIGS_CONTROL_BAR)
		/* The orientation is that of the first rectangle. */
		SetRect(&rect, 0, 0, flag & CTL_HORIZONTAL ? 100 : 16, flag & CTL_HORIZONTAL ? 16 : 100);
	else if (kind != IIGS_CONTROL_BUTTON && kind != IIGS_CONTROL_CHECK && kind != IIGS_CONTROL_RADIO)
		return NULL;
	return NewControl(place->window, &rect, (ConstStr255Param)"\0", false, 0, 0, 1, procs[kind], 0);
}

/* 0 for the lower right corner: the size is that of the title ("Control records"). */
static void best_size(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control)
{
	uint8_t *record = iigs_control_record(managers, control), title[256];
	Rect rect = iigs_unpack_rect(record + CTL_RECT);
	if (rect.bottom || rect.right || !control->host || control->kind == IIGS_CONTROL_BAR)
		return;
	get_title(call, managers, control, title);
	if (!(record = iigs_control_record(managers, control)))
		return;
	/* GUESS: the manual gives no size. The height is that of the buttons and items of Darling's own dialogs; beside the title is the mark of a
	 * check box or a radio button, as HIToolbox places it, or the room in a button that the corners and a little of the face need.
	 */
	const short across = narrow_pixels(managers) ? 2 : 1, width = iigs_system_width(title);
	const bool button = control->kind == IIGS_CONTROL_BUTTON;
	rect.bottom = (short)(rect.top + (button ? 13 : 12));
	rect.right = (short)(rect.left + width + (button ? 16 : TITLE_LEFT + 2) * across);
	iigs_pack_rect(record + CTL_RECT, &rect);
}

/* The scroll bar keeps its value in its range by the rule of volume 3, page 28-4: a value that is too high makes the data size grow.
 * GUESS: a value below 0, for a program that counts with signs, is 0.
 */
static uint16_t fit_value(uint8_t *record, uint16_t value)
{
	uint32_t view = (uint32_t)iigs_read(record + CTL_DATA, 2), all = (uint32_t)iigs_read(record + CTL_DATA + 2, 2);
	if (value & 0x8000)
		return 0;
	if (value + view > all && value) {
		all = value + view > 0xffff ? 0xffff : value + view;
		iigs_write(record + CTL_DATA + 2, 2, all);
		return all > view ? (uint16_t)(all - view) : 0;
	}
	return value;
}

static void fill_record(uint8_t *record, const struct iigs_control *control, const struct iigs_control_spec *spec)
{
	iigs_write(record + CTL_OWNER, 4, spec->window);
	iigs_pack_rect(record + CTL_RECT, &spec->rect);
	record[CTL_FLAG] = (uint8_t)spec->flag;
	record[CTL_HILITE] = (uint8_t)(spec->flag >> 8);
	iigs_write(record + CTL_VALUE, 2, spec->value);
	iigs_write(record + CTL_PROC, 4, spec->proc);
	iigs_write(record + CTL_REFCON, 4, spec->refcon);
	iigs_write(record + CTL_COLOR, 4, spec->color);
	if (control->kind == IIGS_CONTROL_ICON) {
		iigs_write(record + ICON_REF, 4, spec->icon);
		iigs_write(record + ICON_MODE, 2, spec->icon_mode);
	}
	if (control->kind == IIGS_CONTROL_BAR) {
		iigs_write(record + CTL_DATA, 2, spec->view);
		iigs_write(record + CTL_DATA + 2, 2, spec->data);
		iigs_write(record + CTL_VALUE, 2, fit_value(record, spec->value));
	} else {
		iigs_write(record + (control->kind == IIGS_CONTROL_POP_UP ? CTL_MENU : CTL_DATA), 4, spec->title);
	}
	if (control->extended) {
		if (control->kind == IIGS_CONTROL_POP_UP)
			iigs_write(record + CTL_TITLE_WIDTH, 2, spec->title_width);
		else if (control->kind != IIGS_CONTROL_BAR)
			memcpy(record + CTL_KEYS, spec->keys, sizeof(spec->keys));
		if (control->kind == IIGS_CONTROL_TEXT)
			iigs_write(record + CTL_JUST, 2, spec->just);
		iigs_write(record + CTL_ID, 4, spec->id);
		/* The program does not say which control is the target. */
		iigs_write(record + CTL_MORE, 2, spec->more & ~(unsigned)CTL_IS_TARGET);
	}
}

/* Where the text of a line is.
 * GUESS: 3 pixels from the sides of the frame, 6 in 640 mode, and halfway between its top and its bottom; the manual gives only the
 * rectangle of the control.
 */
static Rect inside_of_line(struct iigs_managers *managers, const struct iigs_control *control, Rect rect)
{
	Rect inside = frame_of_line(managers, rect);
	const uint32_t port = managers->qd->port;
	struct iigs_look before;
	int16_t info[4];
	InsetRect(&inside, narrow_pixels(managers) ? 6 : 3, 1);
	if (!iigs_look_plain(managers, control, &before))
		return inside;
	managers->qd->port = control->window;
	iigs_text_info(managers->qd, info);
	managers->qd->port = port;
	iigs_look_again(managers, control->window, &before);
	const short spare = (short)(inside.bottom - inside.top - info[0] - info[1]);
	inside.top = (short)(inside.top + (spare > 1 ? spare / 2 : 0));
	return inside;
}

void iigs_control_place_line(struct iigs_managers *managers, const struct iigs_control *control, Rect rect)
{
	const Rect inside = inside_of_line(managers, control, rect);
	iigs_line_place(managers, control->line, &inside);
}

static uint16_t make_line(struct iigs_managers *managers, struct iigs_control *control, const struct iigs_control_spec *spec)
{
	const Rect inside = inside_of_line(managers, control, spec->rect);
	uint32_t port = managers->qd->port;
	struct iigs_look before;
	if (!iigs_look_plain(managers, control, &before))
		return 0;
	managers->qd->port = spec->window;
	uint16_t error = iigs_line_new(managers, &inside, &inside, spec->view, &control->line);
	managers->qd->port = port;
	iigs_look_again(managers, spec->window, &before);
	uint8_t *record = iigs_control_record(managers, control);
	if (!error && record)
		iigs_write(record + CTL_DATA, 4, control->line);
	return error;
}

uint32_t iigs_control_size(enum iigs_control_kind kind, bool extended)
{
	if (kind == IIGS_CONTROL_EDIT)
		return IIGS_EDIT_RECORD_SIZE;
	if (kind == IIGS_CONTROL_LIST)
		return extended ? CTL_LONG_SIZE : CTL_BAR_SIZE;
	if (kind == IIGS_CONTROL_ICON)
		return ICON_RECORD_SIZE;
	return kind == IIGS_CONTROL_POP_UP ? CTL_POP_UP_SIZE : extended ? CTL_LONG_SIZE : kind == IIGS_CONTROL_BAR ? CTL_BAR_SIZE : CTL_SHORT_SIZE;
}

uint16_t iigs_control_new(struct iigs_invocation *call, struct iigs_managers *managers, const struct iigs_control_spec *spec, uint32_t *handle)
{
	struct iigs_window_place place;
	bool extended = spec->template != 0;
	enum iigs_control_kind kind = spec->list ? IIGS_CONTROL_LIST : spec->hooks ? spec->kind : kind_of(spec->proc, extended, spec->more);
	if (kind == IIGS_CONTROL_LIST && (!spec->list || !managers->lists.started)) {
		*handle = 0;
		return CTL_NOT_STARTED;
	}
	uint32_t size = iigs_control_size(kind, extended), answer = 0;
	*handle = 0;
	/* GUESS: a control for what is no window is not made; the manual has no error for it. */
	if (!iigs_window_at(managers, spec->window))
		return kind == IIGS_CONTROL_LIST || kind == IIGS_CONTROL_ICON ? CTL_NO_WINDOWS : 0;
	/* A definition procedure says how large its record is. */
	if (kind == IIGS_CONTROL_CUSTOM &&
		!send(call, managers, spec->proc & 0xffffff, 0, spec->window, MESSAGE_RECORD_SIZE, spec->template, &answer))
		return 0;
	size = (answer & 0xffff) > size ? answer & 0xffff : size;
	if (!iigs_window_place(managers, spec->window, &place))
		return 0;
	struct iigs_control *control = calloc(1, sizeof(*control));
	if (!control)
		return IIGS_MM_MEMORY;
	control->window = spec->window;
	control->extended = extended;
	control->kind = kind;
	control->hooks = spec->hooks;
	uint16_t error = iigs_mm_allocate(managers->mm, size, managers->controls.owner, 0, 0, &control->handle);
	struct iigs_mm_block block;
	if (!error && iigs_mm_info(managers->mm, control->handle, &block))
		control->generation = block.generation;
	uint8_t *record = error ? NULL : iigs_control_record(managers, control);
	if (!record) {
		free(control);
		return error ? error : IIGS_MM_MEMORY;
	}
	memset(record, 0, size);
	fill_record(record, control, spec);
	control->host = make_host(kind, (uint8_t)spec->flag, &place);
	control->next = managers->controls.list;
	managers->controls.list = control;
	if (kind == IIGS_CONTROL_LIST && (error = iigs_list_make(call, managers, control, spec->list))) {
		if (!control->dead)
			drop(managers, control);
		return error;
	}
	if (kind == IIGS_CONTROL_LINE && (error = make_line(managers, control, spec))) {
		drop(managers, control);
		return error;
	}
	if (kind == IIGS_CONTROL_POP_UP && (error = iigs_pop_up_make(call, managers, control))) {
		if (!control->dead)
			drop(managers, control);
		return error;
	}
	if (control->dead)
		return 0;
	*handle = control->handle;
	chain(managers, spec->window);
	best_size(call, managers, control);
	if (iigs_control_mirror(managers, control, &place))
		iigs_control_put_parts(managers, control, &place);
	iigs_control_ask(call, managers, control, MESSAGE_INIT, extended ? spec->template : (uint32_t)spec->data << 16 | spec->view, &answer);
	return 0;
}

static uint16_t new_control(struct iigs_invocation *call)
{
	struct iigs_managers *managers = enter(call);
	struct iigs_control_spec spec = {.window = call->arguments[0], .title = call->arguments[2], .flag = (uint16_t)call->arguments[3] & 0xff,
		.value = (uint16_t)call->arguments[4], .view = (uint16_t)call->arguments[5], .data = (uint16_t)call->arguments[6],
		.proc = call->arguments[7], .refcon = call->arguments[8], .color = call->arguments[9]};
	uint32_t handle;
	if (!managers->controls.started)
		return CTL_NOT_STARTED;
	if (!iigs_get_rect(managers->memory, call->arguments[1], &spec.rect))
		return iigs_bad_pointer(call);
	uint16_t error = iigs_control_new(call, managers, &spec, &handle);
	call->value = handle;
	return error;
}

/* Toolbox Reference 3, chapters 28 and 49: the control and the TextEdit record share one handle. */
static uint16_t edit_template(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t window, uint32_t address,
	uint32_t size, uint32_t *handle)
{
	if (!iigs_window_at(managers, window))
		return 0x220b;
	struct iigs_control *control = calloc(1, sizeof(*control));
	if (!control)
		return IIGS_MM_MEMORY;
	uint16_t error = iigs_edit_new(call, managers, window, address, size, &control->handle);
	if (error) {
		free(control);
		return error;
	}
	control->window = window;
	control->kind = IIGS_CONTROL_EDIT;
	control->extended = true;
	control->next = managers->controls.list;
	managers->controls.list = control;
	uint8_t *record = iigs_control_record(managers, control);
	Rect bounds = iigs_unpack_rect(record + CTL_RECT);
	uint32_t bar = iigs_read(record + 0x92, 4), grow = 0;
	bool size_box = (iigs_control_more(control, record) & CTL_TELL_SIZE) != 0;
	uint16_t invisible = record[CTL_FLAG] & CTL_INVISIBLE;
	if (iigs_read(record + 0x28, 4) & 0x80000000u || (size_box && !bar))
		error = 0x2205;
	if (!error && bar == UINT32_MAX) {
		struct iigs_control_spec spec = {.window = window, .proc = 0x06000000, .flag = invisible,
			.refcon = control->handle, .rect = bounds};
		spec.rect.left = (short)(bounds.right - iigs_bar_width());
		if (size_box)
			spec.rect.bottom = (short)(bounds.bottom - SIZE_BOX);
		error = iigs_control_new(call, managers, &spec, &bar);
		if (!error && bar) {
			control->edit_bar = bar;
			iigs_control_at(managers, bar)->edit_owner = control->handle;
		}
	} else if (!error && bar) {
		struct iigs_control *external = iigs_control_at(managers, bar);
		uint8_t *data = iigs_control_record(managers, external);
		if (!data || external->kind != IIGS_CONTROL_BAR || external->edit_owner)
			error = 0x2203;
		else {
			control->edit_external_bar = bar;
			external->edit_owner = control->handle;
			iigs_write(data + CTL_REFCON, 4, control->handle);
		}
	}
	if (!error && size_box) {
		struct iigs_control_spec spec = {.window = window, .proc = 0x08000000, .flag = invisible | CTL_CALLS_WINDOWS,
			.rect = {(short)(bounds.bottom - SIZE_BOX), (short)(bounds.right - iigs_bar_width()), bounds.bottom, bounds.right}};
		error = iigs_control_new(call, managers, &spec, &grow);
		if (!error && grow) {
			control->edit_grow = grow;
			iigs_control_at(managers, grow)->edit_owner = control->handle;
		}
	}
	if (error) {
		drop(managers, control);
		return error;
	}
	iigs_edit_set_parts(managers, control->handle, bar, grow);
	chain(managers, window);
	*handle = control->handle;
	return 0;
}

/* The fields after the common ones, by the kind (figures 28-1 to 28-17). The count says how many fields there are. */
static uint16_t from_template(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t window, uint32_t address, uint32_t size,
	uint32_t *handle)
{
	uint8_t bytes[0x32] = {0};
	if (size < TEMPLATE_HEADER || !iigs_guest_read(managers->memory, address, bytes, TEMPLATE_HEADER))
		return iigs_bad_pointer(call);
	if (iigs_read(bytes + 0x0e, 4) == 0x85000000)
		return edit_template(call, managers, window, address, size, handle);
	size = size > sizeof(bytes) ? sizeof(bytes) : size;
	if (!iigs_guest_read(managers->memory, address, bytes, size))
		return iigs_bad_pointer(call);
	unsigned count = (unsigned)iigs_read(bytes, 2);
	struct iigs_control_spec spec = {.window = window, .template = address, .id = (uint32_t)iigs_read(bytes + 2, 4), .rect = iigs_unpack_rect(bytes + 6),
		.proc = (uint32_t)iigs_read(bytes + 0x0e, 4), .flag = (uint16_t)iigs_read(bytes + 0x12, 2), .more = (uint16_t)iigs_read(bytes + 0x14, 2),
		.refcon = (uint32_t)iigs_read(bytes + 0x16, 4)};
	const uint8_t *rest = bytes + TEMPLATE_HEADER;
	if (spec.proc == LIST_CONTROL)
		return iigs_list_template(call, managers, &spec, bytes, size, handle);
	if (spec.proc == ICON_CONTROL)
		return iigs_icon_template(call, managers, &spec, bytes, size, handle);
	enum iigs_control_kind kind = kind_of(spec.proc, true, spec.more);
	switch (kind) {
	case IIGS_CONTROL_BUTTON:
		spec.title = (uint32_t)iigs_read(rest, 4);
		spec.color = count > 7 ? (uint32_t)iigs_read(rest + 4, 4) : 0;
		if (count > 8)
			memcpy(spec.keys, rest + 8, 6);
		break;
	case IIGS_CONTROL_CHECK:
	case IIGS_CONTROL_RADIO:
		spec.title = (uint32_t)iigs_read(rest, 4);
		spec.value = (uint16_t)iigs_read(rest + 4, 2);
		spec.color = count > 8 ? (uint32_t)iigs_read(rest + 6, 4) : 0;
		if (count > 9)
			memcpy(spec.keys, rest + 10, 6);
		break;
	case IIGS_CONTROL_BAR:
		spec.data = (uint16_t)iigs_read(rest, 2);
		spec.view = (uint16_t)iigs_read(rest + 2, 2);
		spec.value = (uint16_t)iigs_read(rest + 4, 2);
		spec.color = count > 9 ? (uint32_t)iigs_read(rest + 6, 4) : 0;
		break;
	case IIGS_CONTROL_GROW:
		spec.color = count > 6 ? (uint32_t)iigs_read(rest, 4) : 0;
		break;
	case IIGS_CONTROL_TEXT:
		spec.title = (uint32_t)iigs_read(rest, 4);
		spec.value = count > 7 ? (uint16_t)iigs_read(rest + 4, 2) : 0;
		spec.just = count > 8 ? (uint16_t)iigs_read(rest + 6, 2) : 0;
		break;
	case IIGS_CONTROL_POP_UP:
		spec.title_width = (uint16_t)iigs_read(rest, 2);
		spec.title = (uint32_t)iigs_read(rest + 2, 4);
		spec.value = (uint16_t)iigs_read(rest + 6, 2);
		spec.color = count > 9 ? (uint32_t)iigs_read(rest + 8, 4) : 0;
		break;
	case IIGS_CONTROL_LINE:
		spec.view = (uint16_t)iigs_read(rest, 2);
		break;
	default:
		/* The program's definition procedure gets the template, and the kinds that are not served are not drawn. */
		break;
	}
	uint16_t error = iigs_control_new(call, managers, &spec, handle);
	struct iigs_control *control = iigs_control_at(managers, *handle);
	uint32_t reference = (uint32_t)iigs_read(rest + 2, 4), text, length;
	if (!error && control && control->line && count > 7 && reference) {
		error = iigs_reference(call, managers, spec.more & 3u, TYPE_STRING, reference, &text, &length);
		if (!error && length && !control->dead) {
			uint32_t characters = managers->memory->ram[text];
			iigs_line_set_text(managers, control->line, managers->memory->ram + text + 1, characters < length ? characters : length - 1);
		}
	}
	return error;
}

uint16_t iigs_controls_new(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t window, unsigned form, uint32_t reference,
	uint32_t *result)
{
	/* By inputDesc: what the reference is, and what the members of a list are */
	enum { SINGLE = 9 };
	static const uint8_t from[] = {0, 1, 2, 0, 0, 0, 1, 1, 1, 2}, members[] = {SINGLE, SINGLE, SINGLE, 0, 1, 2, 0, 1, 2, 2};
	uint32_t address, size, handle = 0;
	*result = 0;
	if (!managers->controls.started)
		return CTL_NOT_STARTED;
	/* GUESS: any other form makes nothing. */
	if (form >= sizeof(from))
		return 0;
	bool list = members[form] != SINGLE;
	uint16_t error = iigs_checked_reference(call, managers, from[form], list ? TYPE_TEMPLATE_LIST : TYPE_TEMPLATE, reference, &address, &size);
	if (error || !list)
		return error ? error : from_template(call, managers, window, address, size, result);
	/* The members first, because making a control can move the list */
	uint32_t *references = malloc(IIGS_CONTROLS_MOST * sizeof(*references));
	unsigned count = 0;
	if (!references)
		return IIGS_MM_MEMORY;
	while (count < IIGS_CONTROLS_MOST && size >= 4 * count + 4 &&
		(references[count] = (uint32_t)iigs_read(managers->memory->ram + address + 4 * count, 4)))
		++count;
	for (unsigned i = 0; i < count && !error && call->dispatch->result.stop == IIGS_DISPATCH_NONE; ++i) {
		error = iigs_checked_reference(call, managers, members[form], TYPE_TEMPLATE, references[i], &address, &size);
		if (!error)
			error = from_template(call, managers, window, address, size, &handle);
	}
	free(references);
	*result = count == 1 ? handle : 0;
	return error;
}

static uint16_t new_control2(struct iigs_invocation *call)
{
	uint32_t handle;
	uint16_t error = iigs_controls_new(call, enter(call), call->arguments[0], (uint16_t)call->arguments[1], call->arguments[2], &handle);
	call->value = handle;
	return error;
}

/* The definition procedure can say that the control stays. It can also close the window, which must not ask it again. */
bool iigs_control_dispose(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control)
{
	uint32_t keep = 0;
	bool told = control->leaving;
	control->leaving = true;
	if (!told && !iigs_control_ask(call, managers, control, MESSAGE_DISPOSE, 0, &keep))
		return false;
	control->leaving = false;
	if (!keep && !control->dead)
		drop(managers, control);
	return true;
}

bool iigs_controls_dispose(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t window)
{
	uint32_t handles[IIGS_CONTROLS_MOST];
	unsigned count = iigs_controls_of(managers, window, handles);
	for (unsigned i = 0; i < count; ++i) {
		struct iigs_control *control = iigs_control_at(managers, handles[i]);
		if (control && !iigs_control_dispose(call, managers, control))
			return false;
	}
	return true;
}

static uint16_t life(struct iigs_invocation *call)
{
	struct iigs_managers *managers = enter(call);
	switch (function(call)) {
	case 0x02:
		if (!managers->windows.started)
			return CTL_NO_WINDOWS;
		managers->controls.owner = (uint16_t)call->arguments[0];
		managers->controls.direct_page = (uint16_t)call->arguments[1];
		managers->controls.started = true;
		break;
	case 0x03: managers->controls.started = false; break; /* "CtlShutDown": the controls go with their windows. */
	case 0x05: iigs_controls_close(managers); break;
	case 0x06: call->value = managers->controls.started ? 0xffff : 0; break;
	case 0x18:
		/* The arrows and boxes are Darling's, so the font is only kept. A negative parameter only asks. */
		call->value = managers->controls.icons;
		if (!(call->arguments[0] & 0x80000000))
			managers->controls.icons = call->arguments[0];
		break;
	case 0x1e: call->value = (uint32_t)iigs_bar_width() << 16 | SIZE_BOX; break;
	case 0x1f: call->value = managers->controls.direct_page; break;
	case 0x34: managers->controls.strings = call->arguments[0]; break;
	case 0x35: call->value = managers->controls.strings; break;
	}
	return 0;
}

#pragma mark Fields

/* One radio button of a family is on. */
static bool others_off(struct iigs_invocation *call, struct iigs_managers *managers, const struct iigs_control *control, unsigned family)
{
	uint32_t handles[IIGS_CONTROLS_MOST], keep = control->handle;
	unsigned count = iigs_controls_of(managers, control->window, handles);
	for (unsigned i = 0; i < count; ++i) {
		struct iigs_control *other = iigs_control_at(managers, handles[i]);
		uint8_t *record = other && handles[i] != keep && other->kind == IIGS_CONTROL_RADIO ? iigs_control_record(managers, other) : NULL;
		if (!record || (record[CTL_FLAG] & 0x7fu) != family || !iigs_read(record + CTL_VALUE, 2))
			continue;
		iigs_write(record + CTL_VALUE, 2, 0);
		if (!iigs_control_draw(call, managers, other, 0))
			return false;
	}
	return true;
}

bool iigs_control_set_value(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, uint16_t value)
{
	uint8_t *record = iigs_control_record(managers, control);
	uint32_t ignored;
	if (!record)
		return true;
	uint16_t old = (uint16_t)iigs_read(record + CTL_VALUE, 2);
	if (control->list_owner)
		return iigs_list_bar_action(call, managers, control, PART_THUMB, value);
	if (control->kind == IIGS_CONTROL_BAR)
		value = fit_value(record, value);
	iigs_write(record + CTL_VALUE, 2, value);
	if (control->kind == IIGS_CONTROL_CUSTOM)
		return iigs_control_ask(call, managers, control, MESSAGE_VALUE, (uint32_t)old << 16 | value, &ignored);
	if (control->kind == IIGS_CONTROL_RADIO && value && !others_off(call, managers, control, record[CTL_FLAG] & 0x7fu))
		return false;
	return iigs_control_draw(call, managers, control, 0);
}

/* SetCtlParams of a scroll bar: -1 keeps a field, and the value goes down when it is out of the range then. */
static bool set_sizes(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, uint16_t data, uint16_t view)
{
	uint8_t *record = iigs_control_record(managers, control);
	uint32_t ignored;
	if (control->kind == IIGS_CONTROL_CUSTOM)
		return iigs_control_ask(call, managers, control, MESSAGE_PARAMS, (uint32_t)data << 16 | view, &ignored);
	if (control->kind != IIGS_CONTROL_BAR)
		return true;
	if (view == 0xffff)
		view = (uint16_t)iigs_read(record + CTL_DATA, 2);
	if (data == 0xffff)
		data = (uint16_t)iigs_read(record + CTL_DATA + 2, 2);
	uint16_t most = data > view ? (uint16_t)(data - view) : 0;
	iigs_write(record + CTL_DATA, 2, view);
	iigs_write(record + CTL_DATA + 2, 2, data);
	if (iigs_read(record + CTL_VALUE, 2) > most)
		iigs_write(record + CTL_VALUE, 2, most);
	return iigs_control_draw(call, managers, control, 0);
}

bool iigs_control_move(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, short x, short y)
{
	uint8_t *record = iigs_control_record(managers, control);
	uint32_t ignored;
	if (!record)
		return true;
	bool was = iigs_control_visible(record);
	if (!hide(call, managers, control, true))
		return false;
	if (!(record = iigs_control_record(managers, control)))
		return true;
	Rect rect = iigs_unpack_rect(record + CTL_RECT);
	short right = (short)(x - rect.left), down = (short)(y - rect.top);
	OffsetRect(&rect, right, down);
	iigs_pack_rect(record + CTL_RECT, &rect);
	if (control->line)
		iigs_line_move(managers, control->line, right, down);
	else if (control->kind == IIGS_CONTROL_EDIT)
		iigs_edit_control_bounds(call, managers, control->handle, &rect);
	if (control->kind == IIGS_CONTROL_POP_UP)
		iigs_pop_up_place(managers, control);
	if (control->kind == IIGS_CONTROL_LIST)
		iigs_list_resize(managers, control);
	if (!iigs_control_ask(call, managers, control, MESSAGE_MOVE, (uint32_t)(uint16_t)right << 16 | (uint16_t)down, &ignored))
		return false;
	return was ? show(call, managers, control) : iigs_control_draw(call, managers, control, 0);
}

static uint16_t field(struct iigs_invocation *call)
{
	struct iigs_managers *managers = enter(call);
	struct iigs_control *control = iigs_control_at(managers, call->arguments[call->report->call->parameter_count - 1]);
	uint8_t *record = iigs_control_record(managers, control);
	uint32_t first = call->arguments[0];
	unsigned number = function(call);
	if (!record)
		return 0;
	switch (number) {
	case 0x0a: iigs_control_dispose(call, managers, control); break;
	case 0x0c:
		if (control->kind == IIGS_CONTROL_LINE)
			break; /* ctlData is LineEdit's record there. */
		iigs_write(record + CTL_DATA, 4, first);
		iigs_control_draw(call, managers, control, 0);
		break;
	case 0x0d: call->value = iigs_read(record + CTL_DATA, 4); break;
	case 0x0e: hide(call, managers, control, true); break;
	case 0x0f: show(call, managers, control); break;
	case 0x11:
		if (control->kind == IIGS_CONTROL_EDIT && first != 0 && first != CTL_INACTIVE)
			return 0x2205;
		if (record[CTL_HILITE] == (uint8_t)first)
			break;
		record[CTL_HILITE] = (uint8_t)first;
		if (control->kind == IIGS_CONTROL_EDIT) {
			bool active = !first && (iigs_control_more(control, record) & CTL_IS_TARGET);
			iigs_edit_control_do(call, managers, control->handle, active ? IIGS_LINE_ACTIVATE : IIGS_LINE_DEACTIVATE, NULL);
			break;
		}
		iigs_control_draw(call, managers, control, (uint8_t)first == CTL_INACTIVE ? 0 : (uint8_t)first);
		break;
	case 0x16: iigs_control_move(call, managers, control, (short)first, (short)call->arguments[1]); break;
	case 0x19: iigs_control_set_value(call, managers, control, (uint16_t)first); break;
	case 0x1a: call->value = iigs_read(record + CTL_VALUE, 2); break;
	case 0x1b: set_sizes(call, managers, control, (uint16_t)first, (uint16_t)call->arguments[1]); break;
	case 0x1c:
		if (control->kind == IIGS_CONTROL_BAR || control->kind == IIGS_CONTROL_CUSTOM)
			call->value = iigs_read(record + CTL_DATA, 2) << 16 | iigs_read(record + CTL_DATA + 2, 2);
		break;
	case 0x20: iigs_write(record + CTL_ACTION, 4, first); break;
	case 0x21: call->value = iigs_read(record + CTL_ACTION, 4); break;
	case 0x22: iigs_write(record + CTL_REFCON, 4, first); break;
	case 0x23: call->value = iigs_read(record + CTL_REFCON, 4); break;
	case 0x24: hide(call, managers, control, false); break;
	case 0x25: iigs_control_draw(call, managers, control, 0); break;
	default:
		if (!control->extended)
			return CTL_NOT_EXTENDED;
		switch (number) {
		case 0x2a: call->value = iigs_read(record + CTL_ID, 4); break;
		case 0x2b: iigs_write(record + CTL_ID, 4, first); break;
		case 0x2e: call->value = iigs_read(record + CTL_MORE, 2); break;
		case 0x2f: iigs_write(record + CTL_MORE, 2, first); break;
		}
	}
	return 0;
}

#pragma mark All controls of a window

bool iigs_control_invalidate(struct iigs_managers *managers, const struct iigs_control *control)
{
	const uint8_t *record = iigs_control_record(managers, control);
	if (record && iigs_control_visible(record)) {
		Rect rect = covered(managers, control, record);
		iigs_window_invalid(managers, control->window, &rect);
	}
	return true;
}

bool iigs_controls_draw(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t window)
{
	uint32_t handles[IIGS_CONTROLS_MOST];
	unsigned count = iigs_controls_of(managers, window, handles);
	for (unsigned i = 0; i < count; ++i) {
		struct iigs_control *control = iigs_control_at(managers, handles[i]);
		if (control && !iigs_control_draw(call, managers, control, 0))
			return false;
	}
	return true;
}

static uint16_t all_of(struct iigs_invocation *call)
{
	struct iigs_managers *managers = enter(call);
	uint32_t handles[IIGS_CONTROLS_MOST];
	unsigned count = iigs_controls_of(managers, call->arguments[0], handles);
	if (function(call) == 0x0b) {
		iigs_controls_dispose(call, managers, call->arguments[0]);
		return 0;
	}
	if (function(call) == 0x10) {
		iigs_controls_draw(call, managers, call->arguments[0]);
		return 0;
	}
	for (unsigned i = 0; i < count; ++i) {
		struct iigs_control *control = iigs_control_at(managers, handles[i]);
		if (control)
			iigs_control_invalidate(managers, control);
	}
	return 0;
}

bool iigs_controls_sized(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t window)
{
	uint32_t handles[IIGS_CONTROLS_MOST], ignored;
	unsigned count = iigs_controls_of(managers, window, handles);
	for (unsigned i = 0; i < count; ++i) {
		struct iigs_control *control = iigs_control_at(managers, handles[i]);
		const uint8_t *record = iigs_control_record(managers, control);
		if (!record)
			continue;
		if (control->kind == IIGS_CONTROL_LIST)
			iigs_list_resize(managers, control);
		if (!(iigs_control_more(control, record) & CTL_TELL_SIZE))
			continue;
		if (control->kind == IIGS_CONTROL_EDIT) {
			Rect port, bounds = iigs_unpack_rect(record + CTL_RECT);
			if (iigs_get_rect(managers->memory, window + PORT_RECT, &port)) {
				bounds.bottom = port.bottom;
				bounds.right = port.right;
				iigs_edit_control_bounds(call, managers, control->handle, &bounds);
			}
			if (call->dispatch->result.stop != IIGS_DISPATCH_NONE)
				return false;
		} else if (!iigs_control_ask(call, managers, control, MESSAGE_WINDOW_SIZE, 0, &ignored))
			return false;
	}
	return true;
}

/* The pseudocode of TaskMaster (volume 3, page 52-44): extended controls get the message, and the others are drawn again. */
bool iigs_controls_activated(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t window, bool active)
{
	uint32_t handles[IIGS_CONTROLS_MOST], ignored;
	unsigned count = iigs_controls_of(managers, window, handles);
	for (unsigned i = 0; i < count; ++i) {
		struct iigs_control *control = iigs_control_at(managers, handles[i]);
		const uint8_t *record = iigs_control_record(managers, control);
		if (!record)
			continue;
		if (control->kind == IIGS_CONTROL_LIST || control->kind == IIGS_CONTROL_ICON || !control->extended)
			iigs_control_invalidate(managers, control);
		else if (control->kind == IIGS_CONTROL_EDIT && iigs_control_more(control, record) & CTL_IS_TARGET) {
			iigs_edit_control_do(call, managers, control->handle, active ? IIGS_LINE_ACTIVATE : IIGS_LINE_DEACTIVATE, NULL);
			if (call->dispatch->result.stop != IIGS_DISPATCH_NONE)
				return false;
		} else if (control->line && iigs_control_more(control, record) & CTL_IS_TARGET)
			iigs_control_edit(managers, control, active ? IIGS_LINE_ACTIVATE : IIGS_LINE_DEACTIVATE, NULL);
		else if (!iigs_control_ask(call, managers, control, MESSAGE_WINDOW_STATE, active, &ignored))
			return false;
	}
	return true;
}

static const iigs_handler handlers[] = {
	[0x01] = life, [0x02] = life, [0x03] = life, [0x05] = life, [0x06] = life, [0x09] = new_control, [0x0a] = field, [0x0b] = all_of,
	[0x0c] = field, [0x0d] = field, [0x0e] = field, [0x0f] = field, [0x10] = all_of, [0x11] = field, [0x12] = life,
	[0x13] = iigs_control_find_call, [0x14] = iigs_control_test_call, [0x15] = iigs_control_track_call, [0x16] = field,
	[0x17] = iigs_control_drag_call, [0x18] = life, [0x19] = field, [0x1a] = field, [0x1b] = field, [0x1c] = field,
	[0x1d] = iigs_drag_rect_call, [0x1e] = life, [0x1f] = life, [0x20] = field, [0x21] = field, [0x22] = field, [0x23] = field,
	[0x24] = field, [0x25] = field, [0x26] = iigs_control_target_call, [0x27] = iigs_control_target_call, [0x28] = iigs_control_target_call,
	[0x29] = iigs_control_event_call, [0x2a] = field, [0x2b] = field, [0x2c] = iigs_control_message_call, [0x2d] = iigs_control_message_call,
	[0x2e] = field, [0x2f] = field, [0x30] = iigs_control_id_call, [0x31] = new_control2, [0x34] = life, [0x35] = life, [0x37] = all_of,
	[0x3c] = iigs_control_id_call, [0x3d] = iigs_control_id_call, [0x3e] = iigs_control_id_call, [0x3f] = iigs_control_id_call,
};
const struct iigs_handler_table iigs_control_handlers = IIGS_HANDLER_TABLE(handlers);
