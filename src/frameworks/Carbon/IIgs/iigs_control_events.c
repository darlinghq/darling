// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// What volume 3 of the Toolbox Reference adds to the Control Manager: the identifiers of controls, the target of the keys, and events
#include "iigs_controls.h"
#include "iigs_edit.h"
#include "iigs_lists.h"
#include "iigs_tools_internal.h"

enum { KEY_LEFT = 8, KEY_TAB = 9, KEY_RETURN = 13, KEY_RIGHT = 21, KEY_ESCAPE = 27 };
enum { FLASH_TICKS = 8 }; /* GUESS: how long a key shows its button pressed; Inside Macintosh has it for the buttons of dialogs. */
#define TAKEN 0xffffffffu /* what a definition procedure answers to an event that it took */

static unsigned function(const struct iigs_invocation *call)
{
	return call->report->number >> 8;
}

/* A search that found nothing says how far it came: no controls, no extended ones, or not the one that was looked for. */
static struct iigs_control *search(struct iigs_managers *managers, uint32_t window, uint32_t id, unsigned flag, uint16_t missing, uint16_t *error)
{
	*error = CTL_NONE;
	for (struct iigs_control *control = managers->controls.list; control; control = control->next) {
		const uint8_t *record = control->window == window ? iigs_control_record(managers, control) : NULL;
		if (!record)
			continue;
		if (*error == CTL_NONE)
			*error = CTL_NO_EXTENDED;
		if (!control->extended)
			continue;
		*error = missing;
		if (flag ? (iigs_control_more(control, record) & flag) != 0 : iigs_read(record + CTL_ID, 4) == id) {
			*error = 0;
			return control;
		}
	}
	return NULL;
}

uint32_t iigs_control_id(struct iigs_managers *managers, uint32_t handle)
{
	const struct iigs_control *control = iigs_control_at(managers, handle);
	const uint8_t *record = iigs_control_record(managers, control);
	return record && control->extended ? (uint32_t)iigs_read(record + CTL_ID, 4) : 0;
}

uint16_t iigs_control_id_call(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	const uint32_t *last = &call->arguments[call->report->call->parameter_count - 1];
	uint32_t window = last[-1] ? last[-1] : iigs_front_window(managers);
	uint16_t error;
	if (!window)
		return CTL_NO_FRONT;
	struct iigs_control *control = search(managers, window, *last, 0, CTL_NO_ID, &error);
	if (!control)
		return error;
	uint8_t *record = iigs_control_record(managers, control);
	switch (function(call)) {
	case 0x30: call->value = control->handle; break;
	case 0x3c: iigs_control_set_value(call, managers, control, (uint16_t)call->arguments[0]); break;
	case 0x3d: call->value = iigs_read(record + CTL_VALUE, 2); break;
	case 0x3e: iigs_control_invalidate(managers, control); break;
	case 0x3f:
		record[CTL_HILITE] = (uint8_t)call->arguments[0];
		iigs_control_draw(call, managers, control, record[CTL_HILITE] == CTL_INACTIVE ? 0 : record[CTL_HILITE]);
		break;
	}
	return 0;
}

#pragma mark The target

static bool tell_target(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, bool target)
{
	uint32_t ignored;
	uint8_t *record = iigs_control_record(managers, control);
	if (!record)
		return true;
	if (control->line)
		iigs_control_edit(managers, control, target ? IIGS_LINE_ACTIVATE : IIGS_LINE_DEACTIVATE, NULL);
	else if (control->kind == IIGS_CONTROL_EDIT)
		iigs_edit_control_do(call, managers, control->handle, target ? IIGS_LINE_ACTIVATE : IIGS_LINE_DEACTIVATE, NULL);
	if (call->dispatch->result.stop != IIGS_DISPATCH_NONE)
		return false;
	return iigs_control_ask(call, managers, control, MESSAGE_TARGET, 0, &ignored);
}

static void set_target_flag(struct iigs_managers *managers, struct iigs_control *control, bool target)
{
	uint8_t *record = iigs_control_record(managers, control);
	if (record)
		iigs_write(record + CTL_MORE, 2, (iigs_control_more(control, record) & ~(unsigned)CTL_IS_TARGET) | (target ? CTL_IS_TARGET : 0));
}

