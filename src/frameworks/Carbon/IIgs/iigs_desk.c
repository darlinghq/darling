// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Desk Manager (Toolbox Reference 1, chapter 5, and 3, chapter 29; System 6.0.1 Programmer's Reference, p. 6): the lists of new and
// classic desk accessories, the calls of their routines, and the run queue. Windows, menus and the screen are the host's.

#include "iigs_tools_internal.h"

#include <stdlib.h>
#include <string.h>

enum {
	QUEUE_NO_ITEM = 0x0380, QUEUE_SIGNATURE, QUEUE_DUPLICATE, /* of AddToQueue, which are returned unchanged (Technical Note 24) */
	NOT_FOUND = 0x0510, NOT_SYSTEM_WINDOW = 0x0511,
};
/* Table 5-3; the edit commands are the numbers of SystemEdit and 4 more. REOPEN is new in System 6. */
enum { EVENT_ACTION = 1, RUN_ACTION, CURSOR_ACTION, EDIT_ACTIONS, REOPEN_ACTION = 12 };
/* Table 7-2 */
enum { MOUSE_DOWN = 1, MOUSE_UP, KEY_DOWN, AUTO_KEY = 5, UPDATE, ACTIVATE = 8, DESK_ACCESSORY = 10 };
/* What FindWindow returns (volume 3, table 52-3) */
enum { IN_DRAG = 0x14, IN_GO_AWAY = 0x16, IN_ZOOM = 0x17, SYSTEM_WINDOW = 0x8000 };

#define ACCESSORIES 249u /* the most in the menu of classic ones (volume 3, 29-2) */
#define RUN_ITEMS 256u
#define NEW_HEADER 20u
#define RUN_HEADER 12u
#define EVENT_RECORD 16u
#define NEVER 0xffffu
#define STACK_ACTION 0x80000000u
#define TEXT_SCREEN 0x800u

struct new_accessory {
	uint32_t handle, open, close, action, init, window;
	uint64_t last;                      /* when it had its last periodic action */
	uint16_t period, mask, menu, number; /* the ID in the menu; the number that OpenNDA returns */
	unsigned pass;
	bool busy; /* its open or close routine is running */
	uint8_t title[256];
};

struct classic_accessory {
	uint32_t handle, activate, shut_down;
	uint8_t title[256];
};

struct run_item {
	uint32_t address;
	uint16_t owner;
	uint64_t last;
	unsigned pass;
};

struct iigs_desk {
	struct new_accessory news[ACCESSORIES];
	struct classic_accessory classics[ACCESSORIES], alternate; /* the replacement of the built-in one for the display */
	struct run_item queue[RUN_ITEMS];
	unsigned new_count, classic_count, queue_count;
	unsigned running; /* routines of accessories that have not returned */
	unsigned next;    /* the accessory for DeskStartUp or DeskShutDown to go on with */
	unsigned pass;    /* of SystemTask: what has this number has had its turn */
	uint64_t tick;    /* when the pass began */
	bool active, choosing, cursor_done;
	uint32_t strings, own_strings; /* the address of the table that the program has set; the handle of ours */

	bool screen_saved, all_saved, display_saved;
	uint8_t screen[4][TEXT_SCREEN], pages[0x200];
	uint32_t token;
	struct iigs_text_device text[3];
	bool text_active;
};

struct iigs_desk *iigs_desk_create(void)
{
	return calloc(1, sizeof(struct iigs_desk));
}

static struct iigs_desk *state(const struct iigs_invocation *call)
{
	return call->dispatch->tools->desk;
}

static uint64_t ticks(const struct iigs_invocation *call)
{
	const struct iigs_tools_host *host = &call->dispatch->tools->host;
	return host->ticks ? host->ticks(host->context) : call->dispatch->tools->heartbeat_tick;
}

/* The main user ID of the owner of a block */
static uint16_t owner_of(const struct iigs_invocation *call, uint32_t handle)
{
	struct iigs_mm_block block;
	return iigs_mm_info(call->dispatch->mm, handle, &block) ? block.owner & 0xf0ffu : 0;
}

/* Run a routine of an accessory. Its files of resources are the current ones meanwhile (Technical Note 71). The index is for the handler
 * that finish is called from.
 */
static bool enter(struct iigs_invocation *call, uint32_t target, unsigned index, uint16_t owner, iigs_handler resume)
{
	struct iigs_desk *desk = state(call);
	target &= 0xffffff;
	if (!iigs_tool_target(call->memory, target) || call->dispatch->guest_depth == IIGS_GUEST_DEPTH)
		return false;
	struct iigs_resources *resources = call->dispatch->tools->resources;
	uint16_t previous = iigs_resources_switch(resources, owner);
	if (!owner)
		(void)iigs_resources_switch(resources, previous);
	call->guest.target = target;
	call->guest.resume = resume;
	call->guest.token = index | (uint32_t)previous << 16;
	call->guest.native = true;
	call->guest.registers.p &= (uint8_t)~(IIGS_P_M | IIGS_P_X);
	++desk->running;
	return true;
}

