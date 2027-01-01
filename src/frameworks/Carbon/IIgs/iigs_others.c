// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Print Manager ($13; Toolbox Reference 1, chapter 15), the List Manager ($1C; chapter 11) and TextEdit ($22; Toolbox Reference 3,
// chapter 49): only what starts and ends them, for the programs that start them with all others. A call of anything else in them is
// reported as one that is not served.
#include "iigs_managers.h"

enum { PRINT = 1, LIST = 2, EDIT = 4 };
enum { EDIT_STARTED = 0x2201, EDIT_NOT_STARTED = 0x2202, EDIT_NEEDS_TOOLS = 0x220d };

static uint16_t life(struct iigs_invocation *call, uint8_t bit)
{
	struct iigs_managers *managers = call->context;
	switch (call->report->number >> 8) {
	case 0x02: managers->others |= bit; return 0;
	case 0x03:
	case 0x05: managers->others &= (uint8_t)~bit; return 0;
	case 0x06: call->value = managers->others & bit ? 0xffff : 0; return 0;
	default: return 0; /* the calls for the start of the system */
	}
}

static uint16_t print(struct iigs_invocation *call)
{
	return life(call, PRINT);
}

static uint16_t list(struct iigs_invocation *call)
{
	return life(call, LIST);
}

static uint16_t edit(struct iigs_invocation *call)
{
	const struct iigs_managers *managers = call->context;
	const unsigned function = call->report->number >> 8;
	if (function == 0x02 && managers->others & EDIT)
		return EDIT_STARTED;
	if (function == 0x02 && !managers->fonts.started)
		return EDIT_NEEDS_TOOLS;
	return function == 0x03 && !(managers->others & EDIT) ? EDIT_NOT_STARTED : life(call, EDIT);
}

static const iigs_handler print_calls[] = {[0x01] = print, [0x02] = print, [0x03] = print, [0x05] = print, [0x06] = print};
const struct iigs_handler_table iigs_print_handlers = IIGS_HANDLER_TABLE(print_calls);
static const iigs_handler list_calls[] = {[0x01] = list, [0x02] = list, [0x03] = list, [0x05] = list, [0x06] = list};
const struct iigs_handler_table iigs_list_handlers = IIGS_HANDLER_TABLE(list_calls);
static const iigs_handler edit_calls[] = {[0x01] = edit, [0x02] = edit, [0x03] = edit, [0x05] = edit, [0x06] = edit};
const struct iigs_handler_table iigs_edit_handlers = IIGS_HANDLER_TABLE(edit_calls);