bool iigs_control_make_target(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t window, uint32_t handle)
{
	uint16_t error;
	struct iigs_control *old = search(managers, window, 0, CTL_IS_TARGET, CTL_NO_TARGET, &error), *control = iigs_control_at(managers, handle);
	if (old == control)
		return true;
	set_target_flag(managers, old, false);
	if (control && control->extended)
		set_target_flag(managers, control, true);
	return tell_target(call, managers, old, false) && tell_target(call, managers, control, true);
}

/* Toolbox Reference 3, chapter 52: TaskMaster sends standard Edit menu choices to the target. */
bool iigs_control_edit_menu(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t window, uint16_t item, uint32_t *target)
{
	static const enum iigs_line_action actions[] = {IIGS_LINE_CUT, IIGS_LINE_COPY, IIGS_LINE_PASTE, IIGS_LINE_DELETE};
	uint16_t ignored;
	struct iigs_control *control = search(managers, window, 0, CTL_IS_TARGET, CTL_NO_TARGET, &ignored);
	if (!control || control->kind != IIGS_CONTROL_EDIT || item < 250 || item > 254)
		return false;
	*target = control->handle;
	if (item == 250)
		iigs_edit_control_undo(call, managers, control->handle);
	else
		iigs_edit_control_do(call, managers, control->handle, actions[item - 251], NULL);
	return true;
}

/* The next control in the list, which goes on at its start after its end; the present target if there is no other, or 0. */
static uint32_t next_target(struct iigs_managers *managers, uint32_t window)
{
	uint32_t handles[IIGS_CONTROLS_MOST];
	unsigned count = iigs_controls_of(managers, window, handles), at = count - 1;
	uint16_t error;
	const struct iigs_control *old = search(managers, window, 0, CTL_IS_TARGET, CTL_NO_TARGET, &error);
	for (unsigned i = 0; old && i < count; ++i)
		if (handles[i] == old->handle)
			at = i;
	for (unsigned i = 1; i <= count; ++i) {
		const struct iigs_control *control = iigs_control_at(managers, handles[(at + i) % count]);
		const uint8_t *record = iigs_control_record(managers, control);
		if (record && iigs_control_visible(record) && iigs_control_more(control, record) & CTL_CAN_BE_TARGET)
			return control->handle;
	}
	return old ? old->handle : 0;
}

uint16_t iigs_control_target_call(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	uint32_t window = iigs_front_window(managers);
	uint16_t error;
	if (function(call) == 0x28) {
		struct iigs_control *control = iigs_control_at(managers, call->arguments[0]);
		const uint8_t *record = iigs_control_record(managers, control);
		if (!record || !control->extended)
			return CTL_NOT_EXTENDED;
		if (!(iigs_control_more(control, record) & CTL_CAN_BE_TARGET))
			return CTL_NOT_FOR_TARGET;
		iigs_control_make_target(call, managers, control->window, control->handle);
		return 0;
	}
	if (!window)
		return CTL_NO_FRONT;
	const struct iigs_control *target = search(managers, window, 0, CTL_IS_TARGET, CTL_NO_TARGET, &error);
	if (function(call) == 0x26) {
		call->value = target ? target->handle : 0;
		return error;
	}
	if (error == CTL_NONE || error == CTL_NO_EXTENDED)
		return error;
	uint32_t next = next_target(managers, window);
	if (!next)
		return CTL_NOTHING_FOR_TARGET;
	iigs_control_make_target(call, managers, window, next);
	call->value = next;
	return 0;
}

#pragma mark Events

/* Figure 28-2: one of two characters, and the modifiers that count */
static bool has_key(const uint8_t *record, const struct iigs_event *event)
{
	const uint8_t *keys = record + CTL_KEYS;
	uint8_t key = (uint8_t)event->message;
	uint16_t care = (uint16_t)iigs_read(keys + 4, 2);
	return key && (key == keys[0] || key == keys[1]) && (event->modifiers & care) == (iigs_read(keys + 2, 2) & care);
}

