// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// LineEdit (Toolbox Reference 1, chapter 10, and 3, chapter 34) over Darling's TextEdit, which draws into guest memory through the world of
// the port and with the port's font. The record and the text in guest memory are the state: a call reads them, lets TextEdit work and
// writes back what changed. The text boxes are laid out here, with QuickDraw II's text.
#include "iigs_managers.h"

#include <stdlib.h>
#include <string.h>

/* Edit record (figure 34-1) */
enum { EDIT_TEXT = 0, EDIT_LENGTH = 4, EDIT_MAX = 6, EDIT_DEST = 8, EDIT_VIEW = 0x10, EDIT_PORT = 0x18, EDIT_HEIGHT = 0x1c,
	EDIT_BASE = 0x1e, EDIT_START = 0x20, EDIT_END = 0x22, EDIT_ACTIVE = 0x24, EDIT_CARET = 0x28, EDIT_HILITE_HOOK = 0x2e,
	EDIT_CARET_HOOK = 0x32, EDIT_JUST = 0x36, EDIT_PASSWORD = 0x38, EDIT_SIZE = 0x3a };
#define PASSWORD_BIT 0x8000u /* of EDIT_MAX */
enum { SCRAP_MAX = 256 };
enum { STARTED_ALREADY = 0x1401, CANNOT_RESET = 0x1402, NOT_ACTIVE = 0x1403, SCRAP_TOO_BIG = 0x1404 };
/* The keys of table 10-3, as the Event Manager reports them */
enum { KEY_FORWARD_DELETE = 6, KEY_LEFT = 8, KEY_RIGHT = 0x15, KEY_CLEAR = 0x18, KEY_CLEAR_TO_END = 0x19, KEY_BACKSPACE = 0x7f };

struct iigs_line {
	struct iigs_line *next;
	uint32_t handle;
	TEHandle text;
	uint32_t click_time;
	int click_place;
	unsigned clicks;
};

static unsigned function(const struct iigs_invocation *call)
{
	return call->report->number >> 8;
}

static struct iigs_line *line_at(struct iigs_managers *managers, uint32_t handle)
{
	struct iigs_line *line = managers->lines.list;
	while (line && line->handle != handle)
		line = line->next;
	return line;
}

/* The record in guest memory, NULL when the program has disposed of it or made it small */
static uint8_t *record_of(struct iigs_managers *managers, const struct iigs_line *line)
{
	uint32_t address, size;
	if (!iigs_guest_block(managers->qd, line->handle, &address, &size) || size < EDIT_SIZE)
		return NULL;
	return managers->memory->ram + address;
}

struct session {
	struct iigs_managers *managers;
	struct iigs_line *line;
	struct iigs_draw draw;
	short old_file;
	uint32_t old_port;
	bool password;
	uint8_t real[SCRAP_MAX]; /* the text of a password field, whose TextEdit record has the echo characters */
	short length;
};

static short text_of(struct session *session, const uint8_t *record, uint8_t *text)
{
	uint32_t address, size, length = iigs_read(record + EDIT_LENGTH, 2);
	if (!iigs_guest_block(session->managers->qd, iigs_read(record + EDIT_TEXT, 4), &address, &size))
		return 0;
	length = length > size ? size : length;
	length = length > SCRAP_MAX ? SCRAP_MAX : length;
	memcpy(text, session->managers->memory->ram + address, length);
	return (short)length;
}

/* TextEdit gets what the guest's record says, and draws into the port of the record. */
static bool start(struct session *session, struct iigs_managers *managers, struct iigs_line *line)
{
	uint8_t *record = record_of(managers, line), shown[SCRAP_MAX];
	uint16_t error;
	*session = (struct session){.managers = managers, .line = line, .old_port = managers->qd->port};
	if (!record)
		return false;
	managers->qd->port = iigs_read(record + EDIT_PORT, 4);
	if (!iigs_draw_begin(managers->qd, &session->draw, &error)) {
		managers->qd->port = session->old_port;
		return false;
	}
	session->old_file = iigs_text_use(managers->qd, &session->draw);
	TEHandle text = line->text;
	(**text).inPort = GetQDGlobalsThePort();
	/* The record has a font and metrics of its own, those of the port that was current when it was made; they are the IIgs port's. */
	CGrafPtr port = GetQDGlobalsThePort();
	FontInfo info;
	GetFontInfo(&info);
	(**text).txFont = GetPortTextFont(port);
	(**text).txFace = GetPortTextFace(port);
	(**text).txSize = GetPortTextSize(port);
	(**text).fontAscent = info.ascent + info.leading;
	(**text).lineHeight = info.ascent + info.descent + info.leading;
	session->password = (iigs_read(record + EDIT_MAX, 2) & PASSWORD_BIT) != 0;
	session->length = text_of(session, record, session->real);
	memcpy(shown, session->real, sizeof(shown));
	if (session->password)
		memset(shown, (int)(iigs_read(record + EDIT_PASSWORD, 2) & 0xff), sizeof(shown));
	if ((**text).teLength != session->length || memcmp(*(**text).hText, shown, (size_t)session->length))
		TESetText(shown, session->length, text);
	short from = (short)iigs_read(record + EDIT_START, 2), to = (short)iigs_read(record + EDIT_END, 2);
	if ((**text).selStart != from || (**text).selEnd != to) {
		(**text).selStart = from < 0 ? 0 : from > session->length ? session->length : from;
		(**text).selEnd = to < (**text).selStart ? (**text).selStart : to > session->length ? session->length : to;
	}
	(**text).destRect = iigs_unpack_rect(record + EDIT_DEST);
	(**text).viewRect = iigs_unpack_rect(record + EDIT_VIEW);
	(**text).just = (short)iigs_read(record + EDIT_JUST, 2);
	TECalText(text);
	return true;
}