static unsigned finish(struct iigs_invocation *call)
{
	--state(call)->running;
	(void)iigs_resources_switch(call->dispatch->tools->resources, (uint16_t)(call->returned->token >> 16));
	return call->returned->token & 0xffff;
}

/* Call an action routine. With the high bit of its address it has the parameters on the stack and not in the registers (System 6.0.1
 * Programmer's Reference, p. 6). memory is what the parameter points to, if that is to be ours: it is on the stack then.
 */
static bool act(struct iigs_invocation *call, unsigned index, uint16_t code, uint32_t data, const uint8_t *memory, unsigned size,
	iigs_handler resume)
{
	const struct new_accessory *accessory = &state(call)->news[index];
	bool stack = accessory->action & STACK_ACTION;
	if (!enter(call, accessory->action, index, owner_of(call, accessory->handle), resume))
		return false;
	struct iigs_guest_request *guest = &call->guest;
	guest->result_size = size + (stack ? 2 : 0);
	if (size)
		data = (uint16_t)(call->cpu->s - size + 1);
	if (stack) {
		guest->tool_entry = true;
		guest->argument_size = 6;
		iigs_write(guest->arguments, 4, data);
		iigs_write(guest->arguments + 4, 2, code);
	} else {
		guest->registers.a = code;
		guest->registers.x = (uint16_t)data;
		guest->registers.y = (uint16_t)(data >> 16);
	}
	if (size)
		memcpy(guest->arguments + guest->argument_size + (stack ? 2 : 0), memory, size);
	return true;
}

static uint16_t action_result(const struct iigs_invocation *call, unsigned index)
{
	return state(call)->news[index].action & STACK_ACTION ? (uint16_t)iigs_read(call->returned->bytes, 2) : call->returned->registers.a;
}

static uint32_t front_window(const struct iigs_invocation *call)
{
	const struct iigs_tools_host *host = &call->dispatch->tools->host;
	struct iigs_desk_window_request request = {.action = IIGS_DESK_FRONT};
	return host->desk_window && !host->desk_window(host->context, &request) ? request.window : 0;
}

static uint16_t select_window(const struct iigs_invocation *call, uint32_t window)
{
	const struct iigs_tools_host *host = &call->dispatch->tools->host;
	struct iigs_desk_window_request request = {.action = IIGS_DESK_SELECT, .window = window};
	return host->desk_window ? host->desk_window(host->context, &request) : 0;
}

/* The place of the accessory whose window it is, or new_count */
static unsigned by_window(const struct iigs_desk *desk, uint32_t window)
{
	unsigned index = 0;
	while (index < desk->new_count && (!window || desk->news[index].window != window))
		++index;
	return index;
}

/* InstallNDA and InstallCDA
 * GUESS: the manual has no error for them. An accessory whose header cannot be right, and one that a running accessory wants to add
 * (Technical Note 71 says only that it fails), get the error for one that is not there. */
static uint16_t install_new(struct iigs_invocation *call)
{
	struct iigs_desk *desk = state(call);
	struct new_accessory accessory = {.handle = call->arguments[0]};
	struct iigs_mm_block block;
	uint8_t header[NEW_HEADER];
	if (desk->running || desk->new_count == ACCESSORIES || !iigs_mm_info(call->dispatch->mm, accessory.handle, &block) ||
		!block.address || block.size <= NEW_HEADER || !iigs_guest_read(call->memory, block.address, header, sizeof(header)))
		return NOT_FOUND;
	uint32_t length = block.size - NEW_HEADER < sizeof(accessory.title) ? block.size - NEW_HEADER : sizeof(accessory.title);
	if (!iigs_guest_read(call->memory, block.address + NEW_HEADER, accessory.title, length) || !memchr(accessory.title, 0, length))
		return NOT_FOUND;
	accessory.open = iigs_read(header, 4);
	accessory.close = iigs_read(header + 4, 4);
	accessory.action = iigs_read(header + 8, 4);
	accessory.init = iigs_read(header + 12, 4);
	accessory.period = (uint16_t)iigs_read(header + 16, 2);
	accessory.mask = (uint16_t)iigs_read(header + 18, 2);
	if (!iigs_tool_target(call->memory, accessory.open & 0xffffff) || !iigs_tool_target(call->memory, accessory.close & 0xffffff) ||
		!iigs_tool_target(call->memory, accessory.action & 0xffffff))
		return NOT_FOUND;
	bool used;
	do {
		++accessory.number;
		used = false;
		for (unsigned i = 0; i < desk->new_count; ++i) {
			if (desk->news[i].handle == accessory.handle)
				return 0;
			used |= desk->news[i].number == accessory.number;
		}
	} while (used);
	desk->news[desk->new_count++] = accessory;
	return 0;
}

