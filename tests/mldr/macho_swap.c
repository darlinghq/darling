// Copyright (C) 2026 Lubos Dolezel
//
// Host-side test of the conversion of a big-endian (PowerPC) 32-bit Mach-O
// header and load commands to the host's byte order: segments and their
// sections (names kept), thread states, the dynamic linker name offset,
// LC_MAIN, linkedit data commands, commands left as they are (LC_UUID), and
// malformed commands (sizes that do not fit, too many sections, truncated
// commands).
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "macho_swap.h"

static int failures;
static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

static void be32(uint8_t* p, uint32_t v)
{
	p[0] = (uint8_t) (v >> 24); p[1] = (uint8_t) (v >> 16); p[2] = (uint8_t) (v >> 8); p[3] = (uint8_t) v;
}
static void be64(uint8_t* p, uint64_t v)
{
	be32(p, (uint32_t) (v >> 32));
	be32(p + 4, (uint32_t) v);
}

static uint8_t cmds[1024];

// a __TEXT segment with one __text section, at `p`; returns its size
static uint32_t put_segment(uint8_t* p, uint32_t nsects_field)
{
	const uint32_t size = sizeof(struct segment_command) + sizeof(struct section);
	be32(p, LC_SEGMENT);
	be32(p + 4, size);
	memcpy(p + 8, "__TEXT", 7);
	be32(p + 24, 0x1000);   // vmaddr
	be32(p + 28, 0x2000);   // vmsize
	be32(p + 32, 0);        // fileoff
	be32(p + 36, 0x2000);   // filesize
	be32(p + 40, 5);        // maxprot
	be32(p + 44, 5);        // initprot
	be32(p + 48, nsects_field);
	be32(p + 52, 0);        // flags
	uint8_t* s = p + sizeof(struct segment_command);
	memcpy(s, "__text", 7);
	memcpy(s + 16, "__TEXT", 7);
	be32(s + 32, 0x1f00);   // addr
	be32(s + 36, 0x40);     // size
	be32(s + 40, 0xf00);    // offset
	be32(s + 44, 2);        // align
	be32(s + 56, 0x80000400); // flags
	return size;
}

static void test_header(void)
{
	uint8_t raw[sizeof(struct mach_header)];
	be32(raw, MH_MAGIC);
	be32(raw + 4, CPU_TYPE_POWERPC);
	be32(raw + 8, CPU_SUBTYPE_POWERPC_ALL);
	be32(raw + 12, MH_EXECUTE);
	be32(raw + 16, 3);
	be32(raw + 20, 0x258);
	be32(raw + 24, MH_NOUNDEFS);
	struct mach_header h;
	memcpy(&h, raw, sizeof(h));
	check(h.magic == MH_CIGAM, "a big-endian header reads as MH_CIGAM");
	mldr_macho_swap_header32(&h);
	check(h.magic == MH_MAGIC && h.cputype == CPU_TYPE_POWERPC && h.filetype == MH_EXECUTE && h.ncmds == 3 &&
		h.sizeofcmds == 0x258 && h.flags == MH_NOUNDEFS, "the header is converted");
}

