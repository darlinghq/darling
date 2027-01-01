// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Dialog Manager ($15; Toolbox Reference 1, chapter 6, and 3, chapter 30). A dialog is a window of the Window Manager, and each of its
// items is a control of the Control Manager. What is here is the list of the items, the line that gets the keys, the default button, the
// alerts and the loop of ModalDialog.
#include "iigs_dialogs.h"
#include "iigs_tools_internal.h"

#include <stdlib.h>
#include <string.h>

enum { BAD_TYPE = 0x150a, ITEM_FAILED = 0x150b, NO_ITEM = 0x150c, NOT_MODAL = 0x150d };
enum { GET_VIEW = 1, GET_TOTAL, GET_VALUE, LINE_UP, LINE_DOWN, PAGE_UP, PAGE_DOWN, TO_THUMB }; /* table 6-4 */
enum { ITEM_TEMPLATE_SIZE = 0x18, HEAD_SIZE = 14 /* of the templates of dialogs and alerts, before the items */ };
enum { STAGE_DRAWN = 0x80, STAGE_CANCEL = 0x40, STAGE_SOUND = 3 };
enum { PART_USER_ITEM = 12, PART_LONG_TEXT, PART_ICON, PART_LONG_TEXT2 }; /* table 6-6 */
enum { LONGEST_TEXT = 32767 };
enum { MOST_ITEMS = 256 }; /* A list that is longer has no end. */

struct item {
	struct item *next;
	uint32_t handle; /* of the control */
	uint16_t id, type;
};

static unsigned function(const struct iigs_invocation *call)
{
	return call->report->number >> 8;
}

static bool can_go_on(const struct iigs_invocation *call)
{
	return call->dispatch->result.stop == IIGS_DISPATCH_NONE;
}

struct iigs_dialog *iigs_dialog_at(struct iigs_managers *managers, uint32_t window)
{
	struct iigs_dialog *dialog = managers->dialogs.list;
	while (dialog && dialog->window != window)
		dialog = dialog->next;
	return dialog;
}

static struct item *item_of(const struct iigs_dialog *dialog, uint16_t id)
{
	struct item *item = dialog ? dialog->items : NULL;
	while (item && item->id != id)
		item = item->next;
	return item;
}

static struct item *item_with(const struct iigs_dialog *dialog, uint32_t handle)
{
	struct item *item = dialog ? dialog->items : NULL;
	while (item && item->handle != handle)
		item = item->next;
	return item;
}

static unsigned kind_of(const struct item *item)
{
	return item->type & ~(unsigned)IIGS_ITEM_DISABLED;
}

static uint8_t *record_of(struct iigs_managers *managers, const struct item *item)
{
	return item ? iigs_control_record(managers, iigs_control_at(managers, item->handle)) : NULL;
}

static bool is_visible(struct iigs_managers *managers, const struct item *item)
{
	const uint8_t *record = record_of(managers, item);
	return record && iigs_control_visible(record);
}

static void pascal_string(struct iigs_managers *managers, uint32_t address, uint8_t string[256])
{
	string[0] = 0;
	address &= 0xffffff;
	if (address && iigs_guest_range(managers->memory, address, 1, false) &&
		iigs_guest_range(managers->memory, address, managers->memory->ram[address] + 1u, false))
		memcpy(string, managers->memory->ram + address, managers->memory->ram[address] + 1u);
}

/* A routine of the program, with the dialog's port as the current one. Its result is the word above its parameters. */
static bool run(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t window, uint32_t routine, const uint8_t *stack,
	unsigned size, uint16_t *result)
{
	uint32_t port = managers->qd->port, space = (uint16_t)(call->cpu->s - 1u);
	uint8_t left[2];
	managers->qd->port = window;
	bool go_on = iigs_guest_run(call, routine, stack, size);
	iigs_port_again(managers, port);
	if (result)
		*result = go_on && iigs_guest_read(managers->memory, space, left, 2) ? (uint16_t)iigs_read(left, 2) : 0;
	iigs_managers_enter(call);
	return go_on;
}

#pragma mark A smaller clip for a while

struct clip {
	uint32_t window, handle;
	RgnHandle old;
};

static void clip_to(struct iigs_managers *managers, uint32_t window, RgnHandle area, struct clip *clip)
{
	uint8_t handle[4] = {0};
	RgnHandle both = NewRgn();
	iigs_guest_read(managers->memory, window + PORT_CLIP, handle, 4);
	*clip = (struct clip){.window = window, .handle = (uint32_t)iigs_read(handle, 4), .old = NewRgn()};
	iigs_get_region(managers->qd, clip->handle, clip->old);
	SectRgn(clip->old, area, both);
	iigs_put_region(managers->qd, clip->handle, both);
	DisposeRgn(both);
}

static void clip_again(struct iigs_managers *managers, struct clip *clip)
{
	if (iigs_window_at(managers, clip->window))
		iigs_put_region(managers->qd, clip->handle, clip->old);
	DisposeRgn(clip->old);
}

#pragma mark What the items draw and do

/* The text of an item with the strings of ParamText in place of ^0 to ^3. The caller frees it. */
static uint8_t *text_of(struct iigs_managers *managers, const struct item *item, uint32_t *length)
{
	const uint8_t *record = record_of(managers, item);
	uint32_t address = (uint32_t)iigs_read(record + CTL_DATA, 4) & 0xffffff, size = (uint32_t)iigs_read(record + CTL_VALUE, 2), marks = 0;
	uint8_t string[256];
	const uint8_t *text = string + 1;
	*length = 0;
	if (kind_of(item) == IIGS_ITEM_TEXT) {
		pascal_string(managers, address, string);
		size = string[0];
	} else {
		if (size > LONGEST_TEXT || !address || !iigs_guest_range(managers->memory, address, size, false))
			return NULL;
		text = managers->memory->ram + address;
	}
	for (uint32_t i = 0; i < size; ++i)
		marks += text[i] == '^';
	uint8_t *result = malloc(size + 255 * marks + 1);
	for (uint32_t i = 0; result && i < size; ++i) {
		unsigned number = text[i] == '^' && i + 1 < size ? text[i + 1] - (unsigned)'0' : 4;
		if (number < 4) {
			memcpy(result + *length, managers->dialogs.texts[number] + 1, managers->dialogs.texts[number][0]);
			*length += managers->dialogs.texts[number][0];
			++i;
		} else {
			result[(*length)++] = text[i];
		}
	}
	return result;
}

