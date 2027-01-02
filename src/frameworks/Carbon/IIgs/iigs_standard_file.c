// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Standard File Operations Tool Set ($17; Toolbox Reference 2, chapter 22, and 3, chapter 48) over Navigation Services, as the
// Standard File Package of classic programs is. The dialog is Darling's: the place, the template and the routines for the dialog that a
// program gives are not used, and the user can leave the disks of the program.
#include "iigs_managers.h"
#include "iigs_os.h"

#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { BAD_PROMPT = 0x1701, BAD_NAME = 0x1702, BAD_REPLY_NAME = 0x1704, BAD_REPLY_PATH = 0x1705, BAD_CALL = 0x1706 };
enum { BAD_PATH = 0x40, NO_VOLUME = 0x45, NO_ACCESS = 0x4e, BUFFER_TOO_SMALL = 0x4f, VOLUME_IN_USE = 0x57 }; /* of GS/OS */
enum { PASCAL_STRING = 0x8006, INPUT_STRING = 0x8023 /* types of resources */, NEW_HANDLE = 3 };
enum { OLD_REPLY = 151, OLD_PATH = 22, OLD_PATH_MOST = 128, NEW_REPLY = 20, MULTI_REPLY = 6, TYPE_ENTRY = 8 };
enum { ANY_AUX = 0x8000, ANY_TYPE = 0x4000, NOT_SELECTABLE = 0x2000, INVISIBLE = 4 /* in the access word */ };
/* What filter routines get: an entry of a ProDOS folder, or the parameters of GetDirEntry with the name behind them */
enum { OLD_RECORD = 0x27, NEW_RECORD = 62, RECORD_ROOM = NEW_RECORD + 4 + 255, SHOW_AND_SELECT = 2 };

/* Where the parameters of a call are. Every one has the prompt, and the reply is the last. */
struct layout {
	bool put, modern, multiple;
	uint8_t prompt, name, filter, types, reply;
};
static const struct layout layouts[] = {
	[0x09] = {.prompt = 2, .filter = 3, .types = 4, .reply = 5},
	[0x0a] = {.put = true, .prompt = 2, .name = 3, .reply = 5},
	[0x0b] = {.prompt = 2, .filter = 3, .types = 4, .reply = 7},
	[0x0c] = {.put = true, .prompt = 2, .name = 3, .reply = 7},
	/* With a description before each reference, and the routine that draws an item after the place */
	[0x0e] = {.modern = true, .prompt = 3, .filter = 4, .types = 5, .reply = 6},
	[0x0f] = {.modern = true, .put = true, .prompt = 3, .name = 5, .reply = 6},
	[0x10] = {.modern = true, .prompt = 4, .filter = 5, .types = 6, .reply = 9},
	[0x11] = {.modern = true, .put = true, .prompt = 4, .name = 6, .reply = 9},
	[0x14] = {.modern = true, .multiple = true, .prompt = 3, .filter = 4, .types = 5, .reply = 6},
	[0x15] = {.modern = true, .multiple = true, .prompt = 4, .filter = 5, .types = 6, .reply = 9},
};

struct question {
	struct iigs_invocation *call;
	struct iigs_managers *managers;
	const struct layout *layout;
	AEDesc folder;      /* that the dialog begins with */
	uint32_t record;    /* the block for a filter routine */
	char (*paths)[PATH_MAX];
	long count;         /* of the paths that the user chose */
	bool stopped;       /* A filter routine has ended the program. */
};

static unsigned function(const struct iigs_invocation *call)
{
	return call->report->number >> 8;
}

#pragma mark What a program gives