static void put_text(struct session *session, uint8_t *record, const uint8_t *text, short length)
{
	uint32_t address, size, most = iigs_read(record + EDIT_MAX, 2) & 0x7fff;
	if (!iigs_guest_block(session->managers->qd, iigs_read(record + EDIT_TEXT, 4), &address, &size))
		return;
	size = size > most ? most : size;
	if ((uint32_t)length > size)
		length = (short)size;
	memcpy(session->managers->memory->ram + address, text, (size_t)length);
	iigs_write(record + EDIT_LENGTH, 2, (uint16_t)length);
}

static void finish(struct session *session)
{
	TEHandle text = session->line->text;
	uint8_t *record = record_of(session->managers, session->line);
	if (record) {
		if (!session->password)
			put_text(session, record, (const uint8_t *)*(**text).hText, (**text).teLength);
		else
			put_text(session, record, session->real, session->length);
		iigs_write(record + EDIT_START, 2, (uint16_t)(**text).selStart);
		iigs_write(record + EDIT_END, 2, (uint16_t)(**text).selEnd);
		iigs_write(record + EDIT_ACTIVE, 2, (**text).active ? 0xffff : 0);
		iigs_write(record + EDIT_CARET, 2, (**text).caretState ? 0xffff : 0);
	}
	iigs_text_used(session->old_file);
	/* Editing does not move the program's pen. */
	Point pen = {(short)iigs_read(session->draw.port + PORT_PEN, 2), (short)iigs_read(session->draw.port + PORT_PEN + 2, 2)};
	MoveTo(pen.h, pen.v);
	iigs_draw_end(&session->draw);
	session->managers->qd->port = session->old_port;
}

/* Puts characters in place of the selection; both texts of a password field change alike. */
static void replace(struct session *session, const uint8_t *with, int length)
{
	TEHandle text = session->line->text;
	const uint8_t *record = record_of(session->managers, session->line);
	int from = (**text).selStart, to = (**text).selEnd, old = (**text).teLength;
	int most = record ? (int)(iigs_read(record + EDIT_MAX, 2) & 0x7fff) : 0;
	uint8_t shown[SCRAP_MAX];
	most = most > SCRAP_MAX ? SCRAP_MAX : most;
	if (length > most - (old - (to - from)))
		length = most - (old - (to - from));
	length = length < 0 ? 0 : length;
	if (session->password) {
		memmove(session->real + from + length, session->real + to, (size_t)(session->length - to));
		memcpy(session->real + from, with, (size_t)length);
		session->length = (short)(session->length - (to - from) + length);
	}
	memcpy(shown, with, (size_t)length);
	if (session->password)
		memset(shown, (int)(iigs_read(record + EDIT_PASSWORD, 2) & 0xff), sizeof(shown));
	TEDelete(text);
	if (length) {
		TEInsert(shown, length, text);
		TESetSelect(from + length, from + length, text);
	}
}

#pragma mark Calls

uint16_t iigs_line_new(struct iigs_managers *managers, const Rect *dest, const Rect *view, uint16_t most, uint32_t *handle)
{
	struct iigs_line *line = calloc(1, sizeof(*line));
	uint32_t address, size, text = 0;
	uint16_t error;
	int16_t info[4];
	if (!line)
		return IIGS_MM_MEMORY;
	error = iigs_mm_allocate(managers->mm, EDIT_SIZE, managers->lines.owner, 0, 0, &line->handle);
	if (!error && (error = iigs_mm_allocate(managers->mm, (most & 0x7fff) ? most & 0x7fff : 1, managers->lines.owner, 0, 0, &text)))
		iigs_mm_dispose(managers->mm, line->handle);
	if (error) {
		free(line);
		return error;
	}
	line->text = TENew(dest, view);
	if (!line->text || !iigs_guest_block(managers->qd, line->handle, &address, &size)) {
		iigs_mm_dispose(managers->mm, text);
		iigs_mm_dispose(managers->mm, line->handle);
		if (line->text)
			TEDispose(line->text);
		free(line);
		return IIGS_MM_MEMORY;
	}
	/* One line, which may be longer than its rectangle */
	(**line->text).crOnly = -1;
	uint8_t *record = managers->memory->ram + address;
	memset(record, 0, EDIT_SIZE);
	iigs_write(record + EDIT_TEXT, 4, text);
	iigs_write(record + EDIT_MAX, 2, most);
	iigs_pack_rect(record + EDIT_DEST, dest);
	iigs_pack_rect(record + EDIT_VIEW, view);
	iigs_write(record + EDIT_PORT, 4, managers->qd->port);
	iigs_text_info(managers->qd, info);
	iigs_write(record + EDIT_HEIGHT, 2, (uint16_t)(info[0] + info[1] + info[3]));
	iigs_write(record + EDIT_BASE, 2, (uint16_t)(info[0] + info[3]));
	iigs_write(record + EDIT_PASSWORD, 2, '*');
	line->next = managers->lines.list;
	managers->lines.list = line;
	*handle = line->handle;
	return 0;
}