static bool draw_text(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control)
{
	const struct item *item = item_with(iigs_dialog_at(managers, control->window), control->handle);
	struct iigs_look before;
	uint32_t length, port = managers->qd->port;
	const Rect rect = iigs_unpack_rect(iigs_control_record(managers, control) + CTL_RECT);
	uint8_t *text = item ? text_of(managers, item, &length) : NULL;
	if (text && iigs_look_plain(managers, control, &before)) {
		managers->qd->port = control->window;
		iigs_text_box(call, managers, text, length, &rect, 0, kind_of(item) == IIGS_ITEM_LONG_TEXT2);
		iigs_port_again(managers, port);
		iigs_look_again(managers, control->window, &before);
		iigs_managers_enter(call);
	}
	free(text);
	return can_go_on(call);
}

/* The item's procedure draws, and nothing outside of the item's rectangle. */
static bool draw_user_item(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control)
{
	const struct item *item = item_with(iigs_dialog_at(managers, control->window), control->handle);
	const uint8_t *record = iigs_control_record(managers, control);
	uint32_t routine = (uint32_t)iigs_read(record + CTL_DATA, 4) & 0xffffff;
	const Rect rect = iigs_unpack_rect(record + CTL_RECT);
	struct clip clip;
	uint8_t stack[6];
	if (!item || !routine)
		return true;
	iigs_write(stack, 2, item->id);
	iigs_write(stack + 2, 4, control->window);
	RgnHandle area = NewRgn();
	RectRgn(area, &rect);
	clip_to(managers, control->window, area, &clip);
	DisposeRgn(area);
	bool go_on = run(call, managers, control->window, routine, stack, sizeof(stack), NULL);
	clip_again(managers, &clip);
	return go_on;
}

/* The action procedure of a scroll bar answers a command. */
static bool ask_bar(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t window, uint32_t routine, uint16_t command,
	uint16_t id, uint16_t *answer)
{
	uint8_t stack[10] = {0};
	iigs_write(stack, 2, id);
	iigs_write(stack + 2, 4, window);
	iigs_write(stack + 6, 2, command);
	return run(call, managers, window, routine, stack, sizeof(stack), answer);
}

static bool scroll(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, uint16_t part)
{
	const struct item *item = item_with(iigs_dialog_at(managers, control->window), control->handle);
	const uint8_t *record = iigs_control_record(managers, control);
	uint32_t routine = record ? (uint32_t)iigs_read(record + CTL_ACTION, 4) : 0;
	uint16_t value;
	if (!item || !routine || (part != PART_THUMB && (part < PART_UP || part > PART_PAGE_DOWN)))
		return true;
	return ask_bar(call, managers, control->window, routine, part == PART_THUMB ? TO_THUMB : (uint16_t)(part - PART_UP + LINE_UP), item->id,
		&value) && iigs_control_set_value(call, managers, control, value);
}

/* The frame of a line is outside of its rectangle. GUESS: 3 pixels, as on the Macintosh; the manual has no number. */
static const struct iigs_control_hooks static_text = {.draw = draw_text, .part = PART_TEXT},
	long_text = {.draw = draw_text, .part = PART_LONG_TEXT}, long_text2 = {.draw = draw_text, .part = PART_LONG_TEXT2},
	user_item = {.draw = draw_user_item, .part = PART_USER_ITEM}, edit_line = {.margin = 3}, scroll_bar = {.act = scroll};

#pragma mark The line that gets the keys

/* NULL when there is none, or it is hidden */
static struct iigs_control *current_line(struct iigs_managers *managers, const struct iigs_dialog *dialog)
{
	const struct item *item = dialog && dialog->line ? item_of(dialog, dialog->line) : NULL;
	return is_visible(managers, item) ? iigs_control_at(managers, item->handle) : NULL;
}

static void edit(struct iigs_managers *managers, const struct iigs_dialog *dialog, enum iigs_line_action action, const struct iigs_event *event)
{
	const struct iigs_control *control = current_line(managers, dialog);
	if (control)
		iigs_control_edit(managers, control, action, event);
}

/* id can be 0. The line is active when its dialog is. */
static void go_to_line(struct iigs_managers *managers, struct iigs_dialog *dialog, uint16_t id)
{
	if (dialog->line == id)
		return;
	edit(managers, dialog, IIGS_LINE_DEACTIVATE, NULL);
	dialog->line = id;
	if (iigs_front_window(managers) == dialog->window)
		edit(managers, dialog, IIGS_LINE_ACTIVATE, NULL);
}

/* The next line that is not hidden, after the last item the first again */
static void next_line(struct iigs_managers *managers, struct iigs_dialog *dialog)
{
	struct item *start = item_of(dialog, dialog->line), *item = start;
	do {
		item = item && item->next ? item->next : dialog->items;
		if (item && kind_of(item) == IIGS_ITEM_LINE && is_visible(managers, item)) {
			go_to_line(managers, dialog, item->id);
			edit(managers, dialog, IIGS_LINE_SELECT_ALL, NULL);
			return;
		}
	} while (item != start && (start || (item && item->next)));
}

#pragma mark Items come and go

static uint16_t user_control2(struct iigs_managers *managers, struct iigs_control_spec *spec, uint32_t address)
{
	/* GUESS: the manual says only that there is a "parameter block". Its fields are those that NewControl has and the template has not: the
	 * definition procedure, the title, and the second and the first additional parameter.
	 */
	uint8_t block[12];
	if (!iigs_guest_read(managers->memory, address & 0xffffff, block, sizeof(block)))
		return ITEM_FAILED;
	spec->proc = (uint32_t)iigs_read(block, 4);
	spec->title = (uint32_t)iigs_read(block + 4, 4);
	spec->data = (uint16_t)iigs_read(block + 8, 2);
	spec->view = (uint16_t)iigs_read(block + 10, 2);
	return 0;
}

