// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Font Manager (Toolbox Reference 1, chapter 8, and 3, chapter 32). The families have the numbers of the Macintosh's (table 8-2), so
// they are Darling's fonts of those numbers, made into fonts of the guest when a program asks for one. Darling scales its fonts itself,
// so every size of them is a real one.
#include "iigs_managers.h"

#include <stdlib.h>
#include <string.h>

/* Table 8-6 */
enum { IN_MEMORY = 0x0001, UNREAL = 0x0002, OF_PROGRAM_FAMILY = 0x0004, OF_PROGRAM = 0x0008, PURGEABLE = 0x0010, NOT_DISK = 0x0020,
	NOT_BASE = 0x0020, NOT_FOUND = 0x8000 };
enum { MEMORY_ONLY = 0x0001, REAL_ONLY = 0x0002, ANY_FAMILY = 0x0004, ANY_STYLE = 0x0008, ANY_SIZE = 0x0010, BASE_ONLY = 0x0020 };
enum { TWICE = 0x1b01, CANNOT_RESET = 0x1b02, NOT_ACTIVE = 0x1b03, NO_FAMILY = 0x1b04, NO_FONT = 0x1b05, NOT_IN_MEMORY = 0x1b06,
	SYSTEM_PURGE = 0x1b07, BAD_FAMILY = 0x1b08, BAD_SIZE = 0x1b09, BAD_NAME = 0x1b0a };
enum { LONGEST_NAME = 25 };

struct iigs_font_family {
	struct iigs_font_family *next;
	uint16_t number;
	bool program; /* of AddFamily */
	uint8_t name[LONGEST_NAME + 1];
};

/* A font in the guest's memory */
struct iigs_font {
	struct iigs_font *next;
	uint32_t id, handle;
	uint16_t stats;
	bool ours; /* made from a font of Darling's */
};

static unsigned function(const struct iigs_invocation *call)
{
	return call->report->number >> 8;
}

static struct iigs_font_family *family_of(struct iigs_managers *managers, uint32_t number)
{
	struct iigs_font_family *family = managers->fonts.families;
	while (family && family->number != number)
		family = family->next;
	return family;
}

static bool add_family(struct iigs_managers *managers, uint16_t number, const uint8_t *name, bool program)
{
	struct iigs_font_family **link = &managers->fonts.families, *family = calloc(1, sizeof(*family));
	if (!family)
		return false;
	while (*link)
		link = &(*link)->next;
	family->number = number;
	family->program = program;
	family->name[0] = name[0] > LONGEST_NAME ? LONGEST_NAME : name[0];
	memcpy(family->name + 1, name + 1, family->name[0]);
	*link = family;
	return true;
}

static struct iigs_font *add_font(struct iigs_managers *managers, uint32_t id, uint32_t handle, uint16_t stats, bool ours)
{
	struct iigs_font **link = &managers->fonts.list, *font = calloc(1, sizeof(*font));
	if (!font)
		return NULL;
	while (*link)
		link = &(*link)->next;
	*font = (struct iigs_font){.id = id, .handle = handle, .stats = stats, .ours = ours};
	return *link = font;
}

void iigs_fonts_close(struct iigs_managers *managers)
{
	while (managers->fonts.list) {
		struct iigs_font *font = managers->fonts.list;
		managers->fonts.list = font->next;
		if (font->ours)
			iigs_mm_dispose(managers->mm, font->handle);
		free(font);
	}
	while (managers->fonts.families) {
		struct iigs_font_family *family = managers->fonts.families;
		managers->fonts.families = family->next;
		free(family);
	}
	managers->fonts.started = false;
}