void iigs_line_dispose(struct iigs_managers *managers, uint32_t handle)
{
	struct iigs_line **link = &managers->lines.list, *line;
	while (*link && (*link)->handle != handle)
		link = &(*link)->next;
	if (!(line = *link))
		return;
	*link = line->next;
	const uint8_t *record = record_of(managers, line);
	if (record) {
		iigs_mm_dispose(managers->mm, iigs_read(record + EDIT_TEXT, 4));
		iigs_mm_dispose(managers->mm, handle);
	}
	(**line->text).active = 0;
	TEDispose(line->text);
	free(line);
}

void iigs_lines_close(struct iigs_managers *managers)
{
	while (managers->lines.list)
		iigs_line_dispose(managers, managers->lines.list->handle);
	if (managers->lines.scrap)
		iigs_mm_dispose(managers->mm, managers->lines.scrap);
	managers->lines.scrap = 0;
	managers->lines.started = false;
}

static uint16_t set_scrap(struct iigs_managers *managers, const uint8_t *text, uint32_t length)
{
	uint32_t address, size;
	length = length > SCRAP_MAX ? SCRAP_MAX : length;
	uint16_t error = iigs_resize(managers->qd, managers->lines.scrap, SCRAP_MAX);
	if (error || !iigs_guest_block(managers->qd, managers->lines.scrap, &address, &size))
		return error;
	if (text)
		memcpy(managers->memory->ram + address, text, length);
	managers->lines.scrap_length = (uint16_t)length;
	return 0;
}

static uint16_t life(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	switch (function(call)) {
	case 0x02: {
		if (managers->lines.started)
			return STARTED_ALREADY;
		managers->lines.owner = (uint16_t)call->arguments[0];
		managers->lines.scrap_length = 0;
		uint16_t error = iigs_mm_allocate(managers->mm, SCRAP_MAX, managers->lines.owner, 0, 0, &managers->lines.scrap);
		managers->lines.started = !error;
		return error;
	}
	case 0x03:
		if (!managers->lines.started)
			return NOT_ACTIVE;
		iigs_lines_close(managers);
		return 0;
	case 0x05: return managers->lines.started ? CANNOT_RESET : 0;
	case 0x06: call->value = managers->lines.started ? 0xffff : 0; return 0;
	}
	return 0;
}

static uint16_t new_line(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	Rect dest, view;
	if (!managers->lines.started)
		return NOT_ACTIVE;
	if (!iigs_get_rect(managers->memory, call->arguments[0], &dest) || !iigs_get_rect(managers->memory, call->arguments[1], &view))
		return iigs_bad_pointer(call);
	uint32_t handle = 0;
	uint16_t error = iigs_line_new(managers, &dest, &view, (uint16_t)call->arguments[2], &handle);
	call->value = handle;
	return error;
}

void iigs_line_set_text(struct iigs_managers *managers, uint32_t handle, const uint8_t *text, uint32_t length)
{
	struct iigs_line *line = line_at(managers, handle);
	uint8_t *record = line ? record_of(managers, line) : NULL;
	struct session session = {.managers = managers, .line = line};
	if (!record)
		return;
	put_text(&session, record, text, (short)(length > SCRAP_MAX ? SCRAP_MAX : length));
	uint16_t now = (uint16_t)iigs_read(record + EDIT_LENGTH, 2);
	iigs_write(record + EDIT_START, 2, now);
	iigs_write(record + EDIT_END, 2, now);
}

void iigs_line_text(struct iigs_managers *managers, uint32_t handle, uint8_t string[256])
{
	struct iigs_line *line = line_at(managers, handle);
	const uint8_t *record = line ? record_of(managers, line) : NULL;
	uint32_t address, size;
	string[0] = 0;
	if (!record || !iigs_guest_block(managers->qd, (uint32_t)iigs_read(record + EDIT_TEXT, 4), &address, &size))
		return;
	uint32_t length = (uint32_t)iigs_read(record + EDIT_LENGTH, 2);
	length = length > size ? size : length;
	string[0] = (uint8_t)(length > 255 ? 255 : length);
	memcpy(string + 1, managers->memory->ram + address, string[0]);
}

void iigs_line_place(struct iigs_managers *managers, uint32_t handle, const Rect *rect)
{
	struct iigs_line *line = line_at(managers, handle);
	uint8_t *record = line ? record_of(managers, line) : NULL;
	if (!record)
		return;
	iigs_pack_rect(record + EDIT_DEST, rect);
	iigs_pack_rect(record + EDIT_VIEW, rect);
}

