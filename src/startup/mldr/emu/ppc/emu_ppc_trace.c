/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// Tracing and the program counter dump of PowerPC guests (emu_ppc_trace.h).
//
// The dump is triggered by a real-time signal that mldr reserves (SIGRTMAX) and no guest can name: a Darwin program has
// the 31 signals of its own system, which libsystem_kernel numbers below the real-time ones, so a guest's handler, mask
// or kill can never meet it (a signal of the guest's own, SIGQUIT for one, is the guest's to handle). The handler only
// wakes the dump thread, which asks each guest thread for its registers: a thread that runs guest code gives them at its
// next safe point (the backend's interrupt callback, which is why the dump works on every core), and a thread that is
// in mldr's code for a system call or a host call, which may not return, has its registers in `host_cpu` all the time.

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "emu_ppc_trace.h"
#include "emu_ppc.h"
#include "emu_ppc_backend.h"
#include "../emu_bridge.h"
#include "../emu_dlsym32.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/eventfd.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

#define SAFE_POINT_WAIT_MS 500
#define DUMP_BUFFER 12288
#define BACK_CHAIN_DEPTH 24
#define MAX_REGIONS 512
#define REGION_NAME 64

static pthread_once_t g_flags_once = PTHREAD_ONCE_INIT;
static uint32_t g_flags;
static unsigned int g_dump_interval;

static void parse_flags(void)
{
	const char* env = getenv("DARLING_PPC_TRACE");
	if (env == NULL)
		return;
	const char* p = env;
	while (*p != '\0') {
		while (*p == ',' || *p == ' ' || *p == '\t')
			p++;
		const char* start = p;
		while (*p != '\0' && *p != ',' && *p != ' ' && *p != '\t')
			p++;
		const size_t len = (size_t)(p - start);
		if (len == 0)
			continue;
		char word[32];
		snprintf(word, sizeof(word), "%.*s", (int)len, start);
		if (strcmp(word, "calls") == 0)
			g_flags |= EMU_PPC_TRACE_CALLS;
		else if (strcmp(word, "syscalls") == 0)
			g_flags |= EMU_PPC_TRACE_SYSCALLS;
		else if (strcmp(word, "traps") == 0)
			g_flags |= EMU_PPC_TRACE_TRAPS;
		else if (strcmp(word, "pcdump") == 0)
			g_flags |= EMU_PPC_TRACE_PCDUMP;
		else if (strncmp(word, "pcdump=", 7) == 0) {
			g_flags |= EMU_PPC_TRACE_PCDUMP;
			g_dump_interval = (unsigned int)strtoul(word + 7, NULL, 10);
		} else
			fprintf(stderr, "mldr: DARLING_PPC_TRACE: unknown option \"%s\" ignored\n", word);
	}
}

uint32_t emu_ppc_trace_flags(void)
{
	pthread_once(&g_flags_once, parse_flags);
	return g_flags;
}

int emu_ppc_trace_pcdump_enabled(void)
{
	return (emu_ppc_trace_flags() & EMU_PPC_TRACE_PCDUMP) != 0;
}

static int g_out_fd = -1;
static pthread_once_t g_out_once = PTHREAD_ONCE_INIT;

// The guest names a host file as /Volumes/SystemRoot/<path>, and this process (not in the guest's file system) opens <path>:
// a path given that way names the same file for the guest side of the trace (LaunchCFMApp) and for mldr.
static void open_output(void)
{
	static const char host_root[] = "/Volumes/SystemRoot/";
	g_out_fd = 2;
	const char* path = getenv("DARLING_PPC_TRACE_OUT");
	if (path == NULL || path[0] == '\0')
		return;
	const char* host_path = strncmp(path, host_root, sizeof(host_root) - 1) == 0 ? path + sizeof(host_root) - 2 : path;
	const int fd = open(host_path, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0644);
	if (fd < 0) {
		fprintf(stderr, "mldr: cannot open trace output %s: %s\n", path, strerror(errno));
		return;
	}
	g_out_fd = fd;
}

static void write_all(const char* buf, size_t len)
{
	pthread_once(&g_out_once, open_output);
	while (len > 0) {
		const ssize_t n = write(g_out_fd, buf, len);
		if (n < 0) {
			if (errno == EINTR)
				continue;
			return;
		}
		buf += n;
		len -= (size_t)n;
	}
}

