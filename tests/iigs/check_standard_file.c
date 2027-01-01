// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Standard File Operations Tool Set: what Darling's file dialogs offer for the types and filter routines of a program, and the
// replies. The user is a timer that selects files in the panel and presses its buttons.
#include "classic_desk.h"

#include <limits.h>
#include <objc/message.h>
#include <objc/runtime.h>
#include <sys/stat.h>
#include <unistd.h>

#define PROMPT DATA
#define NAME (DATA + 0x100)
#define TYPES (DATA + 0x200)
#define REPLY (DATA + 0x300)
#define OUTPUT (DATA + 0x400)
#define OUTPUT2 (DATA + 0x800)
#define RECORD (DATA + 0xc00) /* the address of the last record that the filter routine got */
#define FILTER (CODE + 0x800)

#define SEND(type, object, name, ...) ((type(*)(id, SEL, ...))objc_msgSend)(object, sel_registerName(name), ##__VA_ARGS__)

static struct {
	const char *files[3]; /* to select; none: cancel */
	const char *name;     /* typed in a save dialog */
	char offered[256], folder[PATH_MAX], prompt[64];
	bool seen;
} user;
static char root[PATH_MAX], outside[PATH_MAX];

static id find_view(id view, Class class)
{
	if (SEND(signed char, view, "isKindOfClass:", class))
		return view;
	id children = SEND(id, view, "subviews"), found = nil;
	for (unsigned long i = 0; i < SEND(unsigned long, children, "count") && !found; ++i)
		found = find_view(SEND(id, children, "objectAtIndex:", i), class);
	return found;
}

static const char *utf8(id string)
{
	return string ? SEND(const char *, string, "UTF8String") : "";
}

static void act(CFRunLoopTimerRef timer, void *context)
{
	(void)timer;
	(void)context;
	id panel = SEND(id, SEND(id, (id)objc_getClass("NSApplication"), "sharedApplication"), "modalWindow");
	if (!panel || user.seen)
		return;
	user.seen = true;
	id list = find_view(SEND(id, panel, "contentView"), objc_getClass("NSOutlineView")), delegate = SEND(id, panel, "delegate");
	id rows = SEND(id, (id)objc_getClass("NSMutableIndexSet"), "indexSet");
	CHECK(list);
	strlcpy(user.folder, utf8(SEND(id, SEND(id, panel, "directoryURL"), "path")), sizeof(user.folder));
	strlcpy(user.prompt, utf8(SEND(id, panel, "message")), sizeof(user.prompt));
	for (long row = 0; row < SEND(long, list, "numberOfRows"); ++row) {
		id url = SEND(id, list, "itemAtRow:", row);
		const char *leaf = strrchr(utf8(SEND(id, url, "path")), '/') + 1;
		if (delegate && SEND(signed char, delegate, "panel:shouldEnableURL:", panel, url)) {
			strlcat(user.offered, leaf, sizeof(user.offered));
			strlcat(user.offered, " ", sizeof(user.offered));
		}
		for (unsigned i = 0; i < 3; ++i)
			if (user.files[i] && !strcmp(leaf, user.files[i]))
				SEND(void, rows, "addIndex:", (unsigned long)row);
	}
	SEND(void, list, "selectRowIndexes:byExtendingSelection:", rows, 0);
	if (user.name) {
		CFStringRef name = CFStringCreateWithCString(NULL, user.name, kCFStringEncodingUTF8);
		SEND(void, panel, "setNameFieldStringValue:", name);
		CFRelease(name);
	}
	SEND(void, panel, user.files[0] || user.name ? "ok:" : "cancel:", nil);
}

static void expect_user(const char *first, const char *second, const char *name)
{
	memset(&user, 0, sizeof(user));
	user.files[0] = first;
	user.files[1] = second;
	user.name = name;
}

static void host_file(const char *folder, const char *name, const char *contents)
{
	char path[PATH_MAX];
	snprintf(path, sizeof(path), "%s/%s", folder, name);
	FILE *file = fopen(path, "w");
	CHECK(file && fputs(contents, file) >= 0 && !fclose(file));
}

static void put_pascal(uint32_t address, const char *text)
{
	m.memory->ram[address] = (uint8_t)strlen(text);
	memcpy(m.memory->ram + address + 1, text, strlen(text));
}

