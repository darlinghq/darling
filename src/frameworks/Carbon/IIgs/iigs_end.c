// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
#include "iigs_end.h"

#include "iigs_firmware.h"
#include "iigs_guest.h"
#include "iigs_os_internal.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static bool hidden(uint32_t code)
{
	return code < 0x20 || (code >= 0x7f && code < 0xa0) || code == 0x061c || (code >= 0x200b && code <= 0x200f) ||
		(code >= 0x2028 && code <= 0x202e) || (code >= 0x2060 && code <= 0x206f) || code == 0xfeff;
}

void iigs_end_clean(char *to, size_t room, const void *bytes, size_t size)
{
	const uint8_t *from = bytes;
	size_t at = 0;
	if (!room)
		return;
	while (size) {
		uint32_t code = 0;
		size_t length = os_utf8(from, size, &code), taken = length ? length : 1;
		if (length && !code)
			break;
		if (at + taken >= room)
			break;
		if (!length)
			to[at++] = '?';
		else if (code == '\n' || code == '\r' || code == '\t')
			to[at++] = ' ';
		else if (!hidden(code)) {
			memcpy(to + at, from, length);
			at += length;
		}
		from += taken;
		size -= taken;
	}
	to[at] = 0;
}

/* Text of the machine, which has letters with the high bit set as well */
static void clean_guest(char *to, size_t room, const uint8_t *from, size_t size)
{
	uint8_t plain[256];
	size = size < sizeof(plain) ? size : sizeof(plain);
	for (size_t i = 0; i < size; ++i) {
		plain[i] = from[i] & 0x7f;
		if (!plain[i])
			plain[i] = ' ';
	}
	iigs_end_clean(to, room, plain, size);
}

__attribute__((format(printf, 3, 4))) static void add(char *to, size_t room, const char *format, ...)
{
	size_t at = strlen(to);
	va_list arguments;
	va_start(arguments, format);
	vsnprintf(to + at, room - at, format, arguments);
	va_end(arguments);
}

static void registers(struct iigs_end *end, const struct iigs_cpu *cpu)
{
	end->has_cpu = true;
	end->emulation = cpu->e;
	end->a = cpu->a;
	end->x = cpu->x;
	end->y = cpu->y;
	end->s = cpu->s;
	end->d = cpu->d;
	end->b = cpu->dbr;
	end->p = cpu->p;
}

static void came_from(struct iigs_end *end, uint32_t address)
{
	end->from = address;
	end->has_from = true;
}

static void begin(struct iigs_end *end, enum iigs_end_kind kind, const struct iigs_cpu *cpu)
{
	memset(end, 0, sizeof(*end));
	end->kind = kind;
	if (cpu)
		registers(end, cpu);
}

/* What an entry is there for that the library does not serve, when a program of GS/OS has no use for it but to leave the system or to go
   around it (Firmware Reference: the disks in chapter 7, and appendix C). GUESS: $C500 and $C700 start a disk in slots 5 and 7, as $C600 does
   in slot 6; the manual gives no address for them. */
static const struct { uint16_t entry; enum iigs_end_kind kind; const char *what; } other_uses[] = {
	{0xc500, IIGS_END_TAKEOVER, "a disk"}, {0xc600, IIGS_END_TAKEOVER, "a disk"}, {0xc65e, IIGS_END_TAKEOVER, "a disk"},
	{0xc700, IIGS_END_TAKEOVER, "a disk"}, {0xc50a, IIGS_END_DISK, NULL}, {0xc50d, IIGS_END_DISK, NULL},
	{0xe000, IIGS_END_TAKEOVER, "BASIC"}, {0xe003, IIGS_END_TAKEOVER, "BASIC"},
	{0xfa62, IIGS_END_TAKEOVER, "the machine again"}, {0xfaa6, IIGS_END_TAKEOVER, "the machine again"},
	{0xfaba, IIGS_END_TAKEOVER, "a disk"},
};

