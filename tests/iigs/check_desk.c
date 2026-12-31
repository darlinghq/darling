// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The calls of the Desk Manager, and StartUpTools and ShutDownTools, made by a guest program

#include "tool_test.h"

#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>

#define CALLER (&f->c)

/* Routines and data in the memory of the guest */
#define ROUTINES 0x034000u
#define OPEN ROUTINES
#define CLOSE (ROUTINES + 0x20)
#define ACTION (ROUTINES + 0x40)
#define INIT (ROUTINES + 0x80)
#define CLASSIC (ROUTINES + 0x90)
#define STACK_ACTION (ROUTINES + 0xa0)
#define BROKEN (ROUTINES + 0xe0)
#define TASK (ROUTINES + 0x100)
#define TASK_2 (ROUTINES + 0x140)
#define SEEN 0x034400u /* what the routines have noted, words */
enum { CODE, EVENT, ANSWER, RESULT, APPLICATION, CLOSED, TOLD, CHOSEN, RUNS, RUNS_2, WINDOW, WINDOW_BANK, SEEN_WORDS };
#define WORD(n) (SEEN + 2 * (n))
#define RECORD 0x034500u
#define STRINGS 0x034600u
#define PATH 0x034700u
#define A_WINDOW 0x034800u
#define OTHER_WINDOW 0x034900u
#define CODE_OF_TOOLS 0x035000u
#define LOG 0x033000u /* of the tool sets below: the size of what follows, then the numbers of the calls and their parameters */

#define LONG(address) (uint8_t)(address), (uint8_t)((address) >> 8), (uint8_t)((address) >> 16)
#define COUNT_UP(address) 0xaf, LONG(address), 0x1a, 0x8f, LONG(address) /* LDA, INC, STA */

struct fixture {
	struct machine m;
	struct caller c;
	char root[4096];
	int dir;
	uint64_t tick;
	uint32_t front;
	unsigned selected, clicked, built_in, menu, entries, shown, missing;
	uint16_t choices[8];
	bool close, text;
	char title[40];
};

static uint64_t ticks(void *context)
{
	return ((const struct fixture *)context)->tick;
}

static void missing_toolset(void *context, uint16_t number)
{
	((struct fixture *)context)->missing = number;
}

static bool text_state(void *context, bool restore, uint32_t *token)
{
	struct fixture *f = context;
	CHECK(f->text == restore && (!restore || *token == 0x1234));
	*token = 0x1234;
	f->text = !restore;
	return true;
}

static uint16_t desk_window(void *context, struct iigs_desk_window_request *request)
{
	struct fixture *f = context;
	switch (request->action) {
	case IIGS_DESK_FRONT:
		request->window = f->front;
		break;
	case IIGS_DESK_SELECT:
		f->front = request->window;
		++f->selected;
		break;
	case IIGS_DESK_CLICK:
		CHECK(request->where == 0x140032 && request->modifiers == 0x80);
		request->close = f->close;
		++f->clicked;
		break;
	}
	return 0;
}

static uint16_t desk_menu(void *context, uint16_t menu, const struct iigs_desk_menu_entry *entries, size_t count)
{
	struct fixture *f = context;
	f->menu = menu;
	f->entries = (unsigned)count;
	for (size_t i = 0; i < count; ++i)
		CHECK(entries[i].id == i + 1 && !strcmp((const char *)entries[i].title, "  Test \\H**"));
	return menu ? 0 : 0x510;
}

static uint16_t desk_choose(void *context, const struct iigs_desk_classic_menu *menu)
{
	struct fixture *f = context;
	CHECK(f->text && menu->count >= 2 && menu->entries[0].id == IIGS_DESK_CONTROL_PANEL && menu->entries[1].id == IIGS_DESK_DISPLAY_MODE);
	CHECK(strlen(menu->title) == 39 && strlen(menu->select) == 39 && !strcmp(menu->quit, "Quit"));
	CHECK(!strcmp((const char *)menu->entries[0].title, "Control Panel"));
	strcpy(f->title, (const char *)menu->entries[1].title);
	for (size_t i = 2; i < menu->count; ++i)
		CHECK(!strcmp((const char *)menu->entries[i].title, "Test") && menu->entries[i].id == i + 1);
	return f->choices[f->shown++ % 8];
}

static void desk_builtin(void *context, uint16_t id)
{
	((struct fixture *)context)->built_in = id;
}

