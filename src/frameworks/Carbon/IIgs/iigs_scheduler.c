// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Scheduler ($07; Toolbox Reference 2, chapter 19): tasks that wait until the busy flag is zero. Only the program changes the flag,
// with INCBUSYFLG and DECBUSYFLG: the tool sets here can be called at any time.
#include "iigs_firmware.h"

#define BUSY_FLAG 0xe100ffu

static struct iigs_scheduler *state(const struct iigs_dispatch *dispatch)
{
	return &dispatch->tools->scheduler;
}

/* GUESS: the flag is one byte, since the manual gives an address and no size, and the vectors begin right after it. */
static uint8_t busy(const struct iigs_memory *memory)
{
	uint8_t flag = 0;
	iigs_guest_read(memory, BUSY_FLAG, &flag, 1);
	return flag;
}

static uint16_t task_done(struct iigs_invocation *call);

/* Enters the next task, if there is one and nothing is busy. */
static enum iigs_firmware_done next_task(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu)
{
	struct iigs_scheduler *scheduler = state(dispatch);
	struct iigs_guest_request request = {
		.resume = task_done, .native = true,
		.registers = {cpu->a, cpu->x, cpu->y, cpu->d, cpu->dbr, (uint8_t)(cpu->p & ~(IIGS_P_M | IIGS_P_X | IIGS_P_D))},
	};
	if (!scheduler->count || busy(cpu->memory))
		return FW_DONE;
	request.target = scheduler->tasks[0];
	--scheduler->count;
	for (unsigned i = 0; i < scheduler->count; ++i)
		scheduler->tasks[i] = scheduler->tasks[i + 1];
	return iigs_guest_enter(dispatch, cpu, &request) ? FW_SUSPENDED : FW_FAILED;
}

static uint16_t task_done(struct iigs_invocation *call)
{
	iigs_firmware_finish(call->dispatch, call->cpu, next_task(call->dispatch, call->cpu));
	return 0;
}

enum iigs_firmware_done iigs_scheduler_flag(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, bool more)
{
	uint8_t flag = busy(cpu->memory);
	if (more ? flag == 0xff : !flag) /* GUESS: it does not wrap around. */
		return FW_DONE;
	flag = (uint8_t)(more ? flag + 1 : flag - 1);
	if (!iigs_guest_write(cpu->memory, BUSY_FLAG, &flag, 1))
		return FW_FAILED;
	return more || !dispatch->tools ? FW_DONE : next_task(dispatch, cpu);
}

static uint16_t ran(struct iigs_invocation *call)
{
	call->value = 0xffff;
	return 0;
}

static uint16_t scheduler(struct iigs_invocation *call)
{
	struct iigs_scheduler *scheduler = state(call->dispatch);
	const uint32_t task = call->arguments[0] & 0xffffff;
	static const uint8_t zero;
	switch (call->report->number >> 8) {
	case 0x02: scheduler->stopped = false; return 0;
	case 0x03: scheduler->stopped = true; return 0;
	case 0x04: call->value = IIGS_SCHEDULER_VERSION; return 0;
	case 0x06: call->value = scheduler->stopped ? 0 : 0xffff; return 0; /* The Tool Locator has started it. */
	case 0x09:
		if (!iigs_tool_target(call->memory, task))
			return 0;
		if (!busy(call->memory)) {
			/* GUESS: a task that has nothing to wait for runs before the call returns. */
			call->guest.resume = ran;
			call->guest.target = task;
			call->guest.native = true;
			call->guest.registers.p &= (uint8_t)~(IIGS_P_M | IIGS_P_X | IIGS_P_D);
			return 0;
		}
		if (scheduler->count < sizeof(scheduler->tasks) / sizeof(*scheduler->tasks)) {
			scheduler->tasks[scheduler->count++] = task;
			call->value = 0xffff;
		}
		return 0;
	case 0x0a: scheduler->count = 0; return 0;
	default: /* SchBootInit and SchReset */
		*scheduler = (struct iigs_scheduler){0};
		iigs_guest_write(call->memory, BUSY_FLAG, &zero, 1);
		return 0;
	}
}

static const iigs_handler handlers[] = {
	[0x01] = scheduler, [0x02] = scheduler, [0x03] = scheduler, [0x04] = scheduler, [0x05] = scheduler, [0x06] = scheduler,
	[0x09] = scheduler, [0x0a] = scheduler,
};
const struct iigs_handler_table iigs_scheduler_handlers = IIGS_HANDLER_TABLE(handlers);
