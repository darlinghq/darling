// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Window Manager (Toolbox Reference 2, chapter 25, and 3, chapter 52). A window of Darling's on the classic screen stands for each
// window: it has the frame, the order and the update region. The record in guest memory has the fields of figure 25-8, and its port is a
// port on the whole screen with the visible region of the window, because the program draws into the screen itself. The information bar and
// the scroll bars of the frame are inside the content of Darling's window and outside the content that the program has.
#include "iigs_controls.h"

#include <stdlib.h>
#include <string.h>

/* The classic screen of HIToolbox */
extern void _HIClassicScreenInvalidate(const Rect *rect);

enum { NOT_STARTED = 0x0403 }; /* of QuickDraw II */

static unsigned function(const struct iigs_invocation *call)
{
	return call->report->number >> 8;
}

/* What becomes visible of a window is erased with the background pattern of its port (Toolbox Reference 2, "Draw content routine").
 * The Window Manager here leaves it white. So the pattern goes into the port of its window, and what is new in the update region since
 * the last call is erased; not what the program itself declared invalid.
 */
static void new_background(struct iigs_window *window, bool erase)
{
	RgnHandle update = NewRgn(), fresh = NewRgn(), seen = NewRgn();
	if (update && fresh && seen && window->back && IsWindowVisible(window->window) &&
		GetWindowRegion(window->window, kWindowUpdateRgn, update) == noErr) {
		SectRgn(window->erased, update, window->erased);
		DiffRgn(update, window->erased, fresh);
		if (!erase) {
			CopyRgn(update, window->erased);
		} else if (!EmptyRgn(fresh)) {
			/* What is under another window has its turn when that goes. */
			Rect whole;
			CGrafPtr old;
			GDHandle device;
			GetGWorld(&old, &device);
			SetPortWindowPort(window->window);
			GetWindowBounds(window->window, kWindowContentRgn, &whole);
			OffsetRgn(fresh, (short)-whole.left, (short)-whole.top);
			GetPortVisibleRegion(GetWindowPort(window->window), seen);
			SectRgn(fresh, seen, fresh);
			EraseRgn(fresh);
			OffsetRgn(fresh, whole.left, whole.top);
			UnionRgn(window->erased, fresh, window->erased);
			SetGWorld(old, device);
		}
	}
	RgnHandle regions[] = {update, fresh, seen};
	for (size_t i = 0; i < sizeof(regions) / sizeof(*regions); ++i)
		if (regions[i])
			DisposeRgn(regions[i]);
}

/* The colors of the pattern are those of the screen, so that its pixel values stay. */
static bool make_background(struct iigs_window *window)
{
	PixMapHandle screen = (**GetMainDevice()).gdPMap;
	CTabHandle colors = (**screen).pmTable;
	window->erased = NewRgn();
	window->back = window->erased ? NewPixPat() : NULL;
	PixMapHandle map = window->back ? (**window->back).patMap : NULL;
	if (!map || HandToHand((Handle *)&colors) != noErr)
		return false;
	(**window->back).patType = 1;
	(**map).pixelType = 0;
	(**map).cmpCount = 1;
	(**map).pixelSize = (**map).cmpSize = (**screen).pixelSize;
	if ((**map).pmTable)
		DisposeCTable((**map).pmTable);
	(**map).pmTable = colors;
	SetHandleSize((**window->back).patData, IIGS_PATTERN_BYTES);
	return true;
}

void iigs_windows_background(struct iigs_managers *managers)
{
	for (struct iigs_window *window = managers->windows.list; window; window = window->next) {
		uint8_t bytes[IIGS_PATTERN_BYTES], wide[2];
		if (iigs_guest_read(managers->memory, window->address + PORT_BACK_PATTERN, bytes, sizeof(bytes)) &&
			iigs_guest_read(managers->memory, window->address + PORT_ARC_ROT, wide, 2) &&
			memcmp(bytes, window->back_bytes, sizeof(bytes)) && (window->back || make_background(window))) {
			CGrafPtr old;
			GDHandle device;
			memcpy(window->back_bytes, bytes, sizeof(bytes));
			iigs_set_pattern(window->back, bytes, (unsigned)(**(**window->back).patMap).pixelSize, (iigs_read(wide, 2) & 0x8000u) != 0);
			GetGWorld(&old, &device);
			SetPortWindowPort(window->window);
			BackPixPat(window->back);
			SetGWorld(old, device);
		}
		new_background(window, true);
	}
}

struct iigs_window *iigs_window_at(struct iigs_managers *managers, uint32_t address)
{
	struct iigs_window *window = managers->windows.list;
	while (window && window->address != address)
		window = window->next;
	return window;
}

struct iigs_window *iigs_window_of(struct iigs_managers *managers, WindowRef ref)
{
	struct iigs_window *window = managers->windows.list;
	while (window && window->window != ref)
		window = window->next;
	return window;
}

/* The window behind this one, hidden ones too */
static WindowRef next_window(WindowRef window)
{
	return GetNextWindowOfClass(window, kAllWindowClasses, false);
}

uint32_t iigs_window_address(struct iigs_managers *managers, WindowRef ref)
{
	struct iigs_window *window = iigs_window_of(managers, ref);
	return window ? window->address : 0;
}

#pragma mark Places and regions

static bool shown(const struct iigs_window *window)
{
	return window->frame & VISIBLE;
}

/* The content of Darling's window on the screen */
Rect iigs_window_whole(const struct iigs_window *window)
{
	Rect rect = {0, 0, 0, 0};
	GetWindowBounds(window->window, kWindowContentRgn, &rect);
	return rect;
}

short iigs_window_room(const struct iigs_window *window, char side)
{
	if (side == 't')
		return window->frame & INFO ? (short)window->info_height : 0;
	if (!(window->frame & (GROW_BOX | (side == 'r' ? RIGHT_BAR : BOTTOM_BAR))))
		return 0;
	return side == 'r' ? _HIClassicScreenSizeBoxWidth() : BAR;
}

/* The content the program has */
Rect iigs_window_content(const struct iigs_window *window)
{
	Rect rect = iigs_window_whole(window);
	rect.top = (short)(rect.top + iigs_window_room(window, 't'));
	rect.right = (short)(rect.right - iigs_window_room(window, 'r'));
	rect.bottom = (short)(rect.bottom - iigs_window_room(window, 'b'));
	return rect;
}

static Rect around(const struct iigs_window *window, Rect rect)
{
	rect.top = (short)(rect.top - iigs_window_room(window, 't'));
	rect.right = (short)(rect.right + iigs_window_room(window, 'r'));
	rect.bottom = (short)(rect.bottom + iigs_window_room(window, 'b'));
	return rect;
}

static void desk_region(struct iigs_managers *managers, RgnHandle region)
{
	if (!iigs_get_region(managers->qd, managers->windows.desk, region))
		SetEmptyRgn(region);
}

/* What windows in front of this one, and the desk's own limits, leave of a region; all windows for NULL */
static void subtract_front(struct iigs_managers *managers, WindowRef behind, RgnHandle region)
{
	RgnHandle other = NewRgn();
	desk_region(managers, other);
	SectRgn(region, other, region);
	for (WindowRef window = GetWindowList(); window && window != behind; window = next_window(window))
		if (IsWindowVisible(window) && GetWindowRegion(window, kWindowStructureRgn, other) == noErr)
			DiffRgn(region, other, region);
	DisposeRgn(other);
}