static bool read_classic(const struct iigs_invocation *call, uint32_t handle, struct classic_accessory *accessory)
{
	struct iigs_mm_block block;
	uint8_t length, routines[8];
	*accessory = (struct classic_accessory){.handle = handle};
	if (!iigs_mm_info(call->dispatch->mm, handle, &block) || !block.address || block.size < 1 + sizeof(routines) ||
		!iigs_guest_read(call->memory, block.address, &length, 1) || length > block.size - 1 - sizeof(routines) ||
		!iigs_guest_read(call->memory, block.address + 1, accessory->title, length) ||
		!iigs_guest_read(call->memory, block.address + 1 + length, routines, sizeof(routines)))
		return false;
	accessory->activate = iigs_read(routines, 4) & 0xffffff;
	accessory->shut_down = iigs_read(routines + 4, 4) & 0xffffff;
	return iigs_tool_target(call->memory, accessory->activate);
}

static uint16_t install_classic(struct iigs_invocation *call)
{
	struct iigs_desk *desk = state(call);
	struct classic_accessory accessory;
	if (desk->running || desk->classic_count == ACCESSORIES || !read_classic(call, call->arguments[0], &accessory))
		return NOT_FOUND;
	for (unsigned i = 0; i < desk->classic_count; ++i) {
		if (desk->classics[i].handle == accessory.handle)
			return 0;
	}
	desk->classics[desk->classic_count++] = accessory;
	return 0;
}

static uint16_t remove_classic(struct iigs_invocation *call)
{
	struct iigs_desk *desk = state(call);
	for (unsigned i = 0; !desk->running && i < desk->classic_count; ++i) {
		if (desk->classics[i].handle != call->arguments[0])
			continue;
		memmove(&desk->classics[i], &desk->classics[i + 1], (--desk->classic_count - i) * sizeof(*desk->classics));
		return 0;
	}
	return NOT_FOUND;
}

/* Let the close routine of an accessory run. True if the call waits for it; closed says then which accessory it is. */
static bool close_window(struct iigs_invocation *call, unsigned index, iigs_handler closed)
{
	struct iigs_desk *desk = state(call);
	if (index >= desk->new_count || !desk->news[index].window || desk->news[index].busy)
		return false;
	struct new_accessory *accessory = &desk->news[index];
	if (enter(call, accessory->close, index, owner_of(call, accessory->handle), closed))
		return accessory->busy = true;
	accessory->window = 0; /* The routine is gone, so the window must be too. */
	return false;
}

static unsigned window_closed(struct iigs_invocation *call)
{
	unsigned index = finish(call);
	struct new_accessory *accessory = &state(call)->news[index];
	accessory->window = 0;
	accessory->busy = false;
	return index;
}

static uint16_t close_returned(struct iigs_invocation *call)
{
	(void)window_closed(call);
	return 0;
}

static uint16_t close_by_number(struct iigs_invocation *call)
{
	const struct iigs_desk *desk = state(call);
	unsigned index = 0;
	while (index < desk->new_count && desk->news[index].number != call->arguments[0])
		++index;
	(void)close_window(call, index, close_returned);
	return 0;
}

static uint16_t close_by_window(struct iigs_invocation *call)
{
	unsigned index = by_window(state(call), call->arguments[0]);
	if (index == state(call)->new_count)
		return NOT_SYSTEM_WINDOW;
	(void)close_window(call, index, close_returned);
	return 0;
}

/* True while there is one to close. */
static bool close_next(struct iigs_invocation *call, iigs_handler closed)
{
	for (unsigned i = 0; i < state(call)->new_count; ++i) {
		if (close_window(call, i, closed))
			return true;
	}
	return false;
}

static uint16_t close_all(struct iigs_invocation *call)
{
	if (call->returned)
		(void)window_closed(call);
	(void)close_next(call, close_all);
	return 0;
}

/* GUESS: an open window of the accessory is closed first. The manual does not say what becomes of it. */
static uint16_t remove_new(struct iigs_invocation *call)
{
	struct iigs_desk *desk = state(call);
	if (call->returned)
		(void)window_closed(call);
	for (unsigned i = 0; !desk->running && i < desk->new_count; ++i) {
		if (desk->news[i].handle != call->arguments[0])
			continue;
		if (!close_window(call, i, remove_new))
			memmove(&desk->news[i], &desk->news[i + 1], (--desk->new_count - i) * sizeof(*desk->news));
		return 0;
	}
	return NOT_FOUND;
}