static uint16_t describe(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t window, const struct iigs_item_template *from,
	struct iigs_control_spec *spec)
{
	*spec = (struct iigs_control_spec){.window = window, .rect = from->rect, .title = from->description, .flag = from->flag & 0xff,
		.value = from->value, .color = from->color};
	switch (from->type & ~IIGS_ITEM_DISABLED) {
	case IIGS_ITEM_BUTTON: return 0;
	case IIGS_ITEM_CHECK_BOX: spec->proc = 0x02000000; return 0;
	case IIGS_ITEM_RADIO: spec->proc = 0x04000000; return 0;
	case IIGS_ITEM_BAR: {
		static const uint16_t commands[] = {GET_VIEW, GET_TOTAL, GET_VALUE};
		uint16_t *const answers[] = {&spec->view, &spec->data, &spec->value};
		spec->proc = 0x06000000;
		spec->hooks = &scroll_bar;
		spec->kind = IIGS_CONTROL_BAR;
		for (unsigned i = 0; from->description && i < 3; ++i)
			if (!ask_bar(call, managers, window, from->description, commands[i], from->id, answers[i]))
				return ITEM_FAILED;
		return 0;
	}
	case IIGS_ITEM_CONTROL: spec->proc = from->description; spec->title = 0; return 0;
	case IIGS_ITEM_CONTROL2: return user_control2(managers, spec, from->description);
	case IIGS_ITEM_TEXT: spec->hooks = &static_text; break;
	case IIGS_ITEM_LONG_TEXT: spec->hooks = &long_text; break;
	case IIGS_ITEM_LONG_TEXT2: spec->hooks = &long_text2; break;
	case IIGS_ITEM_USER: spec->hooks = &user_item; break;
	case IIGS_ITEM_LINE:
		spec->hooks = &edit_line;
		spec->kind = IIGS_CONTROL_LINE;
		spec->view = from->value > 255 ? 255 : from->value;
		return 0;
	/* Icons and pictures are in the tables of volume 1, but volume 3 says on pages 30-2 and F-7 that the Dialog Manager does not have them. */
	default: return BAD_TYPE;
	}
	spec->kind = IIGS_CONTROL_ITEM;
	return 0;
}

uint16_t iigs_dialog_add(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t window, const struct iigs_item_template *from)
{
	struct iigs_control_spec spec;
	uint32_t handle;
	uint8_t text[256], *record;
	/* GUESS: an item with the ID 0, which "is invalid", is not made. */
	if (!iigs_dialog_at(managers, window) || !from->id)
		return ITEM_FAILED;
	uint16_t error = describe(call, managers, window, from, &spec);
	if (error)
		return error;
	if (iigs_control_new(call, managers, &spec, &handle) || !handle)
		return ITEM_FAILED;
	struct iigs_dialog *dialog = iigs_dialog_at(managers, window);
	struct item *item = dialog ? calloc(1, sizeof(*item)) : NULL;
	struct iigs_control *control = iigs_control_at(managers, handle);
	if (!item || !(record = iigs_control_record(managers, control))) {
		free(item);
		if (control)
			iigs_control_dispose(call, managers, control);
		return ITEM_FAILED;
	}
	*item = (struct item){.handle = handle, .id = from->id, .type = from->type};
	struct item **link = &dialog->items;
	while (*link)
		link = &(*link)->next;
	*link = item;
	switch (kind_of(item)) {
	case IIGS_ITEM_BUTTON:
		if (item->id == dialog->default_id)
			iigs_control_bold(call, managers, control, true);
		break;
	case IIGS_ITEM_BAR: iigs_write(record + CTL_ACTION, 4, from->description); break;
	case IIGS_ITEM_LINE:
		pascal_string(managers, from->description, text);
		iigs_line_set_text(managers, control->line, text + 1, text[0]);
		if (!item_of(dialog, dialog->line)) {
			go_to_line(managers, dialog, item->id);
			edit(managers, dialog, IIGS_LINE_SELECT_ALL, NULL);
		}
		break;
	}
	return 0;
}

static uint16_t add_template(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t window, uint32_t address)
{
	uint8_t bytes[ITEM_TEMPLATE_SIZE];
	if (!iigs_guest_read(managers->memory, address & 0xffffff, bytes, sizeof(bytes)))
		return iigs_bad_pointer(call);
	const struct iigs_item_template from = {.id = (uint16_t)iigs_read(bytes, 2), .rect = iigs_unpack_rect(bytes + 2),
		.type = (uint16_t)iigs_read(bytes + 0x0a, 2), .description = (uint32_t)iigs_read(bytes + 0x0c, 4),
		.value = (uint16_t)iigs_read(bytes + 0x10, 2), .flag = (uint16_t)iigs_read(bytes + 0x12, 2),
		.color = (uint32_t)iigs_read(bytes + 0x14, 4)};
	return iigs_dialog_add(call, managers, window, &from);
}

/* The pointers to templates after the head of the one for a dialog, up to NIL. GUESS: an item that cannot be made is left out and the dialog
 * has the others; the call gives the first error.
 */
static uint16_t add_templates(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t window, uint32_t list)
{
	uint16_t first = 0;
	for (unsigned i = 0; i < MOST_ITEMS && can_go_on(call); ++i) {
		uint8_t pointer[4];
		if (!iigs_guest_read(managers->memory, list + 4 * i, pointer, 4))
			return iigs_bad_pointer(call);
		if (!iigs_read(pointer, 4))
			break;
		uint16_t error = add_template(call, managers, window, (uint32_t)iigs_read(pointer, 4));
		first = first ? first : error;
	}
	return first;
}

static uint16_t new_item(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_windows_enter(call);
	const uint32_t *arguments = call->arguments;
	if (function(call) == 0x33)
		return add_template(call, managers, arguments[0], arguments[1]);
	struct iigs_item_template from = {.id = (uint16_t)arguments[1], .type = (uint16_t)arguments[3], .description = arguments[4],
		.value = (uint16_t)arguments[5], .flag = (uint16_t)arguments[6], .color = arguments[7]};
	if (!iigs_get_rect(managers->memory, arguments[2], &from.rect))
		return iigs_bad_pointer(call);
	return iigs_dialog_add(call, managers, arguments[0], &from);
}