/* The port of the window follows its place: local coordinates keep their origin. */
static void place_port(struct iigs_managers *managers, struct iigs_window *window)
{
	struct iigs_qd *qd = managers->qd;
	uint8_t port[PORT_SIZE];
	if (!iigs_guest_read(qd->memory, window->address, port, sizeof(port)))
		return;
	Rect place = iigs_window_content(window), rect = iigs_unpack_rect(port + PORT_RECT);
	Rect bounds = {(short)(rect.top - place.top), (short)(rect.left - place.left), 0, 0};
	bounds.bottom = (short)(bounds.top + IIGS_SCREEN_ROWS);
	bounds.right = (short)(bounds.left + (qd->master_scb & IIGS_SCB_640 ? 640 : 320));
	rect.bottom = (short)(rect.top + place.bottom - place.top);
	rect.right = (short)(rect.left + place.right - place.left);
	iigs_pack_rect(port + PORT_BOUNDS, &bounds);
	iigs_pack_rect(port + PORT_RECT, &rect);
	iigs_guest_write(qd->memory, window->address + PORT_BOUNDS, port + PORT_BOUNDS, 16);

	RgnHandle region = NewRgn();
	if (shown(window)) {
		RectRgn(region, &place);
		if (window->updating)
			SectRgn(region, window->update, region);
		subtract_front(managers, window->window, region);
	}
	OffsetRgn(region, bounds.left, bounds.top);
	iigs_put_region(qd, iigs_read(port + PORT_VIS, 4), region);
	DisposeRgn(region);
}

/* After anything that can change windows: the regions, the flags and the list in the records */
void iigs_windows_follow(struct iigs_managers *managers)
{
	struct iigs_qd *qd = managers->qd;
	WindowRef front = NULL;
	RgnHandle region = NewRgn();
	uint32_t next = 0;
	/* From the back, so that each record can name the next one */
	unsigned count = 0;
	struct iigs_window *order[256];
	for (WindowRef ref = GetWindowList(); ref; ref = next_window(ref)) {
		struct iigs_window *window = iigs_window_of(managers, ref);
		if (!front && IsWindowVisible(ref))
			front = ref;
		if (window && count < 256)
			order[count++] = window;
	}
	while (count) {
		struct iigs_window *window = order[--count];
		window->frame = (uint16_t)((window->frame & ~(VISIBLE | HILITED)) | (IsWindowVisible(window->window) ? VISIBLE : 0) |
			(IsWindowHilited(window->window) ? HILITED : 0));
		uint8_t bytes[4];
		iigs_write(bytes, 4, next);
		iigs_guest_write(qd->memory, window->address - RECORD_PORT, bytes, 4);
		iigs_write(bytes, 2, window->frame);
		iigs_guest_write(qd->memory, window->address - RECORD_PORT + RECORD_FRAME, bytes, 2);
		next = window->address;
		place_port(managers, window);
		if (shown(window))
			GetWindowRegion(window->window, kWindowStructureRgn, region);
		else
			SetEmptyRgn(region);
		iigs_put_region(qd, window->regions[0], region);
		Rect place = iigs_window_content(window);
		if (shown(window))
			RectRgn(region, &place);
		iigs_put_region(qd, window->regions[1], region);
		if (GetWindowRegion(window->window, kWindowUpdateRgn, region) != noErr)
			SetEmptyRgn(region);
		iigs_put_region(qd, window->regions[2], region);
	}
	if (managers->windows.background) {
		desk_region(managers, region);
		subtract_front(managers, NULL, region);
		iigs_put_region(qd, managers->windows.background, region);
	}
	DisposeRgn(region);
}

/* Darling's drawing in a window is on the screen before the program draws over it. */
static void show_window(const struct iigs_window *window)
{
	QDFlushPortBuffer(GetWindowPort(window->window), NULL);
}

static void show_windows(struct iigs_managers *managers)
{
	for (struct iigs_window *window = managers->windows.list; window; window = window->next)
		if (shown(window))
			show_window(window);
}

#pragma mark The frame

void iigs_window_bars(struct iigs_window *window)
{
	Rect whole = iigs_window_whole(window), place = iigs_window_content(window);
	short width = (short)(whole.right - whole.left), height = (short)(whole.bottom - whole.top);
	const short line = _HIClassicScreenPixelsAcross(); /* the width of a vertical line */
	for (unsigned axis = 0; axis < 2; ++axis) {
		ControlRef bar = window->bars[axis];
		if (!bar)
			continue;
		short size = (short)(axis ? place.right - place.left : place.bottom - place.top);
		short most = (short)(window->pair[DATA_SIZE][axis] > size ? window->pair[DATA_SIZE][axis] - size : 0);
		if (axis) {
			MoveControl(bar, (short)-line, (short)(height - BAR));
			SizeControl(bar, (short)(width - iigs_window_room(window, 'r') + 2 * line), BAR + 1);
		} else {
			const short room = iigs_window_room(window, 'r');
			MoveControl(bar, (short)(width - room), (short)(iigs_window_room(window, 't') - 1));
			SizeControl(bar, (short)(room + line), (short)(height - iigs_window_room(window, 't') - (iigs_window_room(window, 'b') ? BAR - 2 : -2)));
		}
		SetControlMaximum(bar, most);
		SetControlViewSize(bar, size);
		SetControlValue(bar, (short)window->pair[ORIGIN][axis]);
	}
}

bool iigs_window_place(struct iigs_managers *managers, uint32_t address, struct iigs_window_place *place)
{
	const struct iigs_window *window = iigs_window_at(managers, address);
	uint8_t corner[4];
	if (!window || !iigs_guest_read(managers->memory, address + PORT_BOUNDS, corner, 4))
		return false;
	place->window = window->window;
	place->whole = iigs_window_whole(window);
	place->content = iigs_window_content(window);
	place->local = (Point){.v = (short)iigs_read(corner, 2), .h = (short)iigs_read(corner + 2, 2)};
	place->shown = shown(window);
	return true;
}

uint32_t iigs_front_window(struct iigs_managers *managers)
{
	return managers->windows.started ? iigs_window_address(managers, FrontWindow()) : 0;
}

void iigs_window_controls(struct iigs_managers *managers, uint32_t address, uint32_t handle)
{
	uint8_t bytes[4];
	iigs_write(bytes, 4, handle);
	if (iigs_window_at(managers, address))
		iigs_guest_write(managers->memory, address - RECORD_PORT + RECORD_CONTROLS, bytes, 4);
}

void iigs_port_again(struct iigs_managers *managers, uint32_t port)
{
	const struct iigs_window *closed = managers->closed_windows;
	while (closed && closed->address != port)
		closed = closed->next;
	if (closed && !iigs_window_at(managers, port))
		port = managers->windows.started ? managers->windows.port : managers->qd->standard_port;
	managers->qd->port = port;
}

