// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Event Manager (Toolbox Reference 1, chapter 7, and 3, chapter 31). Mouse and keyboard events come from Darling's Event Manager in
// the order it has them and go into a queue of our own, because the calls here do with the queue what the Macintosh has no calls for: a
// limit of automatic keys, and a size at which the oldest event goes. Activate and update events stay with Darling.
#include "iigs_managers.h"
#include "iigs_tools_internal.h"

#include <stdlib.h>
#include <string.h>

enum {
	DUPLICATE = 0x0601, RESET = 0x0602, NOT_ACTIVE = 0x0603, BAD_CODE = 0x0604, BAD_BUTTON = 0x0605, QUEUE_TOO_LARGE = 0x0606,
	NO_MEMORY = 0x0607,
};
enum { QUEUE_MAX = 3639, QUEUE_DEFAULT = 20 };
enum { CHANGED = 2 };
enum { KEY_DOWN = 3, AUTO_KEY = 5, SECOND_BUTTON_UP = 0x40, KEYPAD = 0x2000 };
enum { LOW_LEVEL = mDownMask | mUpMask | keyDownMask | autoKeyMask, WINDOW_EVENTS = updateMask | activMask };

static struct iigs_managers *managers_of(const struct iigs_invocation *call)
{
	return call->context;
}

static unsigned function(const struct iigs_invocation *call)
{
	return call->report->number >> 8;
}

void iigs_event_pack(uint8_t *bytes, const struct iigs_event *event)
{
	iigs_write(bytes, 2, event->what);
	iigs_write(bytes + 2, 4, event->message);
	iigs_write(bytes + 6, 4, event->when);
	iigs_write(bytes + 10, 2, (uint16_t)event->where.v);
	iigs_write(bytes + 12, 2, (uint16_t)event->where.h);
	iigs_write(bytes + 14, 2, event->modifiers);
}

void iigs_event_unpack(const uint8_t *bytes, struct iigs_event *event)
{
	event->what = (uint16_t)iigs_read(bytes, 2);
	event->message = iigs_read(bytes + 2, 4);
	event->when = iigs_read(bytes + 6, 4);
	event->where = (Point){(short)iigs_read(bytes + 10, 2), (short)iigs_read(bytes + 12, 2)};
	event->modifiers = (uint16_t)iigs_read(bytes + 14, 2);
}

static void enqueue(struct iigs_managers *managers, const struct iigs_event *event)
{
	uint32_t count = managers->events.count;
	if (count == managers->events.size) {
		memmove(managers->events.queue, managers->events.queue + 1, (count - 1) * sizeof(*event));
		--count;
	}
	managers->events.queue[count] = *event;
	managers->events.count = count + 1;
}

/* An automatic key is kept only while there are few of them, so that a slow program does not go on after the key is up. */
static bool wanted(const struct iigs_managers *managers, uint16_t what)
{
	if (!(managers->events.mask & 1u << what))
		return false;
	if (what != AUTO_KEY || !managers->events.count)
		return true;
	uint32_t keys = 0;
	for (uint32_t i = 0; i < managers->events.count; ++i)
		keys += managers->events.queue[i].what == AUTO_KEY;
	return keys < managers->events.limit;
}

/* The keyboards give other codes to a few keys. GUESS: the manual names no table; these are the codes of the Apple II keyboard. */
static uint8_t key_code(uint32_t message)
{
	switch (message >> 8 & 0xff) {
	case 0x33: return 0x7f; /* Delete */
	case 0x47: return 0x18; /* Clear */
	case 0x4c: return 0x0d; /* Enter */
	case 0x7b: return 0x08; /* Left */
	case 0x7c: return 0x15; /* Right */
	case 0x7d: return 0x0a; /* Down */
	case 0x7e: return 0x0b; /* Up */
	default: return (uint8_t)message;
	}
}

static bool on_keypad(uint32_t message)
{
	uint32_t key = message >> 8 & 0xff;
	return key >= 0x41 && key <= 0x5c;
}

