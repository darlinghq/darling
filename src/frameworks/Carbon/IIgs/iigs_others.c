// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Print Manager ($13; Toolbox Reference 1, chapter 15), the List Manager ($1C; chapter 11) and TextEdit ($22; Toolbox Reference 3,
// chapter 49): what starts and ends them, for the programs that start them with all others, and the two calls that make a print record
// and check one, which a program may make before it ever prints. A call of anything else in them is reported as one that is not served.
#include "iigs_managers.h"

#include <string.h>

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

/* The print record (chapter 15, figures 15-7 to 15-10): 140 bytes. There is no printer driver here, so the values stand for an
 * ImageWriter with US Letter paper upright in the 640 mode, whose driver number and style the manual gives.
 */
enum {
	RECORD_SIZE = 140, VERSION = 0, DEVICE = 2, VERTICAL = 4, HORIZONTAL = 6, PAGE = 8, PAPER = 16, STYLE = 24, FEED = STYLE + 8,
	CARRIAGE = STYLE + 12, JOB = 80, FIRST_PAGE = JOB, LAST_PAGE = JOB + 2, COPIES = JOB + 4, LOOP = JOB + 6,
};
enum { IMAGEWRITER = 1 };
/* GUESS: the version of the driver, the pixels that a sheet can print on, and the last page of a job that prints all of them */
enum { DRIVER_VERSION = 1, ALL_PAGES = 999 };

static void default_record(uint8_t record[RECORD_SIZE])
{
	const Rect page = {0, 0, 360, 640}, paper = {-18, -20, 378, 660};
	memset(record, 0, RECORD_SIZE);
	iigs_write(record + VERSION, 2, DRIVER_VERSION);
	iigs_write(record + DEVICE, 2, IMAGEWRITER);
	iigs_write(record + VERTICAL, 2, 36);
	iigs_write(record + HORIZONTAL, 2, 80);
	iigs_pack_rect(record + PAGE, &page);
	iigs_pack_rect(record + PAPER, &paper);
	iigs_write(record + STYLE, 2, 0x000e); /* upright, of normal height and full size */
	iigs_write(record + FEED, 2, 1);       /* by itself */
	iigs_write(record + CARRIAGE, 2, 960);
	iigs_write(record + FIRST_PAGE, 2, 1);
	iigs_write(record + LAST_PAGE, 2, ALL_PAGES);
	iigs_write(record + COPIES, 2, 1);
	record[LOOP] = 128; /* spooled */
}

/* The 140 bytes behind a handle, or NULL: PrDefault does nothing with what is no handle (Technical Note 35). */
static uint8_t *record_of(struct iigs_invocation *call, uint32_t handle)
{
	const struct iigs_managers *managers = call->context;
	uint32_t address, size;
	if (!iigs_guest_block(managers->qd, handle, &address, &size) || size < RECORD_SIZE)
		return NULL;
	return managers->qd->memory->ram + address;
}

static uint16_t print_record(struct iigs_invocation *call)
{
	uint8_t *record = record_of(call, call->arguments[0]);
	const bool validate = call->report->number >> 8 == 0x0a;
	if (!record)
		return 0;
	if (validate && iigs_read(record + VERSION, 2) == DRIVER_VERSION && iigs_read(record + DEVICE, 2) == IMAGEWRITER)
		return 0;
	default_record(record);
	if (validate)
		call->value = 0xffff;
	return 0;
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

static const iigs_handler print_calls[] = {[0x01] = print, [0x02] = print, [0x03] = print, [0x05] = print, [0x06] = print,
	[0x09] = print_record, [0x0a] = print_record};
const struct iigs_handler_table iigs_print_handlers = IIGS_HANDLER_TABLE(print_calls);
static const iigs_handler list_calls[] = {[0x01] = list, [0x02] = list, [0x03] = list, [0x05] = list, [0x06] = list};
const struct iigs_handler_table iigs_list_handlers = IIGS_HANDLER_TABLE(list_calls);
static const iigs_handler edit_calls[] = {[0x01] = edit, [0x02] = edit, [0x03] = edit, [0x05] = edit, [0x06] = edit};
const struct iigs_handler_table iigs_edit_handlers = IIGS_HANDLER_TABLE(edit_calls);