/* The parts of the frame that are inside Darling's window: scroll bars, the size box and the information bar */
bool iigs_window_frame(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_window *window)
{
	CGrafPtr old;
	if (!shown(window) || !(window->frame & (INFO | RIGHT_BAR | BOTTOM_BAR | GROW_BOX)))
		return true;
	GetPort(&old);
	SetPortWindowPort(window->window);
	if (window->frame & (RIGHT_BAR | BOTTOM_BAR))
		DrawControls(window->window);
	if (window->frame & GROW_BOX)
		DrawGrowIcon(window->window);
	Rect whole = iigs_window_whole(window);
	if (window->frame & INFO && call) {
		Rect bar = {0, 0, (short)(window->info_height - 1), (short)(whole.right - whole.left)};
		EraseRect(&bar);
		MoveTo(0, bar.bottom);
		LineTo(bar.right, bar.bottom);
	}
	show_window(window);
	SetPort(old);
	if (!(window->frame & INFO) || !window->info_draw || !call)
		return true;
	/* The program's routine draws in the manager's port, whose origin is the corner of the window (Toolbox Reference 2, "Draw Information Bar
	 * Routine"): it gets the rectangle, the window's value and the window.
	 */
	uint32_t port = managers->qd->port, manager = managers->windows.port, room = managers->windows.room;
	Rect bar = {0, 0, (short)(window->info_height - 1), (short)(whole.right - whole.left)};
	uint8_t stack[12];
	RgnHandle region = NewRgn();
	Rect place = {whole.top, whole.left, (short)(whole.top + bar.bottom), whole.right};
	RectRgn(region, &place);
	subtract_front(managers, window->window, region);
	uint8_t handles[4];
	iigs_guest_read(managers->memory, manager + PORT_VIS, handles, 4);
	iigs_put_region(managers->qd, iigs_read(handles, 4), region);
	iigs_set_origin(call, managers->qd, manager, (short)-whole.left, (short)-whole.top);
	iigs_put_rect(managers->memory, room, &bar);
	iigs_write(stack, 4, window->address);
	iigs_write(stack + 4, 4, window->info_refcon);
	iigs_write(stack + 8, 4, room);
	managers->qd->port = manager;
	bool go_on = iigs_guest_run(call, window->info_draw, stack, sizeof(stack));
	iigs_port_again(managers, port);
	if (managers->windows.port == manager) {
		iigs_set_origin(call, managers->qd, manager, 0, 0);
		SetRectRgn(region, 0, 0, managers->qd->master_scb & IIGS_SCB_640 ? 640 : 320, IIGS_SCREEN_ROWS);
		iigs_put_region(managers->qd, iigs_read(handles, 4), region);
	}
	DisposeRgn(region);
	return go_on;
}

static bool draw_frames(struct iigs_invocation *call, struct iigs_managers *managers)
{
	/* The routines can close windows, so the list is walked anew after each. */
	uint32_t addresses[256];
	unsigned count = 0;
	for (struct iigs_window *window = managers->windows.list; window && count < 256; window = window->next)
		addresses[count++] = window->address;
	for (unsigned i = 0; i < count; ++i) {
		struct iigs_window *window = iigs_window_at(managers, addresses[i]);
		if (window && !iigs_window_frame(call, managers, window))
			return false;
	}
	return true;
}

/* Controls that want to know it hear that their window has another size. */
static void tell_sizes(struct iigs_invocation *call, struct iigs_managers *managers)
{
	struct iigs_window *window = managers->windows.list;
	while (window) {
		Rect place = iigs_window_content(window);
		Point size = {.v = (short)(place.bottom - place.top), .h = (short)(place.right - place.left)};
		if (size.h == window->size.h && size.v == window->size.v) {
			window = window->next;
			continue;
		}
		window->size = size;
		if (!iigs_controls_sized(call, managers, window->address))
			return;
		/* The definition procedures can have closed any window. */
		window = managers->windows.list;
	}
}

void iigs_windows_settle(struct iigs_invocation *call, struct iigs_managers *managers)
{
	show_windows(managers);
	iigs_windows_follow(managers);
	if (draw_frames(call, managers) && call)
		tell_sizes(call, managers);
}

static uint16_t settle(struct iigs_invocation *call)
{
	iigs_windows_settle(call, iigs_managers_enter(call));
	return 0;
}

#pragma mark Windows come and go

static void pascal_string(struct iigs_managers *managers, uint32_t address, uint8_t *string)
{
	string[0] = 0;
	if (address && iigs_guest_range(managers->memory, address, 1, false) &&
		iigs_guest_range(managers->memory, address, managers->memory->ram[address] + 1u, false))
		memcpy(string, managers->memory->ram + address, managers->memory->ram[address] + 1u);
}

/* The title is a string of the program, or with bit 31 a handle to one, which belongs to the window from then on (volume 3, 52-5). */
static void set_title(struct iigs_managers *managers, struct iigs_window *window, uint32_t title, uint8_t *string)
{
	uint32_t address = title, size;
	bool handle = (title & 0x80000000u) != 0;
	if (window->owns_title && window->title != title)
		(void)iigs_mm_dispose(managers->mm, window->title & 0x7fffffff);
	window->title = title;
	window->owns_title = handle;
	if (handle && !iigs_guest_block(managers->qd, title & 0x7fffffff, &address, &size))
		address = 0;
	pascal_string(managers, address, string);
}

static void release(struct iigs_window *window)
{
	if (window->window)
		DisposeWindow(window->window);
	if (window->back)
		DisposePixPat(window->back);
	if (window->erased)
		DisposeRgn(window->erased);
	if (window->update)
		DisposeRgn(window->update);
	free(window);
}

/* Whether a call is waiting for a routine of the program, and may still have a window */
static bool in_routine(const struct iigs_managers *managers)
{
	return managers->dispatch && managers->dispatch->runs;
}

static void release_closed(struct iigs_managers *managers)
{
	/* Darling's window takes its controls with it. */
	iigs_controls_release(managers);
	while (managers->closed_windows) {
		struct iigs_window *window = managers->closed_windows;
		managers->closed_windows = window->next;
		release(window);
	}
}

struct iigs_managers *iigs_windows_enter(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	if (!in_routine(managers))
		release_closed(managers);
	return managers;
}

static void drop(struct iigs_managers *managers, struct iigs_window *window)
{
	struct iigs_window **link = &managers->windows.list;
	while (*link && *link != window)
		link = &(*link)->next;
	if (*link)
		*link = window->next;
	if (window->address) {
		uint8_t handles[8];
		iigs_controls_kill(managers, window->address);
		iigs_dialog_gone(managers, window->address);
		iigs_guest_read(managers->memory, window->address + PORT_CLIP, handles, 8);
		iigs_mm_dispose(managers->mm, iigs_read(handles, 4));
		iigs_mm_dispose(managers->mm, iigs_read(handles + 4, 4));
		/* Drawing after this goes to the manager's port, not into memory that is free. */
		if (managers->qd->port == window->address)
			managers->qd->port = managers->windows.port;
	}
	for (unsigned i = 0; i < 3; ++i)
		if (window->regions[i])
			iigs_mm_dispose(managers->mm, window->regions[i]);
	if (window->owns_title)
		iigs_mm_dispose(managers->mm, window->title & 0x7fffffff);
	if (window->handle)
		iigs_mm_dispose(managers->mm, window->handle);
	if (!in_routine(managers)) {
		iigs_controls_release(managers);
		release(window);
		return;
	}
	if (window->window)
		HideWindow(window->window);
	window->frame &= (uint16_t)~VISIBLE;
	window->closed = true;
	window->next = managers->closed_windows;
	managers->closed_windows = window;
}

static short definition_of(const struct iigs_window *window)
{
	if (window->frame & ALERT)
		return dBoxProc;
	if (!(window->frame & TITLE))
		return plainDBox;
	if (window->frame & ZOOM_BOX)
		return window->frame & GROW_BOX ? zoomDocProc : zoomNoGrow;
	return window->frame & GROW_BOX ? documentProc : noGrowDocProc;
}