void emu_ppc_trace_log(const char* format, ...)
{
	char buf[1024];
	va_list ap;
	va_start(ap, format);
	int n = vsnprintf(buf, sizeof(buf) - 1, format, ap);
	va_end(ap);
	if (n < 0)
		return;
	if ((size_t)n > sizeof(buf) - 2)
		n = (int)sizeof(buf) - 2;
	buf[n++] = '\n';
	write_all(buf, (size_t)n);
}

// ---- regions the guest names ----

static struct {
	uint32_t start;
	uint32_t length;
	char name[REGION_NAME];
} g_regions[MAX_REGIONS];
static unsigned int g_region_count;
static pthread_mutex_t g_region_lock = PTHREAD_MUTEX_INITIALIZER;

void emu_ppc_trace_region(const struct emu_ppc_cpu* cpu)
{
	if (!emu_ppc_trace_pcdump_enabled())
		return;
	char name[REGION_NAME];
	if (emu_dlsym32_copy_cstr(cpu->gpr[5], name, sizeof(name)) != 0 || cpu->gpr[4] == 0)
		return;
	pthread_mutex_lock(&g_region_lock);
	if (g_region_count < MAX_REGIONS) {
		g_regions[g_region_count].start = cpu->gpr[3];
		g_regions[g_region_count].length = cpu->gpr[4];
		memcpy(g_regions[g_region_count].name, name, sizeof(name));
		g_region_count++;
	}
	pthread_mutex_unlock(&g_region_lock);
}

// ---- naming an address ----

struct mapping {
	uintptr_t start;
	uintptr_t end;
	unsigned long long offset;
	char perms[5];
	char path[256];
};

static int read_mappings(struct mapping** out)
{
	FILE* f = fopen("/proc/self/maps", "r");
	if (f == NULL)
		return 0;
	size_t cap = 256, n = 0;
	struct mapping* m = malloc(cap * sizeof(*m));
	char line[512];
	while (m != NULL && fgets(line, sizeof(line), f) != NULL) {
		unsigned long long start, end, offset;
		char perms[8];
		int consumed = 0;
		if (sscanf(line, "%llx-%llx %7s %llx %*s %*s %n", &start, &end, perms, &offset, &consumed) < 4)
			continue;
		if (start >= 0x100000000ULL)
			break;
		if (n == cap) {
			struct mapping* bigger = realloc(m, cap * 2 * sizeof(*m));
			if (bigger == NULL)
				break;
			m = bigger;
			cap *= 2;
		}
		m[n].start = (uintptr_t)start;
		m[n].end = (uintptr_t)end;
		m[n].offset = offset;
		snprintf(m[n].perms, sizeof(m[n].perms), "%.4s", perms);
		m[n].path[0] = '\0';
		if (consumed > 0) {
			const char* path = line + consumed;
			size_t len = strcspn(path, "\n");
			snprintf(m[n].path, sizeof(m[n].path), "%.*s", (int)len, path);
		}
		n++;
	}
	fclose(f);
	*out = m;
	return (int)n;
}

static const char* base_name(const char* path)
{
	const char* slash = strrchr(path, '/');
	return slash != NULL ? slash + 1 : path;
}

static uint32_t be32(const uint8_t* p)
{
	uint32_t v;
	memcpy(&v, p, 4);
	return __builtin_bswap32(v);
}

