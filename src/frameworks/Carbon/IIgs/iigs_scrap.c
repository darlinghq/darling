// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Scrap Manager ($16; Toolbox Reference 2, chapter 20). The desk scrap is Darling's clipboard: text goes to other programs and comes
// from them. The data of every other type keeps its type in the name of its flavor, since a picture of QuickDraw II is no PICT.
#include "iigs_managers.h"
#include "iigs_tools_internal.h"

#include <stdlib.h>
#include <string.h>

enum { NO_SUCH_SCRAP = 0x1610, TEXT_SCRAP = 0 };

/* The block that GetScrapHandle returns for a type */
struct iigs_scrap_copy {
	struct iigs_scrap_copy *next;
	uint32_t handle;
	uint16_t type;
};

static unsigned function(const struct iigs_invocation *call)
{
	return call->report->number >> 8;
}

static ScrapFlavorType flavor(uint16_t type)
{
	return type == TEXT_SCRAP ? kScrapFlavorTypeText : (ScrapFlavorType)('G' << 24 | 'S' << 16 | type);
}

static bool find(uint16_t type, ScrapRef *scrap, Size *size)
{
	*size = 0;
	return GetCurrentScrap(scrap) == noErr && GetScrapFlavorSize(*scrap, flavor(type), size) == noErr && *size >= 0;
}

/* Whether anyone has changed the clipboard since the last time */
static bool has_changed(struct iigs_managers *managers)
{
	if (!managers->scrap.clipboard && PasteboardCreate(kPasteboardClipboard, &managers->scrap.clipboard) != noErr)
		return false;
	return PasteboardSynchronize(managers->scrap.clipboard) & kPasteboardModified;
}

/* A change by the program counts once. */
static void count_change(struct iigs_managers *managers)
{
	has_changed(managers);
	++managers->scrap.count;
}

static uint16_t read_scrap(struct iigs_managers *managers, uint16_t type, uint32_t handle)
{
	ScrapRef scrap;
	Size size, got;
	uint32_t address, room;
	if (!find(type, &scrap, &size))
		return NO_SUCH_SCRAP;
	uint16_t error = iigs_resize(managers->qd, handle, (uint32_t)size);
	if (error || !size)
		return error;
	if (!iigs_guest_block(managers->qd, handle, &address, &room) || room < (uint32_t)size)
		return IIGS_MM_HANDLE;
	got = size;
	return GetScrapFlavorData(scrap, flavor(type), &got, managers->memory->ram + address) == noErr ? 0 : NO_SUCH_SCRAP;
}

struct flavor_data {
	ScrapFlavorInfo info;
	Size size;
	uint8_t *bytes;
};

/* The flavors of the clipboard with their data, and one more place */
static struct flavor_data *read_all(UInt32 *count)
{
	ScrapRef scrap;
	*count = 0;
	if (GetCurrentScrap(&scrap) != noErr || GetScrapFlavorCount(scrap, count) != noErr)
		*count = 0;
	struct flavor_data *all = calloc(*count + 1, sizeof(*all));
	ScrapFlavorInfo *infos = calloc(*count + 1, sizeof(*infos));
	if (!all || !infos || (*count && GetScrapFlavorInfoList(scrap, count, infos) != noErr))
		*count = 0;
	for (UInt32 i = 0; i < *count; ++i) {
		all[i].info = infos[i];
		/* A flavor without data is one that its program does not give. */
		if (GetScrapFlavorSize(scrap, infos[i].flavorType, &all[i].size) != noErr || all[i].size < 0 ||
			!(all[i].bytes = malloc((size_t)all[i].size + 1)) ||
			GetScrapFlavorData(scrap, infos[i].flavorType, &all[i].size, all[i].bytes) != noErr)
			all[i].size = -1;
	}
	free(infos);
	return all;
}

/* Whether a flavor is only another form of the data of other flavors. Darling makes it from them again, and it must not stay as it was when text
 * is added. */
static bool is_other_form(const ScrapFlavorInfo *info, ScrapFlavorType added)
{
	const bool unicode = info->flavorType == 'utf8' || info->flavorType == 'ut16' || info->flavorType == kScrapFlavorTypeUnicode;
	return (info->flavorFlags & kScrapFlavorMaskTranslated) || (unicode && added == kScrapFlavorTypeText);
}

/* This call adds to what there is, of the type and of all others. In Darling's clipboard only the program that has cleared it puts data, and
 * each flavor once. So it is cleared, and all is put again.
 */
static uint16_t put_scrap(struct iigs_invocation *call)
{
	struct iigs_managers *managers = call->context;
	const uint32_t count = call->arguments[0], from = call->arguments[2] & 0xffffff;
	const ScrapFlavorType type = flavor((uint16_t)call->arguments[1]);
	ScrapRef scrap;
	UInt32 flavors, at = 0;
	if (count && !iigs_guest_range(managers->memory, from, count, false))
		return iigs_bad_pointer(call);
	managers->scrap.unloaded = false;
	struct flavor_data *all = read_all(&flavors);
	if (!all)
		return IIGS_MM_MEMORY;
	while (at < flavors && all[at].info.flavorType != type)
		++at;
	if (at == flavors)
		all[flavors++].info.flavorType = type;
	const Size old = all[at].size > 0 ? all[at].size : 0;
	uint8_t *bytes = realloc(all[at].bytes, (size_t)old + count + 1);
	uint16_t error = bytes ? 0 : IIGS_MM_MEMORY;
	if (bytes) {
		if (count)
			memcpy(bytes + old, managers->memory->ram + from, count);
		all[at].bytes = bytes;
		all[at].size = old + (Size)count;
		if (ClearCurrentScrap() != noErr || GetCurrentScrap(&scrap) != noErr)
			error = NO_SUCH_SCRAP;
		for (UInt32 i = 0; i < flavors && !error; ++i)
			if (all[i].size >= 0 && (i == at || !is_other_form(&all[i].info, type)))
				PutScrapFlavor(scrap, all[i].info.flavorType, all[i].info.flavorFlags & kScrapFlavorMaskSenderOnly, all[i].size, all[i].bytes);
		count_change(managers); /* Programmer's Reference for System 6.0.1, chapter 1 */
	}
	for (UInt32 i = 0; i < flavors; ++i)
		free(all[i].bytes);
	free(all);
	return error;
}

