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

extern void *libsystem_thread_self_stack_top(void) __attribute__((visibility("hidden")));

// Frame-pointer walk: each frame is {previous fp, return address}. It stays between the current frame and the thread's stack top and
// stops at a null, misaligned or non-ascending fp, so a frame chain that ends in garbage cannot read past the stack; the first
// entry is the caller of backtrace. A thread whose stack top is unknown gets that first entry only: no window is guessed.
int backtrace(void **buf, int size)
{
	u64 *fp = __builtin_frame_address(0);
	u64 top = (u64)libsystem_thread_self_stack_top();
	int n = 0;
	if (!top) {
		if (size > 0 && fp[1]) buf[n++] = (void *)fp[1];
		return n;
	}
	while (n < size && fp && !((u64)fp & 15) && (u64)fp + 16 <= top) {
		u64 *next = (u64 *)fp[0];
		if (!fp[1]) break;
		buf[n++] = (void *)fp[1];
		if (next <= fp || (u64)next >= top) break;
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
	int n = snprintf(b, sizeof b - 1, "%s: namespace %u code 0x%lx%s%s", what, ns, code, msg ? ": " : "", msg ? msg : "");
	if (n < 0) n = 0;
	if (n > (int)sizeof b - 2) n = sizeof b - 2; // a long reason is cut, never its newline
	b[n++] = '\n';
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

// ---- Mach-O section and segment lookup (a header the caller got from dyld; layouts from <mach-o/loader.h>'s documented fields)
typedef struct { u32 magic, cputype, cpusubtype, filetype, ncmds, sizeofcmds, flags, reserved; } macho_header;
typedef struct { u32 cmd, cmdsize; char segname[16]; u64 vmaddr, vmsize, fileoff, filesize; u32 maxprot, initprot, nsects, flags; } macho_segment;
typedef struct { char sectname[16], segname[16]; u64 addr, size; u32 offset, align, reloff, nreloc, flags, reserved1, reserved2, reserved3; } macho_section;
enum { MACHO_MAGIC_64 = 0xfeedfacf, MACHO_LC_SEGMENT_64 = 0x19 };

static int name_eq(const char *a, const char *b)
{
	for (int i = 0; i < 16; i++) {
		if (a[i] != b[i]) return 0;
		if (!a[i]) return 1;
	}
	return 1;
}

static const macho_segment *next_segment(const macho_header *mh, const macho_segment *prev)
{
	const char *p = prev ? (const char *)prev + prev->cmdsize : (const char *)(mh + 1);
	const char *end = (const char *)(mh + 1) + mh->sizeofcmds;
	if (mh->magic != MACHO_MAGIC_64) return 0;
	for (; p + 8 <= end; p += ((const macho_segment *)p)->cmdsize) {
		if (((const macho_segment *)p)->cmdsize < 8) return 0;
		if (((const macho_segment *)p)->cmd == MACHO_LC_SEGMENT_64) return (const macho_segment *)p;
	}
	return 0;
}

static const macho_segment *find_segment(const macho_header *mh, const char *seg)
{
	for (const macho_segment *s = next_segment(mh, 0); s; s = next_segment(mh, s))
		if (name_eq(s->segname, seg)) return s;
	return 0;
}

// The load slide is where the header sits minus where __TEXT was linked.
static long slide_of(const macho_header *mh)
{
	const macho_segment *t = find_segment(mh, "__TEXT");
	return t ? (long)((u64)mh - t->vmaddr) : 0;
}

static const macho_section *find_section(const macho_header *mh, const char *seg, const char *sect)
{
	const macho_segment *s = find_segment(mh, seg);
	if (!s) return 0;
	const macho_section *sec = (const macho_section *)(s + 1);
	for (u32 i = 0; i < s->nsects; i++)
		if (name_eq(sec[i].sectname, sect) && name_eq(sec[i].segname, seg)) return &sec[i];
	return 0;
}

unsigned char *getsectiondata(const void *mh, const char *seg, const char *sect, unsigned long *size)
{
	const macho_section *s = find_section(mh, seg, sect);
	if (!s) return 0;
	if (size) *size = s->size;
	return (unsigned char *)(s->addr + (u64)slide_of(mh));
}

unsigned char *getsegmentdata(const void *mh, const char *seg, unsigned long *size)
{
	const macho_segment *s = find_segment(mh, seg);
	if (!s) return 0;
	if (size) *size = s->vmsize;
	if (!s->filesize) return 0; // __PAGEZERO: the size is reported, there is no data
	return (unsigned char *)(s->vmaddr + (u64)slide_of(mh));
}

// the unslid address, as the linker recorded it
unsigned char *getsectdatafromheader_64(const void *mh, const char *seg, const char *sect, u64 *size)
{
	const macho_section *s = find_section(mh, seg, sect);
	if (!s) { if (size) *size = 0; return 0; } // the host zeroes it here and leaves the other two alone
	if (size) *size = s->size;
	return (unsigned char *)s->addr;
}
