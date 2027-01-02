// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// AlertWindow, ErrorWindow and CompileText of the Window Manager ($0E; Toolbox Reference 3, chapter 52). An alert window is a dialog of the
// Dialog Manager, made from one string: the size, the icon, the message and up to three buttons.
#include "iigs_dialogs.h"
#include "iigs_tools_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { TEXT_TOO_LARGE = 0x0e04, ALERT_STRING = 0x8015, ERROR_STRING = 0x8020 /* types of resources */ };
enum { MOST_MESSAGE = 1000, MOST_TITLE = 80, MOST_BUTTONS = 3, MESSAGE_ITEM = 9 };
enum { MOST_SOURCE = 4096 }; /* GUESS: of the string; the manual limits only what it becomes. */
enum { BUTTON_HEIGHT = 13, LEAST_BUTTON = 40, MARGIN = 6 };

/* The program's strings for *0 to *9 */
struct strings {
	uint32_t address; /* of an array of pointers, or of the one string */
	bool counted, single;
};

/* How many bytes of a string fit, which are then at to. A string that cannot be read is empty. */
static uint32_t put_string(const struct iigs_memory *memory, const struct strings *strings, unsigned number, uint8_t *to, uint32_t room)
{
	uint8_t bytes[4], length;
	uint32_t address = strings->address & 0xffffff, count = 0, most = UINT16_MAX;
	if (address && !strings->single)
		address = iigs_guest_read(memory, address + 4 * number, bytes, 4) ? (uint32_t)iigs_read(bytes, 4) & 0xffffff : 0;
	if (!address)
		return 0;
	if (strings->counted) {
		if (!iigs_guest_read(memory, address++, &length, 1))
			return 0;
		most = length;
	}
	for (; count < most && count < room && iigs_guest_read(memory, address + count, to + count, 1); ++count)
		if (!strings->counted && !to[count])
			break;
	return count;
}

/* Puts in the strings for #0 to #6 and *0 to *9, and one of these characters for two. False when the text has no room. */
static bool substitute(const struct iigs_memory *memory, const uint8_t *from, uint32_t length, const struct strings *strings, uint8_t *to,
	uint32_t room, uint32_t *made)
{
	static const char *const standard[] = {"OK", "Cancel", "Yes", "No", "Try again", "Quit", "Continue"};
	*made = 0;
	for (uint32_t i = 0; i < length; ++i) {
		const uint8_t next = i + 1 < length ? from[i + 1] : 0;
		if (from[i] == '#' && next >= '0' && next <= '6') {
			const uint32_t count = (uint32_t)strlen(standard[next - '0']);
			if (count > room - *made)
				return false;
			memcpy(to + *made, standard[next - '0'], count);
			*made += count;
			++i;
		} else if (from[i] == '*' && next >= '0' && next <= '9') {
			const uint32_t count = put_string(memory, strings, next - '0', to + *made, room - *made);
			*made += count;
			if (*made == room)
				return false;
			++i;
		} else {
			if (*made == room)
				return false;
			to[(*made)++] = from[i];
			i += (from[i] == '#' || from[i] == '*') && next == from[i];
		}
	}
	return true;
}

static uint16_t compile_text(struct iigs_invocation *call, struct iigs_managers *managers)
{
	enum { MOST = 0x10000 };
	const struct strings strings = {.address = call->arguments[1], .counted = call->arguments[0] == 1};
	const uint32_t from = call->arguments[2] & 0xffffff, length = (uint16_t)call->arguments[3];
	uint32_t made, handle, address, size;
	if (!iigs_guest_range(managers->memory, from, length, false))
		return iigs_bad_pointer(call);
	uint8_t *text = malloc(MOST + 1);
	if (!text)
		return IIGS_MM_MEMORY;
	bool fits = substitute(managers->memory, managers->memory->ram + from, length, &strings, text, MOST + 1, &made) && made <= MOST;
	uint16_t error = fits ? iigs_mm_allocate(managers->mm, made, managers->windows.owner, 0, 0, &handle) : TEXT_TOO_LARGE;
	if (!error) {
		if (made && iigs_guest_block(managers->qd, handle, &address, &size) && size >= made)
			memcpy(managers->memory->ram + address, text, made);
		call->value = handle;
	}
	free(text);
	return error;
}

#pragma mark Alert windows