static void remove_item(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_dialog *dialog, struct item *item)
{
	struct item **link = &dialog->items;
	struct iigs_control *control = iigs_control_at(managers, item->handle);
	const uint32_t window = dialog->window;
	while (*link != item)
		link = &(*link)->next;
	*link = item->next;
	if (control && iigs_control_show(call, managers, control, false))
		iigs_control_dispose(call, managers, control);
	dialog = iigs_dialog_at(managers, window);
	/* GUESS: the line after it gets the keys. */
	if (dialog && dialog->line == item->id) {
		dialog->line = 0;
		next_line(managers, dialog);
	}
	free(item);
}

#pragma mark Dialogs

void iigs_dialog_gone(struct iigs_managers *managers, uint32_t window)
{
	struct iigs_dialog **link = &managers->dialogs.list, *dialog;
	while ((dialog = *link) && dialog->window != window)
		link = &dialog->next;
	if (!dialog)
		return;
	*link = dialog->next;
	while (dialog->items) {
		struct item *next = dialog->items->next;
		free(dialog->items);
		dialog->items = next;
	}
	free(dialog);
}

uint16_t iigs_dialog_close(struct iigs_invocation *call, uint32_t window)
{
	const struct iigs_tool_argument arguments[] = {{4, window}};
	uint32_t ignored;
	uint16_t error = 0;
	iigs_tool_run(call, 0x0b0e, arguments, 1, 0, &ignored, &error); /* CloseWindow */
	return error;
}

static uint16_t make(struct iigs_invocation *call, struct iigs_managers *managers, uint8_t list[LIST_SIZE], bool modal, uint32_t *window)
{
	struct iigs_dialog *dialog = calloc(1, sizeof(*dialog));
	uint8_t font[4];
	*window = 0;
	if (!dialog)
		return IIGS_MM_MEMORY;
	iigs_write(list, 2, LIST_SIZE);
	uint16_t error = iigs_window_new(call, managers, list, window);
	if (error) {
		free(dialog);
		return error;
	}
	*dialog = (struct iigs_dialog){.next = managers->dialogs.list, .window = *window, .modal = modal, .default_id = 1, .icon = -1};
	managers->dialogs.list = dialog;
	iigs_write(font, 4, managers->dialogs.font);
	if (managers->dialogs.font)
		iigs_guest_write(managers->memory, *window + PORT_FONT, font, 4);
	return 0;
}

uint16_t iigs_dialog_new(struct iigs_invocation *call, struct iigs_managers *managers, const Rect *rect, bool visible, uint32_t refcon,
	uint32_t *window)
{
	uint8_t list[LIST_SIZE] = {0};
	iigs_write(list + LIST_FRAME, 2, ALERT | (visible ? VISIBLE : 0u));
	iigs_write(list + LIST_REFCON, 4, refcon);
	iigs_pack_rect(list + LIST_POSITION, rect);
	iigs_write(list + LIST_PLANE, 4, 0xffffffff); /* in front of the others */
	return make(call, managers, list, true, window);
}

static uint16_t new_dialog(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_windows_enter(call);
	const uint32_t *arguments = call->arguments;
	uint8_t head[HEAD_SIZE], list[LIST_SIZE] = {0};
	uint32_t window;
	uint16_t error;
	Rect rect, zoomed = {0, 0, 0, 0};
	if (function(call) == 0x32) { /* GetNewModalDialog */
		if (!iigs_guest_read(managers->memory, arguments[0], head, sizeof(head)))
			return iigs_bad_pointer(call);
		rect = iigs_unpack_rect(head);
		error = iigs_dialog_new(call, managers, &rect, iigs_read(head + 8, 2) != 0, (uint32_t)iigs_read(head + 10, 4), &window);
		call->value = window;
		return error ? error : add_templates(call, managers, window, arguments[0] + HEAD_SIZE);
	}
	if (!iigs_get_rect(managers->memory, arguments[0], &rect))
		return iigs_bad_pointer(call);
	if (function(call) == 0x0a) {
		error = iigs_dialog_new(call, managers, &rect, arguments[1] != 0, arguments[2], &window);
	} else {
		if (arguments[5] && !iigs_get_rect(managers->memory, arguments[5], &zoomed))
			return iigs_bad_pointer(call);
		iigs_write(list + LIST_FRAME, 2, arguments[3]);
		iigs_write(list + LIST_TITLE, 4, arguments[1]);
		iigs_write(list + LIST_REFCON, 4, arguments[4]);
		iigs_pack_rect(list + LIST_ZOOM, &zoomed);
		iigs_pack_rect(list + LIST_POSITION, &rect);
		iigs_write(list + LIST_PLANE, 4, arguments[2]);
		error = make(call, managers, list, false, &window);
	}
	call->value = window;
	return error;
}

/* The stop, note and caution icons are those of Darling's alerts. GUESS: their place and size; in 640 mode, whose pixels are half as wide,
 * they are twice as many pixels wide.
 */
static void draw_icon(struct iigs_managers *managers, const struct iigs_dialog *dialog)
{
	struct iigs_window_place place;
	CGrafPtr old;
	GDHandle device;
	if (dialog->icon < 0 || !iigs_window_place(managers, dialog->window, &place) || !place.shown)
		return;
	Handle icon = GetIcon(dialog->icon);
	Rect rect = {8, 8, 40, managers->qd->master_scb & IIGS_SCB_640 ? 72 : 40};
	if (!icon)
		return;
	OffsetRect(&rect, (short)(place.content.left - place.whole.left), (short)(place.content.top - place.whole.top));
	GetGWorld(&old, &device);
	SetPortWindowPort(place.window);
	PlotIcon(&rect, icon);
	QDFlushPortBuffer(GetWindowPort(place.window), NULL);
	SetGWorld(old, device);
}

static bool draw(struct iigs_invocation *call, struct iigs_managers *managers, const struct iigs_dialog *dialog)
{
	const Point place = {8, managers->qd->master_scb & IIGS_SCB_640 ? 16 : 8};
	draw_icon(managers, dialog);
	if (dialog->picture.image) {
		const uint32_t port = managers->qd->port;
		managers->qd->port = dialog->window;
		iigs_pixels_to_port(call, managers->qd, &dialog->picture, &dialog->picture.bounds, place, 0 /* modeCopy */, 0);
		iigs_port_again(managers, port);
		iigs_managers_enter(call);
	}
	return iigs_controls_draw(call, managers, dialog->window);
}

