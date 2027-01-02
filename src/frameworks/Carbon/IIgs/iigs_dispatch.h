// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// Calls from a guest program into the system. The program jumps to a vector in bank $E1, whose page traps; native code reads the
// parameters from the guest's stack, does the work, and returns to the program as the original would.
#ifndef IIGS_DISPATCH_H
#define IIGS_DISPATCH_H

#include "iigs_omf.h"

enum iigs_call_family {
	IIGS_CALL_TOOL,
	IIGS_CALL_OS, /* GS/OS, whose numbers start at $2000, and ProDOS 16 */
	IIGS_CALL_USER,
};

/* A row of iigs_calls.tsv */
struct iigs_call {
	enum iigs_call_family family;
	uint16_t number;
	const char *name;
	uint8_t result_bytes, parameter_count;
	uint8_t parameter_bytes[32]; /* of an operating system call: the fields of the parameter block, without the parameter count */
};
/* The row of a call, or NULL. A program's own tool sets (IIGS_CALL_USER) have none. */
const struct iigs_call *iigs_call_lookup(enum iigs_call_family family, uint16_t number);

enum iigs_dispatch_stop {
	IIGS_DISPATCH_NONE,
	IIGS_DISPATCH_MISSING,        /* a call that is not served */
	IIGS_DISPATCH_BAD_FRAME,      /* a jump to no known vector, or a stack that cannot be right */
	IIGS_DISPATCH_QUIT,           /* the program has ended; see iigs_os_quit_result */
	IIGS_DISPATCH_SHUTDOWN,       /* a program has shut the system down */
	IIGS_DISPATCH_SYSTEM_FAILURE, /* the original stops with its failure screen; error has the number */
	IIGS_DISPATCH_TEXT_INPUT,     /* the program waits for a character; go on with iigs_dispatch_resume_text */
	IIGS_DISPATCH_MIDI_OUTPUT,    /* the program waits until its MIDI data are sent; let time pass, then run the processor again */
	IIGS_DISPATCH_SPEECH,         /* the program waits until a text is spoken; go on as for MIDI_OUTPUT */
	IIGS_DISPATCH_FIRMWARE,       /* the program gives the machine back: to the Monitor or to BASIC, or for a restart */
	IIGS_DISPATCH_RETURNED,       /* only inside iigs_guest_run: the routine is done */
};
/* Whether the program goes on once the embedder has done something: brought a character, or let time pass. A new reason has to be there. */
bool iigs_dispatch_waits(enum iigs_dispatch_stop stop);

/* The last call. After IIGS_STOP_TRAP, stop says why the processor cannot go on. */
struct iigs_dispatch_result {
	enum iigs_dispatch_stop stop;
	enum iigs_call_family family;
	const struct iigs_call *call; /* NULL when the table does not have it */
	uint32_t caller, vector;      /* the program's JSL, and the address it jumped to */
	uint32_t parameter_block;     /* of an operating system call */
	uint16_t number, error;
	uint8_t stack_bytes[128];     /* the parameters and the space for the result, from the lowest address */
	size_t stack_size;
	const char *firmware;         /* the name of an entry of the firmware, or NULL */
};

#define IIGS_GUEST_DEPTH 8u

struct iigs_invocation;
/* The native side of a call; the value is the tool error or 0. See iigs_handlers.h. */
typedef uint16_t (*iigs_handler)(struct iigs_invocation *call);

struct iigs_handler_table;
/* A tool set that the embedder adds: one that has a state of its own, or that needs libraries which the dispatcher does without */
struct iigs_toolset {
	uint16_t version; /* what its version call returns; not 0 */
	const struct iigs_handler_table *handlers;
	void *context;    /* for its handlers */
};

/* A call that waits for a routine of the guest */
struct iigs_guest_frame {
	struct iigs_cpu cpu;
	struct iigs_dispatch_result report;
	iigs_handler resume;
	uint32_t token;
	uint16_t stack; /* of the processor when the routine returns */
	unsigned result_size;
	bool emulation, jsr;
};