/* What needs no drawing */
static uint16_t field(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	unsigned number = function(call);
	uint32_t handle = call->arguments[call->report->call->parameter_count - 1];
	struct iigs_line *line = line_at(managers, handle);
	uint8_t *record = line ? record_of(managers, line) : NULL;
	if (!record)
		return 0;
	switch (number) {
	case 0x0a: iigs_line_dispose(managers, handle); break;
	case 0x0b:
		if (!iigs_guest_range(managers->memory, call->arguments[0], (uint16_t)call->arguments[1], false))
			return iigs_bad_pointer(call);
		iigs_line_set_text(managers, handle, managers->memory->ram + call->arguments[0], (uint16_t)call->arguments[1]);
		break;
	/* GUESS: the program's own drawing of the caret and of the selection is kept in the record and not called. */
	case 0x1e: iigs_write(record + EDIT_HILITE_HOOK, 4, call->arguments[0]); break;
	case 0x1f: iigs_write(record + EDIT_CARET_HOOK, 4, call->arguments[0]); break;
	case 0x21: iigs_write(record + EDIT_JUST, 2, call->arguments[0]); break;
	case 0x22: call->value = iigs_read(record + EDIT_TEXT, 4); break;
	case 0x23: call->value = iigs_read(record + EDIT_LENGTH, 2); break;
	}
	return 0;
}

/* A password field is one word, so that nothing shows where its spaces are. GUESS: the manual does not say. */
static bool in_word(const struct session *session, int place)
{
	return session->password || session->real[place] > ' ';
}

/* Where an arrow key goes from a place (table 10-3) */
static int moved(const struct session *session, int place, bool right, uint16_t modifiers)
{
	int length = session->length;
	if (modifiers & cmdKey)
		return right ? length : 0;
	if (!(modifiers & optionKey))
		return right ? (place < length ? place + 1 : length) : place > 0 ? place - 1 : 0;
	if (right) {
		while (place < length && in_word(session, place))
			++place;
		while (place < length && !in_word(session, place))
			++place;
	} else {
		while (place > 0 && !in_word(session, place - 1))
			--place;
		while (place > 0 && in_word(session, place - 1))
			--place;
	}
	return place;
}

static void key(struct session *session, uint8_t character, uint16_t modifiers)
{
	TEHandle text = session->line->text;
	int from = (**text).selStart, to = (**text).selEnd, length = (**text).teLength;
	switch (character) {
	case KEY_LEFT:
	case KEY_RIGHT: {
		bool right = character == KEY_RIGHT;
		if (modifiers & shiftKey) {
			/* The end that moves is the one the key goes to. GUESS: the manual does not say which end that is. */
			if (right)
				to = moved(session, to, true, modifiers);
			else
				from = moved(session, from, false, modifiers);
			TESetSelect(from, to, text);
			return;
		}
		int place = from != to && !(modifiers & (cmdKey | optionKey)) ? (right ? to : from)
			: moved(session, right ? to : from, right, modifiers);
		TESetSelect(place, place, text);
		return;
	}
	case KEY_BACKSPACE:
		if (from == to && from > 0)
			TESetSelect(from - 1, from, text);
		replace(session, NULL, 0);
		return;
	case KEY_FORWARD_DELETE:
	case KEY_CLEAR:
	case KEY_CLEAR_TO_END:
		if (from == to)
			TESetSelect(character == KEY_CLEAR ? 0 : from, character == KEY_FORWARD_DELETE && to < length ? to + 1 : length, text);
		replace(session, NULL, 0);
		return;
	}
	replace(session, &character, 1);
}

/* What a click selects at a place: nothing, a word with the spaces after it, or the line */
static void unit(const struct session *session, unsigned clicks, int *from, int *to)
{
	if (clicks > 2) {
		*from = 0;
		*to = session->length;
	} else if (clicks == 2) {
		while (*from > 0 && in_word(session, *from - 1))
			--*from;
		while (*to < session->length && in_word(session, *to))
			++*to;
		while (*to < session->length && !in_word(session, *to))
			++*to;
	}
}

/* The selection from what the click has selected to the place of the mouse */
static void follow(struct session *session, Point where, int first, int last)
{
	TEHandle text = session->line->text;
	int from = TEGetOffset(where, text), to = from;
	unit(session, session->line->clicks, &from, &to);
	from = from < first ? from : first;
	to = to > last ? to : last;
	if (from != (**text).selStart || to != (**text).selEnd)
		TESetSelect(from, to, text);
}