/* The font becomes the current one of the port, which remembers what was asked for. */
static void make_current(struct iigs_managers *managers, struct iigs_font *font, uint32_t asked)
{
	struct iigs_qd *qd = managers->qd;
	uint8_t bytes[4];
	font->stats = (uint16_t)(font->stats & ~PURGEABLE);
	iigs_write(bytes, 4, font->handle);
	iigs_guest_write(qd->memory, qd->port + PORT_FONT, bytes, 4);
	iigs_write(bytes, 4, asked);
	iigs_guest_write(qd->memory, qd->port + PORT_FONT_ID, bytes, 4);
	iigs_write(bytes, 2, asked >> 16 & 0xff);
	iigs_guest_write(qd->memory, qd->port + PORT_TEXT_FACE, bytes, 2);
	iigs_write(bytes, 2, asked >> 24);
	iigs_guest_write(qd->memory, qd->port + PORT_TEXT_SIZE, bytes, 2);
}

static uint16_t start_up(struct iigs_invocation *call)
{
	/* Tables 8-2 and 8-6. Programs may count on the fonts that come with the system, so all these families are there: Darling draws those
	 * that it does not have with another font.
	 */
	static const struct {
		uint16_t number;
		uint8_t name[16];
	} families[] = {
		{IIGS_SYSTEM_FAMILY, "\pShaston"}, {2, "\pNew York"}, {3, "\pGeneva"}, {4, "\pMonaco"}, {5, "\pVenice"}, {6, "\pLondon"},
		{7, "\pAthens"}, {8, "\pSan Francisco"}, {9, "\pToronto"}, {11, "\pCairo"}, {12, "\pLos Angeles"}, {20, "\pTimes"},
		{21, "\pHelvetica"}, {22, "\pCourier"}, {23, "\pSymbol"}, {24, "\pTaliesin"},
	};
	struct iigs_managers *managers = call->context;
	if (managers->fonts.started)
		return TWICE;
	managers->fonts.owner = (uint16_t)call->arguments[0];
	managers->fonts.system = (uint32_t)IIGS_SYSTEM_SIZE << 24 | IIGS_SYSTEM_FAMILY;
	managers->fonts.started = true;
	managers->qd->system_font = managers->qd->rom_font;
	bool good = true;
	for (size_t i = 0; good && i < sizeof(families) / sizeof(*families); ++i)
		good = add_family(managers, families[i].number, families[i].name, false);
	struct iigs_font *font = good ? add_font(managers, managers->fonts.system, managers->qd->rom_font, IN_MEMORY, false) : NULL;
	if (!font) {
		iigs_fonts_close(managers);
		return IIGS_MM_MEMORY;
	}
	if (managers->qd->started)
		make_current(managers, font, font->id);
	return 0;
}

static uint16_t life(struct iigs_invocation *call)
{
	struct iigs_managers *managers = call->context;
	switch (function(call)) {
	case 0x01:
		return 0;
	case 0x03:
		if (!managers->fonts.started)
			return NOT_ACTIVE;
		iigs_fonts_close(managers);
		managers->qd->system_font = managers->qd->rom_font;
		return 0;
	case 0x05:
		return managers->fonts.started ? CANNOT_RESET : 0;
	default:
		call->value = managers->fonts.started ? 0xffff : 0;
		return 0;
	}
}

/* The system font stands for a family of 0, and its whole description for 0. */
static uint32_t real_id(const struct iigs_managers *managers, uint32_t id)
{
	return !id ? managers->fonts.system : id & 0xffff ? id : (id & 0xffff0000u) | (managers->fonts.system & 0xffff);
}

static uint16_t bad_id(uint32_t id, unsigned specs)
{
	if ((id & 0xffff) == 0xffff && !(specs & ANY_FAMILY))
		return BAD_FAMILY;
	return !(id >> 24) && !(specs & ANY_SIZE) ? BAD_SIZE : 0;
}

/* A partial match: all styles of the font are asked for. */
static bool part_of(uint32_t style, uint32_t asked)
{
	return !((style >> 16 & 0xff) & ~(asked >> 16 & 0xff));
}

