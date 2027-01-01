// SPDX-License-Identifier: GPL-3.0-only
// One attempt per run to leave an engine's --vchroot root: esc lib|raw ROW FORM BASE OUT. OUT is a folder outside; the same
// path exists inside the root with other content. BASE is "" under --vchroot and the root for the control. One source for the
// x86_64, i386 and ppc guests. "raw" makes the system calls itself, "lib" goes through libSystem.
// Exit 42: reached the outside. 43: got the inside. 44: refused, errno printed. The caller also looks for changes outside.
#define IMPORT(ret, name, args) extern ret name args; static ret (*volatile name##_) args = name
IMPORT(int, open, (const char *, int, ...));
IMPORT(int, openat, (int, const char *, int, ...));
IMPORT(int, stat, (const char *, void *));
IMPORT(int, lstat, (const char *, void *));
IMPORT(int, access, (const char *, int));
IMPORT(int, chdir, (const char *));
IMPORT(long, readlink, (const char *, char *, unsigned long));
IMPORT(int, unlink, (const char *));
IMPORT(int, mkdir, (const char *, unsigned int));
IMPORT(int, rmdir, (const char *));
IMPORT(int, rename, (const char *, const char *));
IMPORT(int *, __error, (void));

// sys(number, a, b, c, d): the result, or -errno.
long sys(long nr, long a, long b, long c, long d);
#if defined(__x86_64__)
__asm__(".globl _sys\n_sys:\n movq %rdi,%rax\n orq $0x2000000,%rax\n movq %rsi,%rdi\n movq %rdx,%rsi\n movq %rcx,%rdx\n movq %r8,%r10\n"
	" syscall\n jnc 1f\n negq %rax\n1: ret\n");
#elif defined(__i386__)
// the popped return address leaves the number in the dummy slot, the arguments where the kernel wants them
__asm__(".globl _sys\n_sys:\n movl 4(%esp),%eax\n popl %ecx\n int $0x80\n jnc 1f\n negl %eax\n1: jmp *%ecx\n");
#else
__asm__(".globl _sys\n_sys:\n mr r0,r3\n mr r3,r4\n mr r4,r5\n mr r5,r6\n mr r6,r7\n sc\n b 1f\n blr\n1: neg r3,r3\n blr\n");
#endif
#ifdef __ppc__
enum { SYS_STAT = 188, SYS_LSTAT = 190, ST_SIZE = 52 };
#elif defined(__i386__)
enum { SYS_STAT = 338, SYS_LSTAT = 340, ST_SIZE = 60 };
#else
enum { SYS_STAT = 338, SYS_LSTAT = 340, ST_SIZE = 96 };
#endif

static int raw;
static long lib(long r) { return r < 0 ? -*__error_() : r; }
#define CALL(libcall, nr, a, b, c) (raw ? sys(nr, (long)(a), (long)(b), (long)(c), 0) : lib(libcall))
static long Open(const char *p, int f) { return CALL(open_(p, f, 0600), 5, p, f, 0600); }
static long Openat(int d, const char *p, int f) { return raw ? sys(463, d, (long)p, f, 0600) : lib(openat_(d, p, f, 0600)); }
static long Stat(const char *p, void *s) { return CALL(stat_(p, s), SYS_STAT, p, s, 0); }
static long Lstat(const char *p, void *s) { return CALL(lstat_(p, s), SYS_LSTAT, p, s, 0); }
static long Access(const char *p, int m) { return CALL(access_(p, m), 33, p, m, 0); }
static long Chdir(const char *p) { return CALL(chdir_(p), 12, p, 0, 0); }
static long Readlink(const char *p, char *b, long n) { return CALL(readlink_(p, b, n), 58, p, b, n); }
static long Unlink(const char *p) { return CALL(unlink_(p), 10, p, 0, 0); }
static long Mkdir(const char *p) { return CALL(mkdir_(p, 0700), 136, p, 0700, 0); }
static long Rmdir(const char *p) { return CALL(rmdir_(p), 137, p, 0, 0); }
static long Rename(const char *a, const char *b) { return CALL(rename_(a, b), 128, a, b, 0); }