/* Number 0 is silence, and the standard procedure beeps as often as the number says. */
static bool sound(struct iigs_invocation *call, struct iigs_managers *managers, uint16_t number)
{
	uint8_t stack[2];
	iigs_write(stack, 2, number);
	if (managers->dialogs.sound)
		return run(call, managers, managers->qd->port, managers->dialogs.sound & 0xffffff, stack, 2, NULL);
	while (number-- > 0) {
		SysBeep(30);
		if (number)
			Delay(15, NULL); /* so that each is heard */
	}
	return true;
}

static uint16_t life(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_windows_enter(call);
	switch (function(call)) {
	case 0x02:
		if (managers->dialogs.started)
			break;
		memset(&managers->dialogs, 0, sizeof(managers->dialogs));
		managers->dialogs.started = true;
		break;
	case 0x03:
	case 0x05:
		while (managers->dialogs.list && can_go_on(call)) {
			uint32_t window = managers->dialogs.list->window;
			iigs_dialog_close(call, window);
			iigs_dialog_gone(managers, window);
		}
		managers->dialogs.started = false;
		break;
	case 0x06: call->value = managers->dialogs.started ? 0xffff : 0; break;
	case 0x09: managers->dialogs.sound = call->arguments[0]; break;
	case 0x1b:
		/* GUESS: the strings are copied, so that the program can use their memory again. */
		for (unsigned i = 0; i < 4; ++i)
			if (call->arguments[i])
				pascal_string(managers, call->arguments[i], managers->dialogs.texts[i]);
		break;
	case 0x1c: managers->dialogs.font = call->arguments[0]; break;
	case 0x34: call->value = managers->dialogs.stage; break;
	case 0x35:
		managers->dialogs.stage = 0;
		managers->dialogs.any_alert = false;
		break;
	}
	return 0;
}

#pragma mark Events

static uint16_t part_of(const struct item *item)
{
	static const uint16_t parts[] = {[IIGS_ITEM_BUTTON] = PART_BUTTON, PART_CHECK, PART_RADIO, 0, 0, PART_TEXT, PART_LONG_TEXT, PART_LINE,
		[IIGS_ITEM_USER] = PART_USER_ITEM, [IIGS_ITEM_LONG_TEXT2] = PART_LONG_TEXT2};
	return item && kind_of(item) < sizeof(parts) / sizeof(*parts) ? parts[kind_of(item)] : 0;
}

/* The first item whose rectangle has the place on the screen. GUESS: hidden items are not there. */
static struct item *item_under(struct iigs_managers *managers, const struct iigs_dialog *dialog, Point where)
{
	struct iigs_window_place place;
	if (!iigs_window_place(managers, dialog->window, &place) || !PtInRect(where, &place.content))
		return NULL;
	where.h = (short)(where.h + place.local.h);
	where.v = (short)(where.v + place.local.v);
	for (struct item *item = dialog->items; item; item = item->next) {
		const uint8_t *record = record_of(managers, item);
		if (!record || !iigs_control_visible(record))
			continue;
		const Rect rect = iigs_unpack_rect(record + CTL_RECT);
		if (PtInRect(where, &rect))
			return item;
	}
	return NULL;
}

static bool update(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t window)
{
	const struct iigs_tool_argument arguments[] = {{4, window}};
	uint32_t ignored;
	uint16_t error;
	if (!iigs_tool_run(call, 0x1e0e, arguments, 1, 0, &ignored, &error)) /* BeginUpdate */
		return false;
	const struct iigs_dialog *dialog = iigs_dialog_at(managers, window);
	return (!dialog || draw(call, managers, dialog)) && iigs_tool_run(call, 0x1f0e, arguments, 1, 0, &ignored, &error); /* EndUpdate */
}

static uint16_t click(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_dialog *dialog, const struct iigs_event *event,
	uint16_t *part)
{
	const struct item *item = item_under(managers, dialog, event->where);
	if (!item)
		return 0;
	const uint32_t window = dialog->window, handle = item->handle;
	const uint16_t id = item->type & IIGS_ITEM_DISABLED ? 0 : item->id;
	*part = part_of(item);
	switch (kind_of(item)) {
	case IIGS_ITEM_LINE:
		go_to_line(managers, dialog, item->id);
		edit(managers, dialog, IIGS_LINE_CLICK, event);
		return id;
	case IIGS_ITEM_TEXT:
	case IIGS_ITEM_LONG_TEXT:
	case IIGS_ITEM_LONG_TEXT2:
	case IIGS_ITEM_USER: return id;
	}
	*part = iigs_control_track(call, managers, handle, event->where, 0xffffffff, event->modifiers);
	if (*part == PART_THUMB && iigs_dialog_at(managers, window)) {
		struct iigs_control *control = iigs_control_at(managers, handle);
		if (control && control->kind == IIGS_CONTROL_BAR)
			scroll(call, managers, control, PART_THUMB);
	}
	return *part && can_go_on(call) ? id : 0;
}

/* The item that the event is about when the program is to hear of it, or 0 */
static uint16_t handle_event(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_dialog *dialog,
	const struct iigs_event *event, uint16_t *part)
{
	*part = 0;
	switch (event->what) {
	case updateEvt:
		if (event->message != dialog->window)
			break;
		update(call, managers, dialog->window);
		return 0;
	case activateEvt:
		if (event->message == dialog->window)
			edit(managers, dialog, event->modifiers & activeFlag ? IIGS_LINE_ACTIVATE : IIGS_LINE_DEACTIVATE, NULL);
		return 0;
	case keyDown:
	case autoKey: {
		const uint8_t key = (uint8_t)event->message;
		if (event->modifiers & cmdKey || !current_line(managers, dialog))
			return 0;
		if (key == '\t')
			next_line(managers, dialog);
		else if (key != '\r' && key != 0x1b) /* GUESS: a line has no use for Return and Escape. */
			edit(managers, dialog, IIGS_LINE_KEY, event);
		/* GUESS: a Tab is for the line that it goes to. */
		const struct item *item = item_of(dialog, dialog->line);
		*part = PART_LINE;
		return item->type & IIGS_ITEM_DISABLED ? 0 : item->id;
	}
	case mouseDown: return click(call, managers, dialog, event, part);
	}
	edit(managers, dialog, IIGS_LINE_IDLE, NULL);
	return 0;
}

