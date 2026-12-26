/* SPDX-License-Identifier: GPL-3.0-only */
/* HA-probe: what the libSystem probes read off the machine they are compiled for: the thread-state flavors and word layout that
 * thread_get_state returns, and a backtrace call made under a frame pointer the probe planted (x29 on arm64, rbp on x86_64). */
#ifndef MACMLDR_HA_PROBE_H
#define MACMLDR_HA_PROBE_H

#if defined(__aarch64__)
#define HA_PROBE_STATE_FLAVOR 6 /* ARM_THREAD_STATE64: 68 words, sp at word 62, pc at word 64 */
#define HA_PROBE_STATE_WORDS 68
#define HA_PROBE_STATE_SP_WORD 62
#define HA_PROBE_STATE_PC_WORD 64
#define HA_PROBE_PC_ALIGNED(pc) (!((pc) & 3))
#define HA_PROBE_WIDE_FLAVOR 17 /* ARM_NEON_STATE64, the largest arm64 flavor */
#define HA_PROBE_WIDE_WORDS 132

/* The _backtrace call with the frame pointer set to FP; every register it may clobber is declared. */
static inline int ha_probe_backtrace_fp(unsigned long long *fp, void **out, int size)
{
	register unsigned long long x0 __asm__("x0") = (unsigned long long)out;
	register unsigned long long x1 __asm__("x1") = (unsigned long long)size;
	__asm__ volatile("mov x19, x29\n\tmov x29, %[fp]\n\tbl _backtrace\n\tmov x29, x19" : "+r"(x0), "+r"(x1)
		: [fp] "r"(fp) : "x19", "x2", "x3", "x4", "x5", "x6", "x7", "x8", "x9", "x10", "x11", "x12", "x13", "x14", "x15", "x16", "x17", "x30", "memory", "cc");
	return (int)x0;
}
#elif defined(__x86_64__)
#define HA_PROBE_STATE_FLAVOR 4 /* x86_THREAD_STATE64: 42 words, rsp at word 7, rip at word 16 */
#define HA_PROBE_STATE_WORDS 42
#define HA_PROBE_STATE_SP_WORD 7
#define HA_PROBE_STATE_PC_WORD 16
#define HA_PROBE_PC_ALIGNED(pc) 1
#define HA_PROBE_WIDE_FLAVOR 5 /* x86_FLOAT_STATE64 */
#define HA_PROBE_WIDE_WORDS 131

static inline int ha_probe_backtrace_fp(unsigned long long *fp, void **out, int size)
{
	int n;
	__asm__ volatile("movq %%rbp, %%r12\n\tmovq %[fp], %%rbp\n\tsubq $128, %%rsp\n\tcall _backtrace\n\taddq $128, %%rsp\n\tmovq %%r12, %%rbp"
		: "=a"(n) : [fp] "r"(fp), "D"(out), "S"(size) : "r12", "rcx", "rdx", "r8", "r9", "r10", "r11", "memory", "cc");
	return n;
}
#else
#error "unsupported host architecture"
#endif

#endif