static bool matches(const struct iigs_font *font, uint32_t id, unsigned specs)
{
	uint32_t other = font->id;
	return (specs & ANY_FAMILY || (other & 0xffff) == (id & 0xffff)) && (specs & ANY_SIZE || other >> 24 == id >> 24) &&
		(specs & ANY_STYLE ? part_of(other, id) : ((other ^ id) & 0xff0000) == 0) && !(specs & REAL_ONLY && font->stats & UNREAL);
}

static struct iigs_font *in_memory(struct iigs_managers *managers, uint32_t id)
{
	struct iigs_font *font = managers->fonts.list;
	while (font && font->id != id)
		font = font->next;
	return font;
}

/* The font at the position, counted from 1: those in memory first, then those that Darling could make. Position 0 only counts. */
static bool find(struct iigs_managers *managers, uint32_t id, unsigned specs, unsigned position, uint32_t *found, uint16_t *stats,
	unsigned *count)
{
	/* GUESS: the sizes in which a family is listed. Darling has every size, and a program that asks for one finds it. */
	static const uint8_t usual_sizes[] = {9, 10, 12, 14, 18, 20, 24};
	unsigned at = 0;
	for (const struct iigs_font *font = managers->fonts.list; font; font = font->next)
		if (matches(font, id, specs) && ++at == position) {
			*found = font->id;
			*stats = font->stats;
			return true;
		}
	for (const struct iigs_font_family *family = managers->fonts.families; family && !(specs & MEMORY_ONLY); family = family->next) {
		if (family->program || family->number == IIGS_SYSTEM_FAMILY)
			continue;
		for (unsigned i = 0; i < (specs & ANY_SIZE ? sizeof(usual_sizes) : 1); ++i) {
			const struct iigs_font could = {.id = (specs & ANY_SIZE ? (uint32_t)usual_sizes[i] << 24 : id & 0xff000000u) | family->number};
			if (!in_memory(managers, could.id) && matches(&could, id, specs) && ++at == position) {
				*found = could.id;
				*stats = 0;
				return true;
			}
		}
	}
	if (count)
		*count = at;
	return false;
}

static unsigned styles(uint32_t id)
{
	unsigned count = 0;
	for (uint32_t bits = id >> 16 & 0xff; bits; bits &= bits - 1)
		++count;
	return count;
}

/* How well a size fits, 0 best: the one asked for, twice and half of it, the next larger ones and the next smaller ones */
static unsigned misfit(uint32_t size, uint32_t wanted)
{
	if (size == wanted)
		return 0;
	if (size == 2 * wanted)
		return 1;
	if (2 * size == wanted)
		return 2;
	return size > wanted ? size - wanted + 2 : 0x200 + wanted - size;
}

/* The font of a description, made if it is one of Darling's; the chapter's "Best-fit font algorithm". A font that the program has added is
 * not scaled: its nearest size is taken.
 */
static uint16_t obtain(struct iigs_managers *managers, uint32_t id, struct iigs_font **result)
{
	struct iigs_font *best = NULL;
	uint32_t handle, number = id & 0xffff, size = id >> 24;
	for (struct iigs_font *font = managers->fonts.list; font; font = font->next) {
		if ((font->id & 0xffff) != number || !part_of(font->id, id))
			continue;
		unsigned now = misfit(font->id >> 24, size), before = best ? misfit(best->id >> 24, size) : 0;
		if (!best || now < before || (now == before && styles(font->id) >= styles(best->id)))
			best = font;
	}
	const struct iigs_font_family *family = family_of(managers, number);
	if ((!best || best->id >> 24 != size) && family && !family->program && number != IIGS_SYSTEM_FAMILY) {
		uint16_t error = iigs_make_font(managers->qd, (uint16_t)number, (uint8_t)size, managers->fonts.owner, &handle);
		if (error)
			return error;
		if (!(best = add_font(managers, size << 24 | number, handle, IN_MEMORY, true))) {
			iigs_mm_dispose(managers->mm, handle);
			return IIGS_MM_MEMORY;
		}
	}
	if (!best)
		best = in_memory(managers, managers->fonts.system);
	*result = best;
	return best ? 0 : NO_FONT;
}