/* Darling's pointer leaves the screen when it leaves the window; the guest's mouse stops at its clamps, and at the edge of the screen. */
static Point limited(const struct iigs_managers *managers, Point where)
{
	const uint16_t *clamps = managers->dispatch->tools->mouse_clamp;
	int right = clamps[1] < 320 ? 319 : 639, bottom = 199;
	if (!managers->events.started)
		return where;
	where.h = (short)iigs_mouse_between((uint16_t)(where.h > right ? right : where.h), clamps);
	where.v = (short)iigs_mouse_between((uint16_t)(where.v > bottom ? bottom : where.v), clamps + 2);
	return where;
}

uint32_t iigs_event_ticks(const struct iigs_managers *managers)
{
	const struct iigs_tools_host *host = &managers->dispatch->tools->host;
	return host->ticks ? (uint32_t)host->ticks(host->context) : (uint32_t)TickCount();
}

static struct iigs_event from_record(const struct iigs_managers *managers, const EventRecord *record)
{
	/* A program compares the time of an event with the tick count, so it is as far behind as that is. */
	uint32_t behind = (uint32_t)TickCount() - iigs_event_ticks(managers);
	struct iigs_event event = {.what = record->what, .when = (uint32_t)record->when - behind, .where = limited(managers, record->where),
		.modifiers = (uint16_t)((record->modifiers & 0x1f81) | SECOND_BUTTON_UP)};
	if (record->what == KEY_DOWN || record->what == AUTO_KEY) {
		event.message = key_code((uint32_t)record->message);
		if (on_keypad((uint32_t)record->message))
			event.modifiers |= KEYPAD;
	}
	return event;
}

/* What waits in Darling's run loop is done, once a tick at most: the screen is shown, and new input comes in. A program asks far more
 * often than that in loops of its own, and GetNextEvent alone does not wait for it (as classic_events.c does for 68k programs).
 */
static void pass(struct iigs_managers *managers)
{
	UInt32 now = TickCount();
	if (now == managers->events.last_pass)
		return;
	managers->events.last_pass = now;
	CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0, true);
}

/* What the user did since the last look */
static void collect(struct iigs_managers *managers)
{
	EventRecord record;
	pass(managers);
	for (unsigned i = 0; i < 256 && GetNextEvent(LOW_LEVEL, &record); ++i) {
		struct iigs_event event = from_record(managers, &record);
		if (wanted(managers, event.what))
			enqueue(managers, &event);
	}
}

/* For the calls that look at the clock or the button */
static void look(struct iigs_managers *managers)
{
	if (managers->events.started)
		collect(managers);
	else
		pass(managers);
}

static void take(struct iigs_managers *managers, uint32_t at)
{
	--managers->events.count;
	memmove(managers->events.queue + at, managers->events.queue + at + 1,
		(managers->events.count - at) * sizeof(*managers->events.queue));
}

static bool window_event(struct iigs_managers *managers, EventMask mask, bool remove, struct iigs_event *event)
{
	EventRecord record;
	/* An event of a window that is not the program's is not for the program. A few in a row at most: an update comes back. */
	for (unsigned i = 0; i < 16; ++i) {
		if (!EventAvail(mask, &record))
			return false;
		WindowRef window = (WindowRef)(uintptr_t)record.message;
		uint32_t address = iigs_window_address(managers, window);
		if (address) {
			if (remove)
				GetNextEvent(mask, &record);
			*event = from_record(managers, &record);
			event->message = address;
			if (record.what == activateEvt && iigs_window_changes_kind(managers, address, (record.modifiers & activeFlag) != 0, remove))
				event->modifiers |= CHANGED;
			return true;
		}
		GetNextEvent(mask, &record);
		if (record.what == updateEvt) {
			BeginUpdate(window);
			EndUpdate(window);
		}
	}
	return false;
}