// The name of the Mach-O symbol of the image mapped from `path` that starts at `base` (its header, at the file offset
// `slice`) which holds `address`: the nearest defined symbol at or below it. Reads the symbol table from the file.
static bool macho_symbol(const char* path, uint32_t base, uint64_t slice, uint32_t address, char* name, size_t cap,
	uint32_t* offset)
{
	uint8_t header[28];
	if (emu_copy_from_guest(header, (const void*)(uintptr_t)base, sizeof(header)) != 0 || be32(header) != 0xfeedface)
		return false;
	const uint32_t ncmds = be32(header + 16), sizeofcmds = be32(header + 20);
	if (sizeofcmds > (1U << 20))
		return false;
	uint8_t* cmds = malloc(sizeofcmds);
	if (cmds == NULL)
		return false;
	bool found = false;
	uint32_t text_vmaddr = 0, symoff = 0, nsyms = 0, stroff = 0, strsize = 0;
	bool have_text = false;
	if (emu_copy_from_guest(cmds, (const void*)(uintptr_t)(base + 28), sizeofcmds) == 0) {
		uint32_t at = 0;
		for (uint32_t i = 0; i < ncmds && at + 8 <= sizeofcmds; i++) {
			const uint32_t cmd = be32(cmds + at), size = be32(cmds + at + 4);
			if (size < 8 || at + size > sizeofcmds)
				break;
			if (cmd == 1 && size >= 56 && !have_text && memcmp(cmds + at + 8, "__TEXT", 7) == 0) {
				text_vmaddr = be32(cmds + at + 24);
				have_text = true;
			} else if (cmd == 2 && size >= 24) {
				symoff = be32(cmds + at + 8);
				nsyms = be32(cmds + at + 12);
				stroff = be32(cmds + at + 16);
				strsize = be32(cmds + at + 20);
			}
			at += size;
		}
	}
	free(cmds);
	if (!have_text || nsyms == 0 || nsyms > (1U << 22) || strsize == 0)
		return false;
	const uint32_t slide = base - text_vmaddr;
	const int fd = open(path, O_RDONLY | O_CLOEXEC);
	if (fd < 0)
		return false;
	uint8_t* syms = malloc((size_t)nsyms * 12);
	if (syms != NULL && pread(fd, syms, (size_t)nsyms * 12, (off_t)(slice + symoff)) == (ssize_t)((size_t)nsyms * 12)) {
		uint32_t best = 0, best_strx = 0;
		bool have = false;
		for (uint32_t i = 0; i < nsyms; i++) {
			const uint8_t type = syms[12 * i + 4];
			if ((type & 0xe0) != 0 || (type & 0x0e) != 0x0e)
				continue; // a stab, or not defined in a section
			const uint32_t value = be32(syms + 12 * i + 8) + slide;
			if (value <= address && (!have || value > best)) {
				best = value;
				best_strx = be32(syms + 12 * i);
				have = true;
			}
		}
		if (have && best_strx < strsize) {
			char buf[128];
			const ssize_t got = pread(fd, buf, sizeof(buf) - 1, (off_t)(slice + stroff + best_strx));
			if (got > 0) {
				buf[got] = '\0';
				snprintf(name, cap, "%s", buf[0] == '_' ? buf + 1 : buf);
				*offset = address - best;
				found = true;
			}
		}
	}
	free(syms);
	close(fd);
	return found;
}

// Writes the name of `address` into out: a region the guest registered (a section of a PEF fragment), a Mach-O image and
// its nearest symbol, the image and its offset, or the mapping
static void describe(const struct mapping* maps, int nmaps, uint32_t address, char* out, size_t cap)
{
	pthread_mutex_lock(&g_region_lock);
	for (unsigned int i = 0; i < g_region_count; i++) {
		if (address >= g_regions[i].start && address - g_regions[i].start < g_regions[i].length) {
			snprintf(out, cap, "%s+0x%x", g_regions[i].name, address - g_regions[i].start);
			pthread_mutex_unlock(&g_region_lock);
			return;
		}
	}
	pthread_mutex_unlock(&g_region_lock);
	for (int i = 0; i < nmaps; i++) {
		if (address < maps[i].start || address >= maps[i].end)
			continue;
		if (maps[i].path[0] != '/') {
			snprintf(out, cap, "%s%s", maps[i].path[0] != '\0' ? maps[i].path : "anonymous ", maps[i].perms);
			return;
		}
		// the image's header is at the start of its lowest mapping with a Mach-O header
		for (int j = 0; j < nmaps; j++) {
			if (strcmp(maps[j].path, maps[i].path) != 0 || maps[j].start > address)
				continue;
			uint8_t magic[4];
			if (emu_copy_from_guest(magic, (const void*)maps[j].start, 4) != 0 || be32(magic) != 0xfeedface)
				continue;
			char symbol[128];
			uint32_t offset = 0;
			if (macho_symbol(maps[i].path, (uint32_t)maps[j].start, maps[j].offset, address, symbol, sizeof(symbol), &offset))
				snprintf(out, cap, "%s`%s+0x%x", base_name(maps[i].path), symbol, offset);
			else
				snprintf(out, cap, "%s+0x%x", base_name(maps[i].path), address - (uint32_t)maps[j].start);
			return;
		}
		snprintf(out, cap, "%s (file offset 0x%llx)", base_name(maps[i].path),
			maps[i].offset + (address - maps[i].start));
		return;
	}
	snprintf(out, cap, "not mapped");
}

