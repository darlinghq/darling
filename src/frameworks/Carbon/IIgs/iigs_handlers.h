// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// What the native side of a call gets from the dispatcher, for the files that implement tool sets
#ifndef IIGS_HANDLERS_H
#define IIGS_HANDLERS_H

#include "iigs_dispatch.h"

struct iigs_guest_registers {
	uint16_t a, x, y, d;
	uint8_t dbr, p;
};

#define IIGS_GUEST_STACK_BYTES 128u

/* A routine of the guest to run before the call is answered. It is entered as by JSL and returns by RTL. */
struct iigs_guest_request {
	iigs_handler resume; /* goes on with the call when the routine has returned */
	uint32_t target;
	uint32_t token; /* for resume, which finds it in returned */
	struct iigs_guest_registers registers; /* the caller's, unless the handler changes them */
	bool native; /* enter it in native mode, also from emulation mode */
	bool makes_call; /* the target is the vector for calls of tool sets: see iigs_tool_invoke */
	bool jsr; /* enter it as by JSR in emulation mode; it is in bank $00, may be an entry of the firmware, and returns by RTS */
	bool tool_entry; /* it is a function of a tool set, which finds two return addresses */
	/* The routine takes its arguments off the stack and leaves the result, whose space is above them. */
	unsigned argument_size, result_size;
	uint8_t arguments[2 * IIGS_GUEST_STACK_BYTES]; /* from the lowest address, after the return address; then what the result's space holds */
};

struct iigs_guest_result {
	struct iigs_guest_registers registers;
	uint32_t token;
	uint8_t bytes[IIGS_GUEST_STACK_BYTES];
};

struct iigs_invocation {
	struct iigs_dispatch *dispatch;
	struct iigs_memory *memory;
	const struct iigs_dispatch_result *report;
	uint32_t arguments[32]; /* in the order in which the manual declares them */
	uint32_t value;         /* the result */
	uint8_t result[128];    /* the result instead of value, once iigs_tool_result has set it */
	unsigned result_size;
	void *context;          /* of a tool set that the embedder has added */
	struct iigs_cpu *cpu;   /* only the firmware's routines and iigs_guest_run change its registers, the dispatcher sets them when the call is done */
	/* SANE only: the opword says what else is on the stack. The call takes these many more bytes off it, and answers in registers. */
	unsigned extra_bytes;
	struct {
		bool set;
		uint16_t x, y;
		uint8_t mask, status; /* the bits of the status register that change, and their values */
	} registers;
	/* A handler that sets guest.resume is suspended: its error and value are ignored, and resume is called with the same arguments
	 * and with returned set.
	 */
	struct iigs_guest_request guest;
	const struct iigs_guest_result *returned;
};

/* The handlers of a tool set by their function numbers, the high bytes of the calls' numbers */
struct iigs_handler_table {
	const iigs_handler *handlers;
	size_t count;
};
#define IIGS_HANDLER_TABLE(array) { array, sizeof(array) / sizeof((array)[0]) }
extern const struct iigs_handler_table iigs_memory_handlers;
/* All operating system calls that have a row in the table */
uint16_t iigs_os_handler(struct iigs_invocation *call);
/* A routine of the guest that such a call waits for will not return. */
void iigs_os_abandon(struct iigs_os *os);
/* The handler of a row of the table, or NULL */
iigs_handler iigs_handler_for(const struct iigs_dispatch *dispatch, const struct iigs_call *call);
/* Set a result by its bytes, from the lowest address. False if the call has a result of another size. */
bool iigs_tool_result(struct iigs_invocation *call, const void *bytes, unsigned size);
/* Read the stack above the return address and the parameters in the table; offset 0 is what the program has pushed last there. */
bool iigs_tool_stack(const struct iigs_invocation *call, unsigned offset, void *bytes, unsigned size);

struct iigs_tool_argument {
	unsigned size;
	uint32_t value;
};
/* Have the guest make a call of a tool set before the call is answered: through the vector, so that tables which a program has
 * installed count. */
void iigs_tool_invoke(struct iigs_invocation *call, uint16_t number, const struct iigs_tool_argument *arguments, unsigned count,
	unsigned result_size, iigs_handler resume);

/* Enter a routine of the guest from where the processor stands. False, with nothing changed, if the stack or the target is not
 * usable memory or too many calls wait already. The dispatcher does it for a handler that fills in call->guest.
 */
bool iigs_guest_enter(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, const struct iigs_guest_request *request);

/* Run a routine of the guest until it returns, for native code that calls back while it works, such as the loop that follows the mouse in
 * a control. Where the handler can wait, guest.resume is the better way: heartbeat tasks do not run meanwhile here, and a call
 * that has to wait (iigs_dispatch_waits) ends the program. The routine is entered in native mode with 16-bit registers, the direct page and the data bank of the
 * caller; the arguments are on the stack from the lowest address. False when the program cannot go on; the handler returns then.
 */
bool iigs_guest_run(struct iigs_invocation *call, uint32_t target, const void *arguments, unsigned size);
/* The same for a call of a tool set, with a result of up to 4 bytes. error is what the call has returned, 0 for none. */
bool iigs_tool_run(struct iigs_invocation *call, uint16_t number, const struct iigs_tool_argument *arguments, unsigned count,
	unsigned result_size, uint32_t *value, uint16_t *error);

/* Synchronous edit filters and their tool calls must finish in one CPU slice. The stack result of a filter is optional. */
bool iigs_guest_run_filter(struct iigs_invocation *call, uint32_t target, const void *arguments, unsigned size, uint16_t *value);
bool iigs_guest_run_carry(struct iigs_invocation *call, uint32_t target, const void *arguments, unsigned size, bool *carry);
bool iigs_tool_run_filter(struct iigs_invocation *call, uint16_t number, const struct iigs_tool_argument *arguments, unsigned count,
	unsigned result_size, uint32_t *value, uint16_t *error);

#endif