static void null_event(const struct iigs_managers *managers, struct iigs_event *event)
{
	EventRecord record;
	EventAvail(0, &record);
	record.what = nullEvent;
	*event = from_record(managers, &record);
}

bool iigs_event_next(struct iigs_managers *managers, uint16_t mask, bool remove, bool windows, struct iigs_event *event)
{
	collect(managers);
	if (windows && (mask & activMask) && window_event(managers, activMask, remove, event))
		return true;
	for (uint32_t i = 0; i < managers->events.count; ++i)
		if (mask & 1u << managers->events.queue[i].what) {
			*event = managers->events.queue[i];
			if (remove)
				take(managers, i);
			return true;
		}
	if (windows && (mask & updateMask) && window_event(managers, updateMask, remove, event))
		return true;
	null_event(managers, event);
	return false;
}

bool iigs_event_key(struct iigs_managers *managers, uint8_t *key)
{
	struct iigs_event event;
	EventRecord record;
	if (managers->events.started) {
		if (!iigs_event_next(managers, keyDownMask | autoKeyMask, true, false, &event))
			return false;
	} else {
		pass(managers);
		if (!GetNextEvent(keyDownMask | autoKeyMask, &record))
			return false;
		event = from_record(managers, &record);
	}
	*key = (uint8_t)event.message;
	return true;
}

static uint16_t start_up(struct iigs_invocation *call)
{
	struct iigs_managers *managers = managers_of(call);
	uint16_t size = (uint16_t)call->arguments[1];
	if (managers->events.started)
		return DUPLICATE;
	if (size > QUEUE_MAX)
		return QUEUE_TOO_LARGE;
	managers->events.size = size ? size : QUEUE_DEFAULT;
	managers->events.queue = calloc(managers->events.size, sizeof(*managers->events.queue));
	if (!managers->events.queue)
		return NO_MEMORY;
	managers->events.direct_page = (uint16_t)call->arguments[0];
	managers->events.mask = 0xffff;
	managers->events.limit = 0;
	managers->events.count = 0;
	/* The upper limits come one too large (EMStartUp). */
	const uint16_t limits[] = {(uint16_t)call->arguments[2], (uint16_t)(call->arguments[3] - 1), (uint16_t)call->arguments[4],
		(uint16_t)(call->arguments[5] - 1)};
	iigs_misc_start_events(managers->dispatch->tools, managers->memory, limits);
	managers->events.started = true;
	return 0;
}

void iigs_events_close(struct iigs_managers *managers)
{
	free(managers->events.queue);
	managers->events.queue = NULL;
	managers->events.count = managers->events.size = 0;
	managers->events.mask = 0;
	managers->events.started = false;
}

static uint16_t shut_down(struct iigs_invocation *call)
{
	if (!managers_of(call)->events.started)
		return NOT_ACTIVE;
	iigs_misc_stop_events(managers_of(call)->dispatch->tools);
	iigs_events_close(managers_of(call));
	return 0;
}

static uint16_t boot(struct iigs_invocation *call)
{
	(void)call;
	return 0;
}

static uint16_t reset(struct iigs_invocation *call)
{
	return managers_of(call)->events.started ? RESET : 0;
}

static uint16_t state(struct iigs_invocation *call)
{
	struct iigs_managers *managers = managers_of(call);
	switch (function(call)) {
	case 0x06:
		call->value = managers->events.started ? 0xffff : 0;
		break;
	case 0x09:
		call->value = managers->events.direct_page;
		break;
	case 0x18:
		managers->events.mask = (uint16_t)call->arguments[0];
		break;
	case 0x1a:
		managers->events.limit = (uint16_t)call->arguments[0];
		break;
	case 0x1b:
		call->value = managers->events.translation;
		break;
	case 0x1c:
		/* GUESS: the keys come as the host's layout gives them; the number is kept for the call that asks. */
		managers->events.translation = (uint16_t)(call->arguments[0] & 0xff);
		break;
	}
	return 0;
}