/* TextEdit's own click selects words without their spaces, and no lines. */
static void click(struct session *session, const struct iigs_event *event)
{
	struct iigs_line *line = session->line;
	TEHandle text = line->text;
	Rect bounds = session->draw.world->loc.bounds;
	Point where = {(short)(event->where.v + bounds.top), (short)(event->where.h + bounds.left)};
	if (!PtInRect(where, &(**text).viewRect))
		return;
	int place = TEGetOffset(where, text), first = place, last = place;
	if (event->modifiers & shiftKey) {
		/* GUESS: the end of the selection that is nearer to the click moves; the manual does not say which. */
		int from = (**text).selStart, to = (**text).selEnd;
		first = last = abs(place - from) < abs(place - to) ? to : from;
		line->clicks = 1;
	} else {
		bool again = line->clicks && event->when - line->click_time < GetDblTime() && place == line->click_place;
		line->clicks = again ? line->clicks + 1 : 1;
		unit(session, line->clicks, &first, &last);
	}
	line->click_time = event->when;
	line->click_place = place;
	follow(session, where, first, last);
	while (StillDown()) {
		GetMouse(&where);
		follow(session, where, first, last);
	}
	/* A quick click: where it ended is in the queue already. */
	Point release = event->where;
	iigs_event_click_over(session->managers, &release);
	if (release.h != event->where.h || release.v != event->where.v)
		follow(session, (Point){(short)(release.v + bounds.top), (short)(release.h + bounds.left)}, first, last);
}

uint16_t iigs_line_do(struct iigs_managers *managers, uint32_t handle, enum iigs_line_action action, const struct iigs_event *event)
{
	struct iigs_line *line = line_at(managers, handle);
	struct session session;
	uint16_t error = 0;
	if (!line || !start(&session, managers, line))
		return 0;
	switch (action) {
	case IIGS_LINE_IDLE: TEIdle(line->text); break;
	case IIGS_LINE_ACTIVATE:
		if (!(**line->text).active)
			TEActivate(line->text);
		break;
	case IIGS_LINE_DEACTIVATE: TEDeactivate(line->text); break;
	case IIGS_LINE_UPDATE: {
		Rect view = (**line->text).viewRect;
		TEUpdate(&view, line->text);
		break;
	}
	case IIGS_LINE_KEY: key(&session, (uint8_t)event->message, event->modifiers); break;
	case IIGS_LINE_CLICK: click(&session, event); break;
	case IIGS_LINE_SELECT_ALL: TESetSelect(0, session.length, line->text); break;
	case IIGS_LINE_CUT:
	case IIGS_LINE_COPY: {
		/* GUESS: nothing is taken from a password field, and nothing is cut out of it. The manual does not say; other programs could read
		 * the text in the clipboard, and macOS does not copy from its secure fields either.
		 */
		if (session.password)
			break;
		short from = (**line->text).selStart, to = (**line->text).selEnd;
		error = set_scrap(managers, session.real + from, (uint32_t)(to - from));
		if (action == IIGS_LINE_CUT && !error)
			replace(&session, NULL, 0);
		break;
	}
	case IIGS_LINE_PASTE: {
		uint32_t address, size = 0;
		uint8_t text[SCRAP_MAX];
		if (iigs_guest_block(managers->qd, managers->lines.scrap, &address, &size)) {
			size = managers->lines.scrap_length < size ? managers->lines.scrap_length : size;
			size = size > SCRAP_MAX ? SCRAP_MAX : size;
			memcpy(text, managers->memory->ram + address, size);
		}
		replace(&session, text, (int)size);
		break;
	}
	case IIGS_LINE_DELETE: replace(&session, NULL, 0); break;
	}
	finish(&session);
	return error;
}

void iigs_line_move(struct iigs_managers *managers, uint32_t handle, short h, short v)
{
	struct iigs_line *line = line_at(managers, handle);
	uint8_t *record = line ? record_of(managers, line) : NULL;
	static const unsigned fields[] = {EDIT_DEST, EDIT_VIEW};
	for (unsigned i = 0; record && i < 2; ++i) {
		Rect rect = iigs_unpack_rect(record + fields[i]);
		OffsetRect(&rect, h, v);
		iigs_pack_rect(record + fields[i], &rect);
	}
}

void iigs_line_select(struct iigs_managers *managers, uint32_t handle, uint16_t from, uint16_t to)
{
	struct iigs_line *line = line_at(managers, handle);
	struct session session;
	if (!line || !start(&session, managers, line))
		return;
	TESetSelect(from > SCRAP_MAX ? SCRAP_MAX : from, to > SCRAP_MAX ? SCRAP_MAX : to, line->text);
	finish(&session);
}

