// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// Pop-up menus as controls ("Pop-up control" in chapter 28 of Toolbox Reference 3). The record of the control is also the record of a menu bar
// with one menu, so that SetMenuBar makes that menu the one of the Menu Manager's calls. Darling's Menu Manager shows the open menu.
#include "iigs_controls.h"
#include "iigs_menus.h"

/* ctlFlag */
enum { NO_TITLE_LIGHT = 0x20, NO_TITLE = 0x10, NO_RESULT = 0x08, TITLE_RIGHT = 0x02, RESULT_RIGHT = 0x01 };
enum { MENU_IS_TEXT = 4 }; /* ctlMoreFlags */

static short pixel_width(const struct iigs_managers *managers)
{
	return (managers->qd->master_scb & IIGS_SCB_640) != 0 ? 2 : 1;
}

/* GUESS: the room at each side of the chosen item in the box. The manual has only pictures. */
static short margin(const struct iigs_managers *managers)
{
	return (short)(6 * pixel_width(managers));
}

static const struct iigs_menu_item *chosen(const struct iigs_menu *menu, const uint8_t *record)
{
	const uint16_t id = (uint16_t)iigs_read(record + CTL_VALUE, 2);
	for (unsigned i = 0; menu && id && i < menu->count; ++i)
		if (menu->items[i].id == id)
			return &menu->items[i];
	return NULL;
}

Rect iigs_pop_up_place(struct iigs_managers *managers, const struct iigs_control *control)
{
	uint8_t *record = iigs_control_record(managers, control);
	Rect box = iigs_unpack_rect(record + CTL_RECT);
	box.left = (short)(box.left + (short)iigs_read(record + CTL_TITLE_WIDTH, 2));
	/* The shadow is in the control's rectangle too. */
	box.right = (short)(box.right - pixel_width(managers));
	--box.bottom;
	iigs_pack_rect(record + CTL_BOX, &box);
	return box;
}

static void system_look(Style style)
{
	TextFont(0);
	TextSize(0);
	TextFace(style);
	TextMode(srcOr);
}

static void widest_item(struct iigs_managers *managers, const struct iigs_menu *menu, short *width, short *height)
{
	CGrafPtr old, port = CreateNewPort();
	FontInfo font;
	uint8_t name[256];
	*width = *height = 0;
	if (!port)
		return;
	GetPort(&old);
	SetPort(port);
	system_look(normal);
	GetFontInfo(&font);
	*height = (short)(font.ascent + font.descent);
	for (unsigned i = 0; i < menu->count; ++i) {
		iigs_menu_string(managers, &menu->items[i].name, name);
		TextFace((StyleParameter)(menu->items[i].style & 0x1f));
		short wide = StringWidth(name);
		*width = wide > *width ? wide : *width;
	}
	SetPort(old);
	DisposePort(port);
}

/* What the manual has the Menu Manager work out: the width of the title, the lower right corner, and with a title at the right side of its
 * room a rectangle without the room that is left over.
 */
static void lay_out(struct iigs_managers *managers, const struct iigs_control *control, struct iigs_menu *menu)
{
	uint8_t *record = iigs_control_record(managers, control);
	const uint8_t flag = record[CTL_FLAG];
	Rect rect = iigs_unpack_rect(record + CTL_RECT);
	const bool own_size = !rect.right && !rect.bottom;
	short title = menu ? iigs_menu_title_width(managers, menu) : 0, room = (short)iigs_read(record + CTL_TITLE_WIDTH, 2), width = 0, height = 0;
	if (!room && !(flag & NO_TITLE))
		room = title;
	if (flag & TITLE_RIGHT && !(flag & NO_TITLE) && room > title) {
		rect.left = (short)(rect.left + room - title);
		room = title;
	}
	if (own_size) {
		if (menu)
			widest_item(managers, menu, &width, &height);
		/* GUESS: a pixel above and below the text, and the frame and its shadow */
		rect.right = (short)(rect.left + room + width + 2 * margin(managers) + 3 * pixel_width(managers));
		rect.bottom = (short)(rect.top + (height < 8 ? 8 : height) + 5);
	}
	iigs_pack_rect(record + CTL_RECT, &rect);
	iigs_write(record + CTL_TITLE_WIDTH, 2, (uint16_t)room);
	iigs_pop_up_place(managers, control);
}

