// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// Runs small programs that end in one way each (end_programs.py), and compares what the user is told.
#include "iigs_end.h"
#include "iigs_hardware.h"
#include "iigs_os.h"
#include "iigs_test.h"
#include "iigs_tools.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { BREAK = 0xff80 };

static struct {
	struct iigs_memory memory;
	struct iigs_cpu cpu;
	struct iigs_hardware hardware;
	struct iigs_dispatch dispatch;
	struct iigs_end end;
	unsigned long refused;
} m;
static uint8_t *read_file(const char *folder, const char *name, size_t *size)
{
	char path[1024];
	snprintf(path, sizeof(path), "%s/%s", folder, name);
	FILE *file = fopen(path, "rb");
	uint8_t *bytes = malloc(1 << 20);
	if (!file || !bytes) {
		perror(path);
		exit(1);
	}
	*size = fread(bytes, 1, 1 << 20, file);
	fclose(file);
	return bytes;
}

static bool answered(void *context, struct iigs_cpu *cpu)
{
	if (!cpu->pbr && cpu->pc == BREAK) {
		iigs_end_break(&m.end, cpu);
		return false;
	}
	return !iigs_end_entry(&m.end, cpu) && iigs_dispatch_trap(context, cpu);
}

static void refused(void *context, const struct iigs_dispatch_result *result)
{
	(void)context;
	++m.refused;
	CHECK(result->number == 0x2077 && result->error == 1);
}

static void disk(void *context, uint32_t address, bool write)
{
	(void)context;
	iigs_end_disk(&m.end, &m.cpu, address, write);
}

static void run(const char *folder, const char *name, struct iigs_end_text *text)
{
	const struct iigs_tools_host host = {0};
	struct iigs_omf_image image = {0};
	struct iigs_omf_error error = {0};
	uint16_t owner = 0;
	size_t size;
	uint8_t *bytes = read_file(folder, name, &size);
	memset(&m, 0, sizeof(m));
	bool own = iigs_end_launch(&m.end, name, bytes, size);
	struct iigs_omf *file = own ? NULL : iigs_omf_parse(bytes, size, &error);
	if (!own && (!file || !iigs_memory_init(&m.memory) || !(m.dispatch.mm = iigs_mm_create(&m.memory)) ||
		!(m.dispatch.tools = iigs_tools_create(host, NULL)) || !(m.dispatch.os = iigs_os_create()) ||
		iigs_id_new(m.dispatch.mm, 0x1000, &owner))) {
		printf("%s does not load: %s\n", name, error.message);
		exit(1);
	}
	if (!own) {
		iigs_cpu_reset(&m.cpu, &m.memory);
		m.hardware = (struct iigs_hardware){.disk = disk};
		iigs_hardware_install(&m.hardware, &m.memory, &m.cpu);
		m.dispatch.unserved = refused;
		iigs_dispatch_install(&m.dispatch, &m.cpu);
		iigs_end_watch(&m.memory);
		m.cpu.e = false;
		m.cpu.p = IIGS_P_M | IIGS_P_X;
		m.cpu.s = 0x01ff;
		if (!iigs_dispatch_launch(&m.dispatch, &m.cpu, file, owner, &image, &error)) {
			printf("%s does not start: %s\n", name, error.message);
			exit(1);
		}
		iigs_write(m.memory.ram + 0xffe6, 2, BREAK);
		iigs_write(m.memory.ram + 0xffffe6, 2, BREAK);
		m.memory.page[BREAK >> 8] |= IIGS_PAGE_TRAP;
		m.cpu.trap = answered;
		enum iigs_stop stop = IIGS_STOP_BUDGET;
		/* The one that waits for a disk is told of after half a minute of the machine's time. */
		for (unsigned i = 0; i < 10000 && stop == IIGS_STOP_BUDGET && !iigs_end_told(&m.end); ++i)
			stop = iigs_cpu_run(&m.cpu, 10000);
		CHECK(stop != IIGS_STOP_BUDGET || iigs_end_told(&m.end));
		if (!iigs_end_told(&m.end) && stop == IIGS_STOP_TRAP)
			iigs_end_stopped(&m.end, &m.dispatch.result, &m.cpu);
		else if (!iigs_end_told(&m.end))
			iigs_end_crash(&m.end, "stop", &m.cpu, stop == IIGS_STOP_FAULT ? &m.cpu.fault_address : NULL);
		iigs_end_locate(&m.end, &m.dispatch);
		m.end.refused = m.refused;
		if (m.refused) {
			m.end.refused_names = 1;
			strcpy(m.end.refused_name[0], "$2077");
		}
	}
	char shown[64];
	snprintf(shown, sizeof(shown), "%.*s", (int)strcspn(name, ","), name);
	iigs_end_text(&m.end, shown, text);
	if (!own) {
		iigs_omf_unload(m.dispatch.mm, &image);
		iigs_loader_clear(&m.dispatch);
		iigs_tools_destroy(m.dispatch.tools);
		iigs_os_destroy(m.dispatch.os);
		iigs_mm_destroy(m.dispatch.mm);
		iigs_memory_free(&m.memory);
		iigs_omf_free(file);
	}
	free(bytes);
}

