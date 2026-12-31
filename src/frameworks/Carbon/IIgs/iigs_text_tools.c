// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Text Tool Set (Toolbox Reference 2, chapter 23): characters and strings to and from a device of the host, or a driver of the guest

#include "iigs_firmware.h"

#include <string.h>

enum { INPUT, OUTPUT, ERROR_OUTPUT };
enum { BASIC, PASCAL, RAM };
enum { BAD_TYPE = 0x0c01, BAD_NUMBER = 0x0c02, BAD_MODE = 0x0c03, DEVICE_ERROR = 0x0c40 };
enum { RECEIVE, SEND, ECHO };

void iigs_text_reset(struct iigs_tools *tools)
{
	for (unsigned i = 0; i < 3; ++i)
		tools->text[i] = (struct iigs_text_device){3, BASIC, 0xff, 0x80};
}

static uint16_t housekeeping(struct iigs_invocation *call)
{
	struct iigs_tools *tools = call->dispatch->tools;
	switch (call->report->number >> 8) {
	case 0x01:
		iigs_text_reset(tools);
		tools->text_active = false;
		break;
	case 0x02: tools->text_active = true; break;
	case 0x03: tools->text_active = false; break;
	case 0x04: call->value = IIGS_TEXT_TOOLS_VERSION; break;
	case 0x05: iigs_text_reset(tools); break;
	case 0x06: call->value = tools->text_active; break;
	}
	return 0;
}

/* The calls for the masks and for the devices are each in the order input, output, error output. */
static struct iigs_text_device *called_device(const struct iigs_invocation *call)
{
	return &call->dispatch->tools->text[((call->report->number >> 8) - 9) % 3];
}

static uint16_t set_masks(struct iigs_invocation *call)
{
	struct iigs_text_device *device = called_device(call);
	device->and_mask = (uint8_t)call->arguments[0];
	device->or_mask = (uint8_t)call->arguments[1];
	return 0;
}

static uint16_t get_masks(struct iigs_invocation *call)
{
	const struct iigs_text_device *device = called_device(call);
	call->value = (uint32_t)device->and_mask << 16 | device->or_mask;
	return 0;
}

static uint16_t set_device(struct iigs_invocation *call)
{
	if (call->arguments[0] > RAM)
		return BAD_TYPE;
	struct iigs_text_device *device = called_device(call);
	device->type = (uint16_t)call->arguments[0];
	device->location = call->arguments[1];
	return 0;
}

static uint16_t get_device(struct iigs_invocation *call)
{
	const struct iigs_text_device *device = called_device(call);
	uint8_t result[6];
	iigs_write(result, 4, device->location);
	iigs_write(result + 4, 2, device->type);
	return iigs_tool_result(call, result, sizeof(result)) ? 0 : BAD_TYPE;
}

/* The text screen and the keyboard, which are the device in slot 3, through the entries of its firmware */
static uint16_t use_screen(struct iigs_invocation *call, bool pascal, enum iigs_text_action action, uint8_t byte, iigs_handler resume)
{
	if (action == IIGS_TEXT_STATUS) /* always ready */
		return 0;
	if (action == IIGS_TEXT_CONTROL)
		return BAD_MODE;
	/* The caller of a Pascal device sends the line feed itself (page 23-5). */
	if (action == IIGS_TEXT_WRITE && pascal && (byte & 0x7f) == 0x0d) {
		iigs_firmware_put(call->cpu, FW_COLUMN, 0);
		return 0;
	}
	call->guest = (struct iigs_guest_request){
		.target = action == IIGS_TEXT_INIT ? FW_VIDEO_START : action == IIGS_TEXT_READ ? FW_BASIC_IN : FW_BASIC_OUT,
		.resume = resume, .jsr = true, .registers = {.a = byte, .p = call->cpu->p & IIGS_P_I},
	};
	return 0;
}