static bool flash(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control)
{
	uint8_t *record = iigs_control_record(managers, control);
	uint8_t part = (control->kind == IIGS_CONTROL_BUTTON || control->kind == IIGS_CONTROL_ICON) ? PART_BUTTON : control->kind == IIGS_CONTROL_CHECK ? PART_CHECK : PART_RADIO;
	record[CTL_HILITE] = part;
	if (!iigs_control_draw(call, managers, control, part))
		return false;
	Delay(FLASH_TICKS, NULL);
	if ((record = iigs_control_record(managers, control)))
		record[CTL_HILITE] = 0;
	return iigs_control_draw(call, managers, control, part);
}

static bool tab(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t window)
{
	uint32_t next = next_target(managers, window), ignored;
	if (!iigs_control_make_target(call, managers, window, next))
		return false;
	struct iigs_control *control = iigs_control_at(managers, next);
	if (control && control->line)
		iigs_control_edit(managers, control, IIGS_LINE_SELECT_ALL, NULL);
	return !control || iigs_control_ask(call, managers, control, MESSAGE_TAB, 0, &ignored);
}

/* The target gets the event. A line takes Tab and the keys that LineEdit knows. GUESS: with the Apple key those are only the arrows, and
 * Return and Escape stay for the default button and the like.
 */
static uint32_t to_target(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *target,
	const struct iigs_event *event, uint32_t address)
{
	uint32_t said = 0;
	uint8_t key = (uint8_t)event->message;
	if (target->kind == IIGS_CONTROL_EDIT) {
		const uint8_t *record = iigs_control_record(managers, target);
		if (!record || record[CTL_HILITE] == CTL_INACTIVE || !(iigs_control_more(target, record) & CTL_CAN_BE_TARGET))
			return 0;
		if (event->what == nullEvent)
			iigs_edit_control_do(call, managers, target->handle, IIGS_LINE_IDLE, NULL);
		else if (event->what != keyDown && event->what != autoKey)
			return 0;
		else if (key == KEY_TAB && iigs_edit_tab_switch(managers, target->handle))
			tab(call, managers, target->window);
		else if (event->modifiers & cmdKey && key >= ' ')
			return 0;
		else
			iigs_edit_control_do(call, managers, target->handle, IIGS_LINE_KEY, event);
		return TAKEN;
	}
	if (!target->line) {
		iigs_control_ask(call, managers, target, MESSAGE_EVENT, address, &said);
		return said;
	}
	if (event->what == nullEvent) {
		iigs_control_edit(managers, target, IIGS_LINE_IDLE, NULL);
		return TAKEN;
	}
	if ((event->what != keyDown && event->what != autoKey) || key == KEY_RETURN || key == KEY_ESCAPE ||
		(event->modifiers & cmdKey && key != KEY_LEFT && key != KEY_RIGHT))
		return 0;
	if (key == KEY_TAB)
		tab(call, managers, target->window);
	else
		iigs_control_edit(managers, target, IIGS_LINE_KEY, event);
	return TAKEN;
}