/* The accessory puts its window in the space for the result. Without a window it counts as not open, as one that has shown a modal dialog
 * (volume 3, 29-2). */
static uint16_t opened(struct iigs_invocation *call)
{
	struct new_accessory *accessory = &state(call)->news[finish(call)];
	accessory->busy = false;
	accessory->window = iigs_read(call->returned->bytes, 4);
	accessory->last = ticks(call);
	call->value = accessory->number;
	return 0;
}

/* System 6.0.1 Programmer's Reference, p. 6: the accessory can say that its window is not to come to the front. */
static uint16_t reopened(struct iigs_invocation *call)
{
	const struct new_accessory *accessory = &state(call)->news[finish(call)];
	const uint8_t *answer = call->returned->bytes + (accessory->action & STACK_ACTION ? 2 : 0);
	call->value = accessory->number;
	return !accessory->window || iigs_read(answer, 2) ? 0 : select_window(call, accessory->window);
}

static uint16_t open_new(struct iigs_invocation *call)
{
	struct iigs_desk *desk = state(call);
	const uint8_t answer[2] = {0};
	for (unsigned i = 0; call->arguments[0] && i < desk->new_count; ++i) {
		struct new_accessory *accessory = &desk->news[i];
		if (accessory->menu != call->arguments[0])
			continue;
		if (accessory->busy)
			break;
		if (accessory->window)
			return act(call, i, REOPEN_ACTION, 0, answer, sizeof(answer), reopened) ? 0 : NOT_FOUND;
		if (!enter(call, accessory->open, i, owner_of(call, accessory->handle), opened))
			break;
		accessory->busy = true;
		call->guest.result_size = 4;
		return 0;
	}
	return NOT_FOUND;
}

/* The accessories get the IDs from 1 on, in the order in which they were installed. */
static uint16_t fix_menu(struct iigs_invocation *call)
{
	struct iigs_desk *desk = state(call);
	const struct iigs_tools_host *host = &call->dispatch->tools->host;
	struct iigs_desk_menu_entry entries[ACCESSORIES];
	for (unsigned i = 0; i < desk->new_count; ++i) {
		entries[i] = (struct iigs_desk_menu_entry){.id = desk->news[i].menu = (uint16_t)(i + 1), .title = desk->news[i].title};
	}
	return host->desk_menu ? host->desk_menu(host->context, (uint16_t)call->arguments[0], entries, desk->new_count) : 0;
}

/* DeskStartUp and DeskShutDown call the init routine of each new accessory, with a nonzero number in the accumulator or with 0, and
 * DeskShutDown also the shutdown routine of each classic one (5-4 and 5-7).
 * GUESS: DeskShutDown closes the open accessories first. The manual does not say that it closes them. */
static uint16_t start_or_stop(struct iigs_invocation *call);

static uint16_t accessory_told(struct iigs_invocation *call)
{
	(void)finish(call);
	return start_or_stop(call);
}

static uint16_t accessory_closed(struct iigs_invocation *call)
{
	(void)window_closed(call);
	return start_or_stop(call);
}

static uint16_t start_or_stop(struct iigs_invocation *call)
{
	struct iigs_desk *desk = state(call);
	bool start = call->report->number >> 8 == 2;
	if (!call->returned) {
		if (desk->running)
			return NOT_FOUND;
		desk->next = 0;
	}
	if (!start && close_next(call, accessory_closed))
		return 0;
	while (desk->next < desk->new_count + (start ? 0 : desk->classic_count + 1)) {
		unsigned i = desk->next++, classic = i - desk->new_count;
		uint32_t routine, handle;
		if (i < desk->new_count) {
			routine = desk->news[i].init;
			handle = desk->news[i].handle;
		} else {
			const struct classic_accessory *accessory = classic < desk->classic_count ? &desk->classics[classic] : &desk->alternate;
			routine = accessory->shut_down;
			handle = accessory->handle;
		}
		if (routine && enter(call, routine, i, owner_of(call, handle), accessory_told)) {
			call->guest.registers.a = start;
			return 0;
		}
	}
	desk->active = start;
	return 0;
}

/* SaveScrn and RestScrn */
static const uint32_t text_screens[] = {0x000400, 0x010400, 0xe00400, 0xe10400};

static bool save_screen(const struct iigs_invocation *call)
{
	struct iigs_desk *desk = state(call);
	bool read = true;
	for (unsigned i = 0; i < 4; ++i)
		read &= iigs_guest_read(call->memory, text_screens[i], desk->screen[i], TEXT_SCREEN);
	return desk->screen_saved = read;
}