static uint16_t edit(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	unsigned number = function(call);
	struct iigs_line *line = line_at(managers, call->arguments[call->report->call->parameter_count - 1]);
	struct session session;
	struct iigs_event event = {0};
	uint8_t bytes[IIGS_EVENT_SIZE];
	if (!line)
		return 0;
	switch (number) {
	case 0x0c: iigs_line_do(managers, line->handle, IIGS_LINE_IDLE, NULL); return 0;
	case 0x0f: iigs_line_do(managers, line->handle, IIGS_LINE_ACTIVATE, NULL); return 0;
	case 0x10: iigs_line_do(managers, line->handle, IIGS_LINE_DEACTIVATE, NULL); return 0;
	case 0x17: iigs_line_do(managers, line->handle, IIGS_LINE_UPDATE, NULL); return 0;
	case 0x12: return iigs_line_do(managers, line->handle, IIGS_LINE_CUT, NULL);
	case 0x13: return iigs_line_do(managers, line->handle, IIGS_LINE_COPY, NULL);
	case 0x14: return iigs_line_do(managers, line->handle, IIGS_LINE_PASTE, NULL);
	case 0x15: return iigs_line_do(managers, line->handle, IIGS_LINE_DELETE, NULL);
	case 0x0e: iigs_line_select(managers, line->handle, (uint16_t)call->arguments[0], (uint16_t)call->arguments[1]); return 0;
	case 0x0d:
		if (!iigs_guest_read(managers->memory, call->arguments[0], bytes, sizeof(bytes)))
			return iigs_bad_pointer(call);
		iigs_event_unpack(bytes, &event);
		iigs_line_do(managers, line->handle, IIGS_LINE_CLICK, &event);
		return 0;
	case 0x11:
		event.message = call->arguments[0] & 0xff;
		event.modifiers = (uint16_t)call->arguments[1];
		iigs_line_do(managers, line->handle, IIGS_LINE_KEY, &event);
		return 0;
	}
	/* LEInsert: before the selection, which stays on the same characters */
	int length = (uint16_t)call->arguments[1];
	if (!iigs_guest_range(managers->memory, call->arguments[0], (uint32_t)length, false))
		return iigs_bad_pointer(call);
	if (!start(&session, managers, line))
		return 0;
	short from = (**line->text).selStart, to = (**line->text).selEnd, before = (**line->text).teLength;
	TESetSelect(from, from, line->text);
	replace(&session, managers->memory->ram + call->arguments[0], length > SCRAP_MAX ? SCRAP_MAX : length);
	short added = (short)((**line->text).teLength - before);
	TESetSelect(from + added, to + added, line->text);
	finish(&session);
	return 0;
}

/* LEClassifyKey (System 6.0.1 Programmer's Reference, "New Line Edit Calls") */
static uint16_t classify(struct iigs_invocation *call)
{
	struct iigs_managers *managers = call->context;
	struct iigs_event event;
	uint8_t bytes[IIGS_EVENT_SIZE];
	if (!iigs_guest_read(managers->memory, call->arguments[0], bytes, sizeof(bytes)))
		return iigs_bad_pointer(call);
	iigs_event_unpack(bytes, &event);
	if (event.what != keyDown && event.what != autoKey)
		return 0;
	uint8_t character = (uint8_t)event.message, letter = character | 0x20;
	bool special = character == KEY_LEFT || character == KEY_RIGHT || character == KEY_BACKSPACE || character == KEY_FORWARD_DELETE ||
		character == KEY_CLEAR || character == KEY_CLEAR_TO_END;
	call->value = 1u | (special ? 0x8000u : 0) | (character >= '0' && character <= '9' ? 0x4000u : 0) |
		(letter >= 'a' && letter <= 'f' ? 0x2000u : 0) | (letter >= 'a' && letter <= 'z' ? 0x1000u : 0) |
		(character >= ' ' && character != KEY_BACKSPACE ? 0x800u : 0);
	return 0;
}

static uint16_t scrap(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	uint32_t address, size;
	if (!managers->lines.started)
		return NOT_ACTIVE;
	switch (function(call)) {
	case 0x19: {
		/* The desk scrap is Darling's. */
		ScrapRef desk = NULL;
		Size length = 0;
		uint8_t text[SCRAP_MAX];
		if (GetCurrentScrap(&desk) != noErr || GetScrapFlavorSize(desk, kScrapFlavorTypeText, &length) != noErr)
			return set_scrap(managers, NULL, 0);
		if (length > SCRAP_MAX)
			return SCRAP_TOO_BIG;
		if (GetScrapFlavorData(desk, kScrapFlavorTypeText, &length, text) != noErr)
			length = 0;
		return set_scrap(managers, text, (uint32_t)length);
	}
	case 0x1a: {
		ScrapRef desk = NULL;
		if (iigs_guest_block(managers->qd, managers->lines.scrap, &address, &size) && ClearCurrentScrap() == noErr &&
			GetCurrentScrap(&desk) == noErr)
			PutScrapFlavor(desk, kScrapFlavorTypeText, kScrapFlavorMaskNone,
				managers->lines.scrap_length < size ? managers->lines.scrap_length : size, managers->memory->ram + address);
		return 0;
	}
	case 0x1b: call->value = managers->lines.scrap; return 0;
	case 0x1c: call->value = managers->lines.scrap_length; return 0;
	default: return set_scrap(managers, NULL, call->arguments[0]);
	}
}

#pragma mark Text boxes

/* What the embedded changes of table 10-4 set */
struct look {
	bool installed; /* a font by its ID; otherwise it is the one that the port had */
	uint32_t font;
	uint16_t face, fore, back;
	int just, left, right, extra;
};

struct box {
	struct iigs_managers *managers;
	const uint8_t *text;
	uint32_t length;
	bool wrap; /* LETextBox2: lines end at the edge too, and the changes count */
	uint8_t port[PORT_SIZE];
	struct look look, present; /* what the text says, and which font the port has */
	uint16_t error;
};

