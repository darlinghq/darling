// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Tool Locator (Toolbox Reference 2, chapter 24 and appendix A, and 3, chapter 51): tool sets that the program brings along, the
// versions of tool sets, and the messages that programs leave for each other

#include "iigs_tools_internal.h"

#include <stdlib.h>
#include <string.h>

enum {
	TOOL_NOT_FOUND = 0x0001, FUNCTION_NOT_FOUND = 0x0002, OLD_TOOL = 0x0010,
	MESSAGE_NOT_FOUND = 0x0111, MESSAGE_OVERFLOW = 0x0112, NAME_TOO_LONG = 0x0113,
};

#define USER_TOOLS 0x8000u

struct iigs_tools *iigs_tools_create(struct iigs_tools_host host, const uint8_t *battery)
{
	struct iigs_tools *tools = calloc(1, sizeof(*tools));
	if (!tools)
		return NULL;
	tools->resources = iigs_resources_create();
	tools->desk = iigs_desk_create();
	if (!tools->resources || !tools->desk) {
		iigs_tools_destroy(tools);
		return NULL;
	}
	tools->host = host;
	/* GUESS: without an image all settings are zero; Toolbox Reference 1, table 14-3, has no values of a new machine. */
	if (battery)
		memcpy(tools->battery, battery, sizeof(tools->battery));
	iigs_misc_boot(tools, NULL);
	iigs_text_reset(tools);
	return tools;
}

void iigs_tools_save_battery(const struct iigs_tools *tools, uint8_t battery[256])
{
	memcpy(battery, tools->battery, sizeof(tools->battery));
}

void iigs_tools_destroy(struct iigs_tools *tools)
{
	if (!tools)
		return;
	for (size_t i = 0; i < sizeof(tools->messages) / sizeof(*tools->messages); ++i)
		free(tools->messages[i].bytes);
	iigs_resources_destroy(tools->resources);
	free(tools->desk);
	free(tools);
}

static uint16_t bad_frame(struct iigs_invocation *call)
{
	call->dispatch->result.stop = IIGS_DISPATCH_BAD_FRAME;
	return 0;
}

/* A function pointer table (Toolbox Reference 2, table A-2): the number of functions plus 1, then for each function its address less 1 */
static bool table_count(const struct iigs_memory *memory, uint32_t table, uint32_t *count)
{
	uint8_t bytes[4];
	if (!table || !iigs_guest_read(memory, table, bytes, sizeof(bytes)))
		return false;
	*count = iigs_read(bytes, sizeof(bytes));
	return *count <= 256 && iigs_guest_range(memory, table, *count * 4, false);
}

static uint32_t table_entry(const struct iigs_memory *memory, uint32_t table, unsigned function)
{
	uint32_t count;
	uint8_t bytes[4];
	if (!function || !table_count(memory, table, &count) || function >= count ||
		!iigs_guest_read(memory, table + 4 * function, bytes, sizeof(bytes)))
		return 0;
	return iigs_read(bytes, sizeof(bytes));
}

uint32_t iigs_tool_entry(const struct iigs_memory *memory, const struct iigs_tool_slot *slot, unsigned function)
{
	uint32_t entry = table_entry(memory, slot->table, function);
	return entry ? entry : table_entry(memory, slot->fallback, function);
}

/* The Tool Locator's own user ID, of the type for tool sets */
bool iigs_tools_own_id(struct iigs_tools *tools, struct iigs_mm *mm)
{
	return (tools->owner && !iigs_id_status(mm, tools->owner)) || !iigs_id_new(mm, 0x4000, &tools->owner);
}

/* The table of a tool set that native code answers. A program can call through it or copy entries out of it, so each function has a
 * routine in the guest's memory: LDX with the number of the call, and JMP to the dispatcher, which finds two return addresses.
 */