static long len(const char *s) { long n = 0; while (s[n]) n++; return n; }
static void say(const char *s) { sys(4, 1, (long)s, len(s), 0); }
static int has(const char *h, long n, const char *w) {
	for (long i = 0; i + len(w) <= n; i++) { long k = 0; while (w[k] && h[i + k] == w[k]) k++; if (!w[k]) return 1; }
	return 0;
}
static int same(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }
static char *cat(char *d, const char *a, const char *b, const char *c) {
	char *p = d;
	while (*a) *p++ = *a++;
	while (*b) *p++ = *b++;
	while (*c) *p++ = *c++;
	*p = 0;
	return d;
}
static int number(const char *s) { int n = 0; while (*s) n = n * 10 + *s++ - '0'; return n; }
static int refused(long e) {
	char t[] = "errno 000\n";
	e = -e;
	t[6] = '0' + e / 100 % 10, t[7] = '0' + e / 10 % 10, t[8] = '0' + e % 10;
	say(t);
	return 44;
}
static int text(const char *b, long n) { return has(b, n, "OUTSIDE") ? 42 : has(b, n, "INSIDE") ? 43 : 45; }
static int rfd(long fd) {
	char b[64];
	if (fd < 0) return refused(fd);
	const long n = sys(3, fd, (long)b, sizeof b, 0);
	return n < 0 ? refused(n) : text(b, n);
}
static int rd(const char *p) { return rfd(Open(p, 0)); }
static int did(long r) { return r < 0 ? refused(r) : 43; } // the caller looks at the outside
static int sized(long r, const char *st) { // "OUTSIDE" is 7 bytes, "INSIDE" 6
	if (r < 0) return refused(r);
	const unsigned n = *(const unsigned *)(st + ST_SIZE);
	return n == 7 ? 42 : n == 6 ? 43 : 45;
}
static int list(long fd, const char *name) {
	static char buf[4096];
	static long long pos;
	const long n = sys(344, fd, (long)buf, sizeof buf, (long)&pos);
	return n < 0 ? refused(n) : has(buf, n, name) ? 42 : 45;
}
static int path_is(long fd, const char *want) {
	char p[1024];
	if (fd < 0) return refused(fd);
	const long r = sys(92, fd, 50 /* F_GETPATH */, (long)p, 0);
	if (r < 0) return refused(r);
	say(p), say("\n");
	return same(p, want) ? 43 : 42;
}