static void routines(struct fixture *f)
{
	const uint8_t open[] = { /* put the window in the space for the result */
		0xaf, LONG(WORD(WINDOW)), 0x83, 4, 0xaf, LONG(WORD(WINDOW_BANK)), 0x83, 6, 0x6b,
	};
	const uint8_t close[] = {COUNT_UP(WORD(CLOSED)), 0x6b};
	const uint8_t action[] = {
		0x8f, LONG(WORD(CODE)), 0x86, 0xf0, 0x84, 0xf2, /* STX $F0, STY $F2 */
		0xc9, 12, 0, 0xf0, 8,                           /* CMP #12, BEQ */
		0xa7, 0xf0, 0x8f, LONG(WORD(EVENT)), 0x80, 6,   /* LDA [$F0] */
		0xaf, LONG(WORD(ANSWER)), 0x87, 0xf0,           /* STA [$F0] */
		0x48, 0xa2, 0x1e, 0x14, 0x22, 0, 0, 0xe1, 0x68, /* GetCurResourceApp */
		0x8f, LONG(WORD(APPLICATION)), 0xaf, LONG(WORD(RESULT)), 0x6b,
	};
	const uint8_t init[] = {0x8f, LONG(WORD(TOLD)), 0x6b};
	const uint8_t classic[] = {COUNT_UP(WORD(CHOSEN)), 0x6b};
	/* The parameters are on the stack, below two return addresses, which go up over them. */
	const uint8_t stack_action[] = {
		0xa3, 7, 0xaa, 0xa3, 9, 0xa8, 0xa3, 11, 0x22, LONG(ACTION), 0x83, 13,
		0xa3, 5, 0x83, 11, 0xa3, 3, 0x83, 9, 0xa3, 1, 0x83, 7, 0x3b, 0x18, 0x69, 6, 0, 0x1b, 0x6b,
	};
	const uint8_t broken[] = {0x48, 0x5c, LONG(0xe101fc)};
	/* The header of a run item, and then the item: count, and ask for the next run in two ticks */
	const uint8_t task[] = {
		0, 0, 0, 0, 2, 0, 0x5a, 0xa5, 0, 0, 0, 0, COUNT_UP(WORD(RUNS)), 0xa9, 2, 0, 0x8f, LONG(TASK + 4), 0x6b,
	};
	const uint8_t task_2[] = { /* once, by taking itself off the queue */
		0, 0, 0, 0, 0, 0, 0x5a, 0xa5, 0, 0, 0, 0, COUNT_UP(WORD(RUNS_2)),
		0xf4, TASK_2 >> 16, 0, 0xf4, (uint8_t)TASK_2, (uint8_t)(TASK_2 >> 8), 0xa2, 5, 0x20, 0x22, 0, 0, 0xe1, 0x6b,
	};
	uint8_t *ram = f->c.memory->ram;
#define PLACE(address, code) memcpy(ram + address, code, sizeof(code))
	PLACE(OPEN, open);
	PLACE(CLOSE, close);
	PLACE(ACTION, action);
	PLACE(INIT, init);
	PLACE(CLASSIC, classic);
	PLACE(STACK_ACTION, stack_action);
	PLACE(BROKEN, broken);
	PLACE(TASK, task);
	PLACE(TASK_2, task_2);
	memset(ram + SEEN, 0, SEEN_WORDS * 2);
	put(&f->c, WORD(WINDOW), 4, A_WINDOW);
}

static struct fixture *start(const char *directory)
{
	struct fixture *f = calloc(1, sizeof(*f));
	CHECK(f);
	f->m = machine();
	f->c.memory = f->m.memory;
	f->c.dispatch.mm = f->m.mm;
	f->c.dispatch.os = iigs_os_create();
	f->c.dispatch.tools = iigs_tools_create((struct iigs_tools_host){
		.context = f, .ticks = ticks, .missing_toolset = missing_toolset, .text_state = text_state, .desk_window = desk_window,
		.desk_menu = desk_menu, .desk_choose = desk_choose, .desk_builtin = desk_builtin,
	}, NULL);
	CHECK(f->c.dispatch.os && f->c.dispatch.tools);
	int length = snprintf(f->root, sizeof(f->root), "%s/desk-XXXXXX", directory);
	CHECK(length > 0 && (size_t)length < sizeof(f->root) && mkdtemp(f->root));
	CHECK((f->dir = open(f->root, O_RDONLY | O_DIRECTORY)) >= 0);
	CHECK(!iigs_os_register_volume(f->c.dispatch.os, "Test", f->root, false));
	routines(f);
	return f;
}

static void finish(struct fixture *f)
{
	iigs_loader_clear(&f->c.dispatch);
	iigs_tools_destroy(f->c.dispatch.tools);
	iigs_os_destroy(f->c.dispatch.os);
	destroy(&f->m);
	DIR *entries = fdopendir(f->dir);
	CHECK(entries);
	for (const struct dirent *entry; (entry = readdir(entries)); )
		(void)unlinkat(f->dir, entry->d_name, 0);
	CHECK(!closedir(entries) && !rmdir(f->root));
	free(f);
}

static uint16_t seen(const struct fixture *f, unsigned word)
{
	return (uint16_t)iigs_read(f->c.memory->ram + WORD(word), 2);
}