static uint32_t native_table(struct iigs_invocation *call, uint8_t set)
{
	enum { ROUTINE = 7 };
	struct iigs_tools *tools = call->dispatch->tools;
	struct iigs_mm *mm = call->dispatch->mm;
	uint32_t *handle = &tools->native_tables[set];
	struct iigs_mm_block block;
	if (*handle && iigs_mm_info(mm, *handle, &block) && block.owner == tools->owner)
		return block.address;
	unsigned count = 0;
	for (unsigned function = 1; function < 256; ++function) {
		if (iigs_tool_native(call->dispatch, (uint16_t)(function << 8 | set)))
			count = function + 1;
	}
	uint32_t size = count * (4 + ROUTINE);
	if (!count || !iigs_tools_own_id(tools, mm) || iigs_mm_allocate(mm, size, tools->owner,
			IIGS_MM_FIXED | IIGS_MM_LOCKED | IIGS_MM_NO_CROSS | IIGS_MM_NO_SPECIAL, 0, handle))
		return 0;
	uint8_t bytes[256 * (4 + ROUTINE)] = {0};
	if (iigs_mm_info(mm, *handle, &block)) {
		iigs_write(bytes, 4, count);
		for (unsigned function = 1; function < count; ++function) {
			if (!iigs_tool_native(call->dispatch, (uint16_t)(function << 8 | set)))
				continue;
			uint8_t *routine = bytes + count * 4 + function * ROUTINE;
			iigs_write(bytes + function * 4, 4, block.address + (uint32_t)(routine - bytes) - 1);
			routine[0] = 0xa2;
			routine[1] = set;
			routine[2] = (uint8_t)function;
			routine[3] = 0x5c;
			iigs_write(routine + 4, 3, IIGS_NATIVE_TOOL_VECTOR);
		}
		if (iigs_guest_write(call->memory, block.address, bytes, size))
			return block.address;
	}
	iigs_mm_dispose(mm, *handle);
	*handle = 0;
	return 0;
}

static struct iigs_tool_slot *slot_of(struct iigs_invocation *call, uint32_t set)
{
	uint32_t kind = call->arguments[0];
	if (!set || set > 255 || (kind && kind != USER_TOOLS))
		return NULL;
	return &call->dispatch->tools->slots[kind == USER_TOOLS][set];
}

/* Enter a function of a tool set of the guest, with the registers that the dispatcher gives it (appendix A). */
static void run_function(struct iigs_invocation *call, const struct iigs_tool_slot *slot, uint32_t entry, uint16_t number,
	iigs_handler resume)
{
	call->guest.target = entry + 1;
	call->guest.resume = resume;
	call->guest.native = call->guest.tool_entry = true;
	call->guest.registers.a = (uint16_t)slot->work_area;
	call->guest.registers.y = (uint16_t)(slot->work_area >> 16);
	call->guest.registers.x = number;
	call->guest.registers.p &= (uint8_t)~(IIGS_P_M | IIGS_P_X);
}

static uint16_t boot_result(struct iigs_invocation *call)
{
	return call->returned->registers.p & IIGS_P_C ? call->returned->registers.a : 0;
}

/* SetTSPtr calls the BootInit function of the new tool set, and a table without functions takes the tool set away (Technical Note 73). */
static uint16_t set_table(struct iigs_invocation *call)
{
	struct iigs_tool_slot *slot = slot_of(call, call->arguments[1]);
	uint32_t table = call->arguments[2], count;
	if (!slot || !table_count(call->memory, table, &count))
		return TOOL_NOT_FOUND;
	if (!count) {
		*slot = (struct iigs_tool_slot){0};
		return 0;
	}
	struct iigs_tool_slot previous = *slot;
	if (!previous.table && !call->arguments[0])
		previous.table = native_table(call, (uint8_t)call->arguments[1]);
	/* An entry of zero stands for the function that was there before. The new table can be the old one, so read it first. */
	uint8_t entries[255 * 4];
	if (!iigs_guest_read(call->memory, table + 4, entries, (count - 1) * 4))
		return TOOL_NOT_FOUND;
	bool inherits = false;
	for (unsigned function = 1; function < count; ++function) {
		uint8_t *entry = entries + (function - 1) * 4;
		uint32_t before = iigs_read(entry, 4) ? 0 : iigs_tool_entry(call->memory, &previous, function);
		if (before) {
			iigs_write(entry, 4, before);
			inherits = true;
		}
	}
	uint32_t boot = count > 1 ? iigs_read(entries, 4) : iigs_tool_entry(call->memory, &previous, 1);
	if (!boot || !iigs_tool_target(call->memory, boot + 1))
		return FUNCTION_NOT_FOUND;
	if (inherits && !iigs_guest_write(call->memory, table + 4, entries, (count - 1) * 4))
		return TOOL_NOT_FOUND;
	if (slot->table != table)
		slot->fallback = previous.table;
	slot->table = table;
	run_function(call, slot, boot, (uint16_t)(0x0100u | call->arguments[1]), boot_result);
	return 0;
}

