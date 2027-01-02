// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// What the dispatcher, the Tool Locator and the Miscellaneous Tool Set share
#ifndef IIGS_TOOLS_INTERNAL_H
#define IIGS_TOOLS_INTERNAL_H

#include "iigs_handlers.h"
#include "iigs_os.h"
#include "iigs_tools.h"

/* Technical Note 100 */
#define IIGS_TOOL_LOCATOR_VERSION 0x0300u
#define IIGS_MISC_TOOLS_VERSION 0x0301u
#define IIGS_SCHEDULER_VERSION 0x0300u
#define IIGS_ADB_VERSION 0x0300u
#define IIGS_TEXT_TOOLS_VERSION 0x0300u
#define IIGS_RESOURCE_VERSION 0x0101u
#define IIGS_DESK_VERSION 0x0303u
/* GUESS: that of GS/OS, which the loader is a part of. The manual gives only the format. */
#define IIGS_LOADER_VERSION IIGS_OS_VERSION

#define IIGS_HEARTBEAT_TASKS 256u

/* Function pointer table and work area of a tool set that the program has installed. fallback is the table that it replaced, for functions
 * past the end of the new one. */
struct iigs_tool_slot {
	uint32_t table, work_area, fallback;
};

struct iigs_message {
	uint8_t *bytes; /* NULL: free */
	uint32_t size;
	uint16_t id;
	bool named;
	uint8_t name[65];
};

struct iigs_text_device {
	uint32_t location; /* the slot, or the address of the driver */
	uint16_t type;
	uint8_t and_mask, or_mask;
};

/* Where a call of the Text Tool Set is, while it waits for a device */
struct iigs_text_transfer {
	uint32_t address, length, offset;
	uint8_t stream, character, end, tail, phase;
	bool reading, echo, line, single, done;
};

/* Where StartUpTools or ShutDownTools is, while it waits for a call of a tool set */
struct iigs_tool_start {
	uint32_t record, pages, path;  /* the record's address or handle, and handles */
	uint32_t page;                 /* the address of the next tool set's direct pages */
	uint16_t owner, kind, mode, file, error;
	uint8_t sets[256];             /* in the order in which they start */
	unsigned loaded, count, started; /* loaded: entries of the record; the others count in sets */
	bool running, stopping, disposes; /* disposes: of the record, at the end */
};

struct iigs_scheduler {
	bool stopped;
	unsigned count;
	uint32_t tasks[4]; /* the oldest first */
};

struct iigs_tools {
	struct iigs_tools_host host;
	struct iigs_tool_slot slots[2][256], defaults[256]; /* the system's tool sets, then the user's; what TLShutDown goes back to */
	uint32_t native_tables[256];                        /* handles */
	uint16_t owner;                                     /* of the Tool Locator's blocks */
	struct { uint32_t handle, token; } text_saves[16];
	struct iigs_message messages[256];
	uint32_t message_bytes;

	struct iigs_text_device text[3];
	struct iigs_text_transfer transfers[IIGS_GUEST_DEPTH + 1]; /* a driver of the guest can make calls too */
	bool text_active;

	struct iigs_tool_start starts[IIGS_GUEST_DEPTH + 1];
	struct iigs_resources *resources;
	struct iigs_desk *desk;
	struct iigs_scheduler scheduler;
	/* The Apple Desktop Bus Tool Set: what the program has set, configured once it has sent a configuration */
	struct { uint8_t modes, configuration[3]; bool started, configured; } adb;

	uint8_t battery[256];
	bool misc_active, misc_data; /* the data that GetAddr points to is in memory */
	uint16_t interrupts;         /* that are on, as GetIRQEnable returns them */
	uint32_t vectors[256];       /* those that are not in bank $E1 */
	uint32_t heartbeat[IIGS_HEARTBEAT_TASKS], due[IIGS_HEARTBEAT_TASKS];
	size_t heartbeat_count, due_count, due_next;
	uint64_t heartbeat_tick, tick_origin;
	uint16_t mouse_clamp[4], absolute_clamp[4]; /* least and greatest X, then of Y */
	struct { uint16_t x, y, mode; bool down; } mouse; /* as last read */
	bool events_read_mouse; /* the Event Manager is active */
};

