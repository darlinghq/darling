// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#include "iigs_scan.h"

#include "iigs_firmware.h"
#include "iigs_tools_internal.h"

static uint16_t line_returned(struct iigs_invocation *call)
{
	(void)call;
	return 0;
}

/* Firmware Reference, appendix D, IRQ.SCAN through IRQ.OTHER: short registers, data bank and direct page 0, interrupts off. Whether the
 * routine took the interrupt, which it says with the carry, makes no difference, as there is nobody else to ask. */
static bool enter(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, uint32_t routine)
{
	const struct iigs_guest_request request = {
		.target = routine, .resume = line_returned, .native = true,
		.registers = {.a = cpu->a, .x = cpu->x, .y = cpu->y, .p = (uint8_t)((cpu->p & ~IIGS_P_D) | IIGS_P_M | IIGS_P_X | IIGS_P_I)},
	};
	dispatch->result = (struct iigs_dispatch_result){0};
	if (iigs_guest_enter(dispatch, cpu, &request))
		return true;
	dispatch->result.stop = IIGS_DISPATCH_BAD_FRAME;
	return false;
}

enum iigs_stop iigs_scan_run(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, struct iigs_hardware *hardware, uint64_t cycles)
{
	bool waits = false;
	for (;;) {
		bool outside = !dispatch->guest_depth && !dispatch->launch.active && !dispatch->oom.active;
		/* GUESS: a routine that returns has ended the interrupt, also when it has not written the register for that itself. */
		if (hardware->scan_served && outside)
			hardware->scan_line = hardware->scan_served = false;
		uint64_t to_line = iigs_hardware_scan(hardware);
		if (!hardware->scan_enabled)
			return iigs_cpu_run(cpu, cycles);
		if (hardware->scan_line) {
			uint32_t routine;
			if (waits)
				cpu->fault_address = 0; /* an interrupt ends a WAI, also when the processor does not take it */
			/* The routines of the program are in main memory. */
			if (outside && !(cpu->p & IIGS_P_I) && !(iigs_hardware_state(hardware) & IIGS_STATE_AUXILIARY) &&
				iigs_firmware_patched(cpu->memory, IIGS_VECTOR_SCAN, &routine)) {
				if (!enter(dispatch, cpu, routine))
					return IIGS_STOP_TRAP;
				hardware->scan_served = true;
			}
		}
		if (!cycles)
			return IIGS_STOP_BUDGET;
		uint64_t part = to_line < cycles ? to_line : cycles, before = cpu->cycles;
		enum iigs_stop stop = iigs_cpu_run(cpu, part);
		uint64_t spent = cpu->cycles - before;
		waits = stop == IIGS_STOP_WAI;
		if (waits) {
			/* The beam goes on while the processor waits. */
			if (spent < part)
				cpu->cycles = before + part;
			if (part == cycles)
				return stop;
		} else if (stop != IIGS_STOP_BUDGET) {
			return stop;
		}
		/* Traps use the budget up without cycles. */
		spent = spent > part ? spent : part;
		cycles -= spent < cycles ? spent : cycles;
	}
}