static uint32_t block_of(struct fixture *f, uint16_t owner, const uint8_t *bytes, uint32_t size)
{
	uint32_t handle;
	struct iigs_mm_block block;
	CHECK(!iigs_mm_allocate(f->m.mm, size, owner, 0, 0, &handle) && iigs_mm_info(f->m.mm, handle, &block));
	CHECK(iigs_guest_write(f->c.memory, block.address, bytes, size));
	return handle;
}

static uint32_t new_accessory(struct fixture *f, uint16_t owner, uint32_t action, uint16_t period, uint16_t mask)
{
	uint8_t bytes[32] = {0};
	iigs_write(bytes, 4, OPEN);
	iigs_write(bytes + 4, 4, CLOSE);
	iigs_write(bytes + 8, 4, action);
	iigs_write(bytes + 12, 4, INIT);
	iigs_write(bytes + 16, 2, period);
	iigs_write(bytes + 18, 2, mask);
	strcpy((char *)bytes + 20, "  Test \\H**");
	return block_of(f, owner, bytes, sizeof(bytes));
}

static uint32_t classic_accessory(struct fixture *f, const char *name)
{
	uint8_t bytes[40] = {(uint8_t)strlen(name)};
	memcpy(bytes + 1, name, bytes[0]);
	iigs_write(bytes + 1 + bytes[0], 4, CLASSIC);
	iigs_write(bytes + 5 + bytes[0], 4, INIT);
	return block_of(f, f->m.id, bytes, 9u + bytes[0]);
}