static void restore_screen(const struct iigs_invocation *call)
{
	const struct iigs_desk *desk = state(call);
	for (unsigned i = 0; desk->screen_saved && i < 4; ++i)
		(void)iigs_guest_write(call->memory, text_screens[i], desk->screen[i], TEXT_SCREEN);
}

static uint16_t move_screen(struct iigs_invocation *call)
{
	if (call->report->number >> 8 == 9)
		(void)save_screen(call);
	else
		restore_screen(call);
	return 0;
}

/* SaveAll and RestAll: the text screens, pages 0 and 1 of bank 0, the state of the Text Tool Set and that of the display */
static bool save_all(const struct iigs_invocation *call)
{
	struct iigs_tools *tools = call->dispatch->tools;
	struct iigs_desk *desk = tools->desk;
	if (desk->all_saved || !iigs_guest_read(call->memory, 0, desk->pages, sizeof(desk->pages)) || !save_screen(call))
		return false;
	desk->display_saved = tools->host.text_state && tools->host.text_state(tools->host.context, false, &desk->token);
	memcpy(desk->text, tools->text, sizeof(desk->text));
	desk->text_active = tools->text_active;
	return desk->all_saved = true;
}

static void restore_display(struct iigs_tools *tools)
{
	struct iigs_desk *desk = tools->desk;
	if (desk->display_saved)
		(void)tools->host.text_state(tools->host.context, true, &desk->token);
	desk->all_saved = desk->display_saved = false;
}

static void restore_all(const struct iigs_invocation *call)
{
	struct iigs_tools *tools = call->dispatch->tools;
	struct iigs_desk *desk = tools->desk;
	if (!desk->all_saved)
		return;
	restore_screen(call);
	/* The stack can be there. The call still needs what is on it. */
	uint32_t size = call->cpu->s + 1u;
	(void)iigs_guest_write(call->memory, 0, desk->pages, size < sizeof(desk->pages) ? size : sizeof(desk->pages));
	memcpy(tools->text, desk->text, sizeof(desk->text));
	tools->text_active = desk->text_active;
	restore_display(tools);
}

static uint16_t move_all(struct iigs_invocation *call)
{
	if (call->report->number >> 8 == 0x0c)
		restore_all(call);
	else
		(void)save_all(call);
	return 0;
}

/* The strings of the menu of classic accessories: its title, the name of the first built-in one, the last entry and the line below. The
 * manual wants 39 characters in the first and the last. */
enum { TITLE, CONTROL_PANEL, QUIT, SELECT, STRINGS };
#define STRING_SIZE 40u
static const char strings[STRINGS][STRING_SIZE] = {
	"            Desk Accessories           ", "Control Panel", "Quit", "   Select:                   Open:     ",
};

static uint16_t set_strings(struct iigs_invocation *call)
{
	struct iigs_desk *desk = state(call);
	uint32_t handle = call->arguments[0], table = call->arguments[1] & 0xffffff;
	struct classic_accessory alternate = {0};
	if ((handle && !read_classic(call, handle, &alternate)) || (table && !iigs_guest_range(call->memory, table, STRINGS * 4, false)))
		return NOT_FOUND;
	desk->alternate = alternate;
	desk->strings = table;
	return 0;
}

static uint16_t get_strings(struct iigs_invocation *call)
{
	struct iigs_desk *desk = state(call);
	struct iigs_tools *tools = call->dispatch->tools;
	struct iigs_mm *mm = call->dispatch->mm;
	struct iigs_mm_block block;
	call->value = desk->strings;
	if (desk->strings)
		return 0;
	if (!desk->own_strings || !iigs_mm_info(mm, desk->own_strings, &block) || block.owner != tools->owner) {
		if (!iigs_tools_own_id(tools, mm))
			return IIGS_MM_MEMORY;
		uint16_t error = iigs_mm_allocate(mm, STRINGS * (4 + STRING_SIZE), tools->owner,
			IIGS_MM_FIXED | IIGS_MM_LOCKED | IIGS_MM_NO_SPECIAL, 0, &desk->own_strings);
		if (error)
			return error;
	}
	uint8_t bytes[STRINGS * (4 + STRING_SIZE)];
	if (!iigs_mm_info(mm, desk->own_strings, &block))
		return IIGS_MM_HANDLE;
	for (unsigned i = 0; i < STRINGS; ++i)
		iigs_write(bytes + i * 4, 4, block.address + STRINGS * 4 + i * STRING_SIZE);
	memcpy(bytes + STRINGS * 4, strings, sizeof(strings));
	if (!iigs_guest_write(call->memory, block.address, bytes, sizeof(bytes)))
		return IIGS_MM_HANDLE;
	call->value = block.address;
	return 0;
}