static bool pascal_is(uint32_t address, const char *text)
{
	return m.memory->ram[address] == strlen(text) && !memcmp(m.memory->ram + address + 1, text, strlen(text));
}

/* A string of GS/OS behind the size of its block */
static bool output_is(uint32_t address, const char *text)
{
	return get_word(address + 2) == (int)strlen(text) && !memcmp(m.memory->ram + address + 4, text, strlen(text));
}

static bool handle_is(uint32_t handle, const char *text)
{
	uint32_t address, size;
	return iigs_guest_block(&qd, handle, &address, &size) && size == strlen(text) + 4 && get_word(address) == (int)size &&
		output_is(address, text);
}

static bool prefix_is(const char *prefix, const char *folder)
{
	char path[PATH_MAX], real[PATH_MAX];
	int fd = iigs_os_open_path(dispatch.os, prefix);
	const bool good = fd >= 0 && !fcntl(fd, F_GETPATH, path) && realpath(folder, real) && !strcmp(path, real);
	if (fd >= 0)
		close(fd);
	return good;
}

/* The routine that lets through the files with $1234 in the word at an offset of the record */
static void put_filter(unsigned offset)
{
	const uint8_t code[] = {
		0xa3, 4, 0x85, 0xf0, 0x8f, RECORD & 0xff, RECORD >> 8 & 0xff, RECORD >> 16,                          /* the pointer: its low word */
		0xa3, 6, 0x85, 0xf2, 0x8f, (RECORD + 2) & 0xff, (RECORD + 2) >> 8 & 0xff, (RECORD + 2) >> 16,        /* and the high one */
		0xa0, (uint8_t)offset, 0, 0xb7, 0xf0, 0xc9, 0x34, 0x12, 0xd0, 5, 0xa9, 2, 0, 0x80, 3, 0xa9, 0, 0,   /* LDY, LDA [], CMP, 2 or 0 */
		0x83, 8, 0xa3, 2, 0x83, 6, 0xa3, 1, 0x83, 5, 0x68, 0x68, 0x6b,                                      /* the result, and RTL */
	};
	CHECK(iigs_guest_write(m.memory, FILTER, code, sizeof(code)));
}

static void new_reply(unsigned kind, unsigned room)
{
	memset(m.memory->ram + REPLY, 0xee, 0x80);
	put(REPLY + 8, 2, kind);
	put(REPLY + 10, 4, OUTPUT);
	put(REPLY + 14, 2, kind);
	put(REPLY + 16, 4, OUTPUT2);
	memset(m.memory->ram + OUTPUT, 0xee, 0x800);
	put(OUTPUT, 2, room);
	put(OUTPUT2, 2, 0x200);
}

static void old_calls(void)
{
	/* All files; the reply, and the folder where the dialog begins */
	expect_user("Text.txt", NULL, NULL);
	memset(m.memory->ram + REPLY, 0xee, 160);
	TOOL(0x0917, 10, 10, PROMPT, 0, 0, REPLY);
	CHECK(!tool_error && user.seen && !strcmp(user.offered, "Folder Old,B31234 Other,B30001 Text.txt "));
	CHECK(!strcmp(user.folder, root) && !strcmp(user.prompt, "Which one?"));
	CHECK(get_word(REPLY) == -1 && get_word(REPLY + 2) == 4 && get_word(REPLY + 4) == 0 && pascal_is(REPLY + 6, "Text.txt"));
	CHECK(pascal_is(REPLY + 22, "/Disk/Text.txt") && m.memory->ram[REPLY + 151] == 0xee);
	CHECK(prefix_is("0:", root) && prefix_is("8:", root));

	/* Cancel leaves no file, and the prefix. */
	expect_user(NULL, NULL, NULL);
	TOOL(0x0917, 10, 10, PROMPT, 0, 0, REPLY);
	CHECK(!tool_error && user.seen && get_word(REPLY) == 0 && prefix_is("0:", root));

	/* A list of types, and a routine that gets only the files of the list */
	const uint8_t types[] = {2, 0x04, 0xb3};
	CHECK(iigs_guest_write(m.memory, TYPES, types, sizeof(types)));
	put_filter(0x1f);
	expect_user("Old,B31234", NULL, NULL);
	TOOL(0x0b17, 10, 10, PROMPT, FILTER, TYPES, 0, 0, REPLY);
	CHECK(!tool_error && !strcmp(user.offered, "Folder Old,B31234 ") && get_word(REPLY) == -1);
	CHECK(get_word(REPLY + 2) == 0xb3 && get_word(REPLY + 4) == 0x1234 && pascal_is(REPLY + 6, "Old"));
	/* The user looks at the list from the top to the bottom and cancels: the record of the last file is still in the memory of its block. */
	expect_user(NULL, NULL, NULL);
	TOOL(0x0b17, 10, 10, PROMPT, FILTER, TYPES, 0, 0, REPLY);
	const uint8_t *record = m.memory->ram + (get_long(RECORD) & 0xffffff);
	CHECK(record[0] == 0x18 && !memcmp(record + 1, "Text.txt", 8) && record[0x10] == 4 && iigs_read(record + 0x15, 3) == 5);
	CHECK(iigs_read(record + 0x21, 2) >> 9 >= 26 && record[0x1e] & 1);
	m.memory->ram[TYPES] = 1;
	expect_user(NULL, NULL, NULL);
	TOOL(0x0917, 10, 10, PROMPT, 0, TYPES, REPLY);
	CHECK(!strcmp(user.offered, "Folder Text.txt "));

	/* A new file with a long name, whose path is whole in the reply */
	expect_user(NULL, NULL, "A name with many letters");
	TOOL(0x0a17, 10, 10, PROMPT, NAME, 15, REPLY);
	CHECK(!tool_error && get_word(REPLY) == -1 && get_word(REPLY + 2) == 0 && pascal_is(REPLY + 6, "A name with man"));
	CHECK(pascal_is(REPLY + 22, "/Disk/A name with many letters"));
	TOOL(0x0d17, 1);
	CHECK(!tool_error);
}