/* Toolbox Reference 1, 5-3 to 5-8 and 5-12 to 5-20; 3, 29-2; System 6.0.1 Programmer's Reference, p. 6 */
static void new_accessories(struct fixture *f)
{
	uint16_t owner;
	CHECK(!iigs_id_new(f->m.mm, 0x5000, &owner));
	uint32_t handle = new_accessory(f, owner, ACTION, 3, 0x28), other = new_accessory(f, f->m.id, 0x80000000u | STACK_ACTION, 0xffff, 0x2e);
	uint32_t bad = new_accessory(f, f->m.id, 0xe10000, 0, 0), unended = block_of(f, f->m.id, (const uint8_t *)"01234567890123456789Title", 25);
	ERR(0e05, EDGE, 0x510, 0);
	ERR(0e05, EDGE, 0x510, bad);
	ERR(0e05, EDGE, 0x510, unended);
	CHECK(!OK(1b05, EDGE) && !OK(0e05, NORMAL, handle) && !OK(0e05, EDGE, handle) && !OK(0e05, NORMAL, other) && OK(1b05, NORMAL) == 2);
	CHECK(!OK(0605, EDGE) && !OK(0205, NORMAL) && seen(f, TOLD) == 1 && OK(0605, NORMAL) == 1 && !OK(0205, EDGE));
	ERR(1505, EDGE, 0x510, 1); /* There are no IDs before FixAppleMenu. */
	ERR(1e05, EDGE, 0x510, 0);
	CHECK(!OK(1e05, NORMAL, 7) && f->menu == 7 && f->entries == 2);
	ERR(1505, EDGE, 0x510, 3);
	ERR(1505, EDGE, 0x510, 0);

	/* The accessory has an application of the Resource Manager for itself, which is the current one in its routines only. */
	CHECK(!OK(021e, NORMAL, owner) && !OK(021e, NORMAL, f->m.id));
	uint32_t number = OK(1505, NORMAL, 1);
	CHECK(number && f->selected == 0);
	CHECK(OK(1505, NORMAL, 1) == number && seen(f, CODE) == 12 && f->selected == 1 && f->front == A_WINDOW);
	CHECK(seen(f, APPLICATION) == owner && OK(141e, NORMAL) == f->m.id);
	put(&f->c, WORD(ANSWER), 2, 1);
	CHECK(OK(1505, EDGE, 1) == number && f->selected == 1);
	put(&f->c, WORD(ANSWER), 2, 0);
	put(&f->c, WORD(WINDOW), 4, OTHER_WINDOW);
	uint32_t second = OK(1505, NORMAL, 2);
	CHECK(second != number && OK(1505, NORMAL, 2) == second && f->selected == 2 && f->front == OTHER_WINDOW);
	put(&f->c, WORD(ANSWER), 2, 1);
	CHECK(OK(1505, EDGE, 2) == second && f->selected == 2);

	/* SystemEdit */
	put(&f->c, WORD(RESULT), 2, 5);
	CHECK(OK(1805, NORMAL, 1) == 1 && seen(f, CODE) == 5 && OK(1805, NORMAL, 5) == 1 && seen(f, CODE) == 9);
	put(&f->c, WORD(RESULT), 2, 0);
	CHECK(!OK(1805, NORMAL, 3) && seen(f, CODE) == 7 && !OK(1805, EDGE, 6) && !OK(1805, EDGE, 0) && seen(f, CODE) == 7);
	f->front = A_WINDOW;
	put(&f->c, WORD(RESULT), 2, 1);
	CHECK(OK(1805, NORMAL, 2) == 1 && seen(f, CODE) == 6);
	f->front = 0x40000;
	CHECK(!OK(1805, EDGE, 2));

	/* SystemEvent: the last field of the event first */
	f->front = A_WINDOW;
	CHECK(OK(1a05, NORMAL, 0, 0x140032, 9, 0x41, 3) == 1 && seen(f, CODE) == 1 && seen(f, EVENT) == 3);
	CHECK(OK(1a05, NORMAL, 0, 0, 0, 0x41, 5) == 1 && seen(f, EVENT) == 5);
	CHECK(!OK(1a05, EDGE, 0, 0, 0, 0, 2) && !OK(1a05, EDGE, 0, 0, 0, 0, 1) && !OK(1a05, EDGE, 0, 0, 0, 0, 12) && seen(f, EVENT) == 5);
	CHECK(OK(1a05, NORMAL, 0, 0, 0, OTHER_WINDOW, 6) == 1 && seen(f, EVENT) == 6 && OK(1a05, NORMAL, 1, 0, 0, A_WINDOW, 8) == 1);
	CHECK(seen(f, EVENT) == 8 && !OK(1a05, EDGE, 1, 0, 0, 0x40000, 8));
	f->front = OTHER_WINDOW;
	CHECK(OK(1a05, NORMAL, 0, 0x140032, 0, 0, 2) == 1 && seen(f, EVENT) == 2);

	/* SystemClick */
	put(&f->c, RECORD, 2, 1);
	put(&f->c, RECORD + 10, 4, 0x140032);
	put(&f->c, RECORD + 14, 2, 0x80);
	put(&f->c, WORD(CODE), 2, 0);
	CHECK(!OK(1705, NORMAL, RECORD, OTHER_WINDOW, 0x8013) && seen(f, CODE) == 1 && seen(f, EVENT) == 1);
	put(&f->c, WORD(CODE), 2, 0);
	CHECK(!OK(1705, NORMAL, RECORD, A_WINDOW, 0x8013) && f->front == A_WINDOW && !seen(f, CODE)); /* only to the front */
	CHECK(!OK(1705, NORMAL, RECORD, A_WINDOW, 0x8013) && !seen(f, CODE)); /* It does not want these events. */
	CHECK(!OK(1705, EDGE, RECORD, 0x40000, 0x13) && !OK(1705, EDGE, IIGS_RAM_SIZE - 4, A_WINDOW, 0x13));
	CHECK(!OK(1705, NORMAL, RECORD, A_WINDOW, 0x8014) && f->clicked == 1 && !OK(1705, NORMAL, RECORD, A_WINDOW, 0x16) && !seen(f, CLOSED));
	f->close = true;
	CHECK(!OK(1705, NORMAL, RECORD, A_WINDOW, 0x8016) && f->clicked == 3 && seen(f, CLOSED) == 1);
	ERR(1c05, EDGE, 0x511, A_WINDOW);
	ERR(1c05, EDGE, 0x511, 0);
	CHECK(!OK(1605, EDGE, number) && !OK(1605, EDGE, 0) && seen(f, CLOSED) == 1);
	CHECK(!OK(1c05, NORMAL, OTHER_WINDOW) && seen(f, CLOSED) == 2);

	/* A modal dialog has come and gone while the accessory was opened. */
	put(&f->c, WORD(WINDOW), 4, 0);
	put(&f->c, WORD(CODE), 2, 0);
	CHECK(OK(1505, EDGE, 1) == number && OK(1505, EDGE, 1) == number && !seen(f, CODE));
	put(&f->c, WORD(WINDOW), 4, A_WINDOW);
	CHECK(OK(1505, NORMAL, 1) == number && !OK(1605, NORMAL, number) && seen(f, CLOSED) == 3);

	CHECK(OK(1505, NORMAL, 1) == number);
	put(&f->c, WORD(WINDOW), 4, OTHER_WINDOW);
	CHECK(OK(1505, NORMAL, 2) == second && !OK(1d05, NORMAL) && seen(f, CLOSED) == 5 && !OK(1d05, EDGE) && seen(f, CLOSED) == 5);
	CHECK(OK(1505, NORMAL, 2) == second);
	CHECK(!OK(2205, NORMAL, other) && seen(f, CLOSED) == 6 && OK(1b05, NORMAL) == 1);
	ERR(2205, EDGE, 0x510, other);

	/* A routine that never returns as it should does not keep the Desk Manager busy. */
	uint32_t broken = new_accessory(f, f->m.id, BROKEN, 0xffff, 0x2e);
	CHECK(!OK(0e05, NORMAL, broken) && !OK(1e05, NORMAL, 1) && OK(1505, NORMAL, 2));
	STOP(1505, EDGE, IIGS_DISPATCH_BAD_FRAME, 2);
	CHECK(!OK(2205, NORMAL, broken) && seen(f, CLOSED) == 7);
	put(&f->c, WORD(WINDOW), 4, A_WINDOW);
	CHECK(OK(1505, NORMAL, 1) == number);
	CHECK(!OK(0305, NORMAL) && !seen(f, TOLD) && seen(f, CLOSED) == 8 && !OK(0605, NORMAL) && !OK(0305, EDGE));
	CHECK(!OK(0505, NORMAL) && OK(1b05, NORMAL) == 1 && !OK(2205, NORMAL, handle));
}