static const struct {
	const char *program;
	enum iigs_end_kind kind;
	const char *body, *details[3];
} cases[] = {
	{"Quits,B30000", IIGS_END_NORMAL, "", {0}},
	{"Calls ROM,B30000", IIGS_END_FIRMWARE, "a routine in the Apple IIgs ROM, which", {"Address: $FE3456", "(segment \u201cmain\u201d + $5)", "X 1234"}},
	{"Starts BASIC,B30000", IIGS_END_TAKEOVER, "leave GS/OS and start BASIC.", {"Routine: BASIC cold start", "Address: $00E000", 0}},
	{"Calls the Monitor,B30000", IIGS_END_TAKEOVER, "start the Monitor.", {"Routine: MONZ", "+ $4)", "emulation mode"}},
	{"Boots a disk,B30000", IIGS_END_TAKEOVER, "start a disk.", {"Routine: Disk II start", "Address: $00C600", 0}},
	{"Boots slot 5,B30000", IIGS_END_TAKEOVER, "start a disk.", {"Address: $00C500", 0, 0}},
	{"Clears the screen,B30000", IIGS_END_CRASH, "a routine of the ROM in a state of the processor", {"Routine: HOME", "Address: $00FC58", "+ $2)"}},
	{"Control Panel,B30000", IIGS_END_FIRMWARE, "in the Apple IIgs ROM (TOCTRL.PANEL)", {"Routine: TOCTRL.PANEL", "Address: $E10090", "+ $2)"}},
	{"Unknown ROM place,B30000", IIGS_END_FIRMWARE, "in the Apple IIgs ROM, which", {"Address: $FFF801", "Nearest known routine: PLOT ($FFF800)", "+ $2)"}},
	{"Uses SmartPort,B30000", IIGS_END_DISK, "disk drive directly.", {"Routine: SmartPort", "Address: $00C50D", 0}},
	{"Own toolset,B30000", IIGS_END_CALL, "toolbox call ($0934)", {"Call: $0934", "native mode", 0}},
	{"Reads the disk,B30000", IIGS_END_DISK, "the Apple IIgs disk drive directly.", {"Disk register: $00C0EC (read)", "+ $8)", 0}},
	{"Tries the disk,B30000", IIGS_END_NORMAL, "", {0}},
	{"Looks at the disk,B30000", IIGS_END_NORMAL, "", {0}},
	{"Breaks,B30000", IIGS_END_CRASH, "a software break", {"segment \u201cmain\u201d + $2)", 0, 0}},
	{"Breaks later,B30000", IIGS_END_CRASH, "a software break", {"Before that, 2 requests were refused: $2077. That is a likely cause, but not a proven one.", 0, 0}},
	{"Stops the processor,B30000", IIGS_END_CRASH, "stop", {0}},
	{"Gives up,B30000", IIGS_END_OWN_FAILURE, "own message: \u201cNo paper 100% Cn%s\u201d", {"error code: $1234", 0, 0}},
	{"Gives up silently,B30000", IIGS_END_OWN_FAILURE, "could not recover from.", {"error code: $0201", 0, 0}},
	{"Runs in the language card,B30000", IIGS_END_CRASH, "stop", {"From: $00D001", 0, 0}},
	{"Older system,FF2000", IIGS_END_OTHER_SYSTEM, "made for ProDOS 8", {0}},
	{"Own system.2mg", IIGS_END_OTHER_SYSTEM, "It starts its own operating system instead of running under GS/OS.", {0}},
	{"Old programs.po", IIGS_END_OTHER_SYSTEM, "made for ProDOS 8", {0}},
};