struct alert {
	Rect rect;
	bool fixed; /* rect is the program's */
	short icon; /* of Darling's alerts, or -1 */
	struct iigs_loc picture;
	uint8_t message[MOST_MESSAGE], titles[MOST_BUTTONS][MOST_TITLE + 1]; /* titles: Pascal strings */
	uint16_t length, count, preferred; /* preferred: the default button from 1, or 0 */
};

/* The text up to the next separator. A caret goes, and marks the title of the default button; two are one. What is too long is cut. */
static uint16_t take_part(const uint8_t *text, uint32_t length, uint32_t *at, uint8_t separator, uint8_t *to, uint16_t most, bool *marked)
{
	uint16_t made = 0;
	*marked = false;
	for (; *at < length && text[*at] != separator; ++*at) {
		if (text[*at] == '^') {
			if (*at + 1 >= length || text[*at + 1] != '^') {
				*marked = true;
				continue;
			}
			++*at;
		}
		if (made < most)
			to[made++] = text[*at];
	}
	++*at;
	return made;
}

/* The start of the string, up to the separator. False when it is not one. */
static bool take_head(const struct iigs_managers *managers, const uint8_t *bytes, uint32_t length, uint32_t *at, struct alert *alert)
{
	/* Table 52-1: height and width in 320 mode, height and width in 640 mode */
	static const uint16_t sizes[9][4] = {{46, 152, 46, 200}, {62, 176, 54, 228}, {62, 252, 62, 300}, {90, 252, 72, 352}, {54, 252, 46, 400},
		{62, 300, 54, 452}, {80, 300, 62, 500}, {108, 300, 72, 552}, {134, 300, 80, 600}};
	const bool mode640 = managers->qd->master_scb & IIGS_SCB_640;
	alert->icon = -1;
	if (length < 3 || bytes[0] < '0' || bytes[0] > '9')
		return false;
	*at = 1;
	if (bytes[0] == '0') {
		if (length < 11)
			return false;
		alert->rect = iigs_unpack_rect(bytes + 1);
		alert->fixed = true;
		*at = 9;
	} else {
		/* GUESS: in the middle of the screen; the manual has only the sizes. */
		const uint16_t *size = sizes[bytes[0] - '1'] + (mode640 ? 2 : 0);
		const int width = mode640 ? 640 : 320;
		SetRect(&alert->rect, (short)((width - size[1]) / 2), (short)((200 - size[0]) / 2), (short)((width + size[1]) / 2),
			(short)((200 + size[0]) / 2));
	}
	const uint8_t icon = bytes[(*at)++];
	/* Darling has no icons for 5 and 6, a disk and two disks. */
	if (icon >= '2' && icon <= '4')
		alert->icon = (short)(icon - '2');
	if (icon == '1') {
		if (length - *at < 9)
			return false;
		const uint16_t width = (uint16_t)iigs_read(bytes + *at + 4, 2), height = (uint16_t)iigs_read(bytes + *at + 6, 2);
		alert->picture = (struct iigs_loc){.scb = managers->qd->master_scb & 0xff, .image = (uint32_t)iigs_read(bytes + *at, 4) & 0xffffff,
			.width = width, .bounds = {0, 0, (short)height, (short)(width * (mode640 ? 4 : 2))}};
		*at += 8;
		if (width > 160 || height > 200)
			alert->picture.image = 0;
	}
	return *at < length;
}

/* How many lines a message takes in our font, and one more when it is broken, since lines end between words */
static int lines_of(struct iigs_managers *managers, const struct alert *alert, int room)
{
	const uint32_t port = managers->qd->port;
	int lines = 0;
	managers->qd->port = managers->windows.port;
	for (uint32_t at = 0; at <= alert->length; ++at) {
		int16_t width = 0;
		const uint32_t from = at;
		while (at < alert->length && alert->message[at] != '\r')
			++at;
		if (at > from)
			iigs_text_width(managers->qd, alert->message + from, at - from, &width);
		lines += 1 + (width > room ? 1 + width / room : 0);
	}
	managers->qd->port = port;
	return lines;
}

static int line_height(struct iigs_managers *managers)
{
	const uint32_t port = managers->qd->port;
	int16_t info[4] = {0};
	managers->qd->port = managers->windows.port;
	iigs_text_info(managers->qd, info);
	managers->qd->port = port;
	return info[0] + info[1] + info[3];
}