static void test_commands(void)
{
	memset(cmds, 0, sizeof(cmds));
	uint32_t p = 0, n = 0;

	const uint32_t seg_at = p;
	p += put_segment(cmds + p, 1);
	n++;

	// LC_UNIXTHREAD with PPC_THREAD_STATE: flavor 1, count 40, srr0 = entry
	const uint32_t thread_at = p;
	be32(cmds + p, LC_UNIXTHREAD);
	be32(cmds + p + 4, 8 + 8 + 40 * 4);
	be32(cmds + p + 8, 1);
	be32(cmds + p + 12, 40);
	be32(cmds + p + 16, 0x1f00);
	be32(cmds + p + 16 + 39 * 4, 0xdeadbeef); // vrsave, the last word
	p += 8 + 8 + 40 * 4;
	n++;

	const uint32_t dylinker_at = p;
	be32(cmds + p, LC_LOAD_DYLINKER);
	be32(cmds + p + 4, 28);
	be32(cmds + p + 8, 12);
	memcpy(cmds + p + 12, "/usr/lib/dyld", 14);
	p += 28;
	n++;

	const uint32_t main_at = p;
	be32(cmds + p, LC_MAIN);
	be32(cmds + p + 4, 24);
	be64(cmds + p + 8, 0x1234);
	be64(cmds + p + 16, 0x100000);
	p += 24;
	n++;

	const uint32_t sig_at = p;
	be32(cmds + p, LC_CODE_SIGNATURE);
	be32(cmds + p + 4, 16);
	be32(cmds + p + 8, 0x3000);
	be32(cmds + p + 12, 0x200);
	p += 16;
	n++;

	const uint32_t uuid_at = p;
	be32(cmds + p, LC_UUID);
	be32(cmds + p + 4, 24);
	for (int i = 0; i < 16; i++)
		cmds[p + 8 + i] = (uint8_t) (i + 1);
	p += 24;
	n++;

	check(mldr_macho_swap_commands32(cmds, n, p), "well-formed commands are converted");

	const struct segment_command* seg = (const struct segment_command*) (cmds + seg_at);
	check(seg->cmd == LC_SEGMENT && seg->vmaddr == 0x1000 && seg->vmsize == 0x2000 && seg->filesize == 0x2000 &&
		seg->maxprot == 5 && seg->initprot == 5 && seg->nsects == 1, "the segment's fields");
	check(strcmp(seg->segname, "__TEXT") == 0, "the segment's name is kept");
	const struct section* sect = (const struct section*) (seg + 1);
	check(strcmp(sect->sectname, "__text") == 0 && strcmp(sect->segname, "__TEXT") == 0, "the section's names are kept");
	check(sect->addr == 0x1f00 && sect->size == 0x40 && sect->offset == 0xf00 && sect->align == 2 &&
		sect->flags == 0x80000400, "the section's fields");

	const uint32_t* thread = (const uint32_t*) (cmds + thread_at);
	check(thread[0] == LC_UNIXTHREAD && thread[2] == 1 && thread[3] == 40 && thread[4] == 0x1f00 &&
		thread[4 + 39] == 0xdeadbeef, "the thread state, to its last word");

	const struct dylinker_command* dl = (const struct dylinker_command*) (cmds + dylinker_at);
	check(dl->name.offset == 12 && strcmp((const char*) dl + 12, "/usr/lib/dyld") == 0,
		"the dynamic linker's name offset, and its name kept");

	const struct entry_point_command* ep = (const struct entry_point_command*) (cmds + main_at);
	check(ep->entryoff == 0x1234 && ep->stacksize == 0x100000, "LC_MAIN's 64-bit fields");

	const struct linkedit_data_command* sig = (const struct linkedit_data_command*) (cmds + sig_at);
	check(sig->dataoff == 0x3000 && sig->datasize == 0x200, "a linkedit data command");

	const uint8_t* uuid = cmds + uuid_at + 8;
	int uuid_ok = ((const struct load_command*) (cmds + uuid_at))->cmd == LC_UUID;
	for (int i = 0; i < 16; i++)
		uuid_ok &= uuid[i] == i + 1;
	check(uuid_ok, "LC_UUID's bytes are kept");

	const uint32_t version_size = sizeof(struct build_version_command);
	memset(cmds, 0, version_size);
	be32(cmds, LC_BUILD_VERSION);
	be32(cmds + 4, version_size);
	be32(cmds + 8, PLATFORM_MACOS);
	const struct build_version_command* version = (const struct build_version_command*)cmds;
	check(mldr_macho_swap_commands32(cmds, 1, version_size) && version->platform == PLATFORM_MACOS,
		"LC_BUILD_VERSION's platform is converted");
}

static void test_malformed(void)
{
	// a command size past the commands
	memset(cmds, 0, sizeof(cmds));
	be32(cmds, LC_UUID);
	be32(cmds + 4, 64);
	check(!mldr_macho_swap_commands32(cmds, 1, 24), "a command larger than the commands is refused");

	// a command size that is not a multiple of 4, and one smaller than a load command
	be32(cmds, LC_UUID);
	be32(cmds + 4, 22);
	check(!mldr_macho_swap_commands32(cmds, 1, 24), "an unaligned command size is refused");
	be32(cmds, LC_UUID);
	be32(cmds + 4, 4);
	check(!mldr_macho_swap_commands32(cmds, 1, 24), "a command size below 8 is refused");

	// more commands than the size holds
	be32(cmds, LC_UUID);
	be32(cmds + 4, 24);
	check(!mldr_macho_swap_commands32(cmds, 2, 24), "more commands than fit are refused");

	// a segment that claims more sections than it has
	memset(cmds, 0, sizeof(cmds));
	uint32_t size = put_segment(cmds, 2);
	check(!mldr_macho_swap_commands32(cmds, 1, size), "a segment with too many sections is refused");

	// a segment command shorter than a segment_command
	memset(cmds, 0, sizeof(cmds));
	be32(cmds, LC_SEGMENT);
	be32(cmds + 4, 40);
	check(!mldr_macho_swap_commands32(cmds, 1, 40), "a truncated segment command is refused");

	// truncated LC_LOAD_DYLINKER and LC_MAIN
	be32(cmds, LC_LOAD_DYLINKER);
	be32(cmds + 4, 8);
	check(!mldr_macho_swap_commands32(cmds, 1, 8), "a truncated dynamic linker command is refused");
	be32(cmds, LC_MAIN);
	be32(cmds + 4, 16);
	check(!mldr_macho_swap_commands32(cmds, 1, 16), "a truncated LC_MAIN is refused");
	be32(cmds, LC_BUILD_VERSION);
	be32(cmds + 4, 8);
	check(!mldr_macho_swap_commands32(cmds, 1, 8), "a truncated LC_BUILD_VERSION is refused");

	check(mldr_macho_swap_commands32(cmds, 0, 0), "no commands");
}

int main(void)
{
	test_header();
	test_commands();
	test_malformed();
	return failures ? 1 : 0;
}