// ---- the dump ----

struct text {
	char buf[DUMP_BUFFER];
	size_t len;
};

static void put(struct text* t, const char* format, ...) __attribute__((format(printf, 2, 3)));
static void put(struct text* t, const char* format, ...)
{
	if (t->len >= sizeof(t->buf) - 1)
		return;
	va_list ap;
	va_start(ap, format);
	const int n = vsnprintf(t->buf + t->len, sizeof(t->buf) - t->len, format, ap);
	va_end(ap);
	if (n > 0)
		t->len = (size_t)n < sizeof(t->buf) - t->len ? t->len + (size_t)n : sizeof(t->buf) - 1;
}

static void put_address(struct text* t, const struct mapping* maps, int nmaps, const char* label, uint32_t address)
{
	char name[320];
	describe(maps, nmaps, address, name, sizeof(name));
	put(t, "  %-3s 0x%08x  %s\n", label, address, name);
}

static void dump_thread(const struct emu_ppc_trace_thread* thread, const struct emu_ppc_cpu* cpu, const char* where,
	const struct mapping* maps, int nmaps)
{
	struct text* t = malloc(sizeof(*t));
	if (t == NULL)
		return;
	t->len = 0;
	put(t, "mldr: PowerPC thread %u (host thread %d) %s\n", thread->number, thread->tid, where);
	put_address(t, maps, nmaps, "pc", cpu->pc);
	put_address(t, maps, nmaps, "lr", cpu->lr);
	put(t, "  ctr 0x%08x  cr 0x%08x  xer 0x%08x  fpscr 0x%08x\n", cpu->ctr, cpu->cr, cpu->xer, cpu->fpscr);
	for (int i = 0; i < 32; i += 4)
		put(t, "  r%-2d %08x  r%-2d %08x  r%-2d %08x  r%-2d %08x\n", i, cpu->gpr[i], i + 1, cpu->gpr[i + 1], i + 2,
			cpu->gpr[i + 2], i + 3, cpu->gpr[i + 3]);
	// the back chain: each frame's first word is the caller's r1, and the caller's frame holds this function's LR at 8
	uint32_t frame = cpu->gpr[1];
	for (int depth = 0; depth < BACK_CHAIN_DEPTH && frame != 0 && (frame & 3) == 0; depth++) {
		uint32_t back;
		if (emu_copy_from_guest(&back, (const void*)(uintptr_t)frame, sizeof(back)) != 0)
			break;
		const uint32_t caller = __builtin_bswap32(back);
		if (caller <= frame)
			break;
		uint32_t saved;
		if (emu_copy_from_guest(&saved, (const void*)(uintptr_t)(caller + 8), sizeof(saved)) != 0)
			break;
		if (saved == 0)
			break; // the outermost frame
		char label[16];
		snprintf(label, sizeof(label), "#%d", depth);
		put_address(t, maps, nmaps, label, __builtin_bswap32(saved));
		frame = caller;
	}
	// each value that could be an address (at least 0x1000) with what it points at, registers sharing a value on one line;
	// after the back chain, so that a full buffer cuts these lines and not the frames
	for (int i = 0; i < 32; i++) {
		const uint32_t value = cpu->gpr[i];
		bool seen = false;
		for (int j = 0; j < i; j++)
			seen = seen || cpu->gpr[j] == value;
		if (value < 0x1000 || seen)
			continue;
		char names[192]; // at most "r0, r1, ... r31" and a NUL, 149 bytes
		size_t used = 0;
		for (int j = i; j < 32 && used < sizeof(names); j++)
			if (cpu->gpr[j] == value)
				used += (size_t)snprintf(names + used, sizeof(names) - used, used == 0 ? "r%d" : ", r%d", j);
		put_address(t, maps, nmaps, names, value);
	}
	write_all(t->buf, t->len);
	free(t);
}