void iigs_end_watch(struct iigs_memory *memory)
{
	for (uint32_t page = 0xfc00; page < 0xff00; ++page)
		memory->page[page] |= IIGS_PAGE_TRAP;
}

/* The place of a JSL or JSR to the processor's place, which its return address on the stack tells when the instruction is there */
static bool called_from(const struct iigs_cpu *cpu, uint32_t entry, uint32_t *from)
{
	uint8_t frame[3], code[4];
	if (!iigs_guest_read(cpu->memory, (uint16_t)(cpu->s + 1), frame, 3))
		return false;
	*from = (uint32_t)frame[2] << 16 | (uint16_t)(iigs_read(frame, 2) - 3);
	if (iigs_guest_read(cpu->memory, *from, code, 4) && code[0] == 0x22 && iigs_read(code + 1, 3) == entry)
		return true;
	*from = (uint32_t)cpu->pbr << 16 | (uint16_t)(iigs_read(frame, 2) - 2);
	return iigs_guest_read(cpu->memory, *from, code, 3) && code[0] == 0x20 && iigs_read(code + 1, 2) == cpu->pc;
}

bool iigs_end_entry(struct iigs_end *end, const struct iigs_cpu *cpu)
{
	uint32_t entry = (uint32_t)cpu->pbr << 16 | cpu->pc, from;
	if (cpu->pbr < 0xfc || cpu->pbr == 0xff)
		return false;
	begin(end, IIGS_END_FIRMWARE, cpu);
	end->address = entry;
	end->has_address = true;
	if (called_from(cpu, entry, &from))
		came_from(end, from);
	return true;
}

/* The entry of the ROM before an address that is none itself */
static void find_nearest(struct iigs_end *end)
{
	const struct iigs_firmware_entry *entry;
	for (size_t i = 0; (entry = iigs_firmware_entry(i)) && entry->address <= 0xffff && entry->address < (uint16_t)end->address; ++i) {
		end->nearest = entry->name;
		end->nearest_address = (end->address & 0xff0000) | entry->address;
	}
}

/* The dispatcher stopped at an entry of the ROM, or at an address in it that is none. */
static void firmware(struct iigs_end *end, const struct iigs_dispatch_result *result, const struct iigs_cpu *cpu)
{
	uint32_t entry = result->vector, from;
	bool rom = entry <= 0xffff || entry >> 16 == 0xff;
	/* A known routine that did not want to go on, for its registers or a stack that cannot be right */
	bool state = result->stop == IIGS_DISPATCH_BAD_FRAME && result->firmware;
	begin(end, result->stop == IIGS_DISPATCH_FIRMWARE ? IIGS_END_TAKEOVER : state ? IIGS_END_CRASH : IIGS_END_FIRMWARE, cpu);
	end->address = entry;
	end->has_address = true;
	if (state)
		end->what = "It called a routine of the ROM in a state of the processor that cannot be right.";
	else if (end->kind == IIGS_END_TAKEOVER)
		end->what = "the Monitor";
	if (result->firmware)
		snprintf(end->name, sizeof(end->name), "%s", result->firmware);
	else if (rom)
		find_nearest(end);
	if (called_from(cpu, entry, &from))
		came_from(end, from);
	for (size_t i = 0; rom && !state && i < sizeof(other_uses) / sizeof(*other_uses); ++i) {
		if (other_uses[i].entry == (uint16_t)entry) {
			end->kind = other_uses[i].kind;
			end->what = other_uses[i].what;
		}
	}
}

void iigs_end_disk(struct iigs_end *end, const struct iigs_cpu *cpu, uint32_t address, bool write)
{
	uint8_t code[2];
	begin(end, IIGS_END_DISK, cpu);
	end->address = address;
	end->has_address = true;
	end->write = write;
	/* The processor is past the operand of its instruction, which has two or three bytes of the address. */
	uint16_t back = 0;
	if (iigs_guest_read(cpu->memory, (uint32_t)cpu->pbr << 16 | (uint16_t)(cpu->pc - 2), code, 2))
		back = (iigs_read(code, 2) ^ address) & 0xff00 ? 4 : 3;
	came_from(end, (uint32_t)cpu->pbr << 16 | (uint16_t)(cpu->pc - back));
}