uint16_t iigs_pop_up_make(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control)
{
	const uint8_t *record = iigs_control_record(managers, control);
	const unsigned more = iigs_control_more(control, record);
	/* GUESS: before MenuStartUp there is no menu to be had, and the box stays empty. */
	uint16_t error = managers->menus.started ? iigs_menu_of_control_new(call, managers, control->handle, more & 3, more & MENU_IS_TEXT,
		(uint32_t)iigs_read(record + CTL_MENU, 4)) : 0;
	/* The program can have disposed of the control while a resource was loaded. */
	if (!error && iigs_control_record(managers, control))
		lay_out(managers, control, iigs_menu_of_control(managers, control->handle));
	return error;
}

static void draw_string_in(const uint8_t *string, Rect rect, short left, bool gray)
{
	FontInfo font;
	RgnHandle clip = NewRgn(), small = NewRgn();
	GetFontInfo(&font);
	GetClip(clip);
	RectRgn(small, &rect);
	SectRgn(clip, small, small);
	SetClip(small);
	MoveTo(left, (short)((rect.top + rect.bottom + font.ascent - font.descent) / 2));
	DrawString(string);
	if (gray)
		iigs_control_dim(&rect);
	SetClip(clip);
	DisposeRgn(clip);
	DisposeRgn(small);
}

void iigs_pop_up_draw(struct iigs_managers *managers, const struct iigs_control *control, const struct iigs_window_place *place)
{
	Rect box = iigs_control_to_host(place, iigs_pop_up_place(managers, control));
	const uint8_t *record = iigs_control_record(managers, control);
	struct iigs_menu *menu = iigs_menu_of_control(managers, control->handle);
	const struct iigs_menu_item *item = chosen(menu, record);
	const uint8_t flag = record[CTL_FLAG], light = record[CTL_HILITE];
	const short across = pixel_width(managers);
	Rect rect = iigs_control_to_host(place, iigs_unpack_rect(record + CTL_RECT));
	uint8_t string[256];
	PenNormal();
	EraseRect(&rect);
	if (menu && !(flag & NO_TITLE)) {
		Rect title = {rect.top, rect.left, box.bottom, box.left};
		iigs_menu_title(managers, menu, string);
		system_look(normal);
		draw_string_in(string, title, title.left, light == CTL_INACTIVE);
		if (light && light != CTL_INACTIVE && !(flag & NO_TITLE_LIGHT))
			InvertRect(&title);
	}
	PenSize(across, 1);
	FrameRect(&box);
	MoveTo((short)(box.left + across), box.bottom);
	LineTo(box.right, box.bottom);
	LineTo(box.right, (short)(box.top + 1));
	PenNormal();
	/* GUESS: the flag that keeps the result out of the box does so for the initial value too. */
	if (item && !(flag & NO_RESULT)) {
		Rect inside = box;
		InsetRect(&inside, across, 1);
		iigs_menu_string(managers, &item->name, string);
		system_look((Style)(item->style & 0x1f));
		short left = (short)(flag & RESULT_RIGHT ? inside.right - margin(managers) - StringWidth(string) : inside.left + margin(managers));
		draw_string_in(string, inside, left, light == CTL_INACTIVE);
		TextFace(normal);
	}
}

static bool light_title(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, bool light)
{
	uint8_t *record = iigs_control_record(managers, control);
	if (!record)
		return false;
	record[CTL_HILITE] = light ? PART_POP_UP : 0;
	return iigs_control_draw(call, managers, control, 0);
}

uint16_t iigs_pop_up_track(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control,
	const struct iigs_window_place *place, Point click)
{
	struct iigs_menu *menu = iigs_menu_of_control(managers, control->handle);
	if (!menu)
		return 0;
	const Rect box = iigs_pop_up_place(managers, control);
	const Point corner = {.v = (short)(box.top - place->local.v), .h = (short)(box.left - place->local.h)};
	if (!light_title(call, managers, control, true))
		return 0;
	iigs_event_before_tracking(managers, click);
	const uint16_t item = iigs_menu_pop_up(managers, menu, corner,
		(uint16_t)iigs_read(iigs_control_record(managers, control) + CTL_VALUE, 2));
	if (!light_title(call, managers, control, false) || !item || !iigs_control_set_value(call, managers, control, item))
		return 0;
	return PART_POP_UP;
}

bool iigs_pop_up_key(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, const struct iigs_event *event)
{
	struct iigs_menu *menu = iigs_menu_of_control(managers, control->handle);
	const struct iigs_menu_item *item = menu ? iigs_menu_item_of_key(managers, menu, event) : NULL;
	if (!item)
		return false;
	iigs_control_set_value(call, managers, control, item->id);
	return true;
}