struct box_line {
	uint32_t end;
	int width, ascent, descent, leading;
	unsigned spaces;
	bool full; /* it ends at the edge */
};

static void put_word(struct iigs_qd *qd, unsigned at, uint16_t value)
{
	uint8_t bytes[2];
	iigs_write(bytes, 2, value);
	iigs_guest_write(qd->memory, qd->port + at, bytes, 2);
}

static void apply(struct box *box)
{
	struct iigs_qd *qd = box->managers->qd;
	const struct look *look = &box->look;
	if ((look->installed != box->present.installed || look->font != box->present.font) && !box->error) {
		if (look->installed)
			box->error = iigs_font_install(box->managers, look->font);
		else
			iigs_guest_write(qd->memory, qd->port + PORT_FONT, box->port + PORT_FONT, PORT_TEXT_FACE - PORT_FONT);
		box->present = *look;
	}
	put_word(qd, PORT_TEXT_FACE, look->face);
	put_word(qd, PORT_FORE, look->fore);
	put_word(qd, PORT_BACK, look->back);
}

/* Takes the change at the place of a $01 and gives its length. GUESS: of a change that is not whole or not known, only the $01 is passed
 * over.
 */
static uint32_t change(struct box *box, uint32_t at)
{
	const uint8_t *text = box->text + at;
	struct look *look = &box->look;
	uint32_t left = box->length - at;
	if (left < 4)
		return 1;
	uint16_t value = (uint16_t)iigs_read(text + 2, 2);
	switch (text[1]) {
	case 'S': look->face = value; break;
	case 'C': look->fore = value; break;
	case 'B': look->back = value; break;
	case 'J': look->just = (int16_t)value; break;
	case 'L': look->left = (int16_t)value; break;
	case 'M': look->right = (int16_t)value; break;
	case 'X': look->extra = (int16_t)value; break;
	case 'F':
		if (left < 6)
			return 1;
		/* GUESS: without the Font Manager, which the manual asks for here, the font stays. */
		if (box->managers->fonts.started) {
			look->font = iigs_read(text + 2, 4);
			look->face = text[4];
			look->installed = true;
		}
		apply(box);
		return 6;
	default: return 1;
	}
	apply(box);
	return 4;
}

static int width_of(const struct box *box, uint32_t at, uint32_t length)
{
	int16_t width = 0;
	if (length)
		iigs_text_width(box->managers->qd, box->text + at, length, &width);
	return width;
}

/* The characters from a place on that have one look, up to the next space */
static uint32_t word_length(const struct box *box, uint32_t at)
{
	uint32_t from = at;
	while (at < box->length && box->text[at] != '\r' && box->text[at] != ' ' && !(box->wrap && box->text[at] == 1))
		++at;
	return at - from;
}

static void count_font(const struct box *box, struct box_line *line)
{
	int16_t info[4];
	iigs_text_info(box->managers->qd, info);
	line->ascent = info[0] > line->ascent ? info[0] : line->ascent;
	line->descent = info[1] > line->descent ? info[1] : line->descent;
	line->leading = info[3] > line->leading ? info[3] : line->leading;
}

/* The line that begins here: up to a return, or to the spaces before the word that does not fit. A word that is alone on its line and does
 * not fit is split. GUESS: the spaces before that word are not drawn on the next line; the manual does not say what becomes of them.
 */
static struct box_line measure(struct box *box, uint32_t begin, int room)
{
	struct box_line line = {0}, last = {0};
	uint32_t at = begin;
	count_font(box, &line);
	while (at < box->length && box->text[at] != '\r') {
		if (box->wrap && box->text[at] == 1) {
			at += change(box, at);
			count_font(box, &line);
			continue;
		}
		if (box->text[at] == ' ') {
			if (at == begin || box->text[at - 1] != ' ') {
				last = line;
				last.end = at;
			}
			line.width += width_of(box, at++, 1);
			++line.spaces;
			continue;
		}
		uint32_t size = word_length(box, at);
		int width = width_of(box, at, size);
		if (box->wrap && line.width + width > room) {
			if (last.end <= begin) {
				last = line;
				while (size > 1 && line.width + width_of(box, at, size) > room)
					--size;
				if (at == begin || line.width + width_of(box, at, size) <= room) {
					last.width += width_of(box, at, size);
					at += size;
				}
				last.end = at;
			}
			last.full = true;
			return last;
		}
		line.width += width;
		at += size;
	}
	line.end = at;
	return line;
}

/* Draws the line; a filled one shares slack among its spaces. */
static void draw_line(struct box *box, uint32_t at, const struct box_line *line, int left, int base, int slack)
{
	struct iigs_qd *qd = box->managers->qd;
	unsigned passed = 0;
	while (at < line->end && !box->error) {
		if (box->wrap && box->text[at] == 1) {
			at += change(box, at);
			continue;
		}
		uint32_t size = word_length(box, at);
		size += at + size < line->end && box->text[at + size] == ' ';
		size = size > line->end - at ? line->end - at : size;
		iigs_put_point(qd->memory, qd->port + PORT_PEN, (Point){(short)base, (short)left});
		box->error = iigs_text_draw(qd, box->text + at, size);
		left += width_of(box, at, size);
		at += size;
		if (slack && line->spaces && box->text[at - 1] == ' ') {
			++passed;
			left += slack * (int)passed / (int)line->spaces - slack * (int)(passed - 1) / (int)line->spaces;
		}
	}
}