void iigs_end_crash(struct iigs_end *end, const char *what, const struct iigs_cpu *cpu, const uint32_t *address)
{
	begin(end, IIGS_END_CRASH, cpu);
	end->what = what;
	came_from(end, (uint32_t)cpu->pbr << 16 | cpu->pc);
	if (address) {
		end->address = *address;
		end->has_address = true;
	}
}

void iigs_end_break(struct iigs_end *end, const struct iigs_cpu *cpu)
{
	uint8_t frame[4];
	iigs_end_crash(end, "It ran into a software break, which programs have where no code should be.", cpu, NULL);
	/* W65C816S data sheet: the status, the address after the instruction's two bytes, and in native mode the bank */
	if (iigs_guest_read(cpu->memory, cpu->s + 1u, frame, sizeof(frame))) {
		end->p = frame[0];
		came_from(end, (uint32_t)(cpu->e ? 0 : frame[3]) << 16 | (uint16_t)(iigs_read(frame + 1, 2) - 2));
	}
}

void iigs_end_gave_up(struct iigs_end *end, const struct iigs_cpu *cpu)
{
	begin(end, IIGS_END_GAVE_UP, cpu);
}

static void call_name(const struct iigs_dispatch_result *result, char name[IIGS_END_NAME])
{
	snprintf(name, IIGS_END_NAME, "%s%s$%04X", result->call ? result->call->name : "", result->call ? " " : "", result->number);
}

void iigs_end_stopped(struct iigs_end *end, const struct iigs_dispatch_result *result, const struct iigs_cpu *cpu)
{
	if (iigs_firmware_owns(result->vector) && result->stop != IIGS_DISPATCH_SYSTEM_FAILURE) {
		firmware(end, result, cpu);
		return;
	}
	switch (result->stop) {
	case IIGS_DISPATCH_QUIT:
	case IIGS_DISPATCH_SHUTDOWN:
		memset(end, 0, sizeof(*end));
		return;
	case IIGS_DISPATCH_MISSING:
		begin(end, IIGS_END_CALL, cpu);
		end->what = result->family == IIGS_CALL_OS ? "GS/OS" : "toolbox";
		call_name(result, end->name);
		break;
	case IIGS_DISPATCH_SYSTEM_FAILURE: {
		uint8_t length, bytes[255];
		begin(end, IIGS_END_OWN_FAILURE, cpu);
		end->code = result->error;
		if (result->parameter_block && iigs_guest_read(cpu->memory, result->parameter_block, &length, 1) &&
			iigs_guest_read(cpu->memory, result->parameter_block + 1, bytes, length))
			clean_guest(end->message, sizeof(end->message), bytes, length);
		break;
	}
	default:
		begin(end, IIGS_END_CRASH, cpu);
		end->what = "It made a system call with a stack or an address that cannot be right.";
		call_name(result, end->name);
	}
	came_from(end, result->caller);
}

/* ProDOS file system (ProDOS 16 Reference, appendix A): the volume directory begins in block 2 with two pointers and a header, and
   its entries tell the names and types of the files. */
enum { BLOCK = 512, ENTRIES = 13, ENTRY = 39 };

static const uint8_t *block_of(const uint8_t *bytes, size_t size, unsigned number)
{
	return (size_t)number * BLOCK + BLOCK <= size ? bytes + number * BLOCK : NULL;
}