/* A Pascal string, or one of GS/OS with a word for its length. No reference is no string. */
static uint16_t get_string(struct question *question, unsigned argument, uint16_t type, CFStringRef *string)
{
	const uint32_t *arguments = question->call->arguments;
	const unsigned kind = question->layout->modern ? arguments[argument - 1] : IIGS_BY_POINTER, width = type == PASCAL_STRING ? 1 : 2;
	uint32_t address, size;
	*string = NULL;
	if (kind > IIGS_BY_RESOURCE)
		return type == PASCAL_STRING ? BAD_PROMPT : BAD_NAME;
	if (!arguments[argument])
		return 0;
	uint16_t error = iigs_reference(question->call, question->managers, kind, type, arguments[argument], &address, &size);
	if (error || size < width)
		return error ? error : IIGS_MM_HANDLE;
	const uint8_t *bytes = question->managers->memory->ram + address;
	uint32_t length = iigs_read(bytes, width);
	if (length > size - width)
		length = size - width;
	/* Names of files are UTF-8 for the program, as they are on the host. */
	if (argument == question->layout->name)
		*string = CFStringCreateWithBytes(NULL, bytes + width, (CFIndex)length, kCFStringEncodingUTF8, false);
	if (!*string)
		*string = CFStringCreateWithBytes(NULL, bytes + width, (CFIndex)length, kCFStringEncodingMacRoman, false);
	return 0;
}

/* Whether the list of the program has the file: 0 or 1, or 2 when it is to be seen and not chosen.
 * GUESS: the first entry that has it decides.
 */
static unsigned listed(const struct question *question, const struct iigs_os_entry *entry)
{
	const struct iigs_memory *memory = question->managers->memory;
	const bool modern = question->layout->modern;
	uint32_t list = question->call->arguments[question->layout->types] & 0xffffff;
	uint8_t bytes[TYPE_ENTRY];
	if (!list)
		return 1;
	if (!iigs_guest_read(memory, list, bytes, modern ? 2 : 1))
		return 0;
	uint32_t count = modern ? iigs_read(bytes, 2) : bytes[0];
	for (list += modern ? 2 : 1; count; --count, list += modern ? TYPE_ENTRY : 1) {
		if (!iigs_guest_read(memory, list, bytes, modern ? TYPE_ENTRY : 1))
			return 0;
		if (!modern) {
			if (bytes[0] == entry->type)
				return 1;
			continue;
		}
		const uint32_t flags = iigs_read(bytes, 2);
		if ((flags & ANY_TYPE || iigs_read(bytes + 2, 2) == entry->type) && (flags & ANY_AUX || iigs_read(bytes + 4, 4) == entry->aux))
			return flags & NOT_SELECTABLE ? 2 : 1;
	}
	return 0;
}

static void old_record(const struct iigs_os_entry *entry, uint8_t *bytes)
{
	const char *name = entry->path + entry->name;
	const size_t length = strnlen(name, 15);
	bytes[0] = (uint8_t)(entry->storage << 4 | length);
	memcpy(bytes + 1, name, length);
	bytes[0x10] = (uint8_t)entry->type;
	iigs_write(bytes + 0x13, 2, entry->blocks > 0xffff ? 0xffff : entry->blocks);
	iigs_write(bytes + 0x15, 3, entry->eof > 0xffffff ? 0xffffff : entry->eof);
	iigs_write(bytes + 0x18, 4, entry->created);
	bytes[0x1e] = (uint8_t)entry->access;
	iigs_write(bytes + 0x1f, 2, entry->aux);
	iigs_write(bytes + 0x21, 4, entry->modified);
}

static void new_record(const struct iigs_os_entry *entry, uint8_t *bytes, uint32_t address)
{
	const char *name = entry->path + entry->name;
	const size_t length = strnlen(name, 255);
	iigs_write(bytes, 2, 17); /* GUESS: with all parameters */
	iigs_write(bytes + 4, 2, entry->resource ? 0x8000 : 0);
	iigs_write(bytes + 10, 4, address + NEW_RECORD);
	iigs_write(bytes + 16, 2, entry->type);
	iigs_write(bytes + 18, 4, entry->eof);
	iigs_write(bytes + 22, 4, entry->blocks);
	memcpy(bytes + 26, entry->created_long, 8);
	memcpy(bytes + 34, entry->modified_long, 8);
	iigs_write(bytes + 42, 2, entry->access);
	iigs_write(bytes + 44, 4, entry->aux);
	iigs_write(bytes + 48, 2, 1); /* ProDOS, as the calls of GS/OS say */
	iigs_write(bytes + 54, 4, entry->resource_eof);
	iigs_write(bytes + 58, 4, entry->resource_blocks);
	iigs_write(bytes + NEW_RECORD, 2, (uint32_t)length + 4);
	iigs_write(bytes + NEW_RECORD + 2, 2, (uint32_t)length);
	memcpy(bytes + NEW_RECORD + 4, name, length);
}