uint16_t iigs_text_box(struct iigs_invocation *call, struct iigs_managers *managers, const uint8_t *text, uint32_t length, const Rect *rect,
	int just, bool wrap)
{
	struct iigs_qd *qd = managers->qd;
	struct box box = {.managers = managers, .text = text, .length = length, .wrap = wrap};
	struct iigs_draw draw;
	if (!qd->started)
		return 0x0403;
	if (!iigs_guest_read(qd->memory, qd->port, box.port, sizeof(box.port)))
		return iigs_bad_pointer(call);
	if (!iigs_draw_begin(qd, &draw, &box.error))
		return box.error;
	RectRgn(qd->drawn, rect);
	EraseRect(rect);
	iigs_draw_end(&draw);
	/* The text is clipped to the box: the port's clip is smaller for the time. */
	uint32_t clip = iigs_read(box.port + PORT_CLIP, 4), at = 0;
	RgnHandle old = NewRgn(), small = NewRgn();
	iigs_get_region(qd, clip, old);
	RectRgn(small, rect);
	SectRgn(small, old, small);
	box.error = iigs_put_region(qd, clip, small);
	box.look = (struct look){.face = (uint16_t)iigs_read(box.port + PORT_TEXT_FACE, 2), .fore = (uint16_t)iigs_read(box.port + PORT_FORE, 2),
		.back = (uint16_t)iigs_read(box.port + PORT_BACK, 2), .just = just};
	int top = rect->top;
	while (!box.error && at < length && top < rect->bottom) {
		/* Changes at the start of a line count for the whole line. */
		while (wrap && at < length && text[at] == 1)
			at += change(&box, at);
		const struct look look = box.look;
		int room = rect->right - rect->left - look.left - look.right;
		struct box_line line = measure(&box, at, room);
		box.look = look;
		apply(&box);
		int left = rect->left + look.left, slack = room - line.width;
		if (look.just == 1)
			left += slack / 2;
		else if (look.just == -1)
			left += slack;
		draw_line(&box, at, &line, left, top + line.leading + line.ascent, look.just == 2 && line.full && slack > 0 ? slack : 0);
		at = line.end;
		if (line.full)
			while (at < length && text[at] == ' ')
				++at;
		else if (at < length)
			++at; /* the return */
		int height = line.ascent + line.descent + line.leading + look.extra;
		if (height <= 0)
			break;
		top += height;
	}
	iigs_put_region(qd, clip, old);
	DisposeRgn(old);
	DisposeRgn(small);
	/* Pen, font, style and colors are the port's own again. */
	iigs_guest_write(qd->memory, qd->port + PORT_PEN, box.port + PORT_PEN, 4);
	iigs_guest_write(qd->memory, qd->port + PORT_FONT, box.port + PORT_FONT, PORT_TEXT_MODE - PORT_FONT);
	iigs_guest_write(qd->memory, qd->port + PORT_FORE, box.port + PORT_FORE, 4);
	return box.error;
}

static uint16_t text_box(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	uint32_t length = (uint16_t)call->arguments[1];
	Rect rect;
	length = length > 0x7fff ? 0x7fff : length; /* the manual's largest one */
	if (!iigs_guest_range(managers->memory, call->arguments[0], length, false) ||
		!iigs_get_rect(managers->memory, call->arguments[2], &rect))
		return iigs_bad_pointer(call);
	/* A copy, because the text could lie on the screen or in the port */
	uint8_t *text = malloc(length + 1);
	if (!text)
		return IIGS_MM_MEMORY;
	memcpy(text, managers->memory->ram + call->arguments[0], length);
	uint16_t error = iigs_text_box(call, managers, text, length, &rect, (int16_t)call->arguments[3], function(call) == 0x20);
	free(text);
	return error;
}

static const iigs_handler handlers[] = {
	[0x01] = life, [0x02] = life, [0x03] = life, [0x05] = life, [0x06] = life, [0x09] = new_line, [0x0a] = field, [0x0b] = field,
	[0x0c] = edit, [0x0d] = edit, [0x0e] = edit, [0x0f] = edit, [0x10] = edit, [0x11] = edit, [0x12] = edit, [0x13] = edit, [0x14] = edit,
	[0x15] = edit, [0x16] = edit, [0x17] = edit, [0x18] = text_box, [0x19] = scrap, [0x1a] = scrap, [0x1b] = scrap, [0x1c] = scrap,
	[0x1d] = scrap, [0x1e] = field, [0x1f] = field, [0x20] = text_box, [0x21] = field, [0x22] = field, [0x23] = field, [0x25] = classify,
};
const struct iigs_handler_table iigs_line_handlers = IIGS_HANDLER_TABLE(handlers);