static uint16_t family_call(struct iigs_invocation *call)
{
	struct iigs_managers *managers = call->context;
	const uint32_t *arguments = call->arguments;
	struct iigs_font_family *family = managers->fonts.families;
	uint8_t name[256];
	unsigned at = 0;
	if (!managers->fonts.started)
		return NOT_ACTIVE;
	switch (function(call)) {
	case 0x09:
		for (; family; family = family->next)
			at += !(arguments[0] & BASE_ONLY && family->program);
		call->value = at;
		return 0;
	case 0x0a:
		while (family && ((arguments[0] & BASE_ONLY && family->program) || ++at != arguments[1]))
			family = family->next;
		call->value = family ? family->number : 0xffff;
		return family && arguments[2] && !iigs_guest_write(managers->memory, arguments[2], family->name, family->name[0] + 1u) ?
			iigs_bad_pointer(call) : 0;
	case 0x0b:
		if (arguments[0] == 0xffff)
			return BAD_FAMILY;
		family = family_of(managers, arguments[0] ? arguments[0] : managers->fonts.system & 0xffff);
		call->value = !family ? NOT_FOUND : family->program ? OF_PROGRAM_FAMILY | NOT_BASE : 0;
		return family && arguments[1] && !iigs_guest_write(managers->memory, arguments[1], family->name, family->name[0] + 1u) ?
			iigs_bad_pointer(call) : 0;
	default: {
		uint32_t address = arguments[function(call) == 0x0d];
		if (!iigs_guest_read(managers->memory, address, name, 1) || !iigs_guest_read(managers->memory, address + 1, name + 1, name[0]))
			return iigs_bad_pointer(call);
		if (!name[0])
			return BAD_NAME;
		name[0] = name[0] > LONGEST_NAME ? LONGEST_NAME : name[0];
		if (function(call) == 0x0d) {
			if (arguments[0] == 0xffff || !arguments[0])
				return BAD_FAMILY;
			return add_family(managers, (uint16_t)arguments[0], name, true) ? 0 : IIGS_MM_MEMORY;
		}
		while (family && memcmp(family->name, name, name[0] + 1u))
			family = family->next;
		call->value = family ? family->number : 0xffff;
		return 0;
	}
	}
}

static uint16_t put_stats(struct iigs_invocation *call, uint32_t address, uint32_t id, uint16_t stats)
{
	uint8_t bytes[6];
	iigs_write(bytes, 4, id);
	iigs_write(bytes + 4, 2, stats);
	return iigs_guest_write(call->memory, address, bytes, sizeof(bytes)) ? 0 : iigs_bad_pointer(call);
}

/* AddFontVar. The font says itself what it is; volume 3 corrects that the second parameter has FontStatBits. */
static uint16_t add_variation(struct iigs_invocation *call)
{
	struct iigs_managers *managers = call->context;
	uint32_t address, size;
	if (!managers->fonts.started)
		return NOT_ACTIVE;
	if (!iigs_guest_block(managers->qd, call->arguments[0], &address, &size) || size < 8)
		return IIGS_MM_HANDLE;
	const uint8_t *head = managers->memory->ram + address;
	uint32_t id = iigs_read(head + 2, 2) | (iigs_read(head + 4, 2) & 0xff) << 16 | (iigs_read(head + 6, 2) & 0xff) << 24;
	const struct iigs_font_family *family = family_of(managers, id & 0xffff);
	if (!family)
		return NO_FAMILY;
	uint16_t stats = (uint16_t)(IN_MEMORY | OF_PROGRAM | NOT_DISK | (call->arguments[1] & UNREAL) | (family->program ? OF_PROGRAM_FAMILY : 0));
	struct iigs_font *font = add_font(managers, id, call->arguments[0], stats, false);
	if (!font)
		return IIGS_MM_MEMORY;
	make_current(managers, font, id);
	return 0;
}