/* The parameter list has passed the checks for its size here. */
static uint16_t make_window(struct iigs_invocation *call, struct iigs_managers *managers, const uint8_t *list, uint32_t storage)
{
	struct iigs_window *window = calloc(1, sizeof(*window));
	uint32_t record = storage, size, plane = iigs_read(list + LIST_PLANE, 4);
	uint16_t error = 0;
	if (!window)
		return NO_MEMORY;
	window->frame = (uint16_t)(iigs_read(list + LIST_FRAME, 2) & ~(HILITED | ALLOCATED));
	window->refcon = iigs_read(list + LIST_REFCON, 4);
	window->color = iigs_read(list + LIST_COLOR, 4);
	for (unsigned i = 0; i < PAIRS; ++i)
		for (unsigned axis = 0; axis < 2; ++axis)
			window->pair[i][axis] = (uint16_t)iigs_read(list + LIST_ORIGIN + 4 * i + 2 * axis, 2);
	window->info_refcon = iigs_read(list + LIST_INFO_REFCON, 4);
	window->info_height = (uint16_t)iigs_read(list + LIST_INFO_HEIGHT, 2);
	window->definition = iigs_read(list + LIST_DEFINITION, 4);
	window->info_draw = iigs_read(list + LIST_INFO_DRAW, 4);
	window->content_draw = iigs_read(list + LIST_CONTENT_DRAW, 4);
	uint8_t title[256];
	set_title(managers, window, iigs_read(list + LIST_TITLE, 4), title);
	if (!window->color)
		window->color = managers->windows.colors;
	window->other_place = iigs_unpack_rect(list + LIST_ZOOM);
	window->origin_mask = 0xffff;
	if (window->info_height > IIGS_SCREEN_ROWS)
		window->info_height = IIGS_SCREEN_ROWS;
	if (!storage) {
		if (iigs_mm_allocate(managers->mm, RECORD_SIZE, managers->windows.owner, IIGS_MM_LOCKED | IIGS_MM_FIXED | IIGS_MM_NO_CROSS, 0,
			&window->handle) || !iigs_guest_block(managers->qd, window->handle, &record, &size))
			error = NO_MEMORY;
		window->frame |= ALLOCATED;
	} else if (!iigs_guest_range(managers->memory, storage, RECORD_SIZE, true)) {
		error = NO_MEMORY;
	}
	if (!error) {
		memset(managers->memory->ram + record, 0, RECORD_SIZE);
		if (iigs_open_port(managers->qd, record + RECORD_PORT))
			error = NO_MEMORY;
		else
			window->address = record + RECORD_PORT;
	}
	for (unsigned i = 0; !error && i < 3; ++i) {
		if (iigs_new_region(managers->qd, &window->regions[i]))
			error = NO_MEMORY;
		else
			iigs_write(managers->memory->ram + record + RECORD_STRUCTURE + 4 * i, 4, window->regions[i]);
	}
	window->update = NewRgn();
	Rect place = iigs_unpack_rect(list + LIST_POSITION);
	if (place.bottom <= place.top || place.right <= place.left)
		place = (Rect){place.top, place.left, (short)(place.top + 1), (short)(place.left + 1)};
	Rect whole = around(window, place);
	struct iigs_window *behind = iigs_window_at(managers, plane);
	if (!error && window->update)
		window->window = NewCWindow(NULL, &whole, title, false, definition_of(window), plane == 0xffffffff ? (WindowRef)-1 :
			behind ? behind->window : NULL, (window->frame & CLOSE_BOX) != 0, 0);
	if (!window->window) {
		drop(managers, window);
		return error ? error : NO_MEMORY;
	}
	memset(window->back_bytes, 0xff, sizeof(window->back_bytes));
	window->next = managers->windows.list;
	managers->windows.list = window;
	/* The port rectangle begins at 0,0. */
	Rect local = {0, 0, (short)(place.bottom - place.top), (short)(place.right - place.left)};
	iigs_put_rect(managers->memory, window->address + PORT_RECT, &local);
	Rect none = {0, 0, 1, 1};
	if (window->frame & RIGHT_BAR)
		window->bars[0] = NewControl(window->window, &none, (ConstStr255Param)"\0", true, 0, 0, 0, SCROLL_BAR, 0);
	if (window->frame & BOTTOM_BAR)
		window->bars[1] = NewControl(window->window, &none, (ConstStr255Param)"\0", true, 0, 0, 0, SCROLL_BAR, 1);
	iigs_window_bars(window);
	window->size = (Point){.v = local.bottom, .h = local.right};
	if (window->frame & VISIBLE)
		ShowWindow(window->window);
	call->value = window->address;
	return settle(call);
}

uint16_t iigs_window_new(struct iigs_invocation *call, struct iigs_managers *managers, uint8_t list[LIST_SIZE], uint32_t *address)
{
	uint32_t value = call->value;
	*address = 0;
	if (!managers->windows.started)
		return NO_MEMORY;
	uint16_t error = make_window(call, managers, list, 0);
	if (!error)
		*address = call->value;
	call->value = value;
	return error;
}

static uint16_t new_window(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_windows_enter(call);
	uint8_t list[LIST_SIZE];
	if (!managers->windows.started)
		return NO_MEMORY;
	if (!iigs_guest_read(managers->memory, call->arguments[0], list, sizeof(list)))
		return iigs_bad_pointer(call);
	if (iigs_read(list, 2) != LIST_SIZE)
		return LIST_ERROR;
	return make_window(call, managers, list, iigs_read(list + LIST_STORAGE, 4));
}

/* The window gets a copy of the title in a block of its own (volume 3, "rWindParam1"). *title is the reference of the kind before. */
static uint16_t copy_title(struct iigs_invocation *call, struct iigs_managers *managers, unsigned kind, uint32_t *title)
{
	uint8_t string[256];
	uint32_t address, size, handle;
	uint16_t error = iigs_reference(call, managers, kind, 0x8006, *title, &address, &size); /* rPString */
	if (error)
		return error;
	pascal_string(managers, address, string);
	error = iigs_mm_allocate(managers->mm, string[0] + 1u, managers->windows.owner, 0, 0, &handle);
	if (error)
		return error;
	if (iigs_guest_block(managers->qd, handle, &address, &size))
		memcpy(managers->memory->ram + address, string, string[0] + 1u);
	*title = handle | 0x80000000;
	return 0;
}

/* Parameters: title, refCon, content routine, definition, the kind of reference, the reference, the type of the template */
static uint16_t new_window2(struct iigs_invocation *call)
{
	enum { WINDOW_TEMPLATE = 0x800e, COLOR_TABLE = 0x8010 }; /* types of resources */
	struct iigs_managers *managers = iigs_windows_enter(call);
	uint8_t list[TEMPLATE_SIZE];
	uint32_t address, size, title, color, ignored;
	if (!managers->windows.started)
		return NO_MEMORY;
	/* The short template of a window with a definition of its own is not served, as such windows are not. */
	if ((uint16_t)call->arguments[6] != WINDOW_TEMPLATE)
		return LIST_ERROR;
	uint16_t error = iigs_reference(call, managers, (uint16_t)call->arguments[4], WINDOW_TEMPLATE, call->arguments[5], &address, &size);
	if (error)
		return error;
	if (size < TEMPLATE_SIZE || !iigs_guest_read(managers->memory, address, list, sizeof(list)) || iigs_read(list, 2) != TEMPLATE_SIZE)
		return LIST_ERROR;
	unsigned kinds = (unsigned)iigs_read(list + LIST_KINDS, 2);
	uint32_t controls = (uint32_t)iigs_read(list + LIST_CONTROLS, 4);
	/* The refCon is always replaced, the others when they are not NIL. */
	iigs_write(list + LIST_REFCON, 4, call->arguments[1]);
	if (call->arguments[2])
		iigs_write(list + LIST_CONTENT_DRAW, 4, call->arguments[2]);
	if (call->arguments[3])
		iigs_write(list + LIST_DEFINITION, 4, call->arguments[3]);
	color = (uint32_t)iigs_read(list + LIST_COLOR, 4);
	if (color && (kinds >> 10 & 3) != IIGS_BY_POINTER) {
		error = iigs_reference(call, managers, kinds >> 10 & 3, COLOR_TABLE, color, &color, &size);
		if (error)
			return error;
		iigs_write(list + LIST_COLOR, 4, color);
	}
	title = call->arguments[0] ? call->arguments[0] : (uint32_t)iigs_read(list + LIST_TITLE, 4);
	if (title) {
		error = copy_title(call, managers, call->arguments[0] ? IIGS_BY_POINTER : kinds >> 8 & 3, &title);
		if (error)
			return error;
	} else {
		iigs_write(list + LIST_FRAME, 2, iigs_read(list + LIST_FRAME, 2) & ~(unsigned)TITLE);
	}
	iigs_write(list + LIST_TITLE, 4, title);
	error = make_window(call, managers, list, 0);
	if (!error && controls && iigs_window_at(managers, (uint32_t)call->value))
		error = iigs_controls_new(call, managers, (uint32_t)call->value, kinds & 0xff, controls, &ignored);
	return error;
}