extern const struct iigs_handler_table iigs_locator_handlers, iigs_misc_handlers, iigs_text_handlers, iigs_loader_handlers;
extern const struct iigs_handler_table iigs_resource_handlers, iigs_desk_handlers, iigs_scheduler_handlers, iigs_adb_handlers;

uint16_t iigs_start_up_tools(struct iigs_invocation *call);
uint16_t iigs_shut_down_tools(struct iigs_invocation *call);

/* TextBootInit */
void iigs_text_reset(struct iigs_tools *tools);
/* Go on with the call that waits for a character. */
uint16_t iigs_text_continue(struct iigs_invocation *call);

/* The program's jump through a jump table: load the segment that it wants. */
bool iigs_loader_jump(struct iigs_dispatch *dispatch, uint32_t instruction, uint32_t *target);
/* An initialization segment will not return. */
void iigs_loader_abandon(struct iigs_dispatch *dispatch);
/* The path of the first load file of a user ID, as LGetPathname2 returns it */
uint16_t iigs_loader_path(struct iigs_invocation *call, uint16_t owner, uint32_t *address);

struct iigs_resources *iigs_resources_create(void);
void iigs_resources_destroy(struct iigs_resources *resources);
/* A converter routine will not return. */
void iigs_resources_abandon(struct iigs_dispatch *dispatch);
/* Make another application the current one if it has started the Resource Manager, and return which was current, or 0. */
uint16_t iigs_resources_switch(struct iigs_resources *resources, uint16_t application);

struct iigs_desk *iigs_desk_create(void);
/* The routine of a desk accessory will not return. */
void iigs_desk_abandon(struct iigs_dispatch *dispatch);

/* What BootInit does, and Reset; memory is NULL while there is no guest yet. */
void iigs_misc_boot(struct iigs_tools *tools, struct iigs_memory *memory);
/* Put the data that GetAddr points to into memory, unless it is there. */
void iigs_misc_install(struct iigs_tools *tools, struct iigs_memory *memory);
/* Turn the interrupts of the vertical blanks on. */
void iigs_misc_blanks_on(struct iigs_tools *tools);
/* SysFailMgr: the dispatcher stops, and the embedder shows the failure. text is the address of the program's message, or 0, and
 * becomes the parameter_block of the result. */
void iigs_misc_failure(struct iigs_dispatch *dispatch, const struct iigs_memory *memory, uint16_t error, uint32_t text);
void iigs_misc_reset(struct iigs_tools *tools, struct iigs_memory *memory);
/* For EMStartUp: the limits of the mouse and of absolute devices, and the heartbeat, which runs while the Event Manager is active */
void iigs_misc_start_events(struct iigs_tools *tools, struct iigs_memory *memory, const uint16_t limits[4]);
void iigs_misc_stop_events(struct iigs_tools *tools);
/* A place of the mouse inside its limits, of which there is a least and a greatest one */
uint16_t iigs_mouse_between(uint16_t place, const uint16_t *limits);

/* Make sure that the tools have a user ID of their own, tools->owner. */
bool iigs_tools_own_id(struct iigs_tools *tools, struct iigs_mm *mm);
/* Whether native code answers a call */
bool iigs_tool_native(const struct iigs_dispatch *dispatch, uint16_t number);
bool iigs_tool_present(const struct iigs_dispatch *dispatch, uint16_t set);
/* The version of a tool set of ours, or 0 */
uint16_t iigs_tool_version(const struct iigs_dispatch *dispatch, uint8_t set);
/* The entry of a function in the tables of a slot, one less than its address, or 0 */
uint32_t iigs_tool_entry(const struct iigs_memory *memory, const struct iigs_tool_slot *slot, unsigned function);
/* Whether a routine of the guest can be there */
bool iigs_tool_target(const struct iigs_memory *memory, uint32_t address);

/* Where the native functions of a tool set begin when they are called through a function pointer table */
#define IIGS_NATIVE_TOOL_VECTOR 0xe101ecu

#endif