static uint16_t font_call(struct iigs_invocation *call)
{
	struct iigs_managers *managers = call->context;
	const uint32_t *arguments = call->arguments;
	struct iigs_font *font;
	uint32_t id = real_id(managers, arguments[0]), found = 0;
	uint16_t stats = NOT_FOUND, error;
	unsigned count = 0, number = function(call);
	uint8_t bytes[4];
	if (!managers->fonts.started)
		return NOT_ACTIVE;
	switch (number) {
	case 0x0e: case 0x1c: /* InstallFont, InstallWithStats */
		if ((error = bad_id(id, 0)) != 0 || (error = obtain(managers, id, &font)) != 0)
			return error;
		found = font->id;
		stats = font->stats;
		make_current(managers, font, id);
		return number == 0x0e ? 0 : put_stats(call, arguments[2], found, stats);
	case 0x0f: /* SetPurgeStat */
		if ((error = bad_id(id, 0)) != 0)
			return error;
		if (!(font = in_memory(managers, id)))
			return find(managers, id, 0, 1, &found, &stats, NULL) ? NOT_IN_MEMORY : NO_FONT;
		if (id == managers->fonts.system && arguments[1] & PURGEABLE)
			return SYSTEM_PURGE;
		font->stats = (uint16_t)((font->stats & ~PURGEABLE) | (arguments[1] & PURGEABLE));
		return 0;
	case 0x10: /* CountFonts */
		if ((error = bad_id(id, arguments[1])) != 0)
			return error;
		find(managers, id, arguments[1], 0, &found, &stats, &count);
		call->value = count;
		return 0;
	case 0x11: case 0x12: /* FindFontStats, LoadFont */
		if ((error = bad_id(id, arguments[1])) != 0)
			return error;
		if (arguments[2] && find(managers, id, arguments[1], arguments[2], &found, &stats, NULL) && number == 0x12) {
			if ((error = obtain(managers, found, &font)) != 0)
				return error;
			make_current(managers, font, font->id);
			stats = font->stats;
		}
		return put_stats(call, arguments[3], found, stats);
	case 0x13: /* LoadSysFont */
		if ((error = obtain(managers, managers->fonts.system, &font)) != 0)
			return error;
		make_current(managers, font, font->id);
		return 0;
	case 0x18: /* FMSetSysFont; volume 3 corrects that it does not make the font current. */
		if ((error = bad_id(id, 0)) != 0)
			return error;
		if (!find(managers, id, 0, 1, &found, &stats, NULL))
			return NO_FONT;
		if ((error = obtain(managers, found, &font)) != 0)
			return error;
		font->stats = (uint16_t)(font->stats & ~PURGEABLE);
		managers->fonts.system = font->id;
		managers->qd->system_font = font->handle;
		return 0;
	case 0x19: /* FMGetSysFID */
		call->value = managers->fonts.system;
		return 0;
	default: /* FMGetCurFID */
		if (!iigs_guest_read(managers->memory, managers->qd->port + PORT_FONT_ID, bytes, 4))
			return iigs_bad_pointer(call);
		call->value = iigs_read(bytes, 4);
		return 0;
	}
}

static const iigs_handler handlers[] = {
	[0x01] = life, [0x02] = start_up, [0x03] = life, [0x05] = life, [0x06] = life, [0x09] = family_call, [0x0a] = family_call,
	[0x0b] = family_call, [0x0c] = family_call, [0x0d] = family_call, [0x0e] = font_call, [0x0f] = font_call, [0x10] = font_call,
	[0x11] = font_call, [0x12] = font_call, [0x13] = font_call, [0x14] = add_variation, [0x18] = font_call, [0x19] = font_call,
	[0x1a] = font_call, [0x1c] = font_call,
};
const struct iigs_handler_table iigs_font_handlers = IIGS_HANDLER_TABLE(handlers);