static uint16_t close_window(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_windows_enter(call);
	struct iigs_window *window = iigs_window_at(managers, call->arguments[0]);
	/* The definition procedures of controls hear of it, and could close the window themselves. */
	if (!window || !iigs_controls_dispose(call, managers, call->arguments[0]) ||
		!(window = iigs_window_at(managers, call->arguments[0])))
		return 0;
	drop(managers, window);
	return settle(call);
}

/* The manager's own memory, after the windows are gone or when it cannot start */
static uint16_t give_back(struct iigs_managers *managers, uint16_t error)
{
	uint8_t handles[8];
	if (managers->windows.port && iigs_guest_read(managers->memory, managers->windows.port + PORT_CLIP, handles, 8)) {
		iigs_mm_dispose(managers->mm, iigs_read(handles, 4));
		iigs_mm_dispose(managers->mm, iigs_read(handles + 4, 4));
	}
	const uint32_t blocks[] = {managers->windows.desk, managers->windows.handles[0], managers->windows.handles[1]};
	for (unsigned i = 0; i < 3; ++i)
		if (blocks[i])
			iigs_mm_dispose(managers->mm, blocks[i]);
	memset(&managers->windows, 0, sizeof(managers->windows));
	return error;
}

void iigs_windows_close(struct iigs_managers *managers)
{
	if (managers->windows.started) {
		while (managers->windows.list)
			drop(managers, managers->windows.list);
		if (managers->qd->port == managers->windows.port)
			managers->qd->port = managers->qd->standard_port;
		(void)give_back(managers, 0);
	}
	if (!in_routine(managers))
		release_closed(managers);
}

static uint16_t start_up(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_windows_enter(call);
	uint32_t address[2] = {0, 0}, size;
	if (managers->windows.started)
		return 0;
	if (!managers->qd->started)
		return NOT_STARTED;
	memset(&managers->windows, 0, sizeof(managers->windows));
	managers->windows.owner = (uint16_t)call->arguments[0];
	/* GUESS: the manual names no error, but memory cannot belong to a user ID that there is not, so the Memory Manager's error comes back and
	 * the Window Manager is not started.
	 */
	for (unsigned i = 0; i < 2; ++i) {
		uint16_t error = iigs_mm_allocate(managers->mm, i ? IIGS_ROOM_SIZE : PORT_SIZE, managers->windows.owner,
			IIGS_MM_LOCKED | IIGS_MM_FIXED | IIGS_MM_NO_CROSS, 0, &managers->windows.handles[i]);
		if (!error && !iigs_guest_block(managers->qd, managers->windows.handles[i], &address[i], &size))
			error = NO_MEMORY;
		if (error)
			return give_back(managers, error);
	}
	managers->windows.port = address[0];
	managers->windows.room = address[1];
	uint16_t error = iigs_open_port(managers->qd, address[0]);
	if (!error)
		error = iigs_new_region(managers->qd, &managers->windows.desk);
	if (error)
		return give_back(managers, error);
	RgnHandle desk = NewRgn();
	SetRectRgn(desk, 0, GetMBarHeight(), managers->qd->master_scb & IIGS_SCB_640 ? 640 : 320, IIGS_SCREEN_ROWS);
	error = iigs_put_region(managers->qd, managers->windows.desk, desk);
	DisposeRgn(desk);
	if (error)
		return give_back(managers, error);
	managers->windows.started = true;
	return 0;
}

static uint16_t shut_down(struct iigs_invocation *call)
{
	iigs_windows_close(iigs_windows_enter(call));
	return 0;
}

#pragma mark Order, place and size

static uint16_t arrange(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	unsigned number = function(call);
	/* The window is the last parameter of all of these. */
	struct iigs_window *window = iigs_window_at(managers, call->arguments[call->report->call->parameter_count - 1]);
	bool flag = (uint16_t)call->arguments[0] != 0;
	if (!window)
		return 0;
	switch (number) {
	case 0x11: SelectWindow(window->window); break;
	case 0x12: HideWindow(window->window); break;
	case 0x13: ShowWindow(window->window); break;
	case 0x14: {
		struct iigs_window *behind = iigs_window_at(managers, call->arguments[0]);
		if (call->arguments[0] == 0xffffffff)
			BringToFront(window->window);
		else
			SendBehind(window->window, behind ? behind->window : NULL);
		break;
	}
	case 0x22: HiliteWindow(window->window, flag); break;
	case 0x23: ShowHide(window->window, flag); break;
	case 0x24: BringToFront(window->window); break;
	}
	return settle(call);
}

void iigs_window_stale(struct iigs_window *window)
{
	CGrafPtr old;
	Rect place = iigs_window_content(window), whole = iigs_window_whole(window);
	OffsetRect(&place, (short)-whole.left, (short)-whole.top);
	GetPort(&old);
	SetPortWindowPort(window->window);
	EraseRect(&place);
	InvalWindowRect(window->window, &place);
	SetPort(old);
}

static void put_window(struct iigs_window *window, Rect place)
{
	CGrafPtr old;
	Rect whole = around(window, place), before = iigs_window_whole(window);
	GetPort(&old);
	SetPortWindowPort(window->window);
	short width = (short)(whole.right - whole.left), height = (short)(whole.bottom - whole.top);
	bool sized = width != before.right - before.left || height != before.bottom - before.top;
	/* What the bars covered or will cover is drawn again. */
	Rect right = {0, (short)(before.right - before.left - BAR), 4096, 4096};
	Rect bottom = {(short)(before.bottom - before.top - BAR), 0, 4096, 4096};
	if (sized && iigs_window_room(window, 'r')) {
		EraseRect(&right);
		InvalWindowRect(window->window, &right);
	}
	if (sized && iigs_window_room(window, 'b')) {
		EraseRect(&bottom);
		InvalWindowRect(window->window, &bottom);
	}
	MoveWindow(window->window, whole.left, whole.top, false);
	if (sized)
		SizeWindow(window->window, width, height, true);
	iigs_window_bars(window);
	SetPort(old);
}

/* Where a zoomed window is moved to is its normal place then, and the zoomed one is where it was (ZoomWindow). */
void iigs_window_put(struct iigs_window *window, Rect place)
{
	if (window->frame & ZOOMED) {
		window->other_place = iigs_window_content(window);
		window->frame ^= ZOOMED;
	}
	put_window(window, place);
}