static pthread_mutex_t g_thread_lock = PTHREAD_MUTEX_INITIALIZER;
static struct emu_ppc_trace_thread* g_threads;
static unsigned int g_thread_count;
static int g_event_fd = -1;
static void (*g_interrupt)(void);
static __thread struct emu_ppc_trace_thread* t_thread;

void emu_ppc_trace_thread_register(struct emu_ppc_trace_thread* thread)
{
	if (!emu_ppc_trace_pcdump_enabled())
		return;
	thread->snapshot = malloc(sizeof(*thread->snapshot));
	if (thread->snapshot == NULL)
		return;
	thread->tid = (int)syscall(SYS_gettid);
	pthread_mutex_lock(&g_thread_lock);
	thread->number = ++g_thread_count;
	thread->next = NULL;
	// at the end, so that the dump lists the threads in the order they started
	struct emu_ppc_trace_thread** tail = &g_threads;
	while (*tail != NULL)
		tail = &(*tail)->next;
	*tail = thread;
	pthread_mutex_unlock(&g_thread_lock);
	t_thread = thread;
}

void emu_ppc_trace_thread_unregister(struct emu_ppc_trace_thread* thread)
{
	if (thread->tid == 0)
		return;
	pthread_mutex_lock(&g_thread_lock);
	for (struct emu_ppc_trace_thread** p = &g_threads; *p != NULL; p = &(*p)->next) {
		if (*p == thread) {
			*p = thread->next;
			break;
		}
	}
	pthread_mutex_unlock(&g_thread_lock);
	thread->tid = 0;
	free(thread->snapshot);
	thread->snapshot = NULL;
	if (t_thread == thread)
		t_thread = NULL;
}

void emu_ppc_trace_safe_point(struct emu_ppc_trace_thread* thread, const struct emu_ppc_cpu* cpu)
{
	if (thread->tid == 0 || !__atomic_load_n(&thread->dump_request, __ATOMIC_ACQUIRE))
		return;
	// claim the request: a dump that gave up has taken it back
	if (__atomic_exchange_n(&thread->dump_request, 0, __ATOMIC_ACQ_REL) == 0)
		return;
	*thread->snapshot = *cpu;
	__atomic_store_n(&thread->dump_done, 1, __ATOMIC_RELEASE);
}

void emu_ppc_trace_host_set_slow(struct emu_ppc_trace_thread* thread, const struct emu_ppc_trace_host* now,
	struct emu_ppc_trace_host* previous)
{
	if (previous != NULL)
		*previous = thread->host;
	// a sequence lock: the dump reads the state while the generation is even and unchanged
	__atomic_add_fetch(&thread->generation, 1, __ATOMIC_SEQ_CST);
	thread->host = *now;
	__atomic_add_fetch(&thread->generation, 1, __ATOMIC_SEQ_CST);
}

