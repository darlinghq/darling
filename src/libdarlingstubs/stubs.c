/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Darling Developers */

#define _GNU_SOURCE
#include <darling-stubs.h>
#include <errno.h>
#include <fcntl.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifdef __APPLE__
#define PROGRAM_NAME() getprogname()
#else
#define PROGRAM_NAME() program_invocation_short_name
#endif

/* No constructors, locks, malloc or stdio: a stub can be hit from any thread, before main and after fork.
 * Accepted limits: a first hit inside a signal or atexit handler may miss the exit dump, and the records of a
 * dlclose'd C-only dylib stay in the exit list. Races that cost one line or one duplicate row, no spinning: a line is
 * dropped while another thread has the log OPENING (a fork then leaves the child off), and two threads claiming
 * ObjC slots for one key at once leave a duplicate row. A stderr pipe without a reader raises SIGPIPE, as it does for
 * any other program that writes to stderr. */

#define LINE_MAX_BYTES 512
#define LOG_CAP (256 * 1024)
#define LOG_RESERVE (8 * 1024) /* kept free for the exit counts */
#define OBJC_SLOTS 1024
#define OBJC_PROBES 16

enum { MODE_UNKNOWN, MODE_OFF, MODE_FIRST_CALLS, MODE_LOG };
enum { LOG_CLOSED, LOG_OPENING, LOG_OPEN, LOG_DEAD };

static _Atomic int g_mode, g_log_state, g_log_fd, g_exit_registered;
static _Atomic(darling_stub_t *) g_stubs;

typedef struct {
	_Atomic uint32_t state; /* 0 free, 1 being filled, 2 ready */
	const char *class_name, *selector;
	int is_meta;
	_Atomic uint64_t calls;
} objc_slot_t;
static objc_slot_t g_objc[OBJC_SLOTS];
static _Atomic uint64_t g_objc_overflow;

typedef struct { char b[LINE_MAX_BYTES]; size_t n; } line_t;

static void put_s(line_t *l, const char *s, size_t max)
{
	while (*s && max-- && l->n < LINE_MAX_BYTES - 1)
		l->b[l->n++] = *s++;
}

static void put_u(line_t *l, uint64_t v, unsigned base)
{
	char t[20];
	int i = 0;

	do { t[i++] = "0123456789abcdef"[v % base]; v /= base; } while (v);
	while (i && l->n < LINE_MAX_BYTES - 1)
		l->b[l->n++] = t[--i];
}

static void put_hex(line_t *l, uint64_t v) { put_s(l, "0x", 2); put_u(l, v, 16); }

static void begin(line_t *l, const char *kind)
{
	l->n = 0;
	put_s(l, "pid=", 4);
	put_u(l, (uint64_t)getpid(), 10);
	put_s(l, " ", 1);
	put_s(l, kind, 16);
}

static void open_log(void)
{
	line_t p = { .n = 0 };
	const char *name = PROGRAM_NAME();
	int fd = -1;

	put_s(&p, DARLING_STUBS_LOG_DIR, 256);
	for (size_t i = 0; name && name[i] && i < 64 && p.n < LINE_MAX_BYTES - 5; i++) {
		char c = name[i];
		int ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || (c == '.' && i);
		p.b[p.n++] = ok ? c : '_';
	}
	put_s(&p, ".log", 4);
	p.b[p.n] = '\0';
	fd = open(p.b, O_WRONLY | O_APPEND | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0644);
	if (fd < 0) {
		line_t e = { .n = 0 };
		put_s(&e, "darling-stubs: cannot open ", 27);
		put_s(&e, p.b, 300);
		put_s(&e, ", stub logging is off\n", 22);
		(void)!write(2, e.b, e.n);
		atomic_store(&g_log_state, LOG_DEAD);
		return;
	}
	atomic_store(&g_log_fd, fd);
	atomic_store_explicit(&g_log_state, LOG_OPEN, memory_order_release);
}