/* One of the program's strings, cut off where it is too long, or ours if there is none */
static void menu_string(const struct iigs_invocation *call, unsigned index, char string[STRING_SIZE])
{
	const struct iigs_desk *desk = state(call);
	uint8_t pointer[4], byte = 0;
	memcpy(string, strings[index], STRING_SIZE);
	if (!desk->strings || !iigs_guest_read(call->memory, desk->strings + index * 4, pointer, sizeof(pointer)))
		return;
	memset(string, 0, STRING_SIZE);
	uint32_t address = iigs_read(pointer, 4) & 0xffffff;
	for (unsigned i = 0; i + 1 < STRING_SIZE && iigs_guest_read(call->memory, address + i, &byte, 1) && byte; ++i)
		string[i] = (char)byte;
}

/* ChooseCDA shows the menu, runs what the user chooses, and shows the menu again until he chooses to quit (5-3). */
static uint16_t choose_classic(struct iigs_invocation *call)
{
	struct iigs_desk *desk = state(call);
	const struct iigs_tools_host *host = &call->dispatch->tools->host;
	if (call->returned)
		(void)finish(call);
	else if (desk->choosing || !host->desk_choose || !save_all(call))
		return 0;
	desk->choosing = true;
	struct iigs_desk_menu_entry entries[ACCESSORIES + 2];
	char title[STRING_SIZE], control_panel[STRING_SIZE], quit[STRING_SIZE], select[STRING_SIZE];
	menu_string(call, TITLE, title);
	menu_string(call, CONTROL_PANEL, control_panel);
	menu_string(call, QUIT, quit);
	menu_string(call, SELECT, select);
	entries[0] = (struct iigs_desk_menu_entry){IIGS_DESK_CONTROL_PANEL, (const uint8_t *)control_panel};
	entries[1] = (struct iigs_desk_menu_entry){IIGS_DESK_DISPLAY_MODE,
		desk->alternate.handle ? desk->alternate.title : (const uint8_t *)"Alternate Display Mode"};
	for (unsigned i = 0; i < desk->classic_count; ++i)
		entries[i + 2] = (struct iigs_desk_menu_entry){(uint16_t)(i + IIGS_DESK_DISPLAY_MODE + 1), desk->classics[i].title};
	const struct iigs_desk_classic_menu menu = {title, quit, select, entries, desk->classic_count + 2};
	for (uint16_t chosen; (chosen = host->desk_choose(host->context, &menu)) != 0; ) {
		const struct classic_accessory *accessory = chosen == IIGS_DESK_DISPLAY_MODE ? &desk->alternate :
			chosen > IIGS_DESK_DISPLAY_MODE && chosen < menu.count + 1 ? &desk->classics[chosen - IIGS_DESK_DISPLAY_MODE - 1] : NULL;
		if (accessory && accessory->handle) {
			if (enter(call, accessory->activate, 0, owner_of(call, accessory->handle), choose_classic))
				return 0;
		} else if (chosen > IIGS_DESK_DISPLAY_MODE || !host->desk_builtin) {
			break;
		} else {
			host->desk_builtin(host->context, chosen);
		}
	}
	desk->choosing = false;
	restore_all(call);
	call->value = 1; /* for SystemEvent */
	return 0;
}

static uint16_t event_handled(struct iigs_invocation *call)
{
	(void)finish(call);
	return 0;
}

/* Give an event to an accessory, if it wants this kind; those for its window it always gets (table 5-3). */
static bool give_event(struct iigs_invocation *call, unsigned index, uint16_t what, uint32_t address, const uint8_t *record)
{
	const struct iigs_desk *desk = state(call);
	if (index == desk->new_count)
		return false;
	bool window = what == UPDATE || what == ACTIVATE;
	bool input = what == MOUSE_DOWN || what == MOUSE_UP || what == KEY_DOWN || what == AUTO_KEY;
	if (!window && !(input && desk->news[index].mask & 1u << what))
		return false;
	return act(call, index, EVENT_ACTION, address, record, record ? EVENT_RECORD : 0, event_handled);
}