/* Whether the filter routine lets the user choose the file */
static bool passes(struct question *question, const struct iigs_os_entry *entry)
{
	struct iigs_memory *memory = question->managers->memory;
	const uint32_t routine = question->call->arguments[question->layout->filter] & 0xffffff;
	uint8_t bytes[RECORD_ROOM] = {0}, stack[6] = {0};
	if (!routine)
		return true;
	if (question->layout->modern)
		new_record(entry, bytes, question->record);
	else
		old_record(entry, bytes);
	if (!iigs_guest_write(memory, question->record, bytes, sizeof(bytes)))
		return false;
	iigs_write(stack, 4, question->record);
	const uint32_t result = question->call->cpu->s - 1u;
	if (!iigs_guest_run(question->call, routine, stack, sizeof(stack))) {
		question->stopped = true;
		return false;
	}
	return iigs_guest_read(memory, result, stack, 2) && iigs_read(stack, 2) == SHOW_AND_SELECT;
}

#pragma mark The dialog

static bool path_of(const AEDesc *item, char path[PATH_MAX])
{
	FSRef ref;
	AEDesc other = {typeNull, NULL};
	bool good = AECoerceDesc(item, typeFSRef, &other) == noErr && AEGetDescData(&other, &ref, sizeof(ref)) == noErr &&
		FSRefMakePath(&ref, (UInt8 *)path, PATH_MAX) == noErr;
	AEDisposeDesc(&other);
	return good;
}

/* Darling's dialog shows what cannot be chosen as dimmed, or not at all. */
static pascal Boolean shown(AEDesc *item, void *info, void *context, NavFilterModes mode)
{
	struct question *question = context;
	const NavFileOrFolderInfo *about = info;
	struct iigs_os_entry entry;
	char path[PATH_MAX], file[PATH_MAX];
	(void)mode;
	if (question->stopped)
		return false;
	if (!about || about->isFolder)
		return true;
	if (!path_of(item, path) || !realpath(path, file) || iigs_os_describe(file, &entry))
		return false;
	if (entry.access & INVISIBLE && !question->managers->files.invisible)
		return false;
	return listed(question, &entry) == 1 && passes(question, &entry);
}

/* The files of the reply. That of a save dialog has the folder, and the name by itself. */
static bool read_reply(struct question *question, NavReplyRecord *reply)
{
	long count = 0;
	AEKeyword keyword;
	AEDesc item;
	char leaf[NAME_MAX + 1];
	if (!reply->validRecord || AECountItems(&reply->selection, &count) != noErr || count < 1 ||
		!(question->paths = calloc((size_t)count, sizeof(*question->paths))))
		return false;
	for (long i = 1; i <= count; ++i) {
		if (AEGetNthDesc(&reply->selection, i, typeWildCard, &keyword, &item) != noErr)
			continue;
		if (path_of(&item, question->paths[question->count]))
			++question->count;
		AEDisposeDesc(&item);
	}
	if (!question->layout->put || !question->count)
		return question->count;
	/* A slash in a name of the Macintosh is a colon in the file system, where the program cannot have one. */
	char *path = question->paths[0];
	return reply->saveFileName && CFStringGetFileSystemRepresentation(reply->saveFileName, leaf, sizeof(leaf)) && !strchr(leaf, '/') &&
		strlcat(path, "/", PATH_MAX) < PATH_MAX && strlcat(path, leaf, PATH_MAX) < PATH_MAX;
}

static pascal void happened(NavEventCallbackMessage message, NavCBRecPtr parameters, void *context)
{
	struct question *question = context;
	if (message == kNavCBStart && question->folder.dataHandle)
		NavCustomControl(parameters->context, kNavCtlSetLocation, &question->folder);
}

static void find_folder(struct question *question)
{
	/* The new calls look at prefix 8 first. */
	static const char *const prefixes[] = {"8:", "0:"};
	char path[PATH_MAX];
	FSRef ref;
	int folder = -1;
	for (unsigned i = 0; i < 2 && folder < 0; ++i)
		if (i || question->layout->modern)
			folder = iigs_os_open_path(question->call->dispatch->os, prefixes[i]);
	if (folder < 0)
		return;
	if (!fcntl(folder, F_GETPATH, path) && FSPathMakeRef((const UInt8 *)path, &ref, NULL) == noErr)
		AECreateDesc(typeFSRef, &ref, sizeof(ref), &question->folder);
	close(folder);
}