uint32_t iigs_control_event(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t window, bool target_only, uint32_t address,
	uint32_t *said)
{
	uint32_t handles[IIGS_CONTROLS_MOST];
	struct iigs_event event;
	uint8_t bytes[IIGS_EVENT_SIZE];
	uint16_t error;
	*said = 0;
	if (!iigs_guest_read(managers->memory, address, bytes, sizeof(bytes)))
		return 0;
	iigs_event_unpack(bytes, &event);
	bool key = event.what == keyDown || event.what == autoKey;
	/* First those that want events and cannot be the target */
	unsigned count = target_only ? 0 : iigs_controls_of(managers, window, handles);
	for (unsigned i = 0; i < count; ++i) {
		struct iigs_control *control = iigs_control_at(managers, handles[i]);
		const uint8_t *record = iigs_control_record(managers, control);
		if (!record || !iigs_control_visible(record) || record[CTL_HILITE] == CTL_INACTIVE)
			continue;
		/* The icon template reserves fCtlWantEvents even when it contains a key equivalent. */
		if (control->kind != IIGS_CONTROL_ICON &&
			(iigs_control_more(control, record) & (CTL_WANTS_EVENTS | CTL_CAN_BE_TARGET)) != CTL_WANTS_EVENTS)
			continue;
		if (control->kind == IIGS_CONTROL_CUSTOM) {
			if (!iigs_control_ask(call, managers, control, MESSAGE_EVENT, address, said))
				return 0;
		} else if (key && (control->kind == IIGS_CONTROL_BUTTON || control->kind == IIGS_CONTROL_CHECK ||
			control->kind == IIGS_CONTROL_RADIO || control->kind == IIGS_CONTROL_ICON) &&
			has_key(record, &event)) {
			if (!flash(call, managers, control))
				return 0;
			*said = TAKEN;
		} else if (key && control->kind == IIGS_CONTROL_POP_UP && iigs_pop_up_key(call, managers, control, &event)) {
			*said = TAKEN;
		}
		if (*said)
			return handles[i];
	}
	struct iigs_control *target = search(managers, window, 0, CTL_IS_TARGET, CTL_NO_TARGET, &error);
	if (!target && key && !target_only) {
		struct iigs_control *list = iigs_control_at(managers, managers->lists.keyboard);
		const uint8_t *record = iigs_control_record(managers, list);
		if (record && list->kind == IIGS_CONTROL_LIST && list->window == window && iigs_control_visible(record) &&
			record[CTL_HILITE] != CTL_INACTIVE && iigs_list_key(call, managers, list, &event)) {
			*said = TAKEN;
			return list->handle;
		}
		/* GUESS: "an edit field control that can become the target" is looked for then, so the first one becomes it. */
		if (!iigs_control_make_target(call, managers, window, next_target(managers, window)))
			return 0;
		target = search(managers, window, 0, CTL_IS_TARGET, CTL_NO_TARGET, &error);
	}
	if (!target)
		return 0;
	uint32_t handle = target->handle;
	*said = to_target(call, managers, target, &event, address);
	/* The one that took a Tab has given the keys to another. */
	return *said ? handle : 0;
}

uint16_t iigs_control_event_call(struct iigs_invocation *call)
{
	enum { TASK_DATA_2 = 0x1e }; /* of the extended task record */
	struct iigs_managers *managers = iigs_managers_enter(call);
	uint32_t window = call->arguments[1] ? call->arguments[1] : iigs_front_window(managers), record = call->arguments[2], said;
	uint8_t bytes[4];
	uint16_t error;
	if (!window)
		return CTL_NO_FRONT;
	if (!iigs_guest_range(managers->memory, record, TASK_DATA_2 + 4, true))
		return iigs_bad_pointer(call);
	search(managers, window, 0, CTL_IS_TARGET, CTL_NO_TARGET, &error);
	if (error == CTL_NONE || error == CTL_NO_EXTENDED)
		return CTL_NO_EXTENDED;
	uint32_t taken = iigs_control_event(call, managers, window, (uint16_t)call->arguments[0] != 0, record, &said);
	if (taken) {
		iigs_write(bytes, 4, taken);
		iigs_guest_write(managers->memory, record + TASK_DATA_2, bytes, 4);
		call->value = 0xffff;
	}
	return 0;
}

bool iigs_control_toggle(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t handle)
{
	struct iigs_control *control = iigs_control_at(managers, handle);
	const uint8_t *record = iigs_control_record(managers, control);
	if (!record || (control->kind != IIGS_CONTROL_CHECK && control->kind != IIGS_CONTROL_RADIO))
		return true;
	return iigs_control_set_value(call, managers, control, control->kind == IIGS_CONTROL_RADIO || !iigs_read(record + CTL_VALUE, 2));
}

#pragma mark Messages

/* The standard controls have no definition procedure here, but do what the program can want of one. */
static uint32_t standard_message(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, uint16_t message,
	uint32_t param)
{
	uint16_t part = 0;
	switch (message) {
	case MESSAGE_DRAW: iigs_control_draw(call, managers, control, (uint16_t)param); break;
	case MESSAGE_TEST:
		iigs_control_test(call, managers, control, (Point){.v = (short)param, .h = (short)(param >> 16)}, &part);
		return part;
	case MESSAGE_RECORD_SIZE:
		return iigs_control_size(control->kind, control->extended);
	case MESSAGE_BOUNDS:
		if (control->kind == IIGS_CONTROL_LIST)
			iigs_list_resize(managers, control);
		break;
	case MESSAGE_TAB: iigs_control_edit(managers, control, IIGS_LINE_SELECT_ALL, NULL); break;
	}
	return 0;
}

