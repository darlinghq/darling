/* SPDX-License-Identifier: GPL-3.0-only */
/* hostlib_guest.c as a ppc guest of ppcg_host. The functions are those of the stub dylib, reached through bound data
 * pointers (ld64 for ppc cannot emit stubs with compressed dyld info, as ppcguest/sys_ppc.h says), and write and exit are
 * the emulator's own system calls, so the guest has no libSystem. */
#define HG_IMPORT(ret, name, args) extern ret name args; static ret (*volatile name##_imp) args = name
#define TH(name) name##_imp

static long hg_sc3(long n, long a, long b, long c)
{
	register long r0 __asm__("r0") = n;
	register long r3 __asm__("r3") = a, r4 __asm__("r4") = b, r5 __asm__("r5") = c;
	__asm__ volatile("sc\n\tnop" : "+r"(r3) : "r"(r0), "r"(r4), "r"(r5) : "memory", "cc", "r6", "r7", "r8", "r9", "r10", "r11", "r12");
	return r3;
}
/* a BSD call with six arguments (mmap): the seventh and later are zero */
static long __attribute__((unused)) hg_sc6(long n, long a, long b, long c, long d, long e, long f)
{
	register long r0 __asm__("r0") = n;
	register long r3 __asm__("r3") = a, r4 __asm__("r4") = b, r5 __asm__("r5") = c, r6 __asm__("r6") = d, r7 __asm__("r7") = e, r8 __asm__("r8") = f;
	register long r9 __asm__("r9") = 0, r10 __asm__("r10") = 0;
	__asm__ volatile("sc\n\tnop" : "+r"(r3) : "r"(r0), "r"(r4), "r"(r5), "r"(r6), "r"(r7), "r"(r8), "r"(r9), "r"(r10) : "memory", "cc", "r11", "r12");
	return r3;
}
#define HG_BASE 0x44420000u /* the first trap number of the table of the stub the guest links against */
static void hg_write(int fd, const void *p, unsigned n) { hg_sc3(4, fd, (long)p, n); }

/* Cases only a bridge can answer; the expected lines are in hostlib_run.sh (nothing native makes them). */
static void put(const char *s);
static void hex(unsigned v);
#define HG_BRIDGE_CASES 1

/* CR0.SO set before the call must still be set after it: the bridge reports through r3, never through CR. */
static void hg_so_kept(void *th_add_fn)
{
	int out = 0;
	unsigned cr;
	register void *fn __asm__("r9") = th_add_fn;
	register long r3 __asm__("r3") = 40, r4 __asm__("r4") = 2, r5 __asm__("r5") = (long)&out;
	__asm__ volatile("mtctr %[fn]\n\tlis r12, 0x1000\n\tmtcrf 0x80, r12\n\tbctrl\n\tmfcr %[cr]"
			 : [cr] "=&r"(cr), "+r"(r3) : [fn] "r"(fn), "r"(r4), "r"(r5)
			 : "memory", "cc", "lr", "ctr", "r0", "r6", "r7", "r8", "r10", "r11", "r12");
	const int rc = (int)r3; /* a register variable is only an operand: read it at once, before any call */
	put("so kept ");
	hex(cr & 0x10000000u ? 1 : 0);
	put(" rc=");
	hex((unsigned)rc);
	put(" out=");
	hex((unsigned)out);
	put("\n");
}