static uint16_t scrap_handle(struct iigs_invocation *call)
{
	struct iigs_managers *managers = call->context;
	struct iigs_scrap_copy **list = &managers->scrap.copies, *copy = *list;
	const uint16_t type = (uint16_t)call->arguments[0];
	struct iigs_tools *tools = call->dispatch->tools;
	struct iigs_mm_block block;
	ScrapRef scrap;
	Size size;
	if (!find(type, &scrap, &size))
		return NO_SUCH_SCRAP;
	while (copy && copy->type != type)
		copy = copy->next;
	if (!copy) {
		if (!(copy = calloc(1, sizeof(*copy))))
			return IIGS_MM_MEMORY;
		*copy = (struct iigs_scrap_copy){.next = *list, .type = type};
		*list = copy;
	}
	if (!copy->handle || !iigs_mm_info(managers->mm, copy->handle, &block)) {
		copy->handle = 0;
		if (!iigs_tools_own_id(tools, managers->mm))
			return IIGS_MM_MEMORY;
		uint16_t error = iigs_mm_allocate(managers->mm, (uint32_t)size, tools->owner, 0, 0, &copy->handle);
		if (error)
			return error;
	}
	call->value = copy->handle;
	return read_scrap(managers, type, copy->handle);
}

void iigs_scrap_close(struct iigs_managers *managers)
{
	struct iigs_scrap_copy *copy;
	while ((copy = managers->scrap.copies)) {
		managers->scrap.copies = copy->next;
		iigs_mm_dispose(managers->mm, copy->handle);
		free(copy);
	}
	if (managers->scrap.path_block)
		iigs_mm_dispose(managers->mm, managers->scrap.path_block);
	if (managers->scrap.clipboard)
		CFRelease(managers->scrap.clipboard);
	memset(&managers->scrap, 0, sizeof(managers->scrap));
}

static uint16_t scrap_path(struct iigs_invocation *call)
{
	/* GUESS: the manual does not say which path it is before the program sets one. */
	static const uint8_t usual[] = "\x12*/SYSTEM/CLIPBOARD";
	struct iigs_managers *managers = call->context;
	struct iigs_tools *tools = call->dispatch->tools;
	uint32_t address, size;
	if (!managers->scrap.path) {
		if (!iigs_tools_own_id(tools, managers->mm))
			return IIGS_MM_MEMORY;
		uint16_t error = iigs_mm_allocate(managers->mm, sizeof(usual), tools->owner, IIGS_MM_LOCKED | IIGS_MM_FIXED | IIGS_MM_NO_CROSS, 0,
			&managers->scrap.path_block);
		if (error)
			return error;
		if (!iigs_guest_block(managers->qd, managers->scrap.path_block, &address, &size))
			return IIGS_MM_HANDLE;
		memcpy(managers->memory->ram + address, usual, sizeof(usual));
		managers->scrap.path = address;
	}
	call->value = managers->scrap.path;
	return 0;
}

static uint16_t scrap(struct iigs_invocation *call)
{
	struct iigs_managers *managers = call->context;
	const uint16_t type = (uint16_t)call->arguments[0];
	ScrapRef desk;
	Size size;
	switch (function(call)) {
	case 0x02: managers->scrap.started = true; return 0;
	case 0x03:
	case 0x05: iigs_scrap_close(managers); return 0;
	case 0x06: call->value = managers->scrap.started ? 0xffff : 0; return 0;
	/* There is no Clipboard file: Darling's clipboard is not in the program's memory. */
	case 0x09: managers->scrap.unloaded = true; return 0;
	case 0x0a: managers->scrap.unloaded = false; return 0;
	case 0x0b:
		managers->scrap.unloaded = false;
		ClearCurrentScrap();
		count_change(managers);
		return 0;
	case 0x0d: managers->scrap.unloaded = false; return read_scrap(managers, (uint16_t)call->arguments[1], call->arguments[0]);
	case 0x0e: managers->scrap.unloaded = false; return scrap_handle(call);
	case 0x0f:
		if (!find(type, &desk, &size))
			return NO_SUCH_SCRAP;
		call->value = (uint32_t)size;
		return 0;
	case 0x11: managers->scrap.path = call->arguments[0]; return 0;
	case 0x12:
		managers->scrap.count = (uint16_t)(managers->scrap.count + has_changed(managers));
		call->value = managers->scrap.count;
		return 0;
	case 0x13: call->value = !managers->scrap.unloaded; return 0;
	default: return 0; /* ScrapBootInit */
	}
}

static const iigs_handler handlers[] = {
	[0x01] = scrap, [0x02] = scrap, [0x03] = scrap, [0x05] = scrap, [0x06] = scrap, [0x09] = scrap, [0x0a] = scrap, [0x0b] = scrap,
	[0x0c] = put_scrap, [0x0d] = scrap, [0x0e] = scrap, [0x0f] = scrap, [0x10] = scrap_path, [0x11] = scrap, [0x12] = scrap, [0x13] = scrap,
};
const struct iigs_handler_table iigs_scrap_handlers = IIGS_HANDLER_TABLE(handlers);