static void new_calls(void)
{
	/* Strings in blocks of the program, and a block that is too small */
	expect_user("Other,B30001", NULL, NULL);
	new_reply(0, 0x40);
	TOOL(0x0e17, 10, 10, 0, PROMPT, 0, 0, REPLY);
	CHECK(!tool_error && get_word(REPLY) == -1 && get_word(REPLY + 2) == 0xb3 && get_long(REPLY + 4) == 1);
	CHECK(output_is(OUTPUT, "Other") && output_is(OUTPUT2, ":Disk:Other") && !strcmp(user.prompt, "Which one?"));
	expect_user("Other,B30001", NULL, NULL);
	new_reply(0, 7);
	TOOL(0x0e17, 10, 10, 0, PROMPT, 0, 0, REPLY);
	CHECK(tool_error == 0x4f && get_word(REPLY) == -1 && get_word(OUTPUT + 2) == 5 && !memcmp(m.memory->ram + OUTPUT + 4, "Oth\xee", 4));
	CHECK(output_is(OUTPUT2, ":Disk:Other"));

	/* New handles, a list with auxiliary types, and the record of GetDirEntry */
	const uint8_t list[] = {3, 0, 0, 0, 0xb3, 0, 0x34, 0x12, 0, 0, 0, 0xa0, 0xb3, 0, 0, 0, 0, 0, 0, 0x80, 0x04, 0, 9, 9, 9, 9};
	CHECK(iigs_guest_write(m.memory, TYPES, list, sizeof(list)));
	expect_user("Text.txt", NULL, NULL);
	new_reply(3, 0);
	TOOL(0x1017, 10, 10, 0, 0, PROMPT, 0, TYPES, 0, 0, REPLY);
	CHECK(!tool_error && !strcmp(user.offered, "Folder Old,B31234 Text.txt "));
	const uint32_t name = get_long(REPLY + 10), path = get_long(REPLY + 16);
	CHECK(handle_is(name, "Text.txt") && handle_is(path, ":Disk:Text.txt"));
	struct iigs_mm_block block;
	CHECK(iigs_mm_info(m.mm, name, &block));
	put_filter(44);
	expect_user("Old,B31234", NULL, NULL);
	new_reply(1, 0);
	put(REPLY + 10, 4, name);
	put(REPLY + 16, 4, path);
	TOOL(0x0e17, 10, 10, 0, PROMPT, FILTER, 0, REPLY);
	CHECK(!tool_error && !strcmp(user.offered, "Folder Old,B31234 "));
	CHECK(get_long(REPLY + 10) == name && get_word(REPLY + 8) == 1);
	expect_user(NULL, NULL, NULL);
	TOOL(0x0e17, 10, 10, 0, PROMPT, FILTER, 0, REPLY);
	const uint32_t record = get_long(RECORD) & 0xffffff;
	CHECK(get_word(record + 16) == 4 && get_long(record + 18) == 5 && output_is(get_long(record + 10), "Text.txt"));
	CHECK(m.memory->ram[record + 37] >= 126);

	/* A file by a name of GS/OS, which is offered first; the same again replaces nothing of it. */
	expect_user(NULL, NULL, "New.txt");
	new_reply(3, 0);
	put(NAME, 2, 5);
	memcpy(m.memory->ram + NAME + 2, "Title", 5);
	TOOL(0x0f17, 10, 10, 0, PROMPT, 0, NAME, REPLY);
	CHECK(!tool_error && handle_is(get_long(REPLY + 10), "New.txt") && handle_is(get_long(REPLY + 16), ":Disk:New.txt"));
	CHECK(access(root, F_OK) == 0);

	/* Several files, with prefix 8 as their folder */
	expect_user("Old,B31234", "Text.txt", NULL);
	memset(m.memory->ram + REPLY, 0xee, 16);
	TOOL(0x1417, 10, 10, 0, PROMPT, 0, 0, REPLY);
	uint32_t address, size;
	static const uint8_t names[] = {31, 0, 0xb3, 0, 0x34, 0x12, 0, 0, 5, '8', ':', 'O', 'l', 'd', 4, 0, 0, 0, 0, 0, 10, '8', ':', 'T', 'e', 'x',
		't', '.', 't', 'x', 't'};
	CHECK(!tool_error && get_word(REPLY) == 2 && iigs_guest_block(&qd, get_long(REPLY + 2), &address, &size));
	CHECK(size == sizeof(names) && !memcmp(m.memory->ram + address, names, size) && get_word(REPLY + 6) == (int16_t)0xeeee);
	expect_user(NULL, NULL, NULL);
	TOOL(0x1517, 10, 10, 0, 0, PROMPT, 0, 0, 0, 0, REPLY);
	CHECK(!tool_error && get_word(REPLY) == 0);

	/* Invisible files */
	CHECK(TOOL(0x1217, 1) == 0 && TOOL(0x1217, 0) == 1 && TOOL(0x1217, 0) == 0);
}