/* GetTSPtr, GetFuncPtr, GetWAP and SetWAP */
static uint16_t pointers(struct iigs_invocation *call)
{
	unsigned function = call->report->number >> 8;
	bool user = call->arguments[0] != 0;
	uint32_t set = function == 0x0b ? call->arguments[1] & 0xff : call->arguments[1];
	struct iigs_tool_slot *slot = slot_of(call, set);
	if (!slot || !(slot->table || (!user && iigs_tool_present(call->dispatch, (uint16_t)set))))
		return TOOL_NOT_FOUND;
	switch (function) {
	case 0x09:
		call->value = slot->table || user ? slot->table : native_table(call, (uint8_t)set);
		return call->value ? 0 : TOOL_NOT_FOUND;
	case 0x0b:
		call->value = iigs_tool_entry(call->memory, slot, call->arguments[1] >> 8);
		if (!call->value && !user)
			call->value = table_entry(call->memory, native_table(call, (uint8_t)set), call->arguments[1] >> 8);
		return call->value ? 0 : FUNCTION_NOT_FOUND;
	case 0x0c:
		call->value = slot->work_area;
		return 0;
	default:
		/* The program may keep any long there (Technical Note 73). */
		slot->work_area = call->arguments[2];
		return 0;
	}
}

static void default_tools(struct iigs_tools *tools)
{
	memset(tools->slots[1], 0, sizeof(tools->slots[1]));
	memcpy(tools->slots[0], tools->defaults, sizeof(tools->defaults));
}

/* TLShutDown takes the program's tool sets away and goes back to the default tables, which SetDefaultTPT sets (volume 3, 51-2). */
static uint16_t housekeeping(struct iigs_invocation *call)
{
	struct iigs_tools *tools = call->dispatch->tools;
	switch (call->report->number >> 8) {
	case 0x01:
		default_tools(tools);
		iigs_misc_boot(tools, call->memory);
		iigs_text_reset(tools);
		tools->text_active = false;
		break;
	case 0x03:
		default_tools(tools);
		break;
	case 0x04:
		call->value = IIGS_TOOL_LOCATOR_VERSION;
		break;
	case 0x05:
		default_tools(tools);
		iigs_misc_reset(tools, call->memory);
		iigs_text_reset(tools);
		break;
	case 0x06:
		/* GUESS: the manual says TRUE and gives no number for it. */
		call->value = 1;
		break;
	case 0x16:
		memcpy(tools->defaults, tools->slots[0], sizeof(tools->defaults));
		break;
	}
	return 0;
}

/* Compare the version of a tool set with the least that the program wants. A tool set of the guest is asked by a call of its Version
 * function, which resume then gets the answer of.
 */
static uint16_t check_version(struct iigs_invocation *call, uint16_t set, uint16_t least, iigs_handler resume, uint32_t token)
{
	struct iigs_tools *tools = call->dispatch->tools;
	if (!iigs_tool_present(call->dispatch, set)) {
		if (tools->host.missing_toolset)
			tools->host.missing_toolset(tools->host.context, set);
		return TOOL_NOT_FOUND;
	}
	const struct iigs_tool_slot *slot = &tools->slots[0][set];
	uint32_t entry = iigs_tool_entry(call->memory, slot, 4);
	if (!entry)
		return iigs_tool_version(call->dispatch, (uint8_t)set) < least ? OLD_TOOL : 0;
	if (!iigs_tool_target(call->memory, entry + 1))
		return FUNCTION_NOT_FOUND;
	run_function(call, slot, entry, (uint16_t)(0x0400u | set), resume);
	call->guest.token = token;
	call->guest.result_size = 2;
	return 0;
}

static uint16_t version_result(const struct iigs_guest_result *returned, uint16_t least)
{
	if (returned->registers.p & IIGS_P_C)
		return returned->registers.a;
	return iigs_read(returned->bytes, 2) < least ? OLD_TOOL : 0;
}

/* Our tool sets are always there, so nothing is loaded. */
static uint16_t load_one(struct iigs_invocation *call)
{
	uint16_t least = (uint16_t)call->arguments[1];
	if (call->returned)
		return version_result(call->returned, least);
	return check_version(call, (uint16_t)call->arguments[0], least, load_one, 0);
}