/* The standard filter: Return is a click in the default button, and there are keys for cut, copy and paste. True when the program is to hear
 * of it.
 */
static bool default_filter(struct iigs_invocation *call, struct iigs_managers *managers, const struct iigs_dialog *dialog,
	const struct iigs_event *event, uint16_t *hit)
{
	const uint8_t key = (uint8_t)event->message;
	const struct item *item;
	if (event->what != keyDown)
		return false;
	if (key == '\r') {
		const uint8_t *record = record_of(managers, item = item_of(dialog, dialog->default_id));
		/* GUESS: what the mouse could not press, Return does not either. */
		if (!record || kind_of(item) != IIGS_ITEM_BUTTON || item->type & IIGS_ITEM_DISABLED || !iigs_control_visible(record) ||
			record[CTL_HILITE] == CTL_INACTIVE)
			return false;
		*hit = item->id;
		return iigs_control_flash(call, managers, iigs_control_at(managers, item->handle));
	}
	if (!(event->modifiers & cmdKey) || !current_line(managers, dialog))
		return false;
	switch (key) {
	case 'x':
	case 'X': edit(managers, dialog, IIGS_LINE_CUT, NULL); break;
	case 'c':
	case 'C': edit(managers, dialog, IIGS_LINE_COPY, NULL); break;
	case 'v':
	case 'V': edit(managers, dialog, IIGS_LINE_PASTE, NULL); break;
	default: return false;
	}
	item = item_of(dialog, dialog->line);
	*hit = item->id;
	return !(item->type & IIGS_ITEM_DISABLED);
}

/* The filter of the program gets the address of the event, which it can change, and of the word after it for the item. */
static bool ask_filter(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t window, uint32_t filter, uint32_t room,
	uint16_t *hit, bool *taken)
{
	uint8_t stack[14] = {0}, word[2] = {0, 0};
	uint16_t result;
	iigs_guest_write(managers->memory, room + IIGS_EVENT_SIZE, word, 2);
	iigs_write(stack, 4, room + IIGS_EVENT_SIZE);
	iigs_write(stack + 4, 4, room);
	iigs_write(stack + 8, 4, window);
	if (!run(call, managers, window, filter, stack, sizeof(stack), &result))
		return false;
	iigs_guest_read(managers->memory, room + IIGS_EVENT_SIZE, word, 2);
	*taken = result != 0;
	*hit = (uint16_t)iigs_read(word, 2);
	return true;
}

static bool is_outside(struct iigs_managers *managers, uint32_t window, const struct iigs_event *event)
{
	struct iigs_window_place place;
	return event->what == mouseDown && (!iigs_window_place(managers, window, &place) || !PtInRect(event->where, &place.content));
}

/* True when the program is to hear of the event. */
static bool one_event(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t window, uint32_t filter, uint32_t room,
	uint16_t *hit, uint16_t *part)
{
	const uint32_t routine = filter & 0xffffff;
	struct iigs_dialog *dialog;
	struct iigs_event event;
	uint8_t bytes[IIGS_EVENT_SIZE] = {0};
	bool taken = false;
	iigs_guest_read(managers->memory, room, bytes, sizeof(bytes));
	iigs_event_unpack(bytes, &event);
	if (is_outside(managers, window, &event)) {
		sound(call, managers, 1);
		return false;
	}
	if (routine) {
		if (!ask_filter(call, managers, window, routine, room, hit, &taken))
			return false;
		iigs_guest_read(managers->memory, room, bytes, sizeof(bytes));
		iigs_event_unpack(bytes, &event);
	}
	if (!(dialog = iigs_dialog_at(managers, window)))
		return taken;
	if (!taken && (!routine || filter & 0x80000000))
		taken = default_filter(call, managers, dialog, &event, hit);
	if (taken) {
		*part = part_of(item_of(iigs_dialog_at(managers, window), *hit));
		return true;
	}
	*hit = handle_event(call, managers, dialog, &event, part);
	return *hit != 0;
}

uint16_t iigs_dialog_ask(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t filter, uint16_t *hit, uint16_t *part)
{
	const uint32_t window = iigs_front_window(managers);
	const struct iigs_dialog *dialog = iigs_dialog_at(managers, window);
	uint32_t handle, room, size, got, ignored;
	*hit = *part = 0;
	if (!dialog || !dialog->modal)
		return NOT_MODAL;
	/* A block of its own, because a filter can put another dialog up */
	uint16_t error = iigs_mm_allocate(managers->mm, IIGS_EVENT_SIZE + 2, managers->windows.owner,
		IIGS_MM_LOCKED | IIGS_MM_FIXED | IIGS_MM_NO_CROSS, 0, &handle);
	if (error)
		return error;
	if (!iigs_guest_block(managers->qd, handle, &room, &size)) {
		iigs_mm_dispose(managers->mm, handle);
		return IIGS_MM_MEMORY;
	}
	const struct iigs_tool_argument arguments[] = {{2, 0xffff}, {4, room}};
	while (can_go_on(call) && iigs_dialog_at(managers, window)) {
		if (iigs_tool_present(call->dispatch, 5) && !iigs_tool_run(call, 0x1905, NULL, 0, 0, &ignored, &error)) /* SystemTask */
			break;
		if (!iigs_tool_run(call, 0x0a06, arguments, 2, 2, &got, &error) || error) /* GetNextEvent */
			break;
		/* An update event of another window comes again and again until the program draws that window. */
		if (!got || iigs_read(managers->memory->ram + room, 2) == updateEvt)
			Delay(1, NULL);
		if (one_event(call, managers, window, filter, room, hit, part))
			break;
		*hit = *part = 0;
	}
	iigs_mm_dispose(managers->mm, handle);
	return error;
}