/* As wide as the longest title needs in the font of Darling's buttons */
static short button_width(struct iigs_managers *managers, uint32_t window, const struct alert *alert, short most)
{
	struct iigs_window_place place;
	CGrafPtr old;
	GDHandle device;
	short widest = LEAST_BUTTON;
	if (iigs_window_place(managers, window, &place)) {
		GetGWorld(&old, &device);
		SetPortWindowPort(place.window);
		const short font = GetPortTextFont(GetWindowPort(place.window)), size = GetPortTextSize(GetWindowPort(place.window));
		TextFont(0); /* the system font */
		TextSize(0);
		for (uint16_t i = 0; i < alert->count; ++i) {
			const short width = (short)(StringWidth(alert->titles[i]) + (_HIClassicScreenPixelsAcross() > 1 ? 24 : 16));
			widest = width > widest ? width : widest;
		}
		TextFont(font);
		TextSize(size);
		SetGWorld(old, device);
	}
	return widest < most ? widest : most;
}

/* GUESS: the margins and the height of the buttons. The manual has the buttons centered at the bottom with equal distances. It calls the
 * sizes of the windows approximate, so that one of them that is too low for its message becomes higher.
 */
static uint16_t show(struct iigs_invocation *call, struct iigs_managers *managers, struct alert *alert, uint16_t *hit)
{
	const int across = managers->qd->master_scb & IIGS_SCB_640 ? 2 : 1;
	const int wide = alert->rect.right - alert->rect.left;
	int left = MARGIN * across, tallest = 0;
	uint32_t window, block, room, size;
	uint16_t part, error;
	if (alert->icon >= 0) {
		left = 48 * across;
		tallest = 32;
	} else if (alert->picture.image) {
		left = alert->picture.bounds.right + 16 * across;
		tallest = alert->picture.bounds.bottom;
	}
	const int text_width = wide - left - MARGIN * across, below = BUTTON_HEIGHT + 11;
	if (!alert->fixed && text_width > 0) {
		int needs = lines_of(managers, alert, text_width) * line_height(managers);
		needs = (needs > tallest ? needs : tallest) + 2 * MARGIN + below;
		needs = needs > 180 ? 180 : needs;
		if (needs > alert->rect.bottom - alert->rect.top) {
			alert->rect.top = (short)((200 - needs) / 2);
			alert->rect.bottom = (short)(alert->rect.top + needs);
		}
	}
	const int high = alert->rect.bottom - alert->rect.top;

	error = iigs_mm_allocate(managers->mm, sizeof(alert->message) + sizeof(alert->titles), managers->windows.owner,
		IIGS_MM_LOCKED | IIGS_MM_FIXED | IIGS_MM_NO_CROSS, 0, &block);
	if (error)
		return error;
	if (!iigs_guest_block(managers->qd, block, &room, &size)) {
		iigs_mm_dispose(managers->mm, block);
		return IIGS_MM_HANDLE;
	}
	memcpy(managers->memory->ram + room, alert->message, sizeof(alert->message));
	memcpy(managers->memory->ram + room + sizeof(alert->message), alert->titles, sizeof(alert->titles));

	error = iigs_dialog_new(call, managers, &alert->rect, true, 0, &window);
	struct iigs_dialog *dialog = iigs_dialog_at(managers, window);
	if (!error && dialog) {
		dialog->icon = alert->icon;
		dialog->picture = alert->picture;
		dialog->default_id = alert->preferred;
		const struct iigs_item_template message = {.id = MESSAGE_ITEM, .type = IIGS_ITEM_LONG_TEXT2 | IIGS_ITEM_DISABLED, .value = alert->length,
			.description = room, .rect = {MARGIN, (short)left, (short)(high - below), (short)(left + text_width)}};
		error = iigs_dialog_add(call, managers, window, &message);
		const short width = button_width(managers, window, alert, (short)((wide - 4 * (alert->count + 1)) / alert->count));
		const int gap = (wide - alert->count * width) / (alert->count + 1);
		for (uint16_t i = 0; i < alert->count && !error; ++i) {
			struct iigs_item_template button = {.id = (uint16_t)(i + 1), .type = IIGS_ITEM_BUTTON,
				.description = room + (uint32_t)(sizeof(alert->message) + i * sizeof(alert->titles[0]))};
			SetRect(&button.rect, (short)(gap + i * (gap + width)), (short)(high - 7 - BUTTON_HEIGHT), (short)((i + 1) * (gap + width)),
				(short)(high - 7));
			error = iigs_dialog_add(call, managers, window, &button);
		}
		/* A click or a key that was there before is for an alert that the user sees. */
		const struct iigs_tool_argument dialog = {4, window};
		uint32_t none;
		uint16_t ignored;
		if (!error && iigs_tool_run(call, 0x1615, &dialog, 1, 0, &none, &ignored)) /* DrawDialog */
			error = iigs_dialog_ask(call, managers, 0, hit, &part);
		if (iigs_dialog_at(managers, window))
			iigs_dialog_close(call, window);
	}
	iigs_mm_dispose(managers->mm, block);
	return error;
}