/* The table has a count and then for each tool set its number and the least version (figure 24-1). */
static uint16_t load_tools(struct iigs_invocation *call)
{
	uint32_t address = call->arguments[0], i = 0;
	uint8_t bytes[4];
	if (!iigs_guest_read(call->memory, address, bytes, 2))
		return TOOL_NOT_FOUND;
	uint32_t count = iigs_read(bytes, 2);
	if (call->returned) {
		uint16_t error = version_result(call->returned, (uint16_t)call->returned->token);
		if (error)
			return error;
		i = call->returned->token >> 16;
	}
	for (; i < count; ++i) {
		if (!iigs_guest_read(call->memory, address + 2 + i * 4, bytes, sizeof(bytes)))
			return TOOL_NOT_FOUND;
		uint16_t least = (uint16_t)iigs_read(bytes + 2, 2);
		uint16_t error = check_version(call, (uint16_t)iigs_read(bytes, 2), least, load_tools, (i + 1) << 16 | least);
		if (error || call->guest.resume)
			return error;
	}
	return 0;
}

/* The memory of a tool set of the guest may be purged then. Ours stay, as those in the ROM do. */
static uint16_t unload_one(struct iigs_invocation *call)
{
	uint16_t set = (uint16_t)call->arguments[0];
	if (!iigs_tool_present(call->dispatch, set))
		return TOOL_NOT_FOUND;
	uint32_t table = call->dispatch->tools->slots[0][set].table;
	if (!table)
		return 0;
	uint32_t handle, purge[] = {3, 0};
	if (iigs_mm_call(call->dispatch->mm, 0x1a, 0, &table, &handle) || !handle) /* FindHandle */
		return TOOL_NOT_FOUND;
	purge[1] = handle;
	return iigs_mm_call(call->dispatch->mm, 0x24, 0, purge, &handle); /* SetPurge */
}

/* TLMountVolume and TLTextMountVolume. Without someone to ask, the answer is the second button, which stands for cancelling. */
static uint16_t mount_volume(struct iigs_invocation *call)
{
	const struct iigs_tools_host *host = &call->dispatch->tools->host;
	struct iigs_mount_prompt prompt = {.text = call->report->number == 0x1201};
	const uint32_t *strings = call->arguments;
	if (!prompt.text) {
		prompt.x = (int16_t)call->arguments[0];
		prompt.y = (int16_t)call->arguments[1];
		strings += 2;
	}
	call->value = 2;
	for (unsigned i = 0; i < 4; ++i) {
		uint8_t length;
		if (!iigs_guest_read(call->memory, strings[i], &length, 1) ||
			!iigs_guest_read(call->memory, strings[i], prompt.strings[i], length + 1u))
			return 0;
	}
	if (host->mount_volume && host->mount_volume(host->context, &prompt) == 1)
		call->value = 1;
	return 0;
}

/* Both text pages in four banks. What else SaveTextState keeps is Apple's own matter (table 24-4), so it is the host's token. */
static const uint32_t text_screens[] = {0x000400, 0x010400, 0xe00400, 0xe10400};
#define TEXT_SCREEN 0x800u
#define TEXT_SCREENS (sizeof(text_screens) / sizeof(*text_screens))

static bool move_text(struct iigs_memory *memory, uint32_t saved, bool restore)
{
	uint8_t bytes[TEXT_SCREENS * TEXT_SCREEN];
	for (unsigned i = 0; i < TEXT_SCREENS; ++i) {
		if (!iigs_guest_range(memory, text_screens[i], TEXT_SCREEN, restore) ||
			(!restore && !iigs_guest_read(memory, text_screens[i], bytes + i * TEXT_SCREEN, TEXT_SCREEN)))
			return false;
	}
	if (!restore)
		return iigs_guest_write(memory, saved, bytes, sizeof(bytes));
	if (!iigs_guest_read(memory, saved, bytes, sizeof(bytes)))
		return false;
	for (unsigned i = 0; i < TEXT_SCREENS; ++i)
		iigs_guest_write(memory, text_screens[i], bytes + i * TEXT_SCREEN, TEXT_SCREEN);
	return true;
}

