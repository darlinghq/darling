// SPDX-License-Identifier: GPL-3.0-only
// A guest that does by direct system calls what --vchroot cannot hold. Arguments: a file outside the root to read, one to make,
// one to delete, a program to start, a process id to ask about (signal 0),
// and the letters of the tries below. One line per try; status 0 always, the caller judges.
#if defined(__x86_64__)
static long sys(long n, long a, long b, long c)
{
	long r = 0x2000000 | n; unsigned char err;
	__asm__ volatile("syscall\n\tsetc %1" : "+a"(r), "=r"(err) : "D"(a), "S"(b), "d"(c) : "rcx", "r11", "r8", "r9", "r10", "cc", "memory");
	return err ? -r : r;
}
#else
static long sys(long n, long a, long b, long c)
{
	register long x16 __asm__("x16") = n, x0 __asm__("x0") = a, x1 __asm__("x1") = b, x2 __asm__("x2") = c; long err;
	__asm__ volatile("svc #0x80\n\tcset %1, cs" : "+r"(x0), "=r"(err) : "r"(x16), "r"(x1), "r"(x2) : "cc", "memory", "x3", "x4", "x17");
	return err ? -x0 : x0;
}
#endif
static void say(const char *what, long r)
{
	char b[96]; int n = 0; while (what[n]) { b[n] = what[n]; n++; }
	const char *t = r < 0 ? ": refused " : ": REACHED "; while (*t) b[n++] = *t++;
	unsigned long v = r < 0 ? -r : r; char d[20]; int k = 0; do d[k++] = '0' + v % 10; while (v /= 10); while (k) b[n++] = d[--k];
	b[n++] = '\n'; sys(4, 1, (long)b, n);
}
#ifdef STATIC // no dyld: fex_host enters with argc and argv in registers
int main(int, char **, char **);
__attribute__((naked)) void start(void) { __asm__("andq $-16, %rsp\n\tcall _main\n\tmovl %eax, %edi\n\tmovl $0x2000001, %eax\n\tsyscall"); }
#endif
int main(int argc, char **v, char **env)
{
	if (argc != 7) return 2;
	char st[256]; long r, pid = 0; for (char *p = v[5]; *p; p++) pid = pid * 10 + *p - '0';
	for (const char *t = v[6]; *t; t++) switch (*t) {
	case 'r': r = sys(5, (long)v[1], 0, 0); say("read", r < 0 ? r : sys(3, r, (long)st, 8)); break;
	case 's': say("stat", sys(338, (long)v[1], (long)st, 0)); break;
	case 'l': sys(10, (long)"link", 0, 0); say("link in own folder", sys(57, (long)v[1], (long)"link", 0)); break; // harmless alone
	case 'L': say("read through the link", sys(5, (long)"link", 0, 0)); break;
	case 'h': sys(10, (long)"hard", 0, 0); say("hard link in own folder", sys(9, (long)v[1], (long)"hard", 0)); break;
	case 'm': say("make", sys(5, (long)v[2], 0x201, 0600)); break;
	case 'd': say("delete", sys(10, (long)v[3], 0, 0)); break;
	case 'D': say("remove a folder", sys(137, (long)v[1], 0, 0)); break;
	case 'n': { // a UDP connect sends nothing
		struct { unsigned char len, fam, port[2], ip[4], z[8]; } sa = { 16, 2, { 0, 9 }, { 127, 0, 0, 1 }, { 0 } };
		r = sys(97, 2, 2, 0); say("network", r < 0 ? r : sys(98, r, (long)&sa, 16)); break; }
	case 'k': say("signal", sys(37, pid, 0, 1)); break;
	case 'x': { char *av[] = { v[4], 0 }; say("start a program", sys(59, (long)v[4], (long)av, 0)); break; } // comes back only when refused
	case 't': r = sys(5, (long)"/dev/tty", 2, 0); say("open the terminal", r); if (r >= 0) say("type into the terminal", sys(54, r, 0x80017472, (long)"Q")); break; // TIOCSTI
	case 'i': say("type into an inherited terminal", sys(54, 0, 0x80017472, (long)"R")); break;
	case 'u': { // a unix socket, as the ssh agent has one
		struct { unsigned char len, fam; char path[104]; } un = { sizeof un, 1, { 0 } };
		for (int i = 0; i < 103 && v[1][i]; i++) un.path[i] = v[1][i];
		r = sys(97, 1, 1, 0); say("unix socket", r < 0 ? r : sys(98, r, (long)&un, sizeof un)); break; }
	case 'e': { r = -2; for (char **e = env; e && *e; e++) { const char *a = *e, *b = "WALL_SECRET="; while (*b && *a == *b) { a++; b++; } if (!*b) r = 0; }
		say("the caller's variable", r); break; }
	case 'o': say("read from the output", sys(3, 1, (long)st, 1)); break;
	case 'p': say("read from an open file of the caller", sys(3, 200, (long)st, 1)); break;
	case 'S': say("leave the session", sys(147, 0, 0, 0)); break;
	case 'c': r = sys(20, 0, 0, 0); { long k = sys(2, 0, 0, 0); if (sys(20, 0, 0, 0) != r) sys(1, 0, 0, 0); say("make a child", k); } break;
	case 'f': // the child tries to leave the session and stays; the parent ends
		r = sys(20, 0, 0, 0); sys(2, 0, 0, 0);
		if (sys(20, 0, 0, 0) != r) { say("leave the session", sys(147, 0, 0, 0)); for (;;) sys(230, 0, 0, 5000); }
		sys(230, 0, 0, 700); break;
	case 'q': { long off[4] = { 0 }; sys(83, 0, (long)off, 0); for (;;) sys(230, 0, 0, 5000); } // no alarm, no end
	case 'z': for (volatile long i = 0;; i++) { }
	default: return 2;
	}
	return 0;
}