/* Toolbox Reference 1, 5-8 and 5-29; 3, 29-3 to 29-8; the errors are in Technical Note 24 */
static void tasks(struct fixture *f)
{
	f->tick = 10;
	ERR(1f05, EDGE, 0x381, TASK + 2);
	ERR(1f05, EDGE, 0x381, IIGS_RAM_SIZE - 4);
	CHECK(!OK(1f05, NORMAL, TASK) && !OK(1905, NORMAL) && !seen(f, RUNS));
	ERR(1f05, EDGE, 0x382, TASK);
	f->tick = 11;
	CHECK(!OK(1905, NORMAL) && !seen(f, RUNS) && iigs_read(f->c.memory->ram + TASK + 4, 2) == 1);
	f->tick = 12;
	CHECK(!OK(1905, NORMAL) && seen(f, RUNS) == 1 && iigs_read(f->c.memory->ram + TASK + 4, 2) == 2 && !OK(1905, EDGE) && seen(f, RUNS) == 1);
	CHECK(!OK(1f05, NORMAL, TASK_2) && iigs_read(f->c.memory->ram + TASK_2, 4) == TASK);
	f->tick = 20;
	CHECK(!OK(1905, NORMAL) && seen(f, RUNS) == 2 && seen(f, RUNS_2) == 1);
	ERR(2005, EDGE, 0x380, TASK_2);
	put(&f->c, TASK + 4, 2, 0xffff);
	f->tick = 0x20000;
	CHECK(!OK(1905, NORMAL) && seen(f, RUNS) == 2 && iigs_read(f->c.memory->ram + TASK + 4, 2) == 0xffff);
	put(&f->c, TASK + 6, 2, 0);
	CHECK(!OK(1905, EDGE) && !OK(2005, NORMAL, TASK));
	ERR(2005, EDGE, 0x380, TASK);

	uint32_t handle = new_accessory(f, f->m.id, ACTION, 3, 0);
	CHECK(!OK(0e05, NORMAL, handle) && !OK(1e05, NORMAL, 1) && OK(1505, NORMAL, 1));
	f->front = 0;
	put(&f->c, WORD(CODE), 2, 0);
	f->tick += 2;
	CHECK(!OK(1905, NORMAL) && !seen(f, CODE));
	f->tick += 1;
	CHECK(!OK(1905, NORMAL) && seen(f, CODE) == 2);
	f->front = A_WINDOW;
	CHECK(!OK(1905, NORMAL) && seen(f, CODE) == 3);
	CHECK(!OK(1f05, NORMAL, TASK_2) && !OK(0505, EDGE) && !OK(1905, EDGE) && seen(f, RUNS_2) == 1 && !OK(2205, NORMAL, handle));
}