static uint16_t modal_dialog(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_windows_enter(call);
	uint16_t hit, part, error = iigs_dialog_ask(call, managers, call->arguments[0], &hit, &part);
	call->value = function(call) == 0x2c ? (uint32_t)part << 16 | hit : hit;
	return error;
}

/* The dialog that an event is for, or NULL */
static struct iigs_dialog *dialog_for(struct iigs_managers *managers, const struct iigs_event *event)
{
	if (event->what == updateEvt || event->what == activateEvt)
		return iigs_dialog_at(managers, event->message);
	struct iigs_dialog *front = iigs_dialog_at(managers, iigs_front_window(managers));
	return front && !is_outside(managers, front->window, event) ? front : NULL;
}

/* IsDialogEvent, DialogSelect and DefaultFilter */
static uint16_t events(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_windows_enter(call);
	const bool filter = function(call) == 0x36;
	uint8_t bytes[IIGS_EVENT_SIZE];
	struct iigs_event event;
	if (!iigs_guest_read(managers->memory, call->arguments[filter], bytes, sizeof(bytes)))
		return iigs_bad_pointer(call);
	iigs_event_unpack(bytes, &event);
	struct iigs_dialog *dialog = filter ? iigs_dialog_at(managers, call->arguments[0]) : dialog_for(managers, &event);
	if (function(call) == 0x10 || !dialog) {
		call->value = dialog ? 0xffff : 0;
		return 0;
	}
	const uint32_t window = dialog->window;
	uint16_t part, hit = 0;
	bool told = filter ? default_filter(call, managers, dialog, &event, &hit) :
		(hit = handle_event(call, managers, dialog, &event, &part)) != 0;
	if (!told)
		return 0;
	iigs_write(bytes, 4, window);
	iigs_write(bytes + 4, 2, hit);
	if ((!filter && !iigs_guest_write(managers->memory, call->arguments[1], bytes, 4)) ||
		!iigs_guest_write(managers->memory, call->arguments[2], bytes + 4, 2))
		return iigs_bad_pointer(call);
	call->value = 0xffff;
	return 0;
}

static uint16_t alert(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_windows_enter(call);
	uint8_t head[HEAD_SIZE];
	uint32_t window, address = call->arguments[0];
	uint16_t hit = 0, part;
	if (!iigs_guest_read(managers->memory, address, head, sizeof(head)))
		return iigs_bad_pointer(call);
	const Rect rect = iigs_unpack_rect(head);
	const uint16_t id = (uint16_t)iigs_read(head + 8, 2);
	if (!managers->dialogs.any_alert || managers->dialogs.alert != id)
		managers->dialogs.stage = 0;
	else if (managers->dialogs.stage < 3)
		++managers->dialogs.stage;
	managers->dialogs.any_alert = true;
	managers->dialogs.alert = id;
	const uint8_t stage = head[10 + managers->dialogs.stage];
	if (!sound(call, managers, stage & STAGE_SOUND))
		return 0;
	if (!(stage & STAGE_DRAWN)) {
		/* GUESS: -1, as on the Macintosh; the manual does not say what the result is when there is no box. */
		call->value = 0xffff;
		return 0;
	}
	uint16_t error = iigs_dialog_new(call, managers, &rect, true, 0, &window);
	struct iigs_dialog *dialog = iigs_dialog_at(managers, window);
	if (error || !dialog)
		return error;
	dialog->default_id = stage & STAGE_CANCEL ? 2 : 1;
	dialog->icon = function(call) == 0x17 ? -1 : (short)(function(call) - 0x18); /* kStopIcon, kNoteIcon, kCautionIcon */
	add_templates(call, managers, window, address + HEAD_SIZE);
	/* Nothing could end an alert without items. */
	if ((dialog = iigs_dialog_at(managers, window)) && dialog->items)
		error = iigs_dialog_ask(call, managers, call->arguments[1], &hit, &part);
	if (iigs_window_at(managers, window))
		iigs_dialog_close(call, window);
	call->value = hit;
	return error;
}

#pragma mark Calls about one item, and about one dialog

static uint16_t text_call(struct iigs_invocation *call, struct iigs_managers *managers, const struct item *item, uint32_t address)
{
	struct iigs_control *control = iigs_control_at(managers, item->handle);
	uint8_t text[256], *record = record_of(managers, item);
	const bool is_static = kind_of(item) == IIGS_ITEM_TEXT;
	if (!is_static && kind_of(item) != IIGS_ITEM_LINE)
		return BAD_TYPE;
	if (!record)
		return 0;
	if (function(call) == 0x1f) { /* GetIText */
		if (is_static)
			pascal_string(managers, (uint32_t)iigs_read(record + CTL_DATA, 4), text);
		else
			iigs_line_text(managers, control->line, text);
		return iigs_guest_write(managers->memory, address, text, text[0] + 1u) ? 0 : iigs_bad_pointer(call);
	}
	if (is_static) {
		/* GUESS: the string stays in the memory of the program, like that of a template. */
		iigs_write(record + CTL_DATA, 4, address);
	} else {
		pascal_string(managers, address, text);
		iigs_line_set_text(managers, control->line, text + 1, text[0]);
	}
	iigs_control_draw(call, managers, control, 0);
	return 0;
}