/* The line that GETLN reads, and what of it has to be printed */
struct iigs_firmware_line {
	unsigned count, echo_count, echo_next;
	uint8_t echo[4];
	bool cursor_follows, finished;
};

/* What the routines of the firmware for the screen and the keyboard remember besides their bytes in page zero */
struct iigs_firmware_state {
	bool waiting; /* for a key, in the entry at wait_entry */
	uint16_t wait_stack;
	uint32_t wait_entry;
	bool enhanced;                          /* the 80-column firmware is on */
	bool alternate_characters;              /* were on before it */
	bool controls_off, mouse_text;
	uint8_t escape;                         /* how far an escape code has come */
	bool cursor_off, cursor_follows;        /* cursor_follows: the next character that is printed is the new cursor */
	bool own_cursor, cursor_shown;
	uint8_t cursor, shown_cursor, under_cursor;
	uint32_t cursor_cell;
	struct iigs_firmware_line line;
	bool text_copy;                         /* TEXT2COPY is on */
};

struct iigs_os;
struct iigs_tools;
struct iigs_loader;
/* The state of one machine. The embedder sets mm, and os, tools, libraries and unserved if it has any, and the rest to zero. Without tools
 * (iigs_tools.h) the Memory Manager is the only tool set of its own.
 */
struct iigs_dispatch {
	struct iigs_mm *mm;
	struct iigs_os *os;
	struct iigs_tools *tools;
	/* A program has made an operating system call with a number that is not known. It gets an error and goes on. */
	void (*unserved)(void *context, const struct iigs_dispatch_result *result);
	void *unserved_context;
	struct iigs_omf_libraries libraries;
	struct iigs_omf_image *image; /* of the program; NULL once it is shut down */
	struct iigs_loader *loader;   /* the other files that the System Loader has loaded; see iigs_loader_clear */
	struct iigs_toolset toolsets[256]; /* see iigs_dispatch_register */
	struct {
		void (*run)(void *context);
		void *context;
	} midi_poll; /* what MidiInputPoll does, when there is a MIDI Tool Set */
	struct iigs_dispatch_result result;
	struct {
		size_t next;
		uint16_t owner, stack;
		bool emulation, active;
	} launch;
	struct {
		uint32_t queue[IIGS_OOM_QUEUE_CAPACITY], requested;
		size_t count, next;
		unsigned stage;
		bool active;
	} oom;
	struct iigs_firmware_state firmware;
	struct iigs_guest_frame guest[IIGS_GUEST_DEPTH];
	size_t guest_depth;
	unsigned runs;    /* of iigs_guest_run that are not over */
	bool bounded_run;  /* nested routines share the filter call's time limit */
	size_t run_depth; /* what guest_depth was when the last of them began */
};

/* Add a tool set of the system. The handlers and the context stay the caller's. False if the set is there already or incomplete. */
bool iigs_dispatch_register(struct iigs_dispatch *dispatch, uint8_t number, struct iigs_toolset toolset);

/* Have the processor's jumps to the vectors of the system come to iigs_dispatch_trap. */
void iigs_dispatch_install(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu);
bool iigs_dispatch_trap(void *context, struct iigs_cpu *cpu);

/* Load a program and set the processor to its first instruction, or to that of its first initialization segment: the segments after
 * it are loaded once it has returned. The file must outlive the image. On false nothing stays loaded.
 */
bool iigs_dispatch_launch(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu,
	const struct iigs_omf *file, uint16_t owner, struct iigs_omf_image *image, struct iigs_omf_error *error);

/* Forget what the calls of the System Loader have loaded. The embedder does it before it destroys mm or starts another program. */
void iigs_loader_clear(struct iigs_dispatch *dispatch);

/* The segment in memory, of the program or of a file that it has loaded, that an address is in. The name is good until it is unloaded. */
bool iigs_dispatch_locate(const struct iigs_dispatch *dispatch, uint32_t address, const char **name, uint32_t *offset);

/* Ask again for the character that a call of the Text Tool Set or an entry of the firmware waits for. False if there is still none, or for another reason that the
 * result tells.
 */
bool iigs_dispatch_resume_text(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu);

#endif