/* Toolbox Reference 1, 5-3, 5-4 and 5-21 to 5-25 */
static void classic_accessories(struct fixture *f)
{
	uint8_t *ram = f->c.memory->ram;
	uint32_t handle = classic_accessory(f, "Test"), display = classic_accessory(f, "Display");
	/* A title that is longer than the block */
	static const uint8_t cut[14] = "\010Test";
	uint32_t bad = block_of(f, f->m.id, cut, sizeof(cut));
	ERR(0f05, EDGE, 0x510, bad);
	CHECK(!OK(0f05, NORMAL, handle) && !OK(0f05, EDGE, handle));

	CHECK(!OK(0a05, EDGE) && !OK(0c05, EDGE));
	ram[0x10400] = 1;
	CHECK(!OK(0905, NORMAL));
	ram[0x10400] = 2;
	CHECK(!OK(0a05, NORMAL) && ram[0x10400] == 1 && !OK(0905, EDGE));
	ram[0x75] = 3;
	OK(0f0c, NORMAL, 0, 5); /* SetInputDevice */
	CHECK(!OK(0b05, NORMAL) && f->text);
	ram[0x75] = ram[0x10400] = 4;
	OK(0f0c, NORMAL, 0, 6);
	CHECK(!OK(0b05, EDGE) && !OK(0c05, NORMAL) && !f->text && ram[0x75] == 3 && ram[0x10400] == 1);
	CHECK(OK(120c, NORMAL) == 5);

	memcpy(f->choices, (const uint16_t[]){3, 1, 2, 3, 0}, 10);
	CHECK(!OK(1105, NORMAL) && f->shown == 5 && seen(f, CHOSEN) == 2 && f->built_in == 2 && !f->text && !strcmp(f->title, "Alternate Display Mode"));
	f->shown = 0;
	memcpy(f->choices, (const uint16_t[]){3, 99}, 4);
	CHECK(OK(1a05, NORMAL, 0, 0, 0, 0, 10) == 1 && f->shown == 2 && seen(f, CHOSEN) == 3 && !f->text);

	uint32_t table = OK(1405, NORMAL);
	CHECK(table && OK(1405, EDGE) == table && !strcmp((const char *)ram + iigs_read(ram + table + 8, 4), "Quit"));
	for (unsigned i = 0; i < 4; ++i) {
		put(&f->c, STRINGS + i * 4, 4, STRINGS + 0x20 + i * 0x30);
		strcpy((char *)ram + STRINGS + 0x20 + i * 0x30, i == 1 ? "Control Panel" : i == 2 ? "Quit" : "0123456789012345678901234567890123456789012");
	}
	ERR(1305, EDGE, 0x510, bad, 0);
	ERR(1305, EDGE, 0x510, 0, IIGS_RAM_SIZE - 4);
	CHECK(!OK(1305, NORMAL, display, STRINGS) && OK(1405, NORMAL) == STRINGS);
	f->shown = 0;
	memcpy(f->choices, (const uint16_t[]){2, 0}, 4);
	CHECK(!OK(1105, NORMAL) && f->shown == 2 && seen(f, CHOSEN) == 4 && !strcmp(f->title, "Display"));
	CHECK(!OK(0305, NORMAL) && !OK(1305, EDGE, 0, 0) && OK(1405, NORMAL) == table);
	CHECK(!OK(2105, NORMAL, handle));
	ERR(2105, EDGE, 0x510, handle);
	f->shown = 0;
	f->choices[0] = 0;
	CHECK(!OK(1105, EDGE) && f->shown == 1);
	CHECK(OK(0405, NORMAL) == 0x303 && OK(0405, EDGE) == 0x303 && !OK(0105, NORMAL) && !OK(0105, EDGE));
}

/* A tool set of the guest. Its functions note their number and the words of their parameters in the log, take the parameters off the stack,
 * and return the error that is in the word at failing + 2 * function. */
static void tool_set(struct fixture *f, uint8_t set, unsigned words, uint16_t version, uint16_t error)
{
	enum { FUNCTIONS = 0x15, SPACE = 0x400 };
	uint32_t table = CODE_OF_TOOLS + set * SPACE;
	uint8_t *ram = f->c.memory->ram;
	memset(ram + table, 0, SPACE);
	put(&f->c, table, 4, FUNCTIONS);
	uint8_t *out = ram + table + FUNCTIONS * 4;
	for (unsigned function = 1; function < FUNCTIONS; ++function) {
		if (function > 4 && function != 0x0a && function != 0x14)
			continue;
		put(&f->c, table + function * 4, 4, (uint32_t)(out - ram) - 1);
		if (function == 4) {
			const uint8_t code[] = {0xa9, (uint8_t)version, (uint8_t)(version >> 8), 0x83, 7, 0xa9, 0, 0, 0x18, 0x6b};
			memcpy(out, code, sizeof(code));
			out += sizeof(code);
			continue;
		}
		unsigned count = function == 2 ? words : 0;
		uint16_t result = function == 2 ? error : function == 3 ? 0x0303 : 0;
		const uint8_t begin[] = {0x9b, 0xaf, LONG(LOG), 0xaa, 0x98, 0x9f, LONG(LOG + 2), 0xe8, 0xe8}; /* TXY, LDA, TAX, TYA, STA, INX, INX */
		memcpy(out, begin, sizeof(begin));
		out += sizeof(begin);
		for (unsigned i = count; i-- > 0; ) {
			const uint8_t word[] = {0xa3, (uint8_t)(7 + 2 * i), 0x9f, LONG(LOG + 2), 0xe8, 0xe8};
			memcpy(out, word, sizeof(word));
			out += sizeof(word);
		}
		const uint8_t end[] = {0x8a, 0x8f, LONG(LOG)};
		memcpy(out, end, sizeof(end));
		out += sizeof(end);
		for (unsigned i = 6; count && i; i -= 2) {
			const uint8_t move[] = {0xa3, (uint8_t)(i - 1), 0x83, (uint8_t)(i - 1 + 2 * count)};
			memcpy(out, move, sizeof(move));
			out += sizeof(move);
		}
		const uint8_t leave[] = {
			0x3b, 0x18, 0x69, (uint8_t)(2 * count), 0, 0x1b, 0xa9, (uint8_t)result, (uint8_t)(result >> 8), 0xc9, 1, 0, 0x6b,
		};
		memcpy(out, leave, sizeof(leave));
		out += sizeof(leave);
	}
	CHECK(out <= ram + table + SPACE);
	CHECK(!OK(0a01, NORMAL, 0, set, table));
}