void iigs_window_resize(struct iigs_window *window, short width, short height)
{
	Rect place = iigs_window_content(window);
	if (width <= 0 || height <= 0)
		return;
	place.right = (short)(place.left + width);
	place.bottom = (short)(place.top + height);
	/* A window that is not flexible shows no more than there is: its origin goes back (figure 25-19, fFlex). */
	if (!(window->frame & FLEXIBLE))
		for (unsigned axis = 0; axis < 2; ++axis) {
			int size = axis ? width : height, most = window->pair[DATA_SIZE][axis] - size;
			if (window->pair[DATA_SIZE][axis] && window->pair[ORIGIN][axis] > (most > 0 ? most : 0)) {
				window->pair[ORIGIN][axis] = (uint16_t)(most > 0 ? most : 0);
				iigs_window_stale(window);
			}
		}
	iigs_window_put(window, place);
}

void iigs_window_zoom(struct iigs_managers *managers, struct iigs_window *window)
{
	Rect now = iigs_window_content(window), then = window->other_place;
	if (!then.bottom) {
		/* The whole screen under the menu bar and the window's own title */
		Rect inner = iigs_window_whole(window), outer = inner;
		GetWindowBounds(window->window, kWindowStructureRgn, &outer);
		then = (Rect){(short)(GetMBarHeight() + inner.top - outer.top), (short)(inner.left - outer.left),
			(short)(IIGS_SCREEN_ROWS - (outer.bottom - inner.bottom)),
			(short)((managers->qd->master_scb & IIGS_SCB_640 ? 640 : 320) - (outer.right - inner.right))};
		then.top = (short)(then.top + iigs_window_room(window, 't'));
		then.right = (short)(then.right - iigs_window_room(window, 'r'));
		then.bottom = (short)(then.bottom - iigs_window_room(window, 'b'));
	}
	window->other_place = now;
	window->frame ^= ZOOMED;
	put_window(window, then);
}

static uint16_t place(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	unsigned number = function(call);
	struct iigs_window *window = iigs_window_at(managers, call->arguments[number == 0x27 ? 0 : 2]);
	short first = (short)call->arguments[0], second = (short)call->arguments[1];
	Rect rect;
	if (!window)
		return 0;
	switch (number) {
	case 0x19:
		rect = iigs_window_content(window);
		OffsetRect(&rect, (short)(first - rect.left), (short)(second - rect.top));
		iigs_window_put(window, rect);
		break;
	case 0x1c:
		iigs_window_resize(window, first, second);
		break;
	case 0x27:
		iigs_window_zoom(managers, window);
		break;
	case 0x5c:
		if (!iigs_get_rect(managers->memory, call->arguments[1], &rect))
			return iigs_bad_pointer(call);
		iigs_window_put(window, rect);
		break;
	}
	return settle(call);
}

#pragma mark Updates

static void begin_update(struct iigs_managers *managers, struct iigs_window *window)
{
	if (window->updating)
		return;
	if (GetWindowRegion(window->window, kWindowUpdateRgn, window->update) != noErr)
		SetEmptyRgn(window->update);
	BeginUpdate(window->window);
	window->updating = true;
	show_window(window);
	iigs_windows_follow(managers);
}

static void end_update(struct iigs_managers *managers, struct iigs_window *window)
{
	if (!window->updating)
		return;
	EndUpdate(window->window);
	window->updating = false;
	SetEmptyRgn(window->update);
	iigs_windows_follow(managers);
}

/* The window's own routine draws the content, with the port set and the origin where the scroll bars say. */
static bool draw_content(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_window *window)
{
	uint32_t old = managers->qd->port, address = window->address;
	if (window->closed)
		return true;
	managers->qd->port = address;
	iigs_set_origin(call, managers->qd, address, (short)window->pair[ORIGIN][1], (short)window->pair[ORIGIN][0]);
	bool go_on = iigs_guest_run(call, window->content_draw & 0xffffff, NULL, 0);
	if (go_on && !window->closed)
		iigs_set_origin(call, managers->qd, address, 0, 0);
	iigs_port_again(managers, old);
	return go_on;
}

bool iigs_window_update(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_window *window)
{
	begin_update(managers, window);
	bool go_on = iigs_window_frame(call, managers, window) && draw_content(call, managers, window);
	end_update(managers, window);
	return go_on;
}

static uint16_t updates(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_windows_enter(call);
	unsigned number = function(call);
	struct iigs_window *window = iigs_window_at(managers, call->arguments[number == 0x6c]);
	if (!window)
		return 0;
	if (number == 0x1e) {
		begin_update(managers, window);
		iigs_window_frame(call, managers, window);
	} else if (number == 0x1f) {
		end_update(managers, window);
	} else if (window->content_draw && !window->system) {
		/* UpdateWindow (System 6.0.1 Programmer's Reference): bit 15 asks for an update in the background, which bit 31 of the
		 * routine's address must allow. A window of the system gets its updates from GetNextEvent.
		 */
		if (!(call->arguments[0] & 0x8000) || window->content_draw & 0x80000000)
			iigs_window_update(call, managers, window);
	}
	return 0;
}

void iigs_window_invalid(struct iigs_managers *managers, uint32_t address, const Rect *rect)
{
	struct iigs_window_place place;
	Rect global = *rect;
	if (!iigs_window_place(managers, address, &place))
		return;
	OffsetRect(&global, (short)-place.local.h, (short)-place.local.v);
	if (!SectRect(&global, &place.content, &global))
		return;
	OffsetRect(&global, (short)-place.whole.left, (short)-place.whole.top);
	InvalWindowRect(place.window, &global);
	new_background(iigs_window_at(managers, address), false);
	iigs_windows_follow(managers);
}

/* Regions and rectangles are in the local coordinates of the current port, which is a window's. */
static uint16_t invalid(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	unsigned number = function(call);
	struct iigs_window *window = iigs_window_at(managers, managers->qd->port);
	RgnHandle region = NewRgn(), inside = NewRgn();
	uint8_t corner[4];
	Rect rect;
	if (number == 0x3b || number == 0x3d ? !iigs_get_region(managers->qd, call->arguments[0], region)
		: !iigs_get_rect(managers->memory, call->arguments[0], &rect)) {
		DisposeRgn(region);
		DisposeRgn(inside);
		return iigs_bad_pointer(call);
	}
	if (number == 0x3a || number == 0x3c)
		RectRgn(region, &rect);
	if (window && iigs_guest_read(managers->memory, window->address + PORT_BOUNDS, corner, 4)) {
		Rect place = iigs_window_content(window), whole = iigs_window_whole(window);
		OffsetRgn(region, (short)-(short)iigs_read(corner + 2, 2), (short)-(short)iigs_read(corner, 2));
		/* The caller's coordinates are left as global ones: "this routine changes the coordinates you give it". */
		if (number == 0x3b || number == 0x3d) {
			iigs_put_region(managers->qd, call->arguments[0], region);
		} else {
			OffsetRect(&rect, (short)-(short)iigs_read(corner + 2, 2), (short)-(short)iigs_read(corner, 2));
			iigs_put_rect(managers->memory, call->arguments[0], &rect);
		}
		RectRgn(inside, &place);
		SectRgn(region, inside, region);
		OffsetRgn(region, (short)-whole.left, (short)-whole.top);
		if (number < 0x3c)
			InvalWindowRgn(window->window, region);
		else
			ValidWindowRgn(window->window, region);
		new_background(window, false);
		iigs_windows_follow(managers);
	}
	DisposeRgn(region);
	DisposeRgn(inside);
	return 0;
}