/* What a disk starts: false with a directory that has a program of GS/OS or a system folder in it, or that says nothing */
static bool own_system(const uint8_t *bytes, size_t size, const char **what)
{
	/* A volume of the Macintosh starts nothing here. */
	if (size > 1026 && (!memcmp(bytes + 1024, "BD", 2) || !memcmp(bytes + 1024, "H+", 2))) {
		*what = NULL;
		return false;
	}
	const uint8_t *block = block_of(bytes, size, 2);
	bool eight = false;
	*what = NULL;
	if (!block || block[4] >> 4 != 15 || !(block[4] & 15) || block[35] != ENTRY || block[36] != ENTRIES)
		return true;
	unsigned next = 2;
	for (unsigned blocks = 0; next && blocks < 64; ++blocks) {
		if (!(block = block_of(bytes, size, next)))
			break;
		for (unsigned i = 0; i < ENTRIES; ++i) {
			const uint8_t *entry = block + 4 + i * ENTRY;
			unsigned length = entry[0] & 15, type = entry[16];
			if ((!blocks && !i) || !(entry[0] >> 4))
				continue;
			if (type == 0xb3 || (type == 0x0f && length == 6 && !memcmp(entry + 1, "SYSTEM", 6)))
				return false;
			eight = eight || (type == 0xff && length > 7 && !memcmp(entry + 1 + length - 7, ".SYSTEM", 7));
		}
		next = iigs_read(block + 2, 2);
	}
	*what = "ProDOS 8";
	return eight;
}

bool iigs_end_launch(struct iigs_end *end, const char *name, const uint8_t *bytes, size_t size)
{
	static const size_t sizes[] = {143360, 409600, 819200};
	const char *comma = strrchr(name, ','), *what = NULL;
	bool image = false, own = false;
	/* The type that a host name carries: a program for ProDOS 8 is a system file. */
	if (comma && strlen(comma) == 7 && (comma[1] | 32) == 'f' && (comma[2] | 32) == 'f') {
		what = "ProDOS 8";
		own = true;
	} else if (size > 64 && !memcmp(bytes, "2IMG", 4)) {
		uint32_t at = iigs_read(bytes + 24, 4), length = iigs_read(bytes + 28, 4);
		/* Format 1 has the blocks in the order of ProDOS. */
		image = iigs_read(bytes + 12, 4) == 1 && at <= size && length <= size - at;
		if (image)
			own = own_system(bytes + at, length, &what);
	} else {
		for (size_t i = 0; i < sizeof(sizes) / sizeof(*sizes); ++i)
			image = image || size == sizes[i];
		/* 140 KB images mostly have another order of the sectors, which hides the directory. */
		if (image && size != sizes[0])
			own = own_system(bytes, size, &what);
	}
	if (!own)
		return false;
	begin(end, IIGS_END_OTHER_SYSTEM, NULL);
	end->what = what;
	return true;
}

void iigs_end_locate(struct iigs_end *end, const struct iigs_dispatch *dispatch)
{
	const char *name;
	if (end->has_from && iigs_dispatch_locate(dispatch, end->from, &name, &end->offset))
		clean_guest(end->segment, sizeof(end->segment), (const uint8_t *)name, strlen(name));
	else
		end->segment[0] = 0;
}