static uint16_t alert_window(struct iigs_invocation *call, struct iigs_managers *managers, const uint8_t *bytes, uint32_t length,
	const struct strings *strings)
{
	enum { MOST_TEXT = 2 * (MOST_MESSAGE + MOST_BUTTONS * (MOST_TITLE + 1)) };
	struct alert *alert = calloc(1, sizeof(*alert));
	uint8_t text[MOST_TEXT];
	uint32_t at, made, from = 0;
	uint16_t hit = 0, error = 0;
	bool marked;
	if (!alert)
		return IIGS_MM_MEMORY;
	/* GUESS: nothing is shown for a string that is not one, or that has no button to end the alert with. */
	if (take_head(managers, bytes, length, &at, alert)) {
		const uint8_t separator = bytes[at++];
		substitute(managers->memory, bytes + at, length - at, strings, text, sizeof(text), &made);
		alert->length = take_part(text, made, &from, separator, alert->message, MOST_MESSAGE, &marked);
		while (alert->count < MOST_BUTTONS && from < made) {
			uint8_t *title = alert->titles[alert->count++];
			title[0] = (uint8_t)take_part(text, made, &from, separator, title + 1, MOST_TITLE, &marked);
			if (marked)
				alert->preferred = alert->count;
		}
		if (alert->count && !EmptyRect(&alert->rect))
			error = show(call, managers, alert, &hit);
	}
	free(alert);
	call->value = hit ? hit - 1u : 0;
	return error;
}

