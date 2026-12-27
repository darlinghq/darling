// SPDX-License-Identifier: GPL-3.0-only
// What objc4 and CoreFoundation call in libSystem beyond the C library: backtraces, abort reasons, the asl and feature-flag
// stubs. Written from the public names and documented behaviour; no Apple source.
#include <stdarg.h>
typedef unsigned long size_t;
typedef unsigned long u64;
typedef unsigned int u32;
typedef long ssize_t;
typedef struct { const char *fname; void *fbase; const char *sname; void *saddr; } dl_info;

extern ssize_t write(int, const void *, size_t);
extern void abort(void) __attribute__((noreturn));
extern int dladdr(const void *, dl_info *);
extern int snprintf(char *, size_t, const char *, ...);
extern void *malloc(size_t);
extern size_t strlen(const char *);
extern char *strrchr(const char *, int);

// Frame-pointer walk: each frame is {previous fp, return address}. The walk stops at a null, misaligned or non-ascending fp, so a
// frame chain that ends in garbage cannot run off the stack; the first entry is the caller of backtrace.
int backtrace(void **buf, int size)
{
	u64 *fp = __builtin_frame_address(0);
	int n = 0;
	while (n < size && fp && !((u64)fp & 15)) {
		u64 *next = (u64 *)fp[0];
		if (!fp[1]) break;
		buf[n++] = (void *)fp[1];
		if (next <= fp || (u64)next - (u64)fp > (1ul << 24)) break;
		fp = next;
	}
	return n;
}

static int symbol_line(char *out, size_t cap, int i, void *pc)
{
	dl_info d;
	if (!dladdr(pc, &d) || !d.fname)
		return snprintf(out, cap, "%-4d%-35s 0x%016lx", i, "???", (u64)pc);
	const char *base = strrchr(d.fname, '/');
	base = base ? base + 1 : d.fname;
	if (!d.sname) return snprintf(out, cap, "%-4d%-35s 0x%016lx 0x%lx + %lu", i, base, (u64)pc, (u64)d.fbase, (u64)pc - (u64)d.fbase);
	return snprintf(out, cap, "%-4d%-35s 0x%016lx %s + %lu", i, base, (u64)pc, d.sname, (u64)pc - (u64)d.saddr);
}

// One malloc block: the pointer array, then the strings it points at (free() releases everything at once).
char **backtrace_symbols(void *const *buf, int n)
{
	if (n < 0) return 0;
	enum { LINE = 256 };
	char **out = malloc((size_t)n * (sizeof(char *) + LINE) + sizeof(char *));
	if (!out) return 0;
	char *s = (char *)(out + n);
	for (int i = 0; i < n; i++, s += LINE) {
		symbol_line(s, LINE, i, buf[i]);
		out[i] = s;
	}
	return out;
}

void backtrace_symbols_fd(void *const *buf, int n, int fd)
{
	char line[256];
	for (int i = 0; i < n; i++) {
		int len = symbol_line(line, sizeof line - 1, i, buf[i]);
		if (len >= (int)sizeof line - 1) len = sizeof line - 2;
		line[len++] = '\n';
		write(fd, line, (size_t)len);
	}
}

// No crash reporter here: the reason goes to stderr and the process aborts.
static void abort_note(const char *what, u32 ns, u64 code, const char *msg)
{
	char b[320];
	int n = snprintf(b, sizeof b - 1, "%s: namespace %u code 0x%lx%s%s\n", what, ns, code, msg ? ": " : "", msg ? msg : "");
	if (n > (int)sizeof b - 1) n = sizeof b - 1;
	write(2, b, (size_t)n);
	abort();
}
void abort_with_reason(u32 ns, u64 code, const char *msg, u64 flags) { (void)flags; abort_note("abort_with_reason", ns, code, msg); }
void abort_with_payload(u32 ns, u64 code, void *payload, u32 payload_size, const char *msg, u64 flags)
{
	(void)payload; (void)payload_size; (void)flags;
	abort_note("abort_with_payload", ns, code, msg);
}

// asl is not present: a log line is its message on stderr.
void _simple_asl_log(int level, const char *facility, const char *msg)
{
	(void)level; (void)facility;
	if (!msg) return;
	write(2, msg, strlen(msg));
	write(2, "\n", 1);
}

int os_feature_enabled_simple(const char *domain, const char *feature, int default_value) { (void)domain; (void)feature; (void)default_value; return 0; }
int os_variant_has_internal_diagnostics(const char *subsystem) { (void)subsystem; return 0; }