/* A folder that is none of the program's disks becomes one. */
static void other_disks(void)
{
	char inside[PATH_MAX];
	snprintf(inside, sizeof(inside), "%s/Folder", root);
	CHECK(!iigs_os_register_volume(dispatch.os, "Start", outside, false) && !iigs_os_set_prefix(dispatch.os, 8, ":Start"));
	iigs_os_destroy(dispatch.os);
	CHECK((dispatch.os = iigs_os_create()) && !iigs_os_register_volume(dispatch.os, "Other", inside, false));
	char name[PATH_MAX];
	/* The name of the dialog's folder is a path here, which the panel takes as one. */
	snprintf(name, sizeof(name), "%s/Saved", outside);
	expect_user(NULL, NULL, name);
	new_reply(3, 0);
	TOOL(0x0f17, 10, 10, 0, PROMPT, 0, 0, REPLY);
	CHECK(!tool_error && !strcmp(user.folder, inside));
	snprintf(name, sizeof(name), ":%s:Saved", strrchr(outside, '/') + 1);
	CHECK(get_word(REPLY) == -1 && handle_is(get_long(REPLY + 16), name) && prefix_is("8:", outside));
}

static void errors(void)
{
	memset(&user, 0, sizeof(user));
	user.seen = true;
	new_reply(0, 0x40);
	TOOL(0x0e17, 10, 10, 3, PROMPT, 0, 0, REPLY);
	CHECK(tool_error == 0x1701);
	TOOL(0x1417, 10, 10, 3, PROMPT, 0, 0, REPLY);
	CHECK(tool_error == 0x1701);
	TOOL(0x0f17, 10, 10, 0, PROMPT, 4, NAME, REPLY);
	CHECK(tool_error == 0x1702);
	new_reply(2, 0x40);
	TOOL(0x0e17, 10, 10, 0, PROMPT, 0, 0, REPLY);
	CHECK(tool_error == 0x1704);
	put(REPLY + 8, 2, 3);
	TOOL(0x0f17, 10, 10, 0, PROMPT, 0, NAME, REPLY);
	CHECK(tool_error == 0x1705);
	TOOL(0x1317, 0, 0);
	CHECK(tool_error == 0x1706);
}

