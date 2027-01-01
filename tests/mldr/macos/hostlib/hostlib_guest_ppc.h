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
#define HG_BASE 0x4442e000u /* the first trap number of the table of the stub the guest links against */
#define HG_NFUNC 14u /* the functions of that table: the numbers from HG_BASE + HG_NFUNC on are nothing */
#define HG_SPAN 0x1000u /* the numbers of one table */
static void hg_write(int fd, const void *p, unsigned n) { hg_sc3(4, fd, (long)p, n); }

/* Every register but r0 and r3, all of CR, XER, CTR and LR must survive a raw bridge trap, and the instruction after sc is
 * skipped. in[] is loaded into the registers (in[0] is r0, in[3] r3, ...), o[] gets what they hold after the trap. */
static void __attribute__((unused)) hg_regs_raw(unsigned *in, unsigned *o)
{
	register unsigned *p __asm__("r3") = in; register unsigned *q __asm__("r4") = o;
	__asm__ volatile(
		"mflr r0\n\tstwu r1,-240(r1)\n\tstmw r13,64(r1)\n\tstw r0,56(r1)\n\tstw r4,60(r1)\n\t"
		"lis r5,0xabcd\n\tori r5,r5,0x1234\n\tmtcr r5\n\tlis r5,0x1122\n\tmtctr r5\n\tlis r5,0xa000\n\tmtxer r5\n\tlis r5,0x3344\n\tmtlr r5\n\t"
		"lwz r0,0(r3)\n\tlwz r2,8(r3)\n\tlwz r4,16(r3)\n\tlwz r5,20(r3)\n\tlwz r6,24(r3)\n\tlwz r7,28(r3)\n\tlwz r8,32(r3)\n\tlwz r9,36(r3)\n\tlwz r10,40(r3)\n\tlwz r11,44(r3)\n\tlwz r12,48(r3)\n\tlmw r13,52(r3)\n\tlwz r3,12(r3)\n\t"
		"sc\n\ttrap\n\t"
		"stw r31,52(r1)\n\tlwz r31,60(r1)\n\tstw r3,12(r31)\n\tstw r2,8(r31)\n\tstw r4,16(r31)\n\tstw r5,20(r31)\n\tstw r6,24(r31)\n\tstw r7,28(r31)\n\tstw r8,32(r31)\n\tstw r9,36(r31)\n\tstw r10,40(r31)\n\tstw r11,44(r31)\n\tstw r12,48(r31)\n\t"
		"mr r3,r31\n\tlwz r31,52(r1)\n\tstmw r13,52(r3)\n\tmfcr r4\n\tstw r4,0(r3)\n\tmfctr r4\n\tstw r4,4(r3)\n\tmfxer r4\n\tstw r4,128(r3)\n\tmflr r4\n\tstw r4,132(r3)\n\t"
		"lwz r0,56(r1)\n\tmtlr r0\n\tlmw r13,64(r1)\n\taddi r1,r1,240"
		: "+r"(p), "+r"(q) : : "memory", "cc", "lr", "ctr", "xer", "r0", "r2", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12");
}

/* Cases only a bridge can answer; the expected lines are in hostlib_run.sh (nothing native makes them). */
static void put(const char *s);
static void hex(unsigned v);
#define HG_BRIDGE_CASES 1

/* CR0.SO set before the call must still be set after it: the bridge reports through r3, never through CR. */
__attribute__((unused)) static void hg_so_kept(void *th_add_fn)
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
