/* SPDX-License-Identifier: GPL-3.0-only */
#define _DEFAULT_SOURCE
#include "cfm_trace.h"

#include <fcntl.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "cfm_codepool.h"
#include "cfm_gate.h"

#define LINE_MAX_BYTES 600
#define MAX_WRAPPED 0x7FF0u  /* the index of a thunk is the immediate of a li */

static unsigned trace_flags;
static int flags_read;
static int out_fd = 2;
static pthread_once_t read_once = PTHREAD_ONCE_INIT;

static void read_environment(void)
{
	const char *env = getenv("DARLING_PPC_TRACE"), *out = getenv("DARLING_PPC_TRACE_OUT");

	while (env != NULL && *env != '\0') {
		size_t len;
		const char *start;

		while (*env == ',' || *env == ' ' || *env == '\t')
			env++;
		start = env;
		while (*env != '\0' && *env != ',' && *env != ' ' && *env != '\t')
			env++;
		len = (size_t)(env - start);
		if (len == 5 && memcmp(start, "calls", 5) == 0)
			trace_flags |= CFM_TRACE_CALLS;
		else if (len == 5 && memcmp(start, "traps", 5) == 0)
			trace_flags |= CFM_TRACE_TRAPS;
		else if (len >= 6 && memcmp(start, "pcdump", 6) == 0)
			trace_flags |= CFM_TRACE_PCDUMP;
		/* the other words are mldr's (it reports the ones nobody knows) */
	}
	if (out != NULL && out[0] != '\0') {
		int fd = open(out, O_WRONLY | O_CREAT | O_APPEND, 0644);

		if (fd >= 0)
			out_fd = fd;
		else
			fprintf(stderr, "LaunchCFMApp: cannot open trace output %s\n", out);
	}
	flags_read = 1;
}

unsigned cfm_trace_flags(void)
{
	if (!flags_read)
		pthread_once(&read_once, read_environment);
	return trace_flags;
}

static unsigned thread_number(void)
{
#if defined(__APPLE__)
	return (unsigned)pthread_mach_thread_np(pthread_self());
#else
	return (unsigned)((uintptr_t)pthread_self() & 0xFFFFFFu);
#endif
}

void cfm_trace_log(const char *format, ...)
{
	char line[LINE_MAX_BYTES];
	va_list ap;
	int n = snprintf(line, sizeof line - 2, "[%x] ", thread_number()), room, m;
	ssize_t written;
	size_t at = 0;

	if (n < 0)
		return;
	room = (int)sizeof line - 2 - n;
	va_start(ap, format);
	m = vsnprintf(line + n, (size_t)room, format, ap);
	va_end(ap);
	if (m > 0)
		n += m < room ? m : room - 1;
	line[n++] = '\n';
	cfm_trace_flags();
	while (at < (size_t)n) {
		written = write(out_fd, line + at, (size_t)n - at);
		if (written <= 0)
			return;
		at += (size_t)written;
	}
}

static _Thread_local unsigned depth;

static int indent(void)
{
	return (int)(2 * (depth < 8 ? depth : 8));
}

void cfm_trace_bridge_enter(const char *library, const char *name, const uint32_t args[8])
{
	cfm_trace_log("%*scall %s:%s(0x%x, 0x%x, 0x%x, 0x%x, 0x%x, 0x%x, 0x%x, 0x%x)", indent(), "", library, name, args[0], args[1],
		args[2], args[3], args[4], args[5], args[6], args[7]);
	depth++;
}

void cfm_trace_bridge_leave(const char *library, const char *name, uint32_t result, const char *message)
{
	if (depth > 0)
		depth--;
	if (message != NULL)
		cfm_trace_log("%*scall %s:%s stopped: %s", indent(), "", library, name, message);
	else
		cfm_trace_log("%*scall %s:%s = 0x%x", indent(), "", library, name, result);
}

/* ---- the thunks of the imports ---- */

struct wrapped {
	const char *library, *name;
	uint32_t target;
};

static struct wrapped wrapped_table[MAX_WRAPPED];
static unsigned wrapped_count;
static struct cfm_codepool wrapped_pool;
static pthread_mutex_t wrap_lock = PTHREAD_MUTEX_INITIALIZER;

#if defined(__ppc__)
extern void cfm_trace_entry(void);
#endif