/* The tool sets that can only be started */
static void others(void)
{
	check_rows(0x13, 8);
	check_rows(0x1c, 20);
	/* Every call of TextEdit has a handler but TEGetInternalProc, which the manual reserves. */
	unsigned edit_rows = 0;
	for (unsigned function = 1; function < 256; ++function) {
		const struct iigs_call *row = iigs_call_lookup(IIGS_CALL_TOOL, (uint16_t)(function << 8 | 0x22));
		CHECK(!row || function == 0x26 || iigs_handler_for(&dispatch, row));
		edit_rows += row != NULL;
	}
	CHECK(edit_rows == 37);
	CHECK(TOOL(0x0413) == 0x0300 && TOOL(0x041c) == 0x0302 && TOOL(0x0422) == 0x0102);
	TOOL(0x0213, m.id, 0x1800);
	CHECK(!tool_error && TOOL(0x0613) == 0xffff && TOOL(0x061c) == 0);
	TOOL(0x021c);
	TOOL(0x0313);
	CHECK(TOOL(0x061c) == 0xffff && TOOL(0x0613) == 0);
	TOOL(0x031c);
	CHECK(TOOL(0x061c) == 0);
	TOOL(0x0222, m.id, 0x1a00);
	CHECK(tool_error == 0x220d && TOOL(0x0622) == 0);
	TOOL(0x0322);
	CHECK(tool_error == 0x2202);
	TOOL(0x021b, m.id, 0x1b00);
	CHECK(!tool_error);
	TOOL(0x0222, m.id, 0x1a00);
	CHECK(!tool_error && TOOL(0x0622) == 0xffff);
	TOOL(0x0222, m.id, 0x1a00);
	CHECK(tool_error == 0x2201);
	TOOL(0x0322);
	CHECK(!tool_error && TOOL(0x0622) == 0);
	TOOL(0x031b);
}

static void remove_files(const char *folder, const char *const *names)
{
	char path[PATH_MAX];
	for (; *names; ++names) {
		snprintf(path, sizeof(path), "%s/%s", folder, *names);
		CHECK(!remove(path));
	}
	CHECK(!rmdir(folder));
}

int main(int count, char **names)
{
	char first[] = "/tmp/iigs-standard-file-XXXXXX", second[] = "/tmp/iigs-other-XXXXXX", path[PATH_MAX];
	alarm(200);
	CHECK(mkdtemp(first) && mkdtemp(second) && realpath(first, root) && realpath(second, outside));
	host_file(root, "Old,B31234", "1");
	host_file(root, "Other,B30001", "123");
	host_file(root, "Text.txt", "12345");
	snprintf(path, sizeof(path), "%s/Folder", root);
	CHECK(!mkdir(path, 0755));

	open_desk(count > 1 && atoi(names[1]) == 640);
	check_rows(0x17, 19);
	CHECK((dispatch.os = iigs_os_create()) && !iigs_os_register_volume(dispatch.os, "Disk", root, false));
	CHECK(TOOL(0x0617) == 0 && TOOL(0x0417) == 0x0302);
	TOOL(0x0217, m.id, 0x1700);
	CHECK(!tool_error && TOOL(0x0617) == 0xffff);
	put_pascal(PROMPT, "Which one?");
	put_pascal(NAME, "Title");
	CFRunLoopTimerRef timer = CFRunLoopTimerCreate(NULL, CFAbsoluteTimeGetCurrent() + 0.5, 0.5, 0, 0, act, NULL);
	CFRunLoopAddTimer(CFRunLoopGetMain(), timer, kCFRunLoopCommonModes);
	old_calls();
	new_calls();
	other_disks();
	errors();
	others();
	CFRunLoopTimerInvalidate(timer);
	CFRelease(timer);
	TOOL(0x0317);
	CHECK(!tool_error && TOOL(0x0617) == 0);
	iigs_os_destroy(dispatch.os);
	dispatch.os = NULL;
	close_desk();
	remove_files(outside, (const char *const[]){NULL});
	remove_files(root, (const char *const[]){"Folder", "Old,B31234", "Other,B30001", "Text.txt", NULL});
	printf("PASS\n");
	return 0;
}