static long now_ms(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (long)(ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
}

static void describe_host(const struct emu_ppc_trace_host* host, char* out, size_t cap)
{
	if (host->kind == EMU_PPC_HOST_SYSCALL) {
		snprintf(out, cap, "is in mldr, in system call 0x%x", host->arg);
		return;
	}
	struct emu_dlsym32_slot_info info;
	if (emu_dlsym32_slot_info(host->arg, &info) && info.name != NULL && info.name[0] != '\0')
		snprintf(out, cap, "is in the host library function %s", info.name);
	else
		snprintf(out, cap, "is in a host library function (stub %u)", host->arg);
}

// The registers of a thread that is in mldr's code, if it still is after they are read
static bool read_host_state(struct emu_ppc_trace_thread* thread, struct emu_ppc_cpu* cpu, struct emu_ppc_trace_host* host)
{
	for (int attempt = 0; attempt < 100; attempt++) {
		const uint32_t before = __atomic_load_n(&thread->generation, __ATOMIC_SEQ_CST);
		if (before & 1)
			continue;
		*host = thread->host;
		if (host->kind == EMU_PPC_HOST_NONE)
			return false;
		*cpu = *host->cpu;
		if (__atomic_load_n(&thread->generation, __ATOMIC_SEQ_CST) == before)
			return true;
	}
	return false;
}

// Gets the registers of `thread`, which cannot end while this runs (the thread list is locked)
static void dump_one(struct emu_ppc_trace_thread* thread, const struct mapping* maps, int nmaps)
{
	struct emu_ppc_cpu* cpu = malloc(sizeof(*cpu));
	if (cpu == NULL)
		return;
	struct emu_ppc_trace_host host;
	char where[160];
	if (read_host_state(thread, cpu, &host)) {
		describe_host(&host, where, sizeof(where));
		dump_thread(thread, cpu, where, maps, nmaps);
		free(cpu);
		return;
	}
	// guest code: at its next safe point
	__atomic_store_n(&thread->dump_done, 0, __ATOMIC_RELEASE);
	__atomic_store_n(&thread->dump_request, 1, __ATOMIC_RELEASE);
	syscall(SYS_tgkill, (int)getpid(), thread->tid, (int)SIGRTMAX);
	const long deadline = now_ms() + SAFE_POINT_WAIT_MS;
	bool done = false;
	while (!(done = __atomic_load_n(&thread->dump_done, __ATOMIC_ACQUIRE)) && now_ms() < deadline) {
		if (read_host_state(thread, cpu, &host))
			break; // it went into mldr's code meanwhile
		usleep(1000);
	}
	if (!done) {
		// take the request back; a safe point that already claimed it is about to finish
		if (__atomic_exchange_n(&thread->dump_request, 0, __ATOMIC_ACQ_REL) == 0) {
			for (int i = 0; i < 100 && !(done = __atomic_load_n(&thread->dump_done, __ATOMIC_ACQUIRE)); i++)
				usleep(1000);
		}
	}
	if (done) {
		*cpu = *thread->snapshot;
		dump_thread(thread, cpu, "runs guest code", maps, nmaps);
	} else if (read_host_state(thread, cpu, &host)) {
		describe_host(&host, where, sizeof(where));
		dump_thread(thread, cpu, where, maps, nmaps);
	} else {
		emu_ppc_trace_log("mldr: PowerPC thread %u (host thread %d) did not reach a safe point in %d ms "
			"(blocked outside guest code)", thread->number, thread->tid, SAFE_POINT_WAIT_MS);
	}
	free(cpu);
}

void emu_ppc_trace_dump_self(const struct emu_ppc_cpu* cpu, const char* reason)
{
	if (t_thread == NULL)
		return;
	struct mapping* maps = NULL;
	const int nmaps = read_mappings(&maps);
	dump_thread(t_thread, cpu, reason, maps, nmaps);
	// inside a signal handler (the handler of a fault re-raises it, for one): the code the handlers interrupted, which is where it happened
	struct emu_ppc_cpu* interrupted = malloc(8 * sizeof(*interrupted));
	unsigned int count = 0;
	if (interrupted != NULL) {
		emu_ppc_signals_interrupted(interrupted, 8, &count);
		for (unsigned int i = count; i > 0; i--)
			dump_thread(t_thread, &interrupted[i - 1], "was interrupted here by the signal handler above", maps, nmaps);
		free(interrupted);
	}
	free(maps);
}

static void dump_all(void)
{
	struct mapping* maps = NULL;
	const int nmaps = read_mappings(&maps);
	emu_ppc_trace_log("mldr: PowerPC program counter dump (pid %d)", (int)getpid());
	pthread_mutex_lock(&g_thread_lock);
	for (struct emu_ppc_trace_thread* t = g_threads; t != NULL; t = t->next)
		dump_one(t, maps, nmaps);
	pthread_mutex_unlock(&g_thread_lock);
	free(maps);
}

static void* dump_thread_main(void* unused)
{
	(void)unused;
	sigset_t set;
	sigfillset(&set);
	sigdelset(&set, SIGRTMAX);
	pthread_sigmask(SIG_SETMASK, &set, NULL);
	for (;;) {
		struct pollfd pfd = { .fd = g_event_fd, .events = POLLIN };
		const int rc = poll(&pfd, 1, g_dump_interval != 0 ? (int)(g_dump_interval * 1000U) : -1);
		if (rc > 0) {
			uint64_t count;
			if (read(g_event_fd, &count, sizeof(count)) < 0 && errno != EINTR && errno != EAGAIN)
				return NULL;
		} else if (rc < 0 && errno != EINTR) {
			return NULL;
		}
		if (rc != 0 || g_dump_interval != 0)
			dump_all();
	}
}

// The handler of the dump signal. From outside the process (kill) it wakes the dump thread; from the dump thread (tgkill,
// sent to each guest thread) it asks the thread's backend for a safe point. Only async-signal-safe calls.
static void dump_signal_handler(int sig, siginfo_t* info, void* context)
{
	(void)sig;
	(void)context;
	const int saved_errno = errno;
	if (info->si_code == SI_TKILL && info->si_pid == (pid_t)getpid()) {
		if (t_thread != NULL && __atomic_load_n(&t_thread->dump_request, __ATOMIC_ACQUIRE) && g_interrupt != NULL)
			g_interrupt();
	} else {
		const uint64_t one = 1;
		if (write(g_event_fd, &one, sizeof(one)) < 0) {
			// the counter is full: the dump thread is already awake
		}
	}
	errno = saved_errno;
}

void emu_ppc_trace_init(void (*interrupt)(void))
{
	if (!emu_ppc_trace_pcdump_enabled())
		return;
	g_interrupt = interrupt;
	g_event_fd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
	if (g_event_fd < 0) {
		fprintf(stderr, "mldr: DARLING_PPC_TRACE=pcdump: cannot make the dump thread's event: %s\n", strerror(errno));
		return;
	}
	struct sigaction action;
	memset(&action, 0, sizeof(action));
	action.sa_sigaction = dump_signal_handler;
	action.sa_flags = SA_SIGINFO | SA_RESTART | SA_ONSTACK;
	sigemptyset(&action.sa_mask);
	sigaction(SIGRTMAX, &action, NULL);
	pthread_t thread;
	if (pthread_create(&thread, NULL, dump_thread_main, NULL) != 0) {
		fprintf(stderr, "mldr: DARLING_PPC_TRACE=pcdump: cannot start the dump thread\n");
		return;
	}
	pthread_detach(thread);
}

// ---- the calls ----

static __thread unsigned int t_depth;

static unsigned int indent_of(void)
{
	return t_depth < 8 ? t_depth : 8;
}

void emu_ppc_trace_host_call_begin(const struct emu_ppc_cpu* cpu, uint32_t slot)
{
	struct emu_dlsym32_slot_info info;
	const char* name = emu_dlsym32_slot_info(slot, &info) && info.name != NULL ? info.name : "?";
	emu_ppc_trace_log("[%d] %*shost %s(0x%x, 0x%x, 0x%x, 0x%x, 0x%x, 0x%x, 0x%x, 0x%x) lr=0x%08x", (int)syscall(SYS_gettid),
		(int)(2 * indent_of()), "", name, cpu->gpr[3], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7], cpu->gpr[8],
		cpu->gpr[9], cpu->gpr[10], cpu->lr);
	t_depth++;
}