/* The window's parts are the host's to follow the mouse in; a click elsewhere makes it the front window, or is an event for it. */
static uint16_t system_click(struct iigs_invocation *call)
{
	const struct iigs_tools_host *host = &call->dispatch->tools->host;
	uint32_t record = call->arguments[0] & 0xffffff, window = call->arguments[1];
	uint16_t part = call->arguments[2] & (SYSTEM_WINDOW - 1);
	unsigned index = by_window(state(call), window);
	uint8_t bytes[EVENT_RECORD];
	if (index == state(call)->new_count || !iigs_guest_read(call->memory, record, bytes, sizeof(bytes)))
		return 0;
	if (part >= IN_DRAG && part <= IN_ZOOM) {
		struct iigs_desk_window_request request = {
			.action = IIGS_DESK_CLICK, .window = window, .part = part, .where = iigs_read(bytes + 10, 4),
			.modifiers = (uint16_t)iigs_read(bytes + 14, 2),
		};
		if (host->desk_window && !host->desk_window(host->context, &request) && part == IN_GO_AWAY && request.close)
			(void)close_window(call, index, close_returned);
		return 0;
	}
	if (front_window(call) != window)
		return select_window(call, window);
	(void)give_event(call, index, (uint16_t)iigs_read(bytes, 2), record, NULL);
	return 0;
}

/* The parameters are the fields of an event record from the last to the first: Technical Note 24 says that the picture in the manual
 * has them the wrong way round. A click in a window is left to the program, as SystemClick is there for it.
 */
static uint16_t system_event(struct iigs_invocation *call)
{
	const uint32_t *arguments = call->arguments;
	uint16_t what = (uint16_t)arguments[4];
	uint32_t window = what == UPDATE || what == ACTIVATE ? arguments[3] : front_window(call);
	uint8_t record[EVENT_RECORD];
	if (what == DESK_ACCESSORY) {
		call->value = 1;
		return choose_classic(call);
	}
	if (what == MOUSE_DOWN)
		return 0;
	iigs_write(record, 2, what);
	iigs_write(record + 2, 4, arguments[3]);
	iigs_write(record + 6, 4, arguments[2]);
	iigs_write(record + 10, 4, arguments[1]);
	iigs_write(record + 14, 2, arguments[0]);
	if (call->returned)
		(void)event_handled(call);
	else if (!give_event(call, by_window(state(call), window), what, 0, record))
		return 0;
	else
		call->guest.resume = system_event;
	call->value = 1;
	return 0;
}

static uint16_t system_edit(struct iigs_invocation *call)
{
	uint32_t edit = call->arguments[0];
	if (call->returned) {
		call->value = action_result(call, finish(call)) != 0;
		return 0;
	}
	unsigned index = by_window(state(call), front_window(call));
	if (edit >= 1 && edit <= 5 && index < state(call)->new_count)
		(void)act(call, index, (uint16_t)(EDIT_ACTIONS + edit), 0, NULL, 0, system_edit);
	return 0;
}

/* A run item starts with a header (volume 3, figure 29-1): the next one, the period, the signature and the time of its last run. */
static bool read_item(const struct iigs_invocation *call, uint32_t address, uint8_t header[RUN_HEADER])
{
	return iigs_guest_read(call->memory, address, header, RUN_HEADER) && iigs_read(header + 6, 2) == 0xa55a &&
		iigs_guest_range(call->memory, address, RUN_HEADER, true) && iigs_tool_target(call->memory, address + RUN_HEADER);
}

static void write_item(const struct iigs_invocation *call, uint32_t address, unsigned size, uint32_t value)
{
	uint8_t bytes[4];
	iigs_write(bytes, size, value);
	(void)iigs_guest_write(call->memory, address, bytes, size);
}

static uint16_t add_run_item(struct iigs_invocation *call)
{
	struct iigs_desk *desk = state(call);
	uint32_t address = call->arguments[0] & 0xffffff, handle = 0;
	uint8_t header[RUN_HEADER];
	if (!read_item(call, address, header))
		return QUEUE_SIGNATURE;
	for (unsigned i = 0; i < desk->queue_count; ++i) {
		if (desk->queue[i].address == address)
			return QUEUE_DUPLICATE;
	}
	if (desk->queue_count == RUN_ITEMS)
		return IIGS_MM_MEMORY;
	uint64_t now = ticks(call);
	write_item(call, address, 4, desk->queue_count ? desk->queue[0].address : 0);
	write_item(call, address + 8, 4, (uint32_t)now);
	memmove(desk->queue + 1, desk->queue, desk->queue_count++ * sizeof(*desk->queue));
	(void)iigs_mm_call(call->dispatch->mm, 0x1a, 0, &address, &handle); /* FindHandle */
	desk->queue[0] = (struct run_item){.address = address, .owner = handle ? owner_of(call, handle) : 0, .last = now, .pass = desk->pass};
	return 0;
}

static uint16_t remove_run_item(struct iigs_invocation *call)
{
	struct iigs_desk *desk = state(call);
	for (unsigned i = 0; i < desk->queue_count; ++i) {
		if (desk->queue[i].address != (call->arguments[0] & 0xffffff))
			continue;
		if (i)
			write_item(call, desk->queue[i - 1].address, 4, i + 1 < desk->queue_count ? desk->queue[i + 1].address : 0);
		memmove(desk->queue + i, desk->queue + i + 1, (--desk->queue_count - i) * sizeof(*desk->queue));
		return 0;
	}
	return QUEUE_NO_ITEM;
}