static void check_log(struct fixture *f, const uint16_t *words, unsigned count)
{
	const uint8_t *log = f->c.memory->ram + LOG;
	if (iigs_read(log, 2) != 2 * count)
		fprintf(stderr, "%u words in the log, not %u\n", iigs_read(log, 2) / 2, count);
	for (unsigned i = 0; i < count; ++i) {
		if (iigs_read(log + 2 + 2 * i, 2) != words[i])
			fprintf(stderr, "word %u is %04x, not %04x\n", i, iigs_read(log + 2 + 2 * i, 2), words[i]);
		CHECK(iigs_read(log + 2 + 2 * i, 2) == words[i]);
	}
	CHECK(iigs_read(log, 2) == 2 * count);
	put(&f->c, LOG, 2, 0);
}
#define LOGGED(...) check_log(f, (const uint16_t[]){__VA_ARGS__}, sizeof((const uint16_t[]){__VA_ARGS__}) / 2)

static uint32_t record(struct fixture *f, uint8_t *bytes, uint16_t mode, const uint8_t *sets, unsigned count)
{
	memset(bytes, 0, 12);
	iigs_write(bytes + 2, 2, mode);
	iigs_write(bytes + 6, 4, 0x123456); /* not a handle; it is only an output of StartUpTools */
	iigs_write(bytes + 10, 2, count);
	for (unsigned i = 0; i < count; ++i) {
		iigs_write(bytes + 12 + 4 * i, 2, sets[i]);
		iigs_write(bytes + 14 + 4 * i, 2, 0x0100);
	}
	CHECK(iigs_guest_write(f->c.memory, RECORD, bytes, 12 + 4 * count));
	return 12 + 4 * count;
}