/* False when the user cancels */
static bool run_dialog(struct question *question, CFStringRef prompt, CFStringRef name)
{
	NavDialogCreationOptions options;
	NavDialogRef dialog;
	NavReplyRecord reply;
	bool good = false;
	NavGetDefaultDialogCreationOptions(&options);
	options.optionFlags = kNavNoTypePopup | kNavDontAutoTranslate | kNavDontAddTranslateItems;
	if (question->layout->multiple)
		options.optionFlags |= kNavAllowMultipleFiles;
	options.message = prompt;
	options.saveFileName = name;
	options.modality = kWindowModalityAppModal;
	OSStatus error = question->layout->put ? NavCreatePutFileDialog(&options, 'BINA', 'pdos', happened, question, &dialog) :
		NavCreateGetFileDialog(&options, NULL, happened, NULL, shown, question, &dialog);
	if (error != noErr)
		return false;
	find_folder(question);
	if (NavDialogRun(dialog) == noErr && NavDialogGetReply(dialog, &reply) == noErr) {
		good = read_reply(question, &reply);
		NavDisposeReply(&reply);
	}
	NavDialogDispose(dialog);
	AEDisposeDesc(&question->folder);
	return good;
}

#pragma mark The answer

/* A string of GS/OS, into the block or the new handle that the reply names. One that is too long leaves its length and what there is room
 * for.
 */
static uint16_t put_string(struct iigs_managers *managers, uint8_t *reference, const char *text)
{
	const unsigned kind = iigs_read(reference, 2);
	const uint32_t length = (uint32_t)strlen(text);
	uint32_t target = iigs_read(reference + 2, 4), address = target & 0xffffff, size = UINT16_MAX;
	uint8_t bytes[4];
	if (kind == NEW_HANDLE) {
		uint16_t error = iigs_mm_allocate(managers->mm, length + 4, managers->files.owner, 0, 0, &target);
		if (error)
			return error;
		iigs_write(reference + 2, 4, target);
	}
	if (kind != IIGS_BY_POINTER && !iigs_guest_block(managers->qd, target, &address, &size))
		return IIGS_MM_HANDLE;
	iigs_write(bytes, 2, length + 4);
	if (kind != NEW_HANDLE && !iigs_guest_read(managers->memory, address, bytes, 2))
		return BUFFER_TOO_SMALL;
	uint32_t room = iigs_read(bytes, 2);
	if (room > size)
		room = size;
	if (room < 4 || !iigs_guest_range(managers->memory, address, room, true))
		return BUFFER_TOO_SMALL;
	const uint32_t fits = length > room - 4 ? room - 4 : length;
	iigs_write(bytes + 2, 2, length);
	iigs_guest_write(managers->memory, address, bytes, 4);
	if (fits)
		iigs_guest_write(managers->memory, address + 4, text, fits);
	return fits == length ? 0 : BUFFER_TOO_SMALL;
}

/* The record of a reply with several files: their types, and their names with prefix 8 */
static uint16_t put_names(struct question *question, const struct iigs_os_entry *entries, long count, uint8_t *reply)
{
	struct iigs_managers *managers = question->managers;
	uint32_t size = 2, handle, address, room;
	for (long i = 0; i < count; ++i)
		size += 9 + (uint32_t)strlen(entries[i].path + entries[i].name);
	if (size > UINT16_MAX)
		return IIGS_MM_MEMORY;
	uint16_t error = iigs_mm_allocate(managers->mm, size, managers->files.owner, 0, 0, &handle);
	if (error)
		return error;
	if (!iigs_guest_block(managers->qd, handle, &address, &room) || room < size)
		return IIGS_MM_HANDLE;
	uint8_t *at = managers->memory->ram + address;
	iigs_write(at, 2, size);
	at += 2;
	for (long i = 0; i < count; ++i) {
		const char *name = entries[i].path + entries[i].name;
		const size_t length = strlen(name);
		iigs_write(at, 2, entries[i].type);
		iigs_write(at + 2, 4, entries[i].aux);
		at[6] = (uint8_t)(length + 2);
		at[7] = '8';
		at[8] = ':';
		memcpy(at + 9, name, length);
		at += 9 + length;
	}
	iigs_write(reply + 2, 4, handle);
	return 0;
}