/* SystemTask: the run items, then the periodic actions of the open accessories, then the cursor action of the front one. A routine can
 * change the queue, so each search starts from the front. */
static uint16_t system_task(struct iigs_invocation *call)
{
	struct iigs_desk *desk = state(call);
	if (call->returned) {
		(void)finish(call);
	} else {
		if (desk->running)
			return 0;
		++desk->pass;
		desk->tick = ticks(call);
		desk->cursor_done = false;
	}
	for (unsigned i = 0; i < desk->queue_count; ++i) {
		struct run_item *item = &desk->queue[i];
		uint8_t header[RUN_HEADER];
		if (item->pass == desk->pass)
			continue;
		item->pass = desk->pass;
		uint64_t elapsed = desk->tick > item->last ? desk->tick - item->last : 0;
		item->last = desk->tick;
		if (!read_item(call, item->address, header))
			continue;
		uint32_t period = iigs_read(header + 4, 2);
		if (period == NEVER)
			continue;
		period = elapsed < period ? period - (uint32_t)elapsed : 0;
		write_item(call, item->address + 4, 2, period);
		if (period)
			continue;
		write_item(call, item->address + 8, 4, (uint32_t)desk->tick);
		if (enter(call, item->address + RUN_HEADER, 0, item->owner, system_task))
			return 0;
	}
	for (unsigned i = 0; i < desk->new_count; ++i) {
		struct new_accessory *accessory = &desk->news[i];
		if (!accessory->window || accessory->period == NEVER || accessory->pass == desk->pass)
			continue;
		accessory->pass = desk->pass;
		if (desk->tick < accessory->last || desk->tick - accessory->last < accessory->period)
			continue;
		accessory->last = desk->tick;
		if (act(call, i, RUN_ACTION, 0, NULL, 0, system_task))
			return 0;
	}
	if (desk->cursor_done)
		return 0;
	desk->cursor_done = true;
	unsigned front = by_window(desk, front_window(call));
	if (front < desk->new_count)
		(void)act(call, front, CURSOR_ACTION, 0, NULL, 0, system_task);
	return 0;
}

void iigs_desk_abandon(struct iigs_dispatch *dispatch)
{
	struct iigs_tools *tools = dispatch->tools;
	if (!tools)
		return;
	struct iigs_desk *desk = tools->desk;
	desk->running = 0;
	for (unsigned i = 0; i < desk->new_count; ++i)
		desk->news[i].busy = false;
	if (desk->choosing)
		restore_display(tools);
	desk->choosing = false;
}

/* DeskBootInit, DeskVersion, DeskReset, DeskStatus and GetNumNDAs.
 * GUESS: a reset forgets the windows and the run queue. The accessories stay, as the system installs them only when it starts. */
static uint16_t housekeeping(struct iigs_invocation *call)
{
	struct iigs_desk *desk = state(call);
	switch (call->report->number >> 8) {
	case 0x04:
		call->value = IIGS_DESK_VERSION;
		return 0;
	case 0x06:
		call->value = desk->active;
		return 0;
	case 0x1b:
		/* Page 5-17 has the installed ones in its text and the open ones in its picture; page 5-2 too has those that are installed. */
		call->value = desk->new_count;
		return 0;
	}
	if (desk->running)
		return 0;
	if (!desk->choosing)
		restore_all(call);
	desk->active = desk->screen_saved = false;
	desk->queue_count = 0;
	for (unsigned i = 0; i < desk->new_count; ++i)
		desk->news[i].window = 0;
	return 0;
}

static const iigs_handler handlers[] = {
	[0x01] = housekeeping, [0x02] = start_or_stop, [0x03] = start_or_stop, [0x04] = housekeeping, [0x05] = housekeeping,
	[0x06] = housekeeping, [0x09] = move_screen, [0x0a] = move_screen, [0x0b] = move_all, [0x0c] = move_all, [0x0e] = install_new,
	[0x0f] = install_classic, [0x11] = choose_classic, [0x13] = set_strings, [0x14] = get_strings, [0x15] = open_new,
	[0x16] = close_by_number, [0x17] = system_click, [0x18] = system_edit, [0x19] = system_task, [0x1a] = system_event,
	[0x1b] = housekeeping, [0x1c] = close_by_window, [0x1d] = close_all, [0x1e] = fix_menu, [0x1f] = add_run_item,
	[0x20] = remove_run_item, [0x21] = remove_classic, [0x22] = remove_new,
};
const struct iigs_handler_table iigs_desk_handlers = IIGS_HANDLER_TABLE(handlers);
