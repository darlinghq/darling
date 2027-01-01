// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The calls of the Memory Manager's tool set, and the routines that a program has in the out-of-memory queue (Toolbox Reference 3,
// chapter 36): each may free memory when a call that needs some has not found it, before and after the Memory Manager purges.

#include "iigs_handlers.h"

static uint16_t continue_oom(struct iigs_invocation *call);

static uint16_t advance_oom(struct iigs_invocation *call, bool retry)
{
	struct iigs_dispatch *dispatch = call->dispatch;
	uint8_t function = (uint8_t)(call->report->number >> 8);
	unsigned stage = dispatch->oom.stage;
	if (retry) {
		uint16_t error = iigs_mm_try(dispatch->mm, function, call->report->caller,
			call->arguments, &call->value, false);
		if (error != IIGS_MM_MEMORY)
			return error;
	}
	for (; stage < 2; ++stage) {
		while (dispatch->oom.next < dispatch->oom.count) {
			uint32_t callback = dispatch->oom.queue[dispatch->oom.next++];
			if (!iigs_mm_oom_registered(dispatch->mm, callback))
				continue;
			if (!iigs_mm_oom_valid(dispatch->mm, callback)) {
				dispatch->result.stop = IIGS_DISPATCH_SYSTEM_FAILURE;
				return 0x0209;
			}
			/* Toolbox Reference 3, Memory Manager Update, callback stack. */
			call->guest.target = callback + 8;
			call->guest.resume = continue_oom;
			call->guest.argument_size = 6;
			call->guest.result_size = 4;
			iigs_write(call->guest.arguments, 2, stage);
			iigs_write(call->guest.arguments + 2, 4, dispatch->oom.requested);
			return 0;
		}
		if (stage == 0) {
			uint16_t error = iigs_mm_try(dispatch->mm, function, call->report->caller,
				call->arguments, &call->value, true);
			if (error != IIGS_MM_MEMORY)
				return error;
			dispatch->oom.stage = 1;
			dispatch->oom.next = 0;
		}
	}
	return IIGS_MM_MEMORY;
}

static uint16_t continue_oom(struct iigs_invocation *call)
{
	struct iigs_dispatch *dispatch = call->dispatch;
	uint16_t error = advance_oom(call, iigs_read(call->returned->bytes, 4) >= dispatch->oom.requested);
	dispatch->oom.active = call->guest.resume != NULL;
	return error;
}

static uint16_t memory_tool(struct iigs_invocation *call)
{
	struct iigs_dispatch *dispatch = call->dispatch;
	if (!dispatch->mm) {
		dispatch->result.stop = IIGS_DISPATCH_BAD_FRAME;
		return 0;
	}
	uint8_t function = (uint8_t)(call->report->number >> 8);
	bool allocates = function == 9 || function == 10 || function == 11 || function == 0x19;
	if (!allocates || dispatch->oom.active)
		return iigs_mm_call(dispatch->mm, function, call->report->caller, call->arguments,
			&call->value);
	dispatch->oom.count = iigs_mm_oom_snapshot(dispatch->mm, dispatch->oom.queue);
	if (!dispatch->oom.count)
		return iigs_mm_call(dispatch->mm, function, call->report->caller, call->arguments,
			&call->value);
	uint16_t error = iigs_mm_try(dispatch->mm, function, call->report->caller, call->arguments,
		&call->value, false);
	if (error != IIGS_MM_MEMORY)
		return error;
	uint32_t size = call->arguments[0];
	if (function == 11) {
		struct iigs_mm_block block;
		if (!iigs_mm_info(dispatch->mm, call->arguments[0], &block))
			return IIGS_MM_HANDLE;
		size = block.size;
	}
	if (size > IIGS_RAM_SIZE)
		return error;
	dispatch->oom.requested = size;
	dispatch->oom.stage = 0;
	dispatch->oom.next = 0;
	error = advance_oom(call, false);
	dispatch->oom.active = call->guest.resume != NULL;
	return error;
}

static const iigs_handler memory_handlers[] = {
	[0x01] = memory_tool, [0x02] = memory_tool, [0x03] = memory_tool,
	[0x04] = memory_tool, [0x05] = memory_tool, [0x06] = memory_tool,
	[0x09] = memory_tool, [0x0a] = memory_tool, [0x0b] = memory_tool,
	[0x0c] = memory_tool, [0x0d] = memory_tool,
	[0x10] = memory_tool, [0x11] = memory_tool, [0x12] = memory_tool,
	[0x13] = memory_tool, [0x18] = memory_tool, [0x19] = memory_tool,
	[0x1a] = memory_tool, [0x1b] = memory_tool, [0x1c] = memory_tool,
	[0x1d] = memory_tool, [0x1e] = memory_tool, [0x1f] = memory_tool,
	[0x20] = memory_tool, [0x21] = memory_tool, [0x22] = memory_tool,
	[0x23] = memory_tool, [0x24] = memory_tool, [0x25] = memory_tool,
	[0x28] = memory_tool, [0x29] = memory_tool, [0x2a] = memory_tool,
	[0x2b] = memory_tool, [0x2f] = memory_tool,
};
const struct iigs_handler_table iigs_memory_handlers = IIGS_HANDLER_TABLE(memory_handlers);