static uint16_t save_text(struct iigs_invocation *call)
{
	struct iigs_tools *tools = call->dispatch->tools;
	struct iigs_mm *mm = call->dispatch->mm;
	size_t index = 0, count = sizeof(tools->text_saves) / sizeof(*tools->text_saves);
	struct iigs_mm_block block;
	/* A program may have disposed of a record itself. */
	while (index < count && tools->text_saves[index].handle && iigs_mm_info(mm, tools->text_saves[index].handle, &block) &&
		block.owner == tools->owner)
		++index;
	uint32_t handle, token = 0;
	if (index == count || !tools->host.text_state || !iigs_tools_own_id(tools, mm))
		return IIGS_MM_MEMORY;
	uint16_t error = iigs_mm_allocate(mm, TEXT_SCREENS * TEXT_SCREEN, tools->owner, IIGS_MM_FIXED | IIGS_MM_NO_SPECIAL, 0, &handle);
	if (error)
		return error;
	if (!iigs_mm_info(mm, handle, &block) || !move_text(call->memory, block.address, false) ||
		!tools->host.text_state(tools->host.context, false, &token)) {
		iigs_mm_dispose(mm, handle);
		return IIGS_MM_MEMORY;
	}
	tools->text_saves[index].handle = call->value = handle;
	tools->text_saves[index].token = token;
	return 0;
}

static uint16_t restore_text(struct iigs_invocation *call)
{
	struct iigs_tools *tools = call->dispatch->tools;
	uint32_t handle = call->arguments[0];
	struct iigs_mm_block block;
	for (size_t i = 0; handle && i < sizeof(tools->text_saves) / sizeof(*tools->text_saves); ++i) {
		if (tools->text_saves[i].handle != handle)
			continue;
		if (!iigs_mm_info(call->dispatch->mm, handle, &block) || block.owner != tools->owner ||
			block.size != TEXT_SCREENS * TEXT_SCREEN || !move_text(call->memory, block.address, true) ||
			!tools->host.text_state(tools->host.context, true, &tools->text_saves[i].token))
			break;
		tools->text_saves[i].handle = 0;
		return iigs_mm_dispose(call->dispatch->mm, handle);
	}
	return bad_frame(call); /* the call has no error for a handle that SaveTextState has not returned */
}

static struct iigs_message *find_message(struct iigs_tools *tools, uint16_t id)
{
	for (size_t i = 0; i < sizeof(tools->messages) / sizeof(*tools->messages); ++i) {
		if (tools->messages[i].bytes && tools->messages[i].id == id)
			return &tools->messages[i];
	}
	return NULL;
}

static struct iigs_message *free_message(struct iigs_tools *tools)
{
	for (size_t i = 0; i < sizeof(tools->messages) / sizeof(*tools->messages); ++i) {
		if (!tools->messages[i].bytes)
			return &tools->messages[i];
	}
	return NULL;
}

static void remove_message(struct iigs_tools *tools, struct iigs_message *message)
{
	tools->message_bytes -= message->size;
	free(message->bytes);
	*message = (struct iigs_message){0};
}

/* Put a message in this place: six bytes, of which the type is ours to set, and then the data. */
static uint16_t put_message(struct iigs_tools *tools, struct iigs_message *message, uint16_t id, const uint8_t *data, uint32_t size)
{
	if (size > IIGS_RAM_SIZE - (tools->message_bytes - message->size))
		return IIGS_MM_MEMORY;
	uint8_t *bytes = calloc(1, 6 + (size_t)size);
	if (!bytes)
		return IIGS_MM_MEMORY;
	iigs_write(bytes + 4, 2, id);
	memcpy(bytes + 6, data, size);
	tools->message_bytes += 6 + size - message->size;
	free(message->bytes);
	message->bytes = bytes;
	message->size = 6 + size;
	message->id = id;
	return 0;
}

/* Message type 1 (volume 2, 24-15): a word that is 0 to open the files and 1 to print them, and their pathnames as Pascal strings, the last
 * of which is empty. */
bool iigs_tools_open_files(struct iigs_tools *tools, const char *const *paths, size_t count, bool print)
{
	enum { OPEN_FILES = 1 };
	size_t size = 2 + 1;
	for (size_t i = 0; i < count; ++i) {
		size_t length = strlen(paths[i]);
		if (!length || length > 255 || size > 0xffff)
			return false;
		size += 1 + length;
	}
	struct iigs_message *message = find_message(tools, OPEN_FILES);
	if (!message)
		message = free_message(tools);
	uint8_t *data = message ? calloc(1, size) : NULL;
	if (!data)
		return false;
	iigs_write(data, 2, print);
	uint8_t *to = data + 2;
	for (size_t i = 0; i < count; ++i) {
		*to = (uint8_t)strlen(paths[i]);
		memcpy(to + 1, paths[i], *to);
		to += 1 + *to;
	}
	uint16_t error = put_message(tools, message, OPEN_FILES, data, (uint32_t)size);
	free(data);
	return !error;
}