/* Parameters: the dialog and the item's ID, before or after another one */
static uint16_t item_call(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_windows_enter(call);
	const unsigned number = function(call);
	const unsigned at = number == 0x27 || number == 0x2f; /* SetDItemType and SetDItemValue have the new word first. */
	struct iigs_dialog *dialog = iigs_dialog_at(managers, call->arguments[at]);
	struct item *item = item_of(dialog, (uint16_t)call->arguments[at + 1]);
	struct iigs_control *control = item ? iigs_control_at(managers, item->handle) : NULL;
	uint8_t *record = record_of(managers, item);
	const uint32_t other = call->report->call->parameter_count > 2 ? call->arguments[at ? 0 : 2] : 0;
	Rect rect;
	if (number == 0x2b) { /* GetNextDItem */
		call->value = item && item->next ? item->next->id : 0;
		return 0;
	}
	if (!record)
		return number == 0x21 ? 0 : NO_ITEM; /* SelectIText has no errors. */
	switch (number) {
	case 0x0e: remove_item(call, managers, dialog, item); break;
	case 0x1e: call->value = item->handle; break;
	case 0x1f:
	case 0x20: return text_call(call, managers, item, other);
	case 0x21:
		if (kind_of(item) != IIGS_ITEM_LINE)
			break;
		go_to_line(managers, dialog, item->id);
		iigs_control_select(managers, control, (uint16_t)other, (uint16_t)call->arguments[3]);
		break;
	case 0x22:
		if (item->id == dialog->line)
			edit(managers, dialog, IIGS_LINE_DEACTIVATE, NULL);
		iigs_control_show(call, managers, control, false);
		break;
	case 0x23:
		iigs_control_show(call, managers, control, true);
		if ((dialog = iigs_dialog_at(managers, call->arguments[0])) && dialog->line == (uint16_t)call->arguments[1] &&
			iigs_front_window(managers) == dialog->window)
			edit(managers, dialog, IIGS_LINE_ACTIVATE, NULL);
		break;
	case 0x26: call->value = item->type; break;
	case 0x27: item->type = (uint16_t)(kind_of(item) | (other & IIGS_ITEM_DISABLED)); break; /* only the state changes (page 30-2) */
	case 0x28:
		rect = iigs_unpack_rect(record + CTL_RECT);
		return iigs_put_rect(managers->memory, other, &rect) ? 0 : iigs_bad_pointer(call);
	case 0x29:
		if (!iigs_get_rect(managers->memory, other, &rect))
			return iigs_bad_pointer(call);
		iigs_pack_rect(record + CTL_RECT, &rect);
		if (control->line)
			iigs_line_place(managers, control->line, &rect);
		break;
	case 0x2e: call->value = (uint32_t)iigs_read(record + CTL_VALUE, 2); break;
	case 0x2f: iigs_control_set_value(call, managers, control, (uint16_t)other); break;
	case 0x39: item->type |= IIGS_ITEM_DISABLED; break;
	case 0x3a: item->type &= (uint16_t)~IIGS_ITEM_DISABLED; break;
	}
	return 0;
}

static void set_default(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_dialog *dialog, uint16_t id)
{
	const uint32_t window = dialog->window;
	uint16_t ids[] = {dialog->default_id, id};
	dialog->default_id = id;
	for (unsigned i = ids[0] == id; i < 2 && (dialog = iigs_dialog_at(managers, window)); ++i) {
		const struct item *item = item_of(dialog, ids[i]);
		struct iigs_control *control = item && kind_of(item) == IIGS_ITEM_BUTTON ? iigs_control_at(managers, item->handle) : NULL;
		if (!control)
			continue;
		iigs_control_bold(call, managers, control, i);
		if (!iigs_control_draw(call, managers, control, 0))
			return;
	}
}

static uint16_t dialog_call(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_windows_enter(call);
	struct iigs_dialog *dialog = iigs_dialog_at(managers, call->arguments[function(call) == 0x38]);
	const struct item *item;
	if (function(call) == 0x0c)
		return iigs_dialog_close(call, call->arguments[0]);
	if (!dialog)
		return 0;
	switch (function(call)) {
	case 0x12: edit(managers, dialog, IIGS_LINE_CUT, NULL); break;
	case 0x13: edit(managers, dialog, IIGS_LINE_COPY, NULL); break;
	case 0x14: edit(managers, dialog, IIGS_LINE_PASTE, NULL); break;
	case 0x15: edit(managers, dialog, IIGS_LINE_DELETE, NULL); break;
	case 0x16: draw(call, managers, dialog); break;
	case 0x24:
		item = item_under(managers, dialog, (Point){.v = (short)call->arguments[1], .h = (short)(call->arguments[1] >> 16)});
		call->value = item ? item->id : 0;
		break;
	case 0x25: {
		/* GUESS: the region has the coordinates of the dialog's port, as its clip has. */
		struct clip clip;
		RgnHandle area = NewRgn();
		if (iigs_get_region(managers->qd, call->arguments[1], area)) {
			clip_to(managers, dialog->window, area, &clip);
			draw(call, managers, dialog);
			clip_again(managers, &clip);
		}
		DisposeRgn(area);
		break;
	}
	case 0x2a: call->value = dialog->items ? dialog->items->id : 0; break;
	case 0x37:
		item = item_of(dialog, dialog->default_id);
		call->value = item && kind_of(item) == IIGS_ITEM_BUTTON ? item->id : 0;
		break;
	case 0x38: set_default(call, managers, dialog, (uint16_t)call->arguments[0]); break;
	}
	return 0;
}

static const iigs_handler handlers[] = {
	[0x01] = life, [0x02] = life, [0x03] = life, [0x05] = life, [0x06] = life, [0x09] = life, [0x0a] = new_dialog, [0x0b] = new_dialog,
	[0x0c] = dialog_call, [0x0d] = new_item, [0x0e] = item_call, [0x0f] = modal_dialog, [0x10] = events, [0x11] = events,
	[0x12] = dialog_call, [0x13] = dialog_call, [0x14] = dialog_call, [0x15] = dialog_call, [0x16] = dialog_call, [0x17] = alert,
	[0x18] = alert, [0x19] = alert, [0x1a] = alert, [0x1b] = life, [0x1c] = life, [0x1e] = item_call, [0x1f] = item_call,
	[0x20] = item_call, [0x21] = item_call, [0x22] = item_call, [0x23] = item_call, [0x24] = dialog_call, [0x25] = dialog_call,
	[0x26] = item_call, [0x27] = item_call, [0x28] = item_call, [0x29] = item_call, [0x2a] = dialog_call, [0x2b] = item_call,
	[0x2c] = modal_dialog, [0x2e] = item_call, [0x2f] = item_call, [0x32] = new_dialog, [0x33] = new_item, [0x34] = life, [0x35] = life,
	[0x36] = events, [0x37] = dialog_call, [0x38] = dialog_call, [0x39] = item_call, [0x3a] = item_call,
};
const struct iigs_handler_table iigs_dialog_handlers = IIGS_HANDLER_TABLE(handlers);