void iigs_end_text(const struct iigs_end *end, const char *program, struct iigs_end_text *text)
{
	enum { TITLE = sizeof(text->title), BODY = sizeof(text->body), DETAILS = sizeof(text->details) };
	char name[128], *body = text->body, *details = text->details;
	memset(text, 0, sizeof(*text));
	iigs_end_clean(name, sizeof(name), program, strlen(program));
	if (!*name)
		strcpy(name, "The program");
	switch (end->kind) {
	case IIGS_END_NORMAL: return;
	case IIGS_END_CRASH: add(text->title, TITLE, "\u201c%s\u201d quit unexpectedly.", name); break;
	case IIGS_END_OWN_FAILURE: add(text->title, TITLE, "\u201c%s\u201d stopped with an error of its own.", name); break;
	case IIGS_END_GAVE_UP: add(text->title, TITLE, "\u201c%s\u201d quit while it was starting.", name); break;
	default: add(text->title, TITLE, "\u201c%s\u201d needs something Darling doesn\u2019t support yet.", name); break;
	}
	switch (end->kind) {
	case IIGS_END_FIRMWARE:
		if (end->name[0])
			add(body, BODY, "It called a routine in the Apple IIgs ROM (%s), which Darling has no replacement for.", end->name);
		else
			add(body, BODY, "It called a routine in the Apple IIgs ROM, which Darling has no replacement for.");
		break;
	case IIGS_END_CALL: add(body, BODY, "It made a %s call (%s) that Darling doesn\u2019t have.", end->what, end->name); break;
	case IIGS_END_DISK: add(body, BODY, "It tried to use the Apple IIgs disk drive directly."); break;
	case IIGS_END_TAKEOVER:
		add(body, BODY, "It tried to leave GS/OS and start %s.", end->what);
		break;
	case IIGS_END_OTHER_SYSTEM:
		if (end->what)
			add(body, BODY, "It was made for %s, an older Apple II system, and doesn\u2019t run under GS/OS.", end->what);
		else
			add(body, BODY, "It starts its own operating system instead of running under GS/OS.");
		break;
	case IIGS_END_CRASH: add(body, BODY, "%s", end->what ? end->what : "It ran into an error."); break;
	case IIGS_END_OWN_FAILURE:
		if (end->message[0])
			add(body, BODY, "The program\u2019s own message: \u201c%s\u201d", end->message);
		else
			add(body, BODY, "The program reported an error that it could not recover from.");
		break;
	case IIGS_END_GAVE_UP:
		add(body, BODY, "It gave no reason. Before that, Darling had to refuse something it asked for: %s.",
			end->refused_names ? end->refused_name[0] : "a call");
		break;
	default: break;
	}

	if (end->kind == IIGS_END_OWN_FAILURE)
		add(details, DETAILS, "The program\u2019s error code: $%04X\n", end->code);
	if (end->name[0])
		add(details, DETAILS, "%s: %s\n", end->kind == IIGS_END_CALL || (end->kind == IIGS_END_CRASH && !end->has_address) ? "Call" : "Routine", end->name);
	if (end->has_address)
		add(details, DETAILS, "%s: $%06X%s\n", end->kind == IIGS_END_DISK && !end->name[0] ? "Disk register" : "Address", (unsigned)end->address,
			end->write ? " (written)" : end->kind == IIGS_END_DISK && !end->name[0] ? " (read)" : "");
	if (end->nearest)
		add(details, DETAILS, "Nearest known routine: %s ($%06X)\n", end->nearest, (unsigned)end->nearest_address);
	if (end->has_from) {
		add(details, DETAILS, "From: $%06X", (unsigned)end->from);
		if (end->segment[0])
			add(details, DETAILS, " (segment \u201c%s\u201d + $%X)", end->segment, (unsigned)end->offset);
		add(details, DETAILS, "\n");
	}
	if (end->has_cpu)
		add(details, DETAILS, "A %04X  X %04X  Y %04X  S %04X\nD %04X  B %02X  P %02X, %s mode\n", end->a, end->x, end->y, end->s,
			end->d, end->b, end->p, end->emulation ? "emulation" : "native");
	if (end->refused) {
		add(details, DETAILS, "Before that, %lu request%s %s refused", end->refused, end->refused == 1 ? "" : "s",
			end->refused == 1 ? "was" : "were");
		for (unsigned i = 0; i < end->refused_names; ++i)
			add(details, DETAILS, "%s%s", i ? ", " : ": ", end->refused_name[i]);
		add(details, DETAILS, "%s\n", end->kind == IIGS_END_CRASH || end->kind == IIGS_END_OWN_FAILURE || end->kind == IIGS_END_GAVE_UP ?
			". That is a likely cause, but not a proven one." : ".");
	}
	size_t length = strlen(details);
	if (length && details[length - 1] == '\n')
		details[length - 1] = 0;
}