/* Table 24-3. The call also returns errors of the Memory Manager (volume 3, 51-2). */
static uint16_t message_center(struct iigs_invocation *call)
{
	enum { ADD = 1, GET = 2, DELETE = 3 };
	struct iigs_tools *tools = call->dispatch->tools;
	struct iigs_mm *mm = call->dispatch->mm;
	uint16_t action = (uint16_t)call->arguments[0], id = (uint16_t)call->arguments[1];
	uint32_t handle = call->arguments[2], unused;
	struct iigs_message *message = find_message(tools, id);
	struct iigs_mm_block block;
	if (action == DELETE && message) {
		remove_message(tools, message);
		return 0;
	}
	if (action != ADD && !(action == GET && message))
		return MESSAGE_NOT_FOUND;
	if (action == GET) {
		uint32_t size[] = {message->size, handle};
		uint16_t error = iigs_mm_call(mm, 0x19, call->report->caller, size, &unused); /* SetHandleSize */
		if (error)
			return error;
		return iigs_mm_info(mm, handle, &block) && iigs_guest_write(call->memory, block.address, message->bytes, message->size) ?
			0 : IIGS_MM_HANDLE;
	}
	if (!iigs_mm_info(mm, handle, &block) || block.size < 6 || !iigs_guest_range(call->memory, block.address, block.size, false))
		return IIGS_MM_HANDLE;
	if (!message)
		message = free_message(tools);
	return message ? put_message(tools, message, id, call->memory->ram + block.address + 6, block.size - 6) : IIGS_MM_MEMORY;
}

/* Volume 3, 51-13. The high bits of the characters do not count. */
static uint16_t message_by_name(struct iigs_invocation *call)
{
	struct iigs_tools *tools = call->dispatch->tools;
	uint8_t header[3], name[65] = {0};
	uint32_t address = call->arguments[1];
	if (!iigs_guest_read(call->memory, address, header, sizeof(header)))
		return MESSAGE_NOT_FOUND;
	uint32_t length = iigs_read(header, 2), data = 3u + header[2];
	if (header[2] > 64)
		return NAME_TOO_LONG;
	if (length < data || !iigs_guest_range(call->memory, address, length, false))
		return MESSAGE_NOT_FOUND;
	name[0] = header[2];
	for (unsigned i = 0; i < header[2]; ++i)
		name[i + 1] = call->memory->ram[address + 3 + i] & 0x7f;
	struct iigs_message *message = NULL;
	for (size_t i = 0; !message && i < sizeof(tools->messages) / sizeof(*tools->messages); ++i) {
		if (tools->messages[i].named && !memcmp(name, tools->messages[i].name, sizeof(name)))
			message = &tools->messages[i];
	}
	if (!call->arguments[0]) {
		if (!message)
			return MESSAGE_NOT_FOUND;
		call->value = message->id;
		return 0;
	}
	bool created = !message;
	uint16_t id = created ? 0x8000 : message->id;
	if (created) {
		/* GUESS: the manual does not say which numbers these messages get. They are high ones here, as Apple gives out the others. */
		while (find_message(tools, id))
			++id;
		message = free_message(tools);
		if (!message)
			return MESSAGE_OVERFLOW;
	}
	uint16_t error = put_message(tools, message, id, call->memory->ram + address + data, length - data);
	if (error)
		return error;
	message->named = true;
	memcpy(message->name, name, sizeof(name));
	call->value = id | (uint32_t)created << 16;
	return 0;
}

static const iigs_handler handlers[] = {
	[0x01] = housekeeping, [0x02] = housekeeping, [0x03] = housekeeping, [0x04] = housekeeping, [0x05] = housekeeping, [0x06] = housekeeping,
	[0x09] = pointers, [0x0a] = set_table, [0x0b] = pointers, [0x0c] = pointers, [0x0d] = pointers,
	[0x0e] = load_tools, [0x0f] = load_one, [0x10] = unload_one,
	[0x11] = mount_volume, [0x12] = mount_volume, [0x13] = save_text, [0x14] = restore_text,
	[0x15] = message_center, [0x16] = housekeeping, [0x17] = message_by_name,
	[0x18] = iigs_start_up_tools, [0x19] = iigs_shut_down_tools,
};
const struct iigs_handler_table iigs_locator_handlers = IIGS_HANDLER_TABLE(handlers);