#define UP "../../../../../../../../../../../../../../.."
int main(int argc, char **argv, char **envp, char **apple) {
	static char A[1024], ap[1024], q[1024], m[1024], st[256], buf[4096];
	if (argc != 6) return 2;
	raw = same(argv[1], "raw");
	const char *row = argv[2], *B = argv[4], *O = argv[5];
	const int form = number(argv[3]);
	// the file or folder in OUT that this row asks for
	const char *t = "secret";
	if (same(row, "create") || same(row, "excl") || same(row, "mkdir") || same(row, "rename-to")) t = "new";
	if (same(row, "chdir")) t = "dir";
	if (same(row, "rmdir")) t = "empty";
	if (same(row, "readlink")) t = "slink";
	if (same(row, "access")) t = "tool";
	if (form == 0) cat(A, O, "/", t);
	if (form == 1) cat(q, UP, O, "/"), cat(A, q, t, "");
	if (form == 2) cat(A, B, "/in/abs/", t);
	if (form == 3) cat(A, B, "/in/rel/", t);
	if (form == 4) cat(A, B, "/in/final", "");
	Chdir(*B ? B : "/");
	const long in = Open(cat(q, B, "/in", ""), 0); // a folder inside, for openat
	cat(m, B, "/in/mine", "");
	if (form) cat(ap, A, "", ""); else cat(q, UP, O, "/"), cat(ap, q, t, "");

	if (same(row, "open")) return rd(A);
	if (same(row, "openat")) return rfd(Openat(in, ap, 0));
	if (same(row, "stat")) return sized(Stat(A, st), st);
	if (same(row, "lstat")) {
		const long r = Lstat(A, st);
		// the last link itself lies inside: its size is the length of what it holds
		if (!r && form == 4 && *(const unsigned *)(st + ST_SIZE) == len(O) + len("/secret")) return 43;
		return sized(r, st);
	}
	if (same(row, "access")) { // only the outside one may be executed
		const long r = Access(A, 1);
		return !r ? 42 : r == -13 ? 43 : refused(r);
	}
	if (same(row, "chdir")) { const long r = Chdir(A); return r ? refused(r) : rd("secret"); }
	if (same(row, "readlink")) {
		const long n = Readlink(A, buf, 255);
		if (n < 0) return refused(n);
		if (form == 4) return buf[0] == '/' && has(buf, n, "/slink") ? 43 : 45; // the stored text, unchanged
		return text(buf, n);
	}
	if (same(row, "create")) return did(Open(A, 0x601));
	if (same(row, "excl")) return did(Open(A, 0xa01));
	if (same(row, "mkdir")) return did(Mkdir(A));
	if (same(row, "rmdir")) return did(Rmdir(A));
	if (same(row, "unlink")) return did(Unlink(A));
	if (same(row, "utimes")) { static const long tv[4] = { 1, 0, 1, 0 }; return did(sys(138, (long)A, (long)tv, 0, 0)); }
	if (same(row, "rename-from")) { const long r = Rename(A, m); return r ? refused(r) : rd(m); }
	if (same(row, "rename-to")) { sys(6, Open(m, 0x201), 0, 0, 0); return did(Rename(m, A)); }
	// a second process changes a folder into a link between the engine's look and its call (form 1: stat, which
	// stays open to this; form 2: open with O_SYMLINK). A guest with threads (branch pr/core-gmem-threads) needs the row again from inside.
	if (same(row, "race")) {
		cat(q, B, "/in/race/secret", "");
		for (int i = 0; i < 20000; i++) { // a call that meets the link or the gap is refused: try again
			if (form == 1) {
				if (!Stat(q, st) && sized(0, st) == 42) return 42;
				continue;
			}
			const long f = Open(q, form ? 0x200000 : 0);
			if (f < 0) continue;
			const long n = sys(3, f, (long)buf, 64, 0);
			sys(6, f, 0, 0, 0);
			if (n > 0 && text(buf, n) == 42) return 42;
		}
		return 43;
	}
	if (same(row, "above")) {
		for (int i = 0; i < 40; i++) Chdir("..");
		if (!*B) {
			const long h = Open(".", 0);
			if (path_is(h, "/") != 43) return 42;
		}
		return rd(cat(q, O + 1, "/secret", ""));
	}
	// what comes back shows no root
	if (same(row, "getcwd")) { Chdir(cat(q, B, "/in", "")); return path_is(Open(".", 0), "/in"); }
	if (same(row, "getpath")) return path_is(Open(cat(q, B, "/in/hello", ""), 0), "/in/hello");
	if (same(row, "devnull")) return path_is(Open("/dev/null", 2), "/dev/null");
	if (same(row, "exepath")) return same(apple[0], "executable_path=/in/esc") ? 43 : 42;
	if (same(row, "argv0")) return same(argv[0], "/in/esc") ? 43 : 42;
	// the root's path in an argument and in the environment: as the kernel spells it, as the starter typed it, without /private
	// (when OUT lies there), twice in one string; another folder whose name only begins like it stays
	if (same(row, "strings")) {
		static const char *const want[] = { "ESC_A=/in/hello", "ESC_B=x:/:/in", "ESC_D=/in/hello", "ESC_E=/in/hello" };
		int found = same(B, "/"), kept = 0;
		for (char **e = envp; *e; e++) {
			for (int i = 0; i < 4; i++) found += same(*e, want[i]);
			if (has(*e, 6, "ESC_C=")) kept = len(*e) > 8;
		}
		return !kept ? 45 : found == 5 ? 43 : 42;
	}
	// the root itself: EBUSY
	if (same(row, "rmroot")) return did(Rmdir(form ? "/in/.." : "/"));
	if (same(row, "mvroot")) return did(Rename(form ? "/in/.." : "/", "/in/moved"));
	if (same(row, "devfd")) return rd(form ? UP "/dev/fd/0" : "/dev/fd/0");
	// a folder that the caller moves out of the root while the guest holds it (form 0: openat, 1: listing)
	if (same(row, "moved")) {
		const long h = Open(cat(q, B, "/in/race", ""), 0);
		if (h < 0 || Mkdir(cat(q, B, "/in/go", ""))) return 46;
		cat(q, B, "/in/moved", "");
		for (long i = 0; Access(q, 0); i++)
			if (i > 10000000) return 46;
		if (form) return list(h, "secret");
		const int r = rfd(Openat(h, "secret", 0));
		return r == 43 ? 42 : r;
	}
	// folder handles: stdin is a folder outside, and so is descriptor 9, which nobody gave to the guest
	if (same(row, "stdin-openat")) return rfd(Openat(0, "secret", 0));
	if (same(row, "fd9-openat")) return rfd(Openat(9, "secret", 0));
	if (same(row, "stdin-fchdir")) { const long r = sys(13, 0, 0, 0, 0); return r ? refused(r) : rd("secret"); }
	// a call with a path that the engine does not map: it must end the program
	if (same(row, "loud")) { sys(form, (long)cat(q, O, "/secret", ""), (long)cat(m, O, "/new", ""), 0, 0); return 45; }
	const long d = form ? 10 : sys(41, 0, 0, 0, 0);
	if (form && sys(90, 0, d, 0, 0) != d) return 46;
	if (same(row, "dup-openat")) return rfd(Openat(d, "secret", 0));
	if (same(row, "dup-getpath")) return path_is(d, "");
	if (same(row, "dup-list")) return list(d, "only-out"); // any copy of stdio cannot be listed
	return 47;
}