/* GUESS: paths have slashes here, which the calls of ProDOS 16 and of GS/OS both take. */
static void put_old(const struct iigs_os_entry *entry, uint8_t *reply)
{
	const char *name = entry->path + entry->name;
	iigs_write(reply + 2, 2, entry->type);
	iigs_write(reply + 4, 2, entry->aux);
	reply[6] = (uint8_t)strnlen(name, 15);
	memcpy(reply + 7, name, reply[6]);
	reply[OLD_PATH] = (uint8_t)strnlen(entry->path, OLD_PATH_MOST);
	for (unsigned i = 0; i < reply[OLD_PATH]; ++i)
		reply[OLD_PATH + 1 + i] = entry->path[i] == ':' ? '/' : (uint8_t)entry->path[i];
}

/* The folder of the file becomes prefix 8, and prefix 0 if it fits there. */
static void set_prefixes(struct question *question, const struct iigs_os_entry *entry)
{
	struct iigs_os *os = question->call->dispatch->os;
	char folder[sizeof(entry->path)];
	snprintf(folder, sizeof(folder), "%.*s", (int)entry->name, entry->path);
	iigs_os_set_prefix(os, 8, folder);
	if (entry->name <= 64)
		iigs_os_set_prefix(os, 0, folder);
}

/* The user can choose a file out of the program's disks. Its folder becomes one then, with its own name if that is free. */
static uint16_t find_file(struct question *question, const char *chosen, struct iigs_os_entry *entry)
{
	struct iigs_os *os = question->call->dispatch->os;
	char path[PATH_MAX], folder[PATH_MAX], disk[32];
	/* The user may have come there through a link, which the program cannot follow. */
	strlcpy(folder, chosen, sizeof(folder));
	char *leaf = strrchr(folder, '/');
	if (!realpath(chosen, path)) {
		if (!leaf)
			return NO_ACCESS;
		*leaf++ = 0;
		if (!realpath(*folder ? folder : "/", path) || strlcat(path, "/", sizeof(path)) >= sizeof(path) ||
			strlcat(path, leaf, sizeof(path)) >= sizeof(path))
			return NO_ACCESS;
	}
	uint16_t error = iigs_os_find(os, path, entry);
	if (error != NO_VOLUME)
		return error;
	strlcpy(folder, path, sizeof(folder));
	leaf = strrchr(folder, '/');
	if (!leaf || leaf == folder)
		return NO_ACCESS;
	*leaf = 0;
	error = iigs_os_register_volume(os, strrchr(folder, '/') + 1, folder, false);
	for (unsigned number = 1; error == BAD_PATH || error == VOLUME_IN_USE; ++number) {
		snprintf(disk, sizeof(disk), "Folder%u", number);
		error = iigs_os_register_volume(os, disk, folder, false);
	}
	return error ? error : iigs_os_find(os, path, entry);
}

static uint16_t answer(struct question *question, uint32_t address, unsigned size)
{
	struct iigs_managers *managers = question->managers;
	struct iigs_os_entry *entries = calloc((size_t)question->count + 1, sizeof(*entries));
	uint8_t reply[OLD_REPLY] = {0};
	uint16_t error = entries ? 0 : IIGS_MM_MEMORY;
	long count = 0;
	iigs_guest_read(managers->memory, address, reply, size);
	for (long i = 0; i < question->count && !error; ++i) {
		error = find_file(question, question->paths[i], &entries[count]);
		/* A reply with several files has the names in one folder only, and one byte for the length with the prefix. */
		count += !error && (!question->layout->multiple || (strlen(entries[count].path + entries[count].name) <= 253 &&
			entries[count].name == entries->name && !memcmp(entries[count].path, entries->path, entries->name)));
	}
	iigs_write(reply, 2, 0);
	if (count && !error) {
		set_prefixes(question, entries);
		iigs_write(reply, 2, question->layout->multiple ? (uint32_t)count : 0xffff);
		if (question->layout->multiple) {
			error = put_names(question, entries, count, reply);
			if (error)
				iigs_write(reply, 2, 0);
		} else if (question->layout->modern) {
			iigs_write(reply + 2, 2, entries->type);
			iigs_write(reply + 4, 4, entries->aux);
			error = put_string(managers, reply + 8, entries->path + entries->name);
			const uint16_t other = put_string(managers, reply + 14, entries->path);
			error = error ? error : other;
		} else {
			put_old(entries, reply);
		}
	}
	free(entries);
	return iigs_guest_write(managers->memory, address, reply, size) ? error : iigs_bad_pointer(question->call);
}