/* The Desk Manager has seen the event. What it takes is no event for the program, though the record still says what it was. */
static uint16_t event_seen(struct iigs_invocation *call)
{
	call->value = iigs_read(call->returned->bytes, 2) ? 0 : 0xffff;
	return 0;
}

static uint16_t next_event(struct iigs_invocation *call)
{
	struct iigs_managers *managers = managers_of(call);
	unsigned number = function(call);
	struct iigs_event event;
	uint8_t bytes[IIGS_EVENT_SIZE];
	if (!managers->events.started)
		return NOT_ACTIVE;
	if (!iigs_guest_range(managers->memory, call->arguments[1], IIGS_EVENT_SIZE, true))
		return iigs_bad_pointer(call);
	call->value = iigs_event_next(managers, (uint16_t)call->arguments[0], number == 0x0a || number == 0x16, number < 0x16, &event)
		? 0xffff : 0;
	iigs_event_pack(bytes, &event);
	iigs_guest_write(managers->memory, call->arguments[1], bytes, sizeof(bytes));
	/* SystemEvent sees every event first (GetNextEvent, "GetNextEvent and the Desk Manager"). Technical Note 24 has the order of its
	 * parameters.
	 */
	if (number == 0x0a && call->value && iigs_tool_present(call->dispatch, 5)) {
		const struct iigs_tool_argument arguments[] = {
			{2, event.modifiers}, {4, iigs_read(bytes + 10, 4)}, {4, event.when}, {4, event.message}, {2, event.what},
		};
		iigs_tool_invoke(call, 0x1a05, arguments, 5, 2, event_seen);
	}
	return 0;
}

void iigs_event_mouse(struct iigs_managers *managers, uint16_t *x, uint16_t *y, bool *down)
{
	Point where = {0, 0};
	GetGlobalMouse(&where);
	where = limited(managers, where);
	*x = (uint16_t)where.h;
	*y = (uint16_t)where.v;
	*down = Button();
}

/* Whether the click is over already, that is, the button is up again. Then its release is taken from the queue, and where becomes the place
 * of the release.
 */
bool iigs_event_click_over(struct iigs_managers *managers, Point *where)
{
	EventRecord record;
	uint32_t first = 0;
	while (first < managers->events.count && managers->events.queue[first].what != mouseDown &&
		managers->events.queue[first].what != mouseUp)
		++first;
	if (first == managers->events.count)
		return !Button() && !EventAvail(mUpMask, &record);
	if (managers->events.queue[first].what == mouseUp) {
		*where = managers->events.queue[first].where;
		take(managers, first);
	}
	return true;
}

static void post_mouse(UInt32 kind, Point where)
{
	EventRef event;
	if (CreateEvent(NULL, kEventClassMouse, kind, GetCurrentEventTime(), kEventAttributeNone, &event) != noErr)
		return;
	const HIPoint at = {where.h, where.v};
	const EventMouseButton which = kEventMouseButtonPrimary;
	SetEventParameter(event, kEventParamMouseLocation, typeHIPoint, sizeof(at), &at);
	SetEventParameter(event, kEventParamMouseButton, typeMouseButton, sizeof(which), &which);
	PostEventToQueue(GetMainEventQueue(), event, kEventPriorityHigh);
	ReleaseEvent(event);
}

/* The managers of Darling follow the mouse until the release of its button comes out of Carbon's queue. When the click is over it is not
 * there any more, and is put back, or they would wait for the end of another click. The place of the press comes first when the release is
 * elsewhere, because a menu stays open after a click that has not moved.
 */
void iigs_event_before_tracking(struct iigs_managers *managers, Point where)
{
	Point release = where;
	if (!iigs_event_click_over(managers, &release))
		return;
	if (release.h != where.h || release.v != where.v)
		post_mouse(kEventMouseDragged, where);
	post_mouse(kEventMouseUp, release);
}