void emu_ppc_trace_host_call_end(const struct emu_ppc_cpu* cpu, uint32_t slot)
{
	struct emu_dlsym32_slot_info info;
	const char* name = emu_dlsym32_slot_info(slot, &info) && info.name != NULL ? info.name : "?";
	if (t_depth > 0)
		t_depth--;
	union { uint64_t bits; double d; } f1 = { .bits = cpu->fpr[1] };
	emu_ppc_trace_log("[%d] %*shost %s = 0x%x (r4 0x%x, f1 %g)", (int)syscall(SYS_gettid), (int)(2 * indent_of()), "", name,
		cpu->gpr[3], cpu->gpr[4], f1.d);
}

void emu_ppc_trace_syscall_begin(const struct emu_ppc_cpu* cpu)
{
	emu_ppc_trace_log("[%d] %*ssyscall %d(0x%x, 0x%x, 0x%x, 0x%x, 0x%x, 0x%x) pc=0x%08x", (int)syscall(SYS_gettid),
		(int)(2 * indent_of()), "", (int)cpu->gpr[0], cpu->gpr[3], cpu->gpr[4], cpu->gpr[5], cpu->gpr[6], cpu->gpr[7],
		cpu->gpr[8], cpu->pc - 4);
}

void emu_ppc_trace_syscall_end(uint32_t number, uint32_t r3)
{
	emu_ppc_trace_log("[%d] %*ssyscall %d = 0x%x", (int)syscall(SYS_gettid), (int)(2 * indent_of()), "", (int)number, r3);
}
