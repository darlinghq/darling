// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Lubos Dolezel
//
// The Apple Desktop Bus Tool Set ($09; Toolbox Reference 1, chapter 3, and 3, chapter 26): what a program asks the keyboard's
// microcontroller. There is no bus with devices here, only the keyboard and the mouse of the host, so what is sent to a device goes nowhere.
#include "iigs_tools_internal.h"

#include <string.h>

enum { NOT_COMPLETED = 0x0910 };
/* The commands of ReadKeyMicroData (table 3-3) */
enum { READ_MODES = 0x0a, READ_CONFIG, READ_ERROR, READ_VERSION };
/* Those of SendInfo (table 3-4) */
enum { ABORT = 1, RESET_KEYBOARD, FLUSH_KEYBOARD, SET_MODES, CLEAR_MODES, SET_CONFIG, SYNCH, RESET_BUS = 0x40 };
/* Parameters of the battery RAM (volume 1, table 14-3) */
enum { DISPLAY_LANGUAGE = 0x29, KEYBOARD_LAYOUT = 0x2a, REPEAT_RATE = 0x2c, REPEAT_DELAY = 0x2d };

/* GUESS: the keyboard is device 2 and the mouse device 3 of the bus, where the machine puts them. */
#define DEVICE_ADDRESSES 0x32u
/* GUESS: the version of the microcontroller of a ROM 3 machine */
#define MICRO_VERSION 6u

/* The three bytes of readConfig and setConfig (volume 3, page 26-2), as the battery RAM has them until the program sets others */
static void configuration(const struct iigs_tools *tools, uint8_t bytes[3])
{
	const uint8_t *battery = tools->battery;
	if (tools->adb.configured) {
		memcpy(bytes, tools->adb.configuration, 3);
		return;
	}
	bytes[0] = DEVICE_ADDRESSES;
	bytes[1] = (uint8_t)((battery[KEYBOARD_LAYOUT] & 15) | battery[DISPLAY_LANGUAGE] << 4);
	bytes[2] = (uint8_t)((battery[REPEAT_RATE] & 15) | battery[REPEAT_DELAY] << 4);
}

static uint16_t life(struct iigs_invocation *call)
{
	struct iigs_tools *tools = call->dispatch->tools;
	switch (call->report->number >> 8) {
	case 0x02: tools->adb.started = true; break;
	case 0x03: tools->adb.started = false; break;
	case 0x05: memset(&tools->adb, 0, sizeof(tools->adb)); break;
	case 0x06: call->value = tools->adb.started ? 0xffff : 0; break;
	default: break; /* BootInit */
	}
	return 0;
}

static uint16_t version(struct iigs_invocation *call)
{
	call->value = IIGS_ADB_VERSION;
	return 0;
}

static uint16_t read_data(struct iigs_invocation *call)
{
	const struct iigs_tools *tools = call->dispatch->tools;
	uint8_t bytes[3] = {0};
	unsigned size = 1;
	switch (call->arguments[2]) {
	case READ_MODES: bytes[0] = tools->adb.modes; break;
	case READ_CONFIG: configuration(tools, bytes); size = 3; break;
	case READ_ERROR: break;
	case READ_VERSION: bytes[0] = MICRO_VERSION; break;
	default: return NOT_COMPLETED; /* among them the lists of character sets and layouts, whose format the manual leaves open */
	}
	if (call->arguments[0] < size)
		size = call->arguments[0];
	if (size && !iigs_guest_write(call->memory, call->arguments[1], bytes, size))
		call->dispatch->result.stop = IIGS_DISPATCH_BAD_FRAME;
	return 0;
}

static uint16_t send(struct iigs_invocation *call)
{
	struct iigs_tools *tools = call->dispatch->tools;
	unsigned command = call->arguments[2], size = 0;
	uint8_t bytes[4] = {0};
	switch (command) {
	case SET_MODES:
	case CLEAR_MODES: size = 1; break;
	case SET_CONFIG: size = 3; break;
	case SYNCH: size = 4; break;
	case ABORT:
	case RESET_KEYBOARD:
	case FLUSH_KEYBOARD:
	case RESET_BUS: return 0;
	default:
		/* Bytes for a device, and the requests for service of one: $47 to $7F, and from $80 on */
		return command >= 0x47 && command <= 0xff ? 0 : NOT_COMPLETED;
	}
	if (call->arguments[0] < size || !iigs_guest_read(call->memory, call->arguments[1], bytes, size))
		return NOT_COMPLETED;
	if (command == SET_MODES) {
		tools->adb.modes |= bytes[0];
	} else if (command == CLEAR_MODES) {
		tools->adb.modes &= (uint8_t)~bytes[0];
	} else {
		if (command == SYNCH)
			tools->adb.modes = bytes[0];
		memcpy(tools->adb.configuration, bytes + (command == SYNCH), 3);
		tools->adb.configured = true;
	}
	return 0;
}

static const iigs_handler calls[] = {[0x01] = life, [0x02] = life, [0x03] = life, [0x04] = version, [0x05] = life, [0x06] = life,
	[0x09] = send, [0x0a] = read_data};
const struct iigs_handler_table iigs_adb_handlers = IIGS_HANDLER_TABLE(calls);