/* The errors of table 52-4 in words of ours. The program's resources come before them. */
static const char *error_string(uint16_t number)
{
	static const struct {
		uint8_t number;
		const char *words;
	} plain[] = {
		{0x00, "There was no error."}, {0x01, "The system has no call of this number."}, {0x04, "The number of parameters is wrong."},
		{0x07, "GS/OS cannot be called from within one of its calls."}, {0x10, "There is no such device."},
		{0x11, "There is no device of this number."}, {0x20, "The device does not know this request."},
		{0x21, "The device does not know this control or status call."}, {0x22, "A parameter of the call is wrong."},
		{0x23, "The character device has not been opened."}, {0x24, "The character device has been opened before."},
		{0x25, "There is no room for another interrupt handler."}, {0x26, "Something that the call needs is in use."},
		{0x27, "Reading or writing did not work."}, {0x28, "The device is not connected."}, {0x29, "The device's driver is busy."},
		{0x2b, "The disk is write-protected."}, {0x2c, "The number of bytes is wrong."}, {0x2d, "There is no block of this number."},
		{0x2e, "Another disk has been inserted."}, {0x2f, "The device is off, or has no disk."}, {0x40, "This is not a valid pathname."},
		{0x43, "There is no open file of this number."}, {0x44, "A folder of the path cannot be found."}, {0x45, "The disk cannot be found."},
		{0x46, "The file cannot be found."}, {0x47, "This name is already in use."}, {0x48, "The disk has no room left."},
		{0x49, "The main folder of the disk has no room left."}, {0x4a, "The version is not the right one."},
		{0x4b, "The file is stored in an unknown way."}, {0x4c, "The file ends here."}, {0x4d, "The position is outside of the file."},
		{0x4e, "The file may not be used in this way."}, {0x4f, "The result does not fit in its buffer."}, {0x50, "The file is open."},
		{0x51, "The folder is damaged."}, {0x52, "The disk has an unknown format."}, {0x53, "A parameter is outside of its range."},
		{0x54, "There is not enough memory."}, {0x57, "Two disks have the same name."}, {0x58, "The device has no blocks."},
		{0x59, "There is no such level."}, {0x5a, "The number of the block is too large."}, {0x5b, "The file cannot be moved to this path."},
		{0x5c, "The file is not a program."}, {0x5d, "This operating system is not supported."}, {0x5f, "The stack is full."},
		{0x60, "The data is not available."}, {0x61, "The folder has no more entries."}, {0x62, "The file system translator lacks this class of calls."},
		{0x63, "The file does not have the resource."}, {0x64, "The file system translator is not there."},
		{0x65, "The file system translator lacks this call."}, {0x66, "The file system translator returned a strange result."},
		{0x67, "There was an internal error."}, {0x68, "There is no room for another device."}, {0x69, "There is no room for another supervisor."},
		{0x70, "The file has a resource fork already."}, {0x71, "A file of this kind cannot have a resource fork."},
	};
	/* These have an icon or another button. */
	static const char *const others[] = {
		[0x80 - 0x72] = "32|The folder cannot be made: *0|^#1", "32|The file cannot be saved: *0|^#1", "32|You may not open this folder.|^#0",
		"32|The folder cannot be opened: *0|^#1", "32|A file cannot take the place of a folder.|^#1",
		"32|There is a file of this name already.|^#1|Replace", "42|There is not enough memory for this. *0 more would be needed.|^#1",
		"42|The disk cannot be initialized, because it is write-protected.|^#1", "32|The path is too long.|^#0", "34|The disk is write-protected.|^#1",
		"32|The disk has no room left.|^#1", "42|The main folder of the disk has no room left.|^#1",
		"42|The file has a copy protection and cannot be copied.|^#1", "32|There is no memory left.|^#0",
		"42|There is too little memory left for this. Please close windows and try it again.|^#0",
		"42|The item is locked and cannot get another name.|^#1", "42|Reading or writing on the disk did not work.|^#1",
		"32|The disk seems to be damaged.|^#1", "32|This is no ProDOS disk.|^#0", "32|There are no disks.|^#0", "36|Please insert the disk *0.|^#1",
	};
	_Static_assert(sizeof(others) / sizeof(*others) == 0x94 - 0x72 + 1, "up to $94");
	static char made[80];
	for (size_t i = 0; i < sizeof(plain) / sizeof(*plain); ++i) {
		if (plain[i].number == number) {
			snprintf(made, sizeof(made), "30|%s|^#0", plain[i].words);
			return made;
		}
	}
	if (number >= 0x80 && number <= 0x94)
		return others[number - 0x72];
	snprintf(made, sizeof(made), "30|Unknown error: $%04X|^#1", number);
	return made;
}

/* The string ends with a 0, but the numbers of a rectangle and of an icon can have bytes that are 0. */
static uint32_t string_length(const uint8_t *from, uint32_t size)
{
	uint32_t at = size && from[0] == '0' ? 9 : 1;
	if (at < size)
		at += from[at] == '1' ? 9 : 1;
	while (at < size && from[at])
		++at;
	return at < size ? at : size;
}

uint16_t iigs_alert_window(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_windows_enter(call);
	const bool about_error = call->report->number >> 8 == 0x62;
	if (call->report->number >> 8 == 0x60)
		return compile_text(call, managers);
	const struct strings strings = {.address = call->arguments[1], .counted = call->arguments[0] & 1, .single = about_error};
	const uint16_t number = about_error ? (uint16_t)call->arguments[2] : 0;
	uint8_t bytes[MOST_SOURCE];
	uint32_t address, size, length;
	uint16_t error = IIGS_MM_HANDLE;
	if (!about_error)
		error = iigs_reference(call, managers, call->arguments[0] >> 1 & 3, ALERT_STRING, call->arguments[2], &address, &size);
	else if (iigs_tool_present(call->dispatch, 0x1e))
		error = iigs_reference(call, managers, IIGS_BY_RESOURCE, ERROR_STRING, 0x07ff0000u | number, &address, &size);
	if (!error) {
		size = size < sizeof(bytes) ? size : (uint32_t)sizeof(bytes);
		length = string_length(managers->memory->ram + address, size);
		memcpy(bytes, managers->memory->ram + address, length);
	} else if (about_error && call->dispatch->result.stop == IIGS_DISPATCH_NONE) {
		const char *words = error_string(number);
		length = (uint32_t)strlen(words);
		memcpy(bytes, words, length);
	} else {
		/* "Errors: none" */
		return 0;
	}
	return alert_window(call, managers, bytes, length, &strings);
}