static bool good_form(const uint8_t *reference)
{
	const uint32_t kind = iigs_read(reference, 2);
	return kind == IIGS_BY_POINTER || kind == IIGS_BY_HANDLE || kind == NEW_HANDLE;
}

static uint16_t ask(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	struct question question = {.call = call, .managers = managers, .layout = &layouts[function(call)], .folder = {typeNull, NULL}};
	const struct layout *layout = question.layout;
	const uint32_t reply = call->arguments[layout->reply] & 0xffffff;
	const unsigned size = layout->multiple ? MULTI_REPLY : layout->modern ? NEW_REPLY : OLD_REPLY;
	CFStringRef prompt = NULL, name = NULL;
	uint32_t block = 0, room;
	uint8_t bytes[NEW_REPLY];
	if (!iigs_guest_range(managers->memory, reply, size, true))
		return iigs_bad_pointer(call);
	uint16_t error = get_string(&question, layout->prompt, PASCAL_STRING, &prompt);
	if (!error && layout->put)
		error = get_string(&question, layout->name, layout->modern ? INPUT_STRING : PASCAL_STRING, &name);
	if (!error && size == NEW_REPLY) {
		iigs_guest_read(managers->memory, reply, bytes, sizeof(bytes));
		error = !good_form(bytes + 8) ? BAD_REPLY_NAME : !good_form(bytes + 14) ? BAD_REPLY_PATH : 0;
	}
	if (!error && !layout->put && call->arguments[layout->filter]) {
		error = iigs_mm_allocate(managers->mm, RECORD_ROOM, managers->files.owner, IIGS_MM_LOCKED | IIGS_MM_FIXED, 0, &block);
		if (!error && !iigs_guest_block(managers->qd, block, &question.record, &room))
			error = IIGS_MM_HANDLE;
	}
	if (!error) {
		if (!run_dialog(&question, prompt, name))
			question.count = 0;
		if (!question.stopped)
			error = answer(&question, reply, size);
	}
	if (block)
		iigs_mm_dispose(managers->mm, block);
	if (prompt)
		CFRelease(prompt);
	if (name)
		CFRelease(name);
	free(question.paths);
	return error;
}

static uint16_t other(struct iigs_invocation *call)
{
	struct iigs_managers *managers = call->context;
	switch (function(call)) {
	case 0x02:
		managers->files.started = true;
		managers->files.owner = (uint16_t)call->arguments[0];
		return 0;
	case 0x03:
	case 0x05:
		memset(&managers->files, 0, sizeof(managers->files));
		return 0;
	case 0x06: call->value = managers->files.started ? 0xffff : 0; return 0;
	case 0x12:
		call->value = managers->files.invisible;
		managers->files.invisible = call->arguments[0] & 1;
		return 0;
	case 0x13: return BAD_CALL; /* It is for the program's routine for the dialog, which is never called. */
	default: return 0; /* SFBootInit; SFAllCaps, whose names are as Darling's dialog shows them */
	}
}

static const iigs_handler handlers[] = {
	[0x01] = other, [0x02] = other, [0x03] = other, [0x05] = other, [0x06] = other, [0x09] = ask, [0x0a] = ask, [0x0b] = ask, [0x0c] = ask,
	[0x0d] = other, [0x0e] = ask, [0x0f] = ask, [0x10] = ask, [0x11] = ask, [0x12] = other, [0x13] = other, [0x14] = ask, [0x15] = ask,
};
const struct iigs_handler_table iigs_standard_file_handlers = IIGS_HANDLER_TABLE(handlers);