int cfm_trace_wrap(const struct cfm_host *host, const char *library, const char *name, uint32_t target, uint32_t *wrapped)
{
#if defined(__ppc__)
	uint32_t entry_words[CFM_GATE_THUNK_WORDS], entry, index;
	int ok = 0;
	char *lib_copy, *name_copy;

	/* a function that keeps the context of its caller (setjmp, longjmp) does not survive an intermediate frame */
	if (strstr(name, "setjmp") != NULL || strstr(name, "longjmp") != NULL)
		return 0;
	if ((uintptr_t)cfm_trace_entry > UINT32_MAX || !(cfm_trace_flags() & CFM_TRACE_CALLS))
		return 0;
	entry = (uint32_t)(uintptr_t)cfm_trace_entry;
	pthread_mutex_lock(&wrap_lock);
	index = wrapped_count;
	lib_copy = strdup(library);
	name_copy = strdup(name);
	if (index < MAX_WRAPPED && lib_copy != NULL && name_copy != NULL) {
		if (wrapped_pool.host == NULL)
			cfm_codepool_init(&wrapped_pool, host);
		cfm_gate_thunk_words(entry, index, entry_words);
		if (cfm_codepool_put(&wrapped_pool, entry_words, CFM_GATE_THUNK_WORDS, wrapped)) {
			wrapped_table[index] = (struct wrapped){ lib_copy, name_copy, target };
			wrapped_count = index + 1;
			ok = 1;
		}
	}
	pthread_mutex_unlock(&wrap_lock);
	return ok;
#else
	(void)host; (void)library; (void)name; (void)target; (void)wrapped;
	return 0;
#endif
}

/* ---- the names that File Manager calls are made with ----
   A call that takes a file name has the name decoded after its arguments: a Pascal string (a length byte and that many bytes of
   Mac OS Roman, the bytes outside printable ASCII as \xNN), from a ConstStr255Param argument, from the FSSpec an argument points to
   (vRefNum, parID, then the name, Inside Macintosh: Files), or from the ioNamePtr of a parameter block (HParamBlockRec: the
   name at 18, the volume at 22, the directory ID at 48). The pointers are the program's own and are read as they are. */

enum name_kind { NAME_NONE, NAME_ARG0, NAME_ARG2, NAME_SPEC, NAME_PARAM_BLOCK };

struct named_call { const char *name; enum name_kind kind; };

static const struct named_call named_calls[] = {
	{ "FSMakeFSSpec", NAME_ARG2 }, { "HOpenResFile", NAME_ARG2 }, { "HOpen", NAME_ARG2 }, { "HOpenDF", NAME_ARG2 },
	{ "HOpenRF", NAME_ARG2 }, { "HCreate", NAME_ARG2 }, { "HDelete", NAME_ARG2 }, { "HGetFInfo", NAME_ARG2 },
	{ "HCreateResFile", NAME_ARG2 }, { "DirCreate", NAME_ARG2 },
	{ "OpenResFile", NAME_ARG0 }, { "CreateResFile", NAME_ARG0 }, { "FSOpen", NAME_ARG0 }, { "OpenDF", NAME_ARG0 },
	{ "FSDelete", NAME_ARG0 }, { "GetFInfo", NAME_ARG0 }, { "Create", NAME_ARG0 },
	{ "FSpOpenDF", NAME_SPEC }, { "FSpOpenRF", NAME_SPEC }, { "FSpOpenResFile", NAME_SPEC }, { "FSpCreate", NAME_SPEC },
	{ "FSpDelete", NAME_SPEC }, { "FSpGetFInfo", NAME_SPEC }, { "FSpCreateResFile", NAME_SPEC },
	{ "ResolveAliasFile", NAME_SPEC }, { "FSpDirCreate", NAME_SPEC },
};

/* Whether len bytes at address can be read: a write of them to /dev/null fails with EFAULT where they cannot, which a program's own
   bad pointer would otherwise turn into a fault in the traced call */
static int readable(uint32_t address, size_t len)
{
	static int null_fd = -2;

	if (address < 0x1000)
		return 0;
	if (null_fd == -2)
		null_fd = open("/dev/null", O_WRONLY);
	return null_fd >= 0 && write(null_fd, (const void *)(uintptr_t)address, len) == (ssize_t)len;
}

static int read_pascal(char *out, size_t cap, uint32_t address)
{
	const unsigned char *p = (const unsigned char *)(uintptr_t)address;
	size_t n, i, o = 0;

	if (address == 0)
		return snprintf(out, cap, "NULL");
	if (!readable(address, 1) || !readable(address, 1u + p[0]))
		return snprintf(out, cap, "?");
	n = p[0];
	for (i = 0; i < n && o + 5 < cap; i++) {
		if (p[1 + i] >= 32 && p[1 + i] < 127 && p[1 + i] != '"' && p[1 + i] != '\\')
			out[o++] = (char)p[1 + i];
		else
			o += (size_t)snprintf(out + o, cap - o, "\\x%02x", p[1 + i]);
	}
	out[o] = 0;
	return (int)o;
}