static uint16_t get_mouse(struct iigs_invocation *call)
{
	struct iigs_managers *managers = managers_of(call);
	EventRecord record;
	uint8_t corner[4] = {0};
	look(managers);
	EventAvail(0, &record);
	record.where = limited(managers, record.where);
	/* Local coordinates of the guest's port, not of Darling's; without a port they are the screen's. */
	if (managers->qd->started)
		iigs_guest_read(managers->memory, managers->qd->port + PORT_BOUNDS, corner, 4);
	Point where = {(short)(record.where.v + (short)iigs_read(corner, 2)), (short)(record.where.h + (short)iigs_read(corner + 2, 2))};
	return iigs_put_point(managers->memory, call->arguments[0], where) ? 0 : iigs_bad_pointer(call);
}

static uint16_t button(struct iigs_invocation *call)
{
	struct iigs_managers *managers = managers_of(call);
	unsigned number = function(call);
	if (call->arguments[0] > 1)
		return BAD_BUTTON;
	look(managers);
	/* The mouse has one button. */
	bool down = !call->arguments[0] && Button();
	if (number != 0x0d) {
		/* A mouse event in the queue means that this is not the press the program began with. */
		uint32_t first = 0;
		while (first < managers->events.count && managers->events.queue[first].what != mouseDown &&
			managers->events.queue[first].what != mouseUp)
			++first;
		if (first < managers->events.count) {
			down = false;
			if (number == 0x0f && managers->events.queue[first].what == mouseUp)
				take(managers, first);
		}
	}
	call->value = down ? 0xffff : 0;
	return 0;
}

static uint16_t clock_value(struct iigs_invocation *call)
{
	unsigned number = function(call);
	look(managers_of(call));
	call->value = number == 0x10 ? iigs_event_ticks(managers_of(call)) : number == 0x11 ? (uint32_t)GetDblTime() : (uint32_t)GetCaretTime();
	return 0;
}

static uint16_t post(struct iigs_invocation *call)
{
	struct iigs_managers *managers = managers_of(call);
	uint16_t what = (uint16_t)call->arguments[0];
	uint32_t message = call->arguments[1];
	struct iigs_event event;
	if (!managers->events.started)
		return NOT_ACTIVE;
	if (what > 15)
		return BAD_CODE;
	collect(managers);
	null_event(managers, &event);
	event.what = what;
	event.message = message;
	/* The high word of a keyboard or mouse event's message are the modifiers. */
	if (what >= mouseDown && what <= AUTO_KEY && what != 4) {
		event.modifiers = (uint16_t)(message >> 16);
		event.message = message & 0xffff;
	}
	if (!wanted(managers, what)) {
		call->value = 1;
		return 0;
	}
	enqueue(managers, &event);
	return 0;
}

static uint16_t flush(struct iigs_invocation *call)
{
	struct iigs_managers *managers = managers_of(call);
	uint32_t mask = call->arguments[0], stop = call->arguments[1];
	if (!managers->events.started)
		return NOT_ACTIVE;
	collect(managers);
	for (uint32_t i = 0; i < managers->events.count;) {
		uint16_t what = managers->events.queue[i].what;
		if (stop & 1u << what) {
			call->value = what;
			return 0;
		}
		if (mask & 1u << what)
			take(managers, i);
		else
			++i;
	}
	return 0;
}

static const iigs_handler handlers[] = {
	[0x01] = boot, [0x05] = reset, [0x02] = start_up, [0x03] = shut_down, [0x06] = state, [0x09] = state, [0x0a] = next_event,
	[0x0b] = next_event,
	[0x0c] = get_mouse, [0x0d] = button, [0x0e] = button, [0x0f] = button, [0x10] = clock_value, [0x11] = clock_value,
	[0x12] = clock_value, [0x14] = post, [0x15] = flush, [0x16] = next_event, [0x17] = next_event, [0x18] = state, [0x1a] = state,
	[0x1b] = state, [0x1c] = state,
};
const struct iigs_handler_table iigs_event_handlers = IIGS_HANDLER_TABLE(handlers);