static uint16_t check_update(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	struct iigs_event event;
	uint8_t bytes[IIGS_EVENT_SIZE];
	if (!iigs_guest_range(managers->memory, call->arguments[0], IIGS_EVENT_SIZE, true))
		return iigs_bad_pointer(call);
	/* The queue stays as it is: only updates are asked for. */
	if (managers->events.started && iigs_event_next(managers, 1u << updateEvt, false, true, &event)) {
		iigs_event_pack(bytes, &event);
		iigs_guest_write(managers->memory, call->arguments[0], bytes, sizeof(bytes));
		call->value = 0xffff;
	}
	return 0;
}

#pragma mark Values

/* Pairs come as one value, the height or vertical one in the low word, and are set with the horizontal one first. */
static uint32_t pair_value(const struct iigs_window *window, unsigned pair)
{
	return (uint32_t)window->pair[pair][1] << 16 | window->pair[pair][0];
}

static uint16_t set_pair(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	unsigned number = function(call);
	bool second = number == 0x57;
	struct iigs_window *window = iigs_window_at(managers, call->arguments[2 + second]);
	if (!window)
		return 0;
	unsigned pair = number == 0x3f || second ? ORIGIN : number == 0x41 ? DATA_SIZE : number == 0x43 ? MAX_GROW : number == 0x45 ? SCROLL : PAGE;
	window->pair[pair][1] = (uint16_t)call->arguments[0 + second];
	window->pair[pair][0] = (uint16_t)call->arguments[1 + second];
	/* SetDataSize leaves the bars as they are. */
	if (pair != ORIGIN)
		return 0;
	iigs_window_bars(window);
	/* GUESS: without the scroll flag there is no update event either, though the manual ends with the sentence on it from SetContentOrigin. */
	if (!second || (uint16_t)call->arguments[0])
		iigs_window_stale(window);
	return settle(call);
}

static uint16_t get_value(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	unsigned number = function(call);
	struct iigs_window *window = iigs_window_at(managers, call->arguments[0]);
	switch (number) {
	case 0x06: call->value = managers->windows.started ? 0xffff : 0; return 0;
	case 0x15: {
		WindowRef ref = FrontWindow();
		call->value = iigs_window_address(managers, ref);
		return 0;
	}
	case 0x20: call->value = managers->windows.port; return 0;
	case 0x52: {
		WindowRef ref = GetWindowList();
		while (ref && !iigs_window_of(managers, ref))
			ref = next_window(ref);
		call->value = iigs_window_address(managers, ref);
		return 0;
	}
	case 0x56:
		if (call->arguments[0] & 0x8000)
			managers->windows.global &= (uint16_t)call->arguments[0];
		else
			managers->windows.global |= (uint16_t)call->arguments[0];
		call->value = managers->windows.global;
		return 0;
	}
	if (!window)
		return 0;
	switch (number) {
	case 0x0e: call->value = window->title; break;
	case 0x33: {
		uint8_t bytes[4];
		if (iigs_guest_read(managers->memory, window->address - RECORD_PORT + RECORD_CONTROLS, bytes, 4))
			call->value = iigs_read(bytes, 4);
		break;
	}
	case 0x37: {
		/* The rectangle is in the end of the record, whose layout the manual leaves to the manager. */
		uint8_t bytes[8];
		uint32_t at = window->address - RECORD_PORT + RECORD_SIZE - 8;
		iigs_pack_rect(bytes, &window->other_place);
		iigs_guest_write(managers->memory, at, bytes, 8);
		call->value = at;
		break;
	}
	case 0x29: call->value = window->refcon; break;
	case 0x2a: {
		WindowRef ref = next_window(window->window);
		while (ref && !iigs_window_of(managers, ref))
			ref = next_window(ref);
		call->value = iigs_window_address(managers, ref);
		break;
	}
	case 0x2b: call->value = window->system ? 0x8000 : 0; break;
	case 0x2c: call->value = window->frame; break;
	case 0x2e: call->value = window->regions[0]; break;
	case 0x2f: call->value = window->regions[1]; break;
	case 0x30:
		iigs_windows_follow(managers);
		call->value = window->regions[2];
		break;
	case 0x31: call->value = window->definition; break;
	case 0x35: call->value = window->info_refcon; break;
	case 0x3e: call->value = pair_value(window, ORIGIN); break;
	case 0x40: call->value = pair_value(window, DATA_SIZE); break;
	case 0x42: call->value = pair_value(window, MAX_GROW); break;
	case 0x44: call->value = pair_value(window, SCROLL); break;
	case 0x46: call->value = pair_value(window, PAGE); break;
	case 0x48: call->value = window->content_draw; break;
	case 0x4a: call->value = window->info_draw; break;
	case 0x4c: call->value = window->system ? 0xffff : 0; break;
	}
	return 0;
}

static uint16_t set_value(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	struct iigs_window *window = iigs_window_at(managers, call->arguments[call->report->call->parameter_count - 1]);
	uint32_t value = call->arguments[0];
	uint8_t string[256], colors[10] = {0};
	if (function(call) == 0x0f) { /* figure 25-20 */
		*(window ? &window->color : &managers->windows.colors) = value;
		return 0;
	}
	if (function(call) == 0x10) {
		/* Without a table of its own: black, white and the pattern of the standard frame. GUESS: no default is printed as numbers. */
		iigs_write(colors + 2, 2, 0x0f00);
		iigs_write(colors + 4, 2, 0x020f);
		iigs_write(colors + 6, 2, 0x00f0);
		iigs_write(colors + 8, 2, 0x00f0);
		uint32_t table = window ? window->color : managers->windows.colors;
		if (table && !iigs_guest_read(managers->memory, table, colors, sizeof(colors)))
			return iigs_bad_pointer(call);
		return iigs_guest_write(managers->memory, value, colors, sizeof(colors)) ? 0 : iigs_bad_pointer(call);
	}
	if (!window)
		return 0;
	switch (function(call)) {
	case 0x0d:
		set_title(managers, window, value, string);
		SetWTitle(window->window, string);
		return settle(call);
	case 0x16:
		window->info_draw = value;
		iigs_window_frame(call, managers, window);
		break;
	case 0x28: window->refcon = value; break;
	case 0x2d:
		window->frame = (uint16_t)value;
		iigs_windows_follow(managers);
		break;
	case 0x32: window->definition = value; break;
	case 0x34: window->origin_mask = (uint16_t)value; break;
	case 0x36: window->info_refcon = value; break;
	case 0x38:
		if (!iigs_get_rect(managers->memory, value, &window->other_place))
			return iigs_bad_pointer(call);
		window->frame &= (uint16_t)~ZOOMED; /* where it is now is its normal place (volume 3, appendix F) */
		iigs_windows_follow(managers);
		break;
	case 0x49: window->content_draw = value; break;
	case 0x4b: window->system = true; break;
	}
	return 0;
}

static uint16_t draw_calls(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	unsigned number = function(call);
	struct iigs_window *window = iigs_window_at(managers, call->arguments[call->report->call->parameter_count > 1]);
	Rect bar = {0, 0, 0, 0};
	switch (number) {
	case 0x4d:
		if (!window)
			return 0;
		managers->qd->port = window->address;
		return iigs_set_origin(call, managers->qd, window->address, (short)window->pair[ORIGIN][1], (short)window->pair[ORIGIN][0]);
	case 0x4f:
	case 0x50:
		if (window && (window->frame & INFO)) {
			Rect inner = iigs_window_whole(window), outer = inner;
			GetWindowBounds(window->window, kWindowStructureRgn, &outer);
			bar = (Rect){(short)(inner.top - outer.top), (short)(inner.left - outer.left),
				(short)(inner.top - outer.top + window->info_height - 1), (short)(inner.right - outer.left)};
			if (number == 0x50) {
				managers->windows.info_port = managers->qd->port;
				managers->qd->port = managers->windows.port;
				iigs_set_origin(call, managers->qd, managers->windows.port, (short)-outer.left, (short)-outer.top);
			}
		}
		return iigs_put_rect(managers->memory, call->arguments[0], &bar) ? 0 : iigs_bad_pointer(call);
	case 0x51:
		iigs_set_origin(call, managers->qd, managers->windows.port, 0, 0);
		if (managers->windows.info_port)
			managers->qd->port = managers->windows.info_port;
		managers->windows.info_port = 0;
		return 0;
	default:
		if (window)
			iigs_window_frame(call, managers, window);
		return 0;
	}
}