static void describe_names(const char *name, const uint32_t gpr[8], char *out, size_t cap)
{
	size_t i;
	char text[300];
	const unsigned char *b;
	uint32_t vref = 0, dir = 0, namep = 0;
	int kind = NAME_NONE;

	out[0] = 0;
	for (i = 0; i < sizeof named_calls / sizeof named_calls[0]; i++)
		if (strcmp(name, named_calls[i].name) == 0)
			kind = named_calls[i].kind;
	/* the parameter-block calls whose block names a file (the others name an open file by its reference number, and the bytes of
	   ioNamePtr are something else) */
	if (kind == NAME_NONE && strncmp(name, "PB", 2) == 0 && (strstr(name, "Open") || strstr(name, "Create") ||
		strstr(name, "Delete") || strstr(name, "FInfo") || strstr(name, "CatInfo") || strstr(name, "MakeFSSpec") || strstr(name, "VInfo")) &&
		(strstr(name, "Sync") || strstr(name, "Async")) && gpr[0] != 0 && !strstr(name, "OpenFork") && readable(gpr[0], 52))
		kind = NAME_PARAM_BLOCK;
	if (kind == NAME_NONE)
		return;
	switch (kind) {
	case NAME_ARG0: namep = gpr[0]; break;
	case NAME_ARG2: vref = gpr[0]; dir = gpr[1]; namep = gpr[2]; break;
	case NAME_SPEC:
		if (!readable(gpr[0], 6))
			return;
		b = (const unsigned char *)(uintptr_t)gpr[0];
		vref = (uint32_t)(int16_t)((b[0] << 8) | b[1]);
		dir = ((uint32_t)b[2] << 24) | (b[3] << 16) | (b[4] << 8) | b[5];
		namep = gpr[0] + 6;
		break;
	default:
		b = (const unsigned char *)(uintptr_t)gpr[0];
		namep = ((uint32_t)b[18] << 24) | (b[19] << 16) | (b[20] << 8) | b[21];
		vref = (uint32_t)(int16_t)((b[22] << 8) | b[23]);
		dir = ((uint32_t)b[48] << 24) | (b[49] << 16) | (b[50] << 8) | b[51];
		break;
	}
	read_pascal(text, sizeof text, namep);
	if (strstr(name, "VInfo") && readable(gpr[0], 30)) {
		/* a volume call: the volume index (the word at offset 28 of the block) says how the volume is named */
		b = (const unsigned char *)(uintptr_t)gpr[0];
		snprintf(out, cap, " name=\"%s\" vRefNum=%d volIndex=%d", text, (int)vref, (int)(int16_t)((b[28] << 8) | b[29]));
		return;
	}
	snprintf(out, cap, " name=\"%s\" vRefNum=%d dirID=%u", text, (int)vref, dir);
}

uint32_t cfm_trace_enter(uint32_t index, const uint32_t gpr[8], const uint64_t fpr[13], uint32_t caller)
{
	const struct wrapped *w = &wrapped_table[index];
	union { uint64_t bits; double d; } f1;

	f1.bits = fpr[0];
	char names[360];

	describe_names(w->name, gpr, names, sizeof names);
	cfm_trace_log("%*scall %s:%s(0x%x, 0x%x, 0x%x, 0x%x, 0x%x, 0x%x, 0x%x, 0x%x) f1=%g lr=0x%08x%s", indent(), "", w->library, w->name,
		gpr[0], gpr[1], gpr[2], gpr[3], gpr[4], gpr[5], gpr[6], gpr[7], f1.d, caller, names);
	depth++;
	return w->target;
}

void cfm_trace_leave(uint32_t index, const uint32_t result[2], const uint64_t *f1)
{
	const struct wrapped *w = &wrapped_table[index];
	union { uint64_t bits; double d; } f;

	f.bits = *f1;
	if (depth > 0)
		depth--;
	cfm_trace_log("%*scall %s:%s = 0x%x (r4 0x%x, f1 %g)", indent(), "", w->library, w->name, result[0], result[1], f.d);
}

/* ---- the names of the sections of a fragment, for mldr's program counter dump ---- */

#if defined(__ppc__)
static void register_region(uint32_t start, uint32_t length, const char *name)
{
	register uint32_t r0 __asm__("r0") = 0x44430001u;  /* DARLING_EMU_PPC_TRACE_SYSCALL of mldr's emulation layer (emu_bridge.h) */
	register uint32_t r3 __asm__("r3") = start;
	register uint32_t r4 __asm__("r4") = length;
	register uint32_t r5 __asm__("r5") = (uint32_t)(uintptr_t)name;

	__asm__ volatile(".long 0x44000022" : "+r"(r3) : "r"(r0), "r"(r4), "r"(r5) : "memory", "cr0", "r6", "r7", "r8", "r9", "r10",
		"r11", "r12", "ctr", "lr");
}
#endif

void cfm_trace_section(uint32_t index, uint8_t kind, uint32_t address, uint32_t length)
{
	static unsigned fragments_seen;
	static uint32_t last_index = 0xFFFFFFFFu;
	char name[64];
	const char *what = kind == 0 ? "code" : kind == 1 ? "data" : kind == 2 ? "pattern data" : kind == 3 ? "constant" : "section";

	if (!(cfm_trace_flags() & CFM_TRACE_PCDUMP))
		return;
	if (index <= last_index)
		fragments_seen++;
	last_index = index;
	snprintf(name, sizeof name, "PEF fragment %u section %u (%s)", fragments_seen, (unsigned)index, what);
#if defined(__ppc__)
	register_region(address, length, name);
#else
	(void)address; (void)length;
#endif
}