/* One write(2) per line: appends from several processes interleave whole lines. `final` lines may use the reserve. */
static void emit(line_t *l, int final)
{
	int state = atomic_load_explicit(&g_log_state, memory_order_acquire);
	int closed = LOG_CLOSED;
	struct stat sb;

	if (state == LOG_CLOSED && atomic_compare_exchange_strong(&g_log_state, &closed, LOG_OPENING)) {
		open_log();
		state = atomic_load_explicit(&g_log_state, memory_order_acquire);
	}
	l->b[l->n++] = '\n';
	if (state != LOG_OPEN || fstat(atomic_load(&g_log_fd), &sb) != 0)
		return;
	uint64_t limit = final ? LOG_CAP : LOG_CAP - LOG_RESERVE;
	if ((uint64_t)sb.st_size + l->n > limit) {
		/* Only the writer that crosses the line says so, and its note fills the file to the line, so later processes stay silent. */
		if (!final && (uint64_t)sb.st_size < limit) {
			line_t c;
			begin(&c, "cap");
			put_s(&c, " reached, further events are dropped", 40);
			while (c.n < LINE_MAX_BYTES - 2 && (uint64_t)sb.st_size + c.n + 1 < limit)
				c.b[c.n++] = ' ';
			c.b[c.n++] = '\n';
			if ((uint64_t)sb.st_size + c.n <= LOG_CAP)
				(void)!write(atomic_load(&g_log_fd), c.b, c.n);
		}
		return;
	}
	(void)!write(atomic_load(&g_log_fd), l->b, l->n);
}

static void dump_at_exit(void)
{
	line_t l;

	for (darling_stub_t *s = atomic_load(&g_stubs); s; s = s->next) {
		uint64_t n = atomic_load_explicit(&s->calls, memory_order_relaxed);
		if (n <= 3)
			continue;
		begin(&l, "exit");
		put_s(&l, " label=", 7); put_s(&l, s->label, 160);
		put_s(&l, " calls=", 7); put_u(&l, n, 10);
		put_s(&l, " (includes the counts of a fork parent)", 40);
		emit(&l, 1);
	}
	for (size_t i = 0; i < OBJC_SLOTS; i++) {
		objc_slot_t *s = &g_objc[i];
		uint64_t n = atomic_load_explicit(&s->calls, memory_order_relaxed);
		if (atomic_load_explicit(&s->state, memory_order_acquire) != 2 || n <= 3)
			continue;
		begin(&l, "exit");
		put_s(&l, s->is_meta ? " objc class+=" : " objc class=", 13); put_s(&l, s->class_name, 80);
		put_s(&l, " sel=", 5); put_s(&l, s->selector, 80);
		put_s(&l, " calls=", 7); put_u(&l, n, 10);
		emit(&l, 1);
	}
	if (atomic_load(&g_objc_overflow)) {
		begin(&l, "exit");
		put_s(&l, " objc table full, uncounted=", 28); put_u(&l, atomic_load(&g_objc_overflow), 10);
		emit(&l, 1);
	}
}

/* The switch is read once: DARLING_STUBS=0 is silent, DARLING_STUBS=1 or else the conf file turns the log on. */
static int mode(void)
{
	int m = atomic_load_explicit(&g_mode, memory_order_relaxed);
	int registered = 0;

	if (m == MODE_UNKNOWN) {
		const char *e = getenv("DARLING_STUBS");
		if (e && (e[0] == '0' || e[0] == '1') && !e[1])
			m = e[0] == '1' ? MODE_LOG : MODE_OFF;
		else
			m = access(DARLING_STUBS_CONF, F_OK) == 0 ? MODE_LOG : MODE_FIRST_CALLS;
		atomic_store_explicit(&g_mode, m, memory_order_relaxed);
	}
	if (m == MODE_LOG && atomic_compare_exchange_strong(&g_exit_registered, &registered, 1))
		atexit(dump_at_exit);
	return m;
}

/* A zero result can pass for success, so the first call of each stub says on stderr that nothing was done. */
static void put_notice(line_t *l)
{
	put_s(l, " is a placeholder, returning 0\n", 31);
	(void)!write(2, l->b, l->n);
}

/* The first 3 calls and every power of ten from 10 on. */
static int loggable(uint64_t n)
{
	if (n <= 3)
		return 1;
	while (n % 10 == 0)
		n /= 10;
	return n == 1;
}