#pragma mark The desk

void iigs_windows_menu_bar(struct iigs_managers *managers, bool shown)
{
	if (!managers->windows.started)
		return;
	RgnHandle desk = NewRgn(), bar = NewRgn();
	SetRectRgn(bar, 0, 0, managers->qd->master_scb & IIGS_SCB_640 ? 640 : 320, GetMBarHeight());
	desk_region(managers, desk);
	if (shown)
		DiffRgn(desk, bar, desk);
	else
		UnionRgn(desk, bar, desk);
	iigs_put_region(managers->qd, managers->windows.desk, desk);
	DisposeRgn(desk);
	DisposeRgn(bar);
	iigs_windows_follow(managers);
}

static uint16_t desktop(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	uint32_t value = call->arguments[1];
	RgnHandle desk = NewRgn(), other = NewRgn();
	uint16_t error = 0;
	desk_region(managers, desk);
	switch ((uint16_t)call->arguments[0]) {
	case 0:
	case 1:
		if (!iigs_get_region(managers->qd, value, other)) {
			error = iigs_bad_pointer(call);
			break;
		}
		if (call->arguments[0] & 1)
			UnionRgn(desk, other, desk);
		else
			DiffRgn(desk, other, desk);
		error = iigs_put_region(managers->qd, managers->windows.desk, desk);
		iigs_windows_follow(managers);
		break;
	case 2:
		call->value = managers->windows.desk;
		break;
	case 3:
		if (iigs_get_region(managers->qd, value, other))
			managers->windows.desk = value;
		call->value = value;
		iigs_windows_follow(managers);
		break;
	case 4:
		call->value = managers->windows.pattern;
		break;
	case 5:
		/* GUESS: the desk on the screen keeps Darling's gray; the program's pattern is kept for the call that asks. */
		managers->windows.pattern = value;
		break;
	case 6:
		subtract_front(managers, NULL, desk);
		error = iigs_put_region(managers->qd, value, desk);
		break;
	case 7:
		managers->windows.background = value;
		iigs_windows_follow(managers);
		break;
	}
	DisposeRgn(desk);
	DisposeRgn(other);
	return error;
}

static uint16_t refresh(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	Rect rect;
	if (function(call) == 0x25)
		return 0;
	if (call->arguments[0] && !iigs_get_rect(managers->memory, call->arguments[0], &rect))
		return iigs_bad_pointer(call);
	if (!call->arguments[0])
		rect = (Rect){0, 0, IIGS_SCREEN_ROWS, 640};
	_HIClassicScreenInvalidate(&rect);
	return settle(call);
}

static uint16_t pin(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	Rect rect;
	Point point = {.v = (short)call->arguments[1], .h = (short)call->arguments[0]};
	if (!iigs_get_rect(managers->memory, call->arguments[2], &rect))
		return iigs_bad_pointer(call);
	/* A point on the right or bottom edge is not a pixel of the rectangle and is pinned too (volume 3, page 52-2). */
	call->value = (uint32_t)PinRect(&rect, point);
	/* Darling gives the vertical one in the high word, the IIgs the horizontal one. */
	call->value = call->value << 16 | call->value >> 16;
	return 0;
}

/* HandleDiskInsert. GUESS: it is in none of the manuals. It was seen in one third-party program, at one place, which leaves room for four
 * bytes of result and pushes two words. What these mean is not known, and they are not looked at. The answer is that no disk was inserted,
 * which is so here: a program's disks do not change while it runs.
 */
static uint16_t disk_insert(struct iigs_invocation *call)
{
	call->value = 0;
	return 0;
}

static uint16_t housekeeping(struct iigs_invocation *call)
{
	/* WindReset is for the system's reset. GUESS: the windows go with it. */
	if (function(call) == 0x05)
		iigs_windows_close(call->context);
	return 0;
}

bool iigs_window_changes_kind(struct iigs_managers *managers, uint32_t address, bool active, bool remember)
{
	const struct iigs_window *window = iigs_window_at(managers, address), *front = iigs_window_of(managers, FrontWindow());
	bool system = window && window->system, other = active ? managers->windows.was_system : front ? front->system : system;
	if (remember && !active)
		managers->windows.was_system = system;
	return system != other;
}

static const iigs_handler handlers[] = {
	[0x01] = housekeeping, [0x02] = start_up, [0x03] = shut_down, [0x05] = housekeeping, [0x06] = get_value, [0x09] = new_window,
	[0x0a] = check_update, [0x0b] = close_window, [0x0c] = desktop, [0x0d] = set_value, [0x0e] = get_value, [0x0f] = set_value,
	[0x10] = set_value, [0x11] = arrange, [0x12] = arrange, [0x13] = arrange, [0x14] = arrange, [0x15] = get_value, [0x16] = set_value,
	[0x17] = iigs_find_window, [0x18] = iigs_track_window, [0x19] = place, [0x1a] = iigs_track_window, [0x1b] = iigs_track_window,
	[0x1c] = place, [0x1d] = iigs_task_master, [0x1e] = updates, [0x1f] = updates, [0x20] = get_value, [0x21] = pin, [0x22] = arrange,
	[0x23] = arrange, [0x24] = arrange, [0x25] = refresh, [0x26] = iigs_track_window, [0x27] = place, [0x28] = set_value,
	[0x29] = get_value, [0x2a] = get_value, [0x2b] = get_value, [0x2c] = get_value, [0x2d] = set_value, [0x2e] = get_value,
	[0x2f] = get_value, [0x30] = get_value, [0x31] = get_value, [0x32] = set_value, [0x33] = get_value, [0x34] = set_value, [0x35] = get_value,
	[0x36] = set_value, [0x37] = get_value, [0x38] = set_value, [0x39] = refresh, [0x3a] = invalid, [0x3b] = invalid, [0x3c] = invalid,
	[0x3d] = invalid, [0x3e] = get_value, [0x3f] = set_pair, [0x40] = get_value, [0x41] = set_pair, [0x42] = get_value,
	[0x43] = set_pair, [0x44] = get_value, [0x45] = set_pair, [0x46] = get_value, [0x47] = set_pair, [0x48] = get_value,
	[0x49] = set_value, [0x4a] = get_value, [0x4b] = set_value, [0x4c] = get_value, [0x4d] = draw_calls, [0x4f] = draw_calls,
	[0x50] = draw_calls, [0x51] = draw_calls, [0x52] = get_value, [0x53] = iigs_drag_rect_call, [0x55] = draw_calls, [0x56] = get_value,
	[0x57] = set_pair, [0x59] = iigs_alert_window, [0x5c] = place, [0x5f] = iigs_task_master, [0x60] = iigs_alert_window,
	[0x61] = new_window2, [0x62] = iigs_alert_window, [0x6b] = disk_insert, [0x6c] = updates,
};
const struct iigs_handler_table iigs_window_handlers = IIGS_HANDLER_TABLE(handlers);