static uint32_t message_to(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t handle, uint16_t message, uint32_t param)
{
	struct iigs_control *control = iigs_control_at(managers, handle);
	uint32_t result = 0;
	const uint8_t *record = iigs_control_record(managers, control);
	if (!record)
		return 0;
	if (control->kind != IIGS_CONTROL_CUSTOM)
		return standard_message(call, managers, control, message, param);
	/* A borrowed List Manager adapter can only act on a List Manager control. */
	uint32_t list_definition = iigs_list_definition(managers);
	if (!list_definition || iigs_read(record + CTL_PROC, 4) != list_definition)
		iigs_control_ask(call, managers, control, message, param, &result);
	return result;
}

/* Toolbox Reference 3, chapter 28: adapt the CDEF stack to CallCtlDefProc's Pascal order. */
uint16_t iigs_control_definition(struct iigs_invocation *call, uint32_t *definition, uint64_t *generation, uint32_t *address)
{
	static const uint8_t routine[] = {
		0xf4, 0, 0, 0xf4, 0, 0,                  /* PEA twice: result space */
		0xa3, 10, 0x48, 0xa3, 10, 0x48,        /* Handle, high word then low */
		0xa3, 20, 0x48,                        /* Message */
		0xa3, 20, 0x48, 0xa3, 20, 0x48,        /* Parameter, high word then low */
		0xa2, 0x10, 0x2c, 0x22, 0, 0, 0xe1,    /* LDX #$2C10; JSL $E10000 */
		0x68, 0x83, 16, 0x68, 0x83, 16,        /* Place the result in the caller's space */
		0xa3, 2, 0x83, 12, 0xa3, 1, 0x83, 11,  /* Move the return address up past the arguments */
		0x3b, 0x18, 0x69, 10, 0, 0x1b, 0x6b   /* TSC; CLC; ADC #10; TCS; RTL */
	};
	struct iigs_managers *managers = call->context;
	struct iigs_mm_block block;
	uint32_t handle = *definition;
	*address = 0;
	if (!iigs_mm_info(managers->mm, handle, &block) || block.generation != *generation ||
		block.size < sizeof(routine)) {
		struct iigs_tools *tools = call->dispatch->tools;
		if (iigs_mm_info(managers->mm, handle, &block) && block.generation == *generation)
			iigs_mm_dispose(managers->mm, handle);
		*definition = 0;
		if (!iigs_tools_own_id(tools, managers->mm))
			return IIGS_MM_MEMORY;
		uint16_t error = iigs_mm_allocate(managers->mm, sizeof(routine), tools->owner,
			IIGS_MM_FIXED | IIGS_MM_LOCKED | IIGS_MM_NO_CROSS | IIGS_MM_NO_SPECIAL, 0, &handle);
		if (error)
			return error;
		iigs_mm_info(managers->mm, handle, &block);
		*definition = handle;
		*generation = block.generation;
	}
	if (!iigs_guest_write(managers->memory, block.address, routine, sizeof(routine)))
		return IIGS_MM_HANDLE;
	*address = block.address;
	return 0;
}

/* CallCtlDefProc, and NotifyCtls for all controls of a window that have a flag of the mask */
uint16_t iigs_control_message_call(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	uint32_t handles[IIGS_CONTROLS_MOST];
	if (function(call) == 0x2c) {
		call->value = message_to(call, managers, call->arguments[0], (uint16_t)call->arguments[1], call->arguments[2]);
		return 0;
	}
	unsigned count = iigs_controls_of(managers, call->arguments[3], handles);
	for (unsigned i = 0; i < count && call->dispatch->result.stop == IIGS_DISPATCH_NONE; ++i) {
		const struct iigs_control *control = iigs_control_at(managers, handles[i]);
		const uint8_t *record = iigs_control_record(managers, control);
		if (record && iigs_control_more(control, record) & call->arguments[0])
			message_to(call, managers, handles[i], (uint16_t)call->arguments[1], call->arguments[2]);
	}
	return 0;
}