static void test_programs(const char *folder)
{
	static const char *const titles[] = {
		[IIGS_END_CRASH] = "\u201c%.*s\u201d quit unexpectedly.", [IIGS_END_OWN_FAILURE] = "\u201c%.*s\u201d stopped with an error of its own."};
	for (size_t i = 0; i < sizeof(cases) / sizeof(*cases); ++i) {
		struct iigs_end_text text;
		char title[256];
		int length = (int)strcspn(cases[i].program, ",");
		enum iigs_end_kind kind = cases[i].kind;
		run(folder, cases[i].program, &text);
		if (kind == IIGS_END_CRASH || kind == IIGS_END_OWN_FAILURE)
			snprintf(title, sizeof(title), titles[kind], length, cases[i].program);
		else
			snprintf(title, sizeof(title), "\u201c%.*s\u201d needs something Darling doesn\u2019t support yet.", length, cases[i].program);
		bool right = m.end.kind == kind && !strcmp(text.title, kind == IIGS_END_NORMAL ? "" : title) &&
			strstr(text.body, cases[i].body) && (kind == IIGS_END_NORMAL) == !*text.body && !strstr(text.details, folder);
		for (unsigned d = 0; d < 3 && cases[i].details[d]; ++d)
			right = right && strstr(text.details, cases[i].details[d]);
		if (!right)
			fprintf(stderr, "%s: kind %d\n%s\n%s\n%s\n", cases[i].program, m.end.kind, text.title, text.body, text.details);
		CHECK(right);
	}
}

/* Files that are no program of GS/OS, but do not start a system of their own either */
static void test_other_files(const char *folder)
{
	static const char *const names[] = {"New programs.2mg", "Documents.po", "Cut off.2mg"};
	struct iigs_end end = {0};
	size_t size;
	for (size_t i = 0; i < sizeof(names) / sizeof(*names); ++i) {
		uint8_t *bytes = read_file(folder, names[i], &size);
		CHECK(!iigs_end_launch(&end, names[i], bytes, size));
		free(bytes);
	}
	CHECK(!iigs_end_launch(&end, "a,b", (const uint8_t *)"", 0));
	CHECK(!iigs_end_told(&end));
}

static void test_clean(void)
{
	char text[16];
	static const struct { const char *from, *to; } cleaned[] = {
		{"plain", "plain"}, {"a\nb\tc\x01" "d\x7f", "a b cd"}, {"%n%s", "%n%s"}, {"\xff\xc3", "??"}, {"\xc0\x80", "??"},
		{"a\u202eb\u200fc", "abc"}, {"\xed\xa0\x80", "???"}, {"12345678901234\u00e9", "12345678901234"}, {"1234567890123456789", "123456789012345"},
	};
	for (size_t i = 0; i < sizeof(cleaned) / sizeof(*cleaned); ++i) {
		iigs_end_clean(text, sizeof(text), cleaned[i].from, strlen(cleaned[i].from));
		CHECK(!strcmp(text, cleaned[i].to));
	}
	/* The longest of everything still ends with a zero. */
	struct iigs_end end = {.kind = IIGS_END_OWN_FAILURE, .has_address = true, .has_from = true, .has_cpu = true, .refused = 99999,
		.refused_names = IIGS_END_NAMES};
	struct iigs_end_text whole;
	char name[300];
	memset(name, 'n', sizeof(name) - 1);
	name[sizeof(name) - 1] = 0;
	memset(end.message, 'm', sizeof(end.message) - 1);
	memset(end.name, 'r', sizeof(end.name) - 1);
	memset(end.segment, 's', sizeof(end.segment) - 1);
	for (unsigned i = 0; i < IIGS_END_NAMES; ++i)
		memset(end.refused_name[i], 'c', IIGS_END_NAME - 1);
	iigs_end_text(&end, name, &whole);
	CHECK(strstr(whole.title, "of its own.") && strstr(whole.body, "m\u201d") && strstr(whole.details, "proven one."));
	end = (struct iigs_end){0};
	iigs_end_gave_up(&end, &m.cpu);
	end.refused = end.refused_names = 1;
	strcpy(end.refused_name[0], "toolset $32");
	iigs_end_text(&end, "One", &whole);
	CHECK(!strcmp(whole.title, "\u201cOne\u201d quit while it was starting.") && strstr(whole.body, "asked for: toolset $32.") &&
		strstr(whole.details, "1 request was refused: toolset $32. That is a likely cause"));
	iigs_end_text(&end, "", &whole);
	CHECK(strstr(whole.title, "The program"));
}

int main(int argc, char **argv)
{
	if (argc != 2)
		return 2;
	test_programs(argv[1]);
	test_other_files(argv[1]);
	test_clean();
	return 0;
}