/* Have a device do something. When this is left to the guest, or has to wait, resume goes on with the call. */
static uint16_t use_device(struct iigs_invocation *call, unsigned stream, enum iigs_text_action action, uint8_t *byte, iigs_handler resume)
{
	const struct iigs_tools *tools = call->dispatch->tools;
	const struct iigs_text_device *device = &tools->text[stream];
	if (device->type == RAM) {
		/* Page 23-4: five entry points, three bytes apart, that are called in the full native mode and return with RTL */
		uint32_t entry = device->location + 3u * action;
		if (!iigs_tool_target(call->memory, entry))
			return BAD_TYPE;
		call->guest.target = entry;
		call->guest.resume = resume;
		call->guest.native = true;
		call->guest.registers.a = *byte;
		call->guest.registers.p &= (uint8_t)~(IIGS_P_M | IIGS_P_X);
		return 0;
	}
	/* A BASIC driver can do no more. */
	if (device->type == BASIC && (action == IIGS_TEXT_STATUS || action == IIGS_TEXT_CONTROL))
		return BAD_TYPE;
	if (!tools->host.text_device) {
		enum { SCREEN_SLOT = 3 };
		return device->location == SCREEN_SLOT ? use_screen(call, device->type == PASCAL, action, *byte, resume) : BAD_TYPE;
	}
	uint16_t error = tools->host.text_device(tools->host.context, stream, device->type == PASCAL, device->location, action, byte);
	if (error != IIGS_TEXT_WAIT)
		return error;
	if (action != IIGS_TEXT_READ)
		return DEVICE_ERROR;
	call->dispatch->result.stop = IIGS_DISPATCH_TEXT_INPUT;
	return 0;
}

static uint16_t control_done(struct iigs_invocation *call)
{
	(void)call;
	return 0;
}

static uint16_t control_device(struct iigs_invocation *call)
{
	static const enum iigs_text_action actions[] = {IIGS_TEXT_INIT, IIGS_TEXT_CONTROL, IIGS_TEXT_STATUS};
	unsigned which = (call->report->number >> 8) - 0x15;
	uint8_t code = (uint8_t)call->arguments[1];
	if (call->arguments[0] > ERROR_OUTPUT) /* InitTextDev has only the other error. */
		return which ? BAD_NUMBER : BAD_TYPE;
	return use_device(call, call->arguments[0], actions[which], &code, control_done);
}

static uint8_t masked(const struct iigs_text_device *device, uint8_t value)
{
	return (value & device->and_mask) | device->or_mask;
}

static uint16_t received(struct iigs_invocation *call, struct iigs_text_transfer *transfer, uint8_t character)
{
	transfer->character = masked(&call->dispatch->tools->text[INPUT], character);
	/* GUESS: the character that ends a line is one of those that are stored and counted; the manual does not say. */
	transfer->done = transfer->single || (transfer->line && transfer->character == transfer->end);
	if (!transfer->single && !iigs_guest_write(call->memory, transfer->address + transfer->offset, &transfer->character, 1))
		return DEVICE_ERROR;
	++transfer->offset;
	transfer->phase = transfer->echo ? ECHO : RECEIVE;
	return 0;
}

/* The next character that the call sends */
static bool next_character(const struct iigs_invocation *call, struct iigs_text_transfer *transfer, uint8_t *byte)
{
	uint32_t offset = transfer->offset++;
	if (transfer->single)
		*byte = transfer->character;
	else if (offset < transfer->length)
		return iigs_guest_read(call->memory, transfer->address + offset, byte, 1);
	else
		*byte = offset == transfer->length ? '\r' : '\n';
	return true;
}

uint16_t iigs_text_continue(struct iigs_invocation *call)
{
	struct iigs_tools *tools = call->dispatch->tools;
	struct iigs_text_transfer *transfer = &tools->transfers[call->dispatch->guest_depth];
	uint16_t error = 0;
	if (call->returned) { /* from a driver of the guest */
		if (transfer->phase == RECEIVE)
			error = received(call, transfer, (uint8_t)call->returned->registers.a);
		else if (transfer->phase == ECHO)
			transfer->phase = RECEIVE;
	}
	while (!error && (transfer->phase == ECHO || (!transfer->done && transfer->offset < transfer->length + transfer->tail))) {
		uint8_t byte = 0;
		unsigned stream = transfer->phase == ECHO ? (unsigned)OUTPUT : transfer->stream;
		enum iigs_text_action action = transfer->phase == RECEIVE ? IIGS_TEXT_READ : IIGS_TEXT_WRITE;
		if (transfer->phase == ECHO)
			byte = transfer->character;
		else if (transfer->phase == SEND && !next_character(call, transfer, &byte))
			return DEVICE_ERROR;
		if (action == IIGS_TEXT_WRITE)
			byte = masked(&tools->text[stream], byte);
		error = use_device(call, stream, action, &byte, iigs_text_continue);
		if (error || call->guest.resume || call->dispatch->result.stop != IIGS_DISPATCH_NONE)
			return error;
		if (transfer->phase == ECHO)
			transfer->phase = RECEIVE;
		else if (transfer->phase == RECEIVE)
			error = received(call, transfer, byte);
	}
	if (transfer->reading)
		call->value = transfer->single ? transfer->character : transfer->offset;
	return error;
}