static void hit(darling_stub_t *stub, const void *caller, const long *gpr, const double *fpr)
{
	int m = mode();
	line_t l;

	if (m == MODE_OFF)
		return;
	uint64_t n = atomic_fetch_add_explicit(&stub->calls, 1, memory_order_relaxed) + 1;
	if (n == 1) {
		l.n = 0;
		put_s(&l, "darling-stubs: ", 15); put_s(&l, stub->label, 300);
		put_notice(&l);
	}
	if (m != MODE_LOG)
		return;
	if (n == 1) {
		darling_stub_t *head = atomic_load(&g_stubs);
		do { stub->next = head; } while (!atomic_compare_exchange_weak(&g_stubs, &head, stub));
	}
	if (!loggable(n))
		return;
	begin(&l, "call");
	put_s(&l, " label=", 7); put_s(&l, stub->label, 160);
	put_s(&l, " n=", 3); put_u(&l, n, 10);
	put_s(&l, " from=", 6); put_hex(&l, (uintptr_t)caller);
	put_s(&l, " spec=", 6); put_s(&l, stub->argspec, 48);
	for (int i = 0; i < DARLING_STUBS_GPRS; i++) {
		put_s(&l, " a", 2); put_u(&l, (uint64_t)i, 10); put_s(&l, "=", 1); put_hex(&l, (uint64_t)gpr[i]);
	}
	for (int i = 0; i < 8; i++) {
		uint64_t bits;
		memcpy(&bits, &fpr[i], sizeof(bits));
		if (bits) {
			put_s(&l, " d", 2); put_u(&l, (uint64_t)i, 10); put_s(&l, "=", 1); put_hex(&l, bits);
		}
	}
	emit(&l, 0);
}

static void objc_hit(const char *class_name, const char *selector, const void *receiver, int is_meta)
{
	int m = mode();

	if (m == MODE_OFF)
		return;
	uint64_t x = (uintptr_t)class_name * 0x9E3779B97F4A7C15ull ^ (uintptr_t)selector * 0xC2B2AE3D27D4EB4Full ^ (uint64_t)is_meta << 20;
	size_t h = (size_t)(x >> 54);
	objc_slot_t *slot = NULL;
	line_t l;

	for (size_t i = 0; i < OBJC_PROBES && !slot; i++) {
		objc_slot_t *s = &g_objc[(h + i) % OBJC_SLOTS];
		uint32_t state = 0;
		if (atomic_compare_exchange_strong(&s->state, &state, 1)) {
			s->class_name = class_name;
			s->selector = selector;
			s->is_meta = is_meta;
			atomic_store_explicit(&s->state, 2, memory_order_release);
			slot = s;
		} else if (state == 2 && s->class_name == class_name && s->selector == selector && s->is_meta == is_meta) {
			slot = s;
		}
	}
	uint64_t n = slot ? atomic_fetch_add_explicit(&slot->calls, 1, memory_order_relaxed) + 1
	                  : atomic_fetch_add_explicit(&g_objc_overflow, 1, memory_order_relaxed) + 1;
	if (slot && n == 1) {
		l.n = 0;
		put_s(&l, is_meta ? "darling-stubs: +[" : "darling-stubs: -[", 17); put_s(&l, class_name, 160);
		put_s(&l, " ", 1); put_s(&l, selector, 160); put_s(&l, "]", 1);
		put_notice(&l);
	}
	if (!slot && n == 1) {
		static const char full[] = "darling-stubs: too many different placeholder messages, the next ones are not named\n";
		(void)!write(2, full, sizeof(full) - 1);
	}
	if (m != MODE_LOG || (slot ? !loggable(n) : n > 4))
		return;
	begin(&l, slot ? "call" : "objc-full");
	put_s(&l, is_meta ? " objc +[" : " objc -[", 8); put_s(&l, class_name, 80);
	put_s(&l, " ", 1); put_s(&l, selector, 80); put_s(&l, "]", 1);
	put_s(&l, " n=", 3); put_u(&l, n, 10);
	put_s(&l, " self=", 6); put_hex(&l, (uintptr_t)receiver);
	emit(&l, 0);
}

/* A caller may read errno after a placeholder, so the lookup of the switch and the writes must not change it. */
void darling_stub_hit(darling_stub_t *stub, const void *caller, const long *gpr, const double *fpr)
{
	int saved = errno;
	hit(stub, caller, gpr, fpr);
	errno = saved;
}

void darling_stub_objc_hit(const char *class_name, const char *selector, const void *receiver, int is_meta)
{
	int saved = errno;
	objc_hit(class_name, selector, receiver, is_meta);
	errno = saved;
}