/* Toolbox Reference 3, 51-3 to 51-12, 51-17 to 51-19 and E-69; System 6.0.1 Programmer's Reference, p. 32; Technical Notes 24 and 83 */
static void start_up_tools(struct fixture *f)
{
	static const struct { uint8_t set, words; } sets[] = {
		{0x04, 4}, {0x06, 7}, {0x0e, 1}, {0x0f, 2}, {0x10, 2}, {0x12, 0}, {0x14, 2}, {0x17, 2}, {0x19, 3}, {0x1a, 4}, {0x23, 0},
	};
	uint8_t bytes[12 + 4 * 16];
	const uint8_t *ram = f->c.memory->ram;
	struct iigs_mm_block block;
	uint16_t id = f->m.id;
	ERR(1801, EDGE, 0x103, id, 3, RECORD);
	ERR(1801, EDGE, 0x103, id, 0, 0);
	ERR(1801, EDGE, 0x103, id, 1, 0x123456);
	uint32_t size = record(f, bytes, 0x80, (const uint8_t[]){0x99}, 1);
	put(&f->c, RECORD, 2, 1);
	ERR(1801, EDGE, 0x103, id, 0, RECORD);
	put(&f->c, RECORD, 2, 0);
	ERR(1801, EDGE, 0x207, 0x3fff, 0, RECORD);
	ERR(1801, EDGE, 0x46, id, 0, RECORD); /* GS/OS runs no program. */

	/* The program has a resource fork with a record in it. */
	const char *path = ":Test:Main";
	put(&f->c, PATH, 2, (uint32_t)strlen(path));
	CHECK(iigs_guest_write(f->c.memory, PATH + 2, path, (uint32_t)strlen(path)));
	CHECK(!OK(021e, NORMAL, id) && !OK(091e, NORMAL, 0, 6, 0xc3, PATH));
	uint32_t file = OK(0a1e, NORMAL, 3, 0, PATH);
	size = record(f, bytes, 0, (const uint8_t[]){0x04}, 1);
	CHECK(!OK(0c1e, NORMAL, block_of(f, id, bytes, size), 0, 0x8013, 9) && !OK(0b1e, NORMAL, file) && !OK(031e, NORMAL));
	CHECK(!iigs_os_set_program(f->c.dispatch.os, path));

	record(f, bytes, 0x80, (const uint8_t[]){0x99}, 1);
	ERR(1801, EDGE, 0x104, id, 0, RECORD);
	CHECK(f->missing == 0x99 && OK(141e, NORMAL) == 0x401e); /* The Resource Manager is shut down again. */
	for (unsigned i = 0; i < sizeof(sets) / sizeof(*sets); ++i)
		tool_set(f, sets[i].set, sets[i].words, 0x0201, 0);
	put(&f->c, LOG, 2, 0);
	record(f, bytes, 0x80, (const uint8_t[]){0x04}, 1);
	put(&f->c, RECORD + 14, 2, 0x0202);
	ERR(1801, EDGE, 0x104, id, 0, RECORD);
	put(&f->c, RECORD + 14, 2, 0x0201);
	put(&f->c, LOG, 2, 0);

	/* In any order, with some that are there in any case, twice, or not in the manual */
	record(f, bytes, 0x80, (const uint8_t[]){5, 0x23, 0x1a, 0x19, 0x17, 0x14, 0x0f, 0x10, 0x0e, 0x06, 0x12, 0x04, 3, 0x1e, 1, 4}, 16);
	CHECK(OK(1801, NORMAL, id, 0, RECORD) == RECORD && OK(0605, NORMAL) == 1 && OK(061e, NORMAL) == 1 && OK(141e, NORMAL) == id);
	uint32_t pages = iigs_read(ram + RECORD + 6, 4);
	file = iigs_read(ram + RECORD + 4, 2);
	CHECK(file && OK(121e, NORMAL) == file && iigs_mm_info(f->m.mm, pages, &block) && block.owner == id && block.size == 0xb00);
	CHECK(block.address < 0x10000 && !(block.address & 0xff));
	uint16_t page = (uint16_t)block.address;
	LOGGED(0x204, page, 0x80, 160, id, 0x212, 0x206, (uint16_t)(page + 0x300), 20, 0, 640, 0, 200, id, 0x20e, id,
		0x210, id, (uint16_t)(page + 0x400), 0x20f, id, (uint16_t)(page + 0x500), 0x214, id, (uint16_t)(page + 0x600),
		0x217, id, (uint16_t)(page + 0x700), 0x219, 0, 0, 0, 0x21a, (uint16_t)(page + 0x800), 0, 0, 20, 0x141a, 0x223, 0x0a12);
	/* An error of a tool set does not keep the others from being shut down; it is returned at the end. */
	ERR(1901, EDGE, 0x303, 0, RECORD);
	LOGGED(0x323, 0x31a, 0x319, 0x317, 0x314, 0x30f, 0x310, 0x30e, 0x306, 0x312, 0x304);
	CHECK(!OK(0605, NORMAL) && OK(141e, NORMAL) == 0x401e && !iigs_mm_info(f->m.mm, pages, &block));

	/* A record in a block, and one in a resource. Standard File may have been shut down by an accessory. */
	size = record(f, bytes, 0, (const uint8_t[]){0x17}, 1);
	uint32_t handle = block_of(f, id, bytes, size);
	CHECK(OK(1801, NORMAL, id, 1, handle) == handle && !OK(1901, NORMAL, 1, handle) && !iigs_mm_info(f->m.mm, handle, &block));
	put(&f->c, LOG, 2, 0);
	ERR(1801, EDGE, 0x1e06, id, 2, 8);
	handle = OK(1801, NORMAL, id, 2, 9);
	CHECK(iigs_mm_info(f->m.mm, handle, &block) && iigs_read(ram + block.address + 4, 2) == OK(121e, NORMAL));
	CHECK(iigs_mm_info(f->m.mm, iigs_read(ram + block.address + 6, 4), &block));
	LOGGED(0x204, (uint16_t)block.address, 0, 160, id);
	ERR(1901, EDGE, 0x303, 1, handle);
	CHECK(!iigs_mm_info(f->m.mm, handle, &block) && !OK(1901, EDGE, 0, 0));
	ERR(1901, EDGE, 0x103, 2, 9);
	put(&f->c, LOG, 2, 0);

	/* One that does not start: those before it are shut down, and the program keeps its block. */
	tool_set(f, 0x0e, 1, 0x0201, 0x0e01);
	put(&f->c, LOG, 2, 0);
	size = record(f, bytes, 0, (const uint8_t[]){0x0e, 0x06, 0x17}, 3);
	handle = block_of(f, id, bytes, size);
	struct outcome out = RUN(1801, EDGE, id, 1, handle);
	CHECK(out.error == 0x0e01 && !iigs_read(out.bytes, 4) && iigs_mm_info(f->m.mm, handle, &block) && OK(141e, NORMAL) == 0x401e);
	page = (uint16_t)iigs_read(ram + LOG + 4, 2);
	LOGGED(0x206, page, 20, 0, 320, 0, 200, id, 0x20e, id, 0x306);
	CHECK(f->c.coverage[0x18][1] == (NORMAL | EDGE) && f->c.coverage[0x19][1] == (NORMAL | EDGE));
}

int main(int argc, char **argv)
{
	CHECK(argc == 3);
	struct fixture *f = start(argv[2]);
	if (!strcmp(argv[1], "accessories")) {
		new_accessories(f);
		tasks(f);
		classic_accessories(f);
		check_coverage(&f->c, 5);
	} else if (!strcmp(argv[1], "start_tools")) {
		start_up_tools(f);
	} else {
		CHECK(!strcmp(argv[1], "random") && !OK(0e05, NORMAL, new_accessory(f, f->m.id, ACTION, 0, 0x2e)) && !OK(1e05, NORMAL, 1));
		CHECK(!OK(0f05, NORMAL, classic_accessory(f, "Test")) && OK(1505, NORMAL, 1));
		f->front = A_WINDOW;
		memset(f->choices, 0, sizeof(f->choices));
		random_calls(&f->c, 5, 1);
	}
	finish(f);
	return 0;
}