static uint16_t start(struct iigs_invocation *call, struct iigs_text_transfer transfer)
{
	if (!transfer.single && (transfer.address >= IIGS_RAM_SIZE ||
		(transfer.length && !iigs_guest_range(call->memory, transfer.address, transfer.length, transfer.reading))))
		return DEVICE_ERROR;
	call->dispatch->tools->transfers[call->dispatch->guest_depth] = transfer;
	return iigs_text_continue(call);
}

static uint16_t read_character(struct iigs_invocation *call)
{
	return start(call, (struct iigs_text_transfer){.reading = true, .single = true, .length = 1, .echo = call->arguments[0] & 1});
}

static uint16_t read_block(struct iigs_invocation *call)
{
	const uint32_t *arguments = call->arguments;
	return start(call, (struct iigs_text_transfer){
		.reading = true, .address = arguments[0] + arguments[1], .length = arguments[2], .echo = arguments[3] & 1,
	});
}

static uint16_t read_line(struct iigs_invocation *call)
{
	const uint32_t *arguments = call->arguments;
	return start(call, (struct iigs_text_transfer){
		.reading = true, .line = true, .address = arguments[0], .length = arguments[1], .end = (uint8_t)arguments[2],
		.echo = arguments[3] & 1,
	});
}

/* Each call that writes has another for the error output, whose number is the next. */
static uint8_t output(const struct iigs_invocation *call)
{
	return call->report->number & 0x100 ? ERROR_OUTPUT : OUTPUT;
}

static uint16_t write_character(struct iigs_invocation *call)
{
	return start(call, (struct iigs_text_transfer){
		.phase = SEND, .stream = output(call), .single = true, .character = (uint8_t)call->arguments[0], .length = 1,
	});
}

/* WriteLine and WriteString, a Pascal string with and without the end of a line */
static uint16_t write_string(struct iigs_invocation *call)
{
	uint8_t length, stream = output(call);
	if (!iigs_guest_read(call->memory, call->arguments[0], &length, 1))
		return DEVICE_ERROR;
	bool line = call->report->number >> 8 <= 0x1b;
	return start(call, (struct iigs_text_transfer){
		.phase = SEND, .stream = stream, .address = call->arguments[0] + (length ? 1 : 0), .length = length,
		.tail = !line ? 0 : call->dispatch->tools->text[stream].type == PASCAL ? 2 : 1,
	});
}

static uint16_t write_block(struct iigs_invocation *call)
{
	return start(call, (struct iigs_text_transfer){
		.phase = SEND, .stream = output(call), .address = call->arguments[0] + call->arguments[1], .length = call->arguments[2],
	});
}

static uint16_t write_c_string(struct iigs_invocation *call)
{
	uint32_t address = call->arguments[0], end = address;
	uint8_t byte;
	do {
		if (!iigs_guest_read(call->memory, end++, &byte, 1))
			return DEVICE_ERROR;
	} while (byte);
	return start(call, (struct iigs_text_transfer){.phase = SEND, .stream = output(call), .address = address, .length = end - 1 - address});
}

static const iigs_handler handlers[] = {
	[0x01] = housekeeping, [0x02] = housekeeping, [0x03] = housekeeping, [0x04] = housekeeping, [0x05] = housekeeping,
	[0x06] = housekeeping,
	[0x09] = set_masks, [0x0a] = set_masks, [0x0b] = set_masks, [0x0c] = get_masks, [0x0d] = get_masks, [0x0e] = get_masks,
	[0x0f] = set_device, [0x10] = set_device, [0x11] = set_device, [0x12] = get_device, [0x13] = get_device, [0x14] = get_device,
	[0x15] = control_device, [0x16] = control_device, [0x17] = control_device,
	[0x18] = write_character, [0x19] = write_character, [0x1a] = write_string, [0x1b] = write_string, [0x1c] = write_string,
	[0x1d] = write_string, [0x1e] = write_block, [0x1f] = write_block, [0x20] = write_c_string, [0x21] = write_c_string,
	[0x22] = read_character, [0x23] = read_block, [0x24] = read_line,
};
const struct iigs_handler_table iigs_text_handlers = IIGS_HANDLER_TABLE(handlers);
