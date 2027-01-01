#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "emu_bridge.h"
#include "emu_host_abi.h"
#include "emu_syscall_shared.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/ioctl.h>
#include <sys/ipc.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/statfs.h>
#include <sys/syscall.h>
#include <sys/sysinfo.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/uio.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <sys/xattr.h>
#include <stdlib.h>
#include <ucontext.h>
#include <time.h>
#include <unistd.h>

#define X86_ARCH_SET_GS 0x1001
#define X86_ARCH_SET_FS 0x1002
#define X86_ARCH_GET_FS 0x1003
#define X86_ARCH_GET_GS 0x1004

struct x86_64_linux_stat {
	uint64_t st_dev;
	uint64_t st_ino;
	uint64_t st_nlink;
	uint32_t st_mode;
	uint32_t st_uid;
	uint32_t st_gid;
	uint32_t __pad0;
	uint64_t st_rdev;
	int64_t  st_size;
	int64_t  st_blksize;
	int64_t  st_blocks;
	uint64_t st_atime_sec;
	uint64_t st_atime_nsec;
	uint64_t st_mtime_sec;
	uint64_t st_mtime_nsec;
	uint64_t st_ctime_sec;
	uint64_t st_ctime_nsec;
	int64_t  __unused[3];
};

_Static_assert(sizeof(struct x86_64_linux_stat) == 144, "x86_64 linux_stat must be 144 bytes");
_Static_assert(offsetof(struct x86_64_linux_stat, st_nlink) == 16, "st_nlink offset");
_Static_assert(offsetof(struct x86_64_linux_stat, st_mode) == 24, "st_mode offset");
_Static_assert(offsetof(struct x86_64_linux_stat, st_size) == 48, "st_size offset");

struct __attribute__((packed)) x86_64_epoll_event {
	uint32_t events;
	uint64_t data;
};

_Static_assert(sizeof(struct x86_64_epoll_event) == 12, "x86_64 epoll_event must be 12 bytes");

// What semctl(IPC_STAT) fills in: x86_64 has an unused word after each of the two times, arm64 does not.
struct arm64_semid_ds {
	uint8_t sem_perm[48];
	uint64_t sem_otime, sem_ctime, sem_nsems, unused[2];
};
struct x86_64_semid_ds {
	uint8_t sem_perm[48];
	uint64_t sem_otime, unused1, sem_ctime, unused2, sem_nsems, unused[2];
};
_Static_assert(sizeof(struct arm64_semid_ds) == 88, "arm64 semid64_ds must be 88 bytes");
_Static_assert(sizeof(struct x86_64_semid_ds) == 104, "x86_64 semid64_ds must be 104 bytes");

static __thread uint64_t t_current_gs_base = 0;

void emu_set_current_thread_gs_base(uint64_t gs_base)
{
	t_current_gs_base = gs_base;
}

uint64_t emu_get_current_thread_gs_base(void)
{
	return t_current_gs_base;
}

static long raw_host_syscall(long nr, long a1, long a2, long a3, long a4, long a5, long a6)
{
#if defined(__aarch64__)
	register long x8 asm("x8") = nr;
	register long x0 asm("x0") = a1;
	register long x1 asm("x1") = a2;
	register long x2 asm("x2") = a3;
	register long x3 asm("x3") = a4;
	register long x4 asm("x4") = a5;
	register long x5 asm("x5") = a6;
	__asm__ volatile(
		"svc #0"
		: "+r"(x0)
		: "r"(x1), "r"(x2), "r"(x3), "r"(x4), "r"(x5), "r"(x8)
		: "memory", "cc"
	);
	return x0;
#else
	long ret = syscall(nr, a1, a2, a3, a4, a5, a6);
	return (ret == -1) ? -errno : ret;
#endif
}

#if defined(__aarch64__)
// The host syscall that carries out a guest syscall enters the kernel at emu_guest_svc_insn, and only that
// one: a host handler can tell that the thread is at the kernel entry of the guest's own syscall
// (hold_for_syscall_return), not of a helper syscall mldr makes around it.
long emu_guest_svc(long a1, long a2, long a3, long a4, long a5, long a6, long nr);
__asm__(
	".text\n"
	".p2align 2\n"
	".globl emu_guest_svc\n"
	".hidden emu_guest_svc\n"
	".type emu_guest_svc, %function\n"
	"emu_guest_svc:\n"
	"	mov x8, x6\n"
	".globl emu_guest_svc_insn\n"
	".hidden emu_guest_svc_insn\n"
	"emu_guest_svc_insn:\n"
	"	svc #0\n"
	"	ret\n"
	".size emu_guest_svc, .-emu_guest_svc\n");

// Sets the guest's blocked set, then execve. A signal let in after the rt_sigprocmask counts as arriving at
// the guest syscall's entry and ends it with EINTR, instead of being kept here and lost with the image.
long emu_guest_exec_svc(long path, long argv, long envp, const uint64_t* mask);
__asm__(
	".text\n"
	".p2align 2\n"
	".globl emu_guest_exec_svc\n"
	".hidden emu_guest_exec_svc\n"
	".type emu_guest_exec_svc, %function\n"
	"emu_guest_exec_svc:\n"
	"	mov x9, x0\n"
	"	mov x10, x1\n"
	"	mov x11, x2\n"
	"	mov x0, #2\n" // SIG_SETMASK
	"	mov x1, x3\n"
	"	mov x2, #0\n"
	"	mov x3, #8\n"
	"	mov x8, #135\n" // rt_sigprocmask
	"	svc #0\n"
	".globl emu_guest_exec_entry\n"
	".hidden emu_guest_exec_entry\n"
	"emu_guest_exec_entry:\n"
	"	mov x0, x9\n"
	"	mov x1, x10\n"
	"	mov x2, x11\n"
	"	mov x8, #221\n" // execve
	".globl emu_guest_exec_insn\n"
	".hidden emu_guest_exec_insn\n"
	"emu_guest_exec_insn:\n"
	"	svc #0\n"
	"	ret\n"
	".size emu_guest_exec_svc, .-emu_guest_exec_svc\n");
#elif defined(__x86_64__)
// The same entries on x86_64 hosts, which run 32-bit guests of another architecture (ppc) through this layer.
// The syscall number is the seventh argument, on the stack; `syscall` takes the fourth argument in %r10.
long emu_guest_svc(long a1, long a2, long a3, long a4, long a5, long a6, long nr);
__asm__(
	".text\n"
	".p2align 4\n"
	".globl emu_guest_svc\n"
	".hidden emu_guest_svc\n"
	".type emu_guest_svc, @function\n"
	"emu_guest_svc:\n"
	"	movq 8(%rsp), %rax\n"
	"	movq %rcx, %r10\n"
	".globl emu_guest_svc_insn\n"
	".hidden emu_guest_svc_insn\n"
	"emu_guest_svc_insn:\n"
	"	syscall\n"
	"	ret\n"
	".size emu_guest_svc, .-emu_guest_svc\n");

long emu_guest_exec_svc(long path, long argv, long envp, const uint64_t* mask);
__asm__(
	".text\n"
	".p2align 4\n"
	".globl emu_guest_exec_svc\n"
	".hidden emu_guest_exec_svc\n"
	".type emu_guest_exec_svc, @function\n"
	"emu_guest_exec_svc:\n"
	"	pushq %rdi\n"
	"	pushq %rsi\n"
	"	pushq %rdx\n"
	"	movl $2, %edi\n" // SIG_SETMASK
	"	movq %rcx, %rsi\n"
	"	xorl %edx, %edx\n"
	"	movl $8, %r10d\n"
	"	movl $14, %eax\n" // rt_sigprocmask
	"	syscall\n"
	".globl emu_guest_exec_entry\n"
	".hidden emu_guest_exec_entry\n"
	"emu_guest_exec_entry:\n"
	"	movq 16(%rsp), %rdi\n"
	"	movq 8(%rsp), %rsi\n"
	"	movq (%rsp), %rdx\n"
	"	movl $59, %eax\n" // execve
	".globl emu_guest_exec_insn\n"
	".hidden emu_guest_exec_insn\n"
	"emu_guest_exec_insn:\n"
	"	syscall\n"
	"	addq $24, %rsp\n"
	"	ret\n"
	".size emu_guest_exec_svc, .-emu_guest_exec_svc\n");
#endif

static long guest_host_syscall(long nr, long a1, long a2, long a3, long a4, long a5, long a6)
{
#if defined(__aarch64__) || defined(__x86_64__)
	return emu_guest_svc(a1, a2, a3, a4, a5, a6, nr);
#else
	return raw_host_syscall(nr, a1, a2, a3, a4, a5, a6);
#endif
}

#if DARLING_EMU_GUEST_X86_64
static void convert_host_stat_to_x86_64(const struct emu_host_kernel_stat* src, struct x86_64_linux_stat* dst)
{
	memset(dst, 0, sizeof(*dst));
	dst->st_dev = src->st_dev;
	dst->st_ino = src->st_ino;
	dst->st_nlink = src->st_nlink;
	dst->st_mode = src->st_mode;
	dst->st_uid = src->st_uid;
	dst->st_gid = src->st_gid;
	dst->st_rdev = src->st_rdev;
	dst->st_size = src->st_size;
	dst->st_blksize = src->st_blksize;
	dst->st_blocks = src->st_blocks;
	dst->st_atime_sec = (uint64_t)src->st_atime_sec;
	dst->st_atime_nsec = src->st_atime_nsec;
	dst->st_mtime_sec = (uint64_t)src->st_mtime_sec;
	dst->st_mtime_nsec = src->st_mtime_nsec;
	dst->st_ctime_sec = (uint64_t)src->st_ctime_sec;
	dst->st_ctime_nsec = src->st_ctime_nsec;
}
#endif

#if DARLING_EMU_GUEST_X86_64
static int map_x86_64_nr_to_arm64(uint64_t x86_nr)
{
	switch (x86_nr) {
		case 0:   return 63;
		case 1:   return 64;
		case 3:   return 57;
		case 8:   return 62;
		case 9:   return 222;
		case 10:  return 226;
		case 11:  return 215;
		case 12:  return 214;
		case 13:  return 134;
		case 14:  return 135;
		case 15:  return 139;
		case 16:  return 29;
		case 17:  return 67;
		case 18:  return 68;
		case 19:  return 65;
		case 20:  return 66;
		case 24:  return 124;
		case 25:  return 216;
		case 26:  return 227;
		case 27:  return 232;
		case 28:  return 233;
		case 32:  return 23;
		case 35:  return 101;
		case 36:  return 102;
		case 38:  return 103;
		case 39:  return 172;
		case 40:  return 71;
		case 41:  return 198;
		case 42:  return 203;
		case 43:  return 202;
		case 44:  return 206;
		case 45:  return 207;
		case 46:  return 211;
		case 47:  return 212;
		case 48:  return 210;
		case 49:  return 200;
		case 50:  return 201;
		case 51:  return 204;
		case 52:  return 205;
		case 53:  return 199;
		case 54:  return 208;
		case 55:  return 209;
		case 59:  return 221;
		case 60:  return 93;
		case 61:  return 260;
		case 62:  return 129;
		case 64:  return 190;
		case 65:  return 193;
		case 72:  return 25;
		case 73:  return 32;
		case 74:  return 82;
		case 75:  return 83;
		case 76:  return 45;
		case 77:  return 46;
		case 79:  return 17;
		case 80:  return 49;
		case 81:  return 50;
		case 91:  return 52;
		case 93:  return 55;
		case 95:  return 166;
		case 96:  return 169;
		case 97:  return 163;
		case 98:  return 165;
		case 99:  return 179;
		case 102: return 174;
		case 103: return 116;
		case 104: return 176;
		case 105: return 146;
		case 106: return 144;
		case 107: return 175;
		case 108: return 177;
		case 109: return 154;
		case 110: return 173;
		case 112: return 157;
		case 115: return 158;
		case 116: return 159;
		case 117: return 147;
		case 118: return 148;
		case 119: return 149;
		case 120: return 150;
		case 121: return 155;
		case 124: return 156;
		case 125: return 90;
		case 126: return 91;
		case 127: return 136;
		case 128: return 137;
		case 129: return 138;
		case 130: return 133;
		case 131: return 132;
		case 135: return 92;
		case 137: return 43;
		case 138: return 44;
		case 140: return 141;
		case 141: return 140;
		case 149: return 228;
		case 150: return 229;
		case 157: return 167;
		case 159: return 171;
		case 160: return 164;
		case 161: return 51;
		case 162: return 81;
		case 166: return 39;
		case 170: return 161;
		case 171: return 162;
		case 186: return 178;
		case 188: return 5;
		case 189: return 6;
		case 190: return 7;
		case 191: return 8;
		case 192: return 9;
		case 193: return 10;
		case 194: return 11;
		case 195: return 12;
		case 196: return 13;
		case 197: return 14;
		case 198: return 15;
		case 199: return 16;
		case 200: return 130;
		case 202: return 98;
		case 203: return 122;
		case 204: return 123;
		case 217: return 61;
		case 218: return 96;
		case 221: return 223;
		case 228: return 113;
		case 229: return 114;
		case 230: return 115;
		case 231: return 94;
		case 234: return 131;
		case 247: return 95;
		case 254: return 27;
		case 255: return 28;
		case 257: return 56;
		case 258: return 34;
		case 259: return 33;
		case 260: return 54;
		case 263: return 35;
		case 264: return 38;
		case 265: return 37;
		case 266: return 36;
		case 267: return 78;
		case 268: return 53;
		case 269: return 48;
		case 270: return 72;
		case 271: return 73;
		case 273: return 99;
		case 274: return 100;
		case 280: return 88;
		case 283: return 85;
		case 285: return 47;
		case 286: return 86;
		case 287: return 87;
		case 288: return 242;
		case 290: return 19;
		case 291: return 20;
		case 292: return 24;
		case 293: return 59;
		case 294: return 26;
		case 295: return 69;
		case 296: return 70;
		case 297: return 240;
		case 301: return 263;
		case 302: return 261;
		case 306: return 267;
		case 309: return 168;
		case 310: return 270;
		case 311: return 271;
		case 316: return 276;
		case 318: return 278;
		case 319: return 279;
		case 325: return 284;
		case 326: return 285;
		case 332: return 291;
		case 424: return 424;
		case 434: return 434;
		case 439: return 439;
		case 449: return 449;
		case 462: return 462;
		default:  return -1;
	}
}
#endif

#if DARLING_EMU_GUEST_X86_64
static long copy_host_stat_to_guest(const struct emu_host_kernel_stat* host_st, uintptr_t guest_addr)
{
	struct x86_64_linux_stat guest_st;
	convert_host_stat_to_x86_64(host_st, &guest_st);
	return emu_copy_to_guest((void*)guest_addr, &guest_st, sizeof(guest_st));
}
#endif

// Guest signals. The guest's rt_sigaction cannot go to the host kernel: a guest handler is x86_64 code the
// kernel would run natively, and it would replace the host SIGSEGV/SIGBUS/... handlers the backend's generated code
// depends on. The guest's actions and each thread's alternate signal stack are kept here, and the host gets
// emu_host_signal_handler, which hands a signal to the guest thread running on the interrupted host thread:
// the backend builds the x86_64 signal frame and the thread resumes in the guest handler, which comes back
// through rt_sigreturn. The host's blocked set is the guest's, less the signals the JIT needs.
#define GUEST_SIG_DFL 0
#define GUEST_SIG_IGN 1
#define GUEST_NSIG 65
#define GUEST_SS_AUTODISARM (1U << 31)
#define GUEST_MINSIGSTKSZ 2048

// The kernel's struct sigaction on arm64 and x86_64.
struct host_ksigaction {
	uint64_t handler;
	uint64_t flags;
	uint64_t restorer;
	uint64_t mask;
};

static struct emu_guest_sigaction g_guest_sigactions[GUEST_NSIG];
static pthread_mutex_t g_guest_sigactions_lock = PTHREAD_MUTEX_INITIALIZER;
static __thread struct emu_guest_stack t_guest_altstack = { .flags = EMU_GUEST_SS_DISABLE };
static emu_signal_preempt_fn_t g_signal_preempt;
static emu_signal_deliver_fn_t g_signal_deliver;
static emu_signal_return_fn_t g_signal_return;
static emu_invalidate_code_fn_t g_invalidate_code;
static emu_protect_code_fn_t g_protect_code;

void emu_signals_set_invalidate_hook(emu_invalidate_code_fn_t invalidate)
{
	__atomic_store_n(&g_invalidate_code, invalidate, __ATOMIC_RELEASE);
}

void emu_signals_set_protect_hook(emu_protect_code_fn_t protect)
{
	__atomic_store_n(&g_protect_code, protect, __ATOMIC_RELEASE);
}

void emu_protect_code_range(uint64_t start, uint64_t length, int prot)
{
	emu_protect_code_fn_t fn = __atomic_load_n(&g_protect_code, __ATOMIC_ACQUIRE);
	if (fn && length != 0)
		fn(start, length, prot);
}

void emu_invalidate_code_range(uint64_t start, uint64_t length)
{
	emu_invalidate_code_fn_t fn = __atomic_load_n(&g_invalidate_code, __ATOMIC_ACQUIRE);
	if (fn && length != 0)
		fn(start, length, false);
}

void emu_prepare_mremap_code_range(uint64_t start, uint64_t length)
{
	emu_invalidate_code_fn_t fn = __atomic_load_n(&g_invalidate_code, __ATOMIC_ACQUIRE);
	if (fn && length != 0)
		fn(start, length, true);
}

bool emu_guest_signals_has_hooks(void)
{
	return g_signal_deliver != NULL;
}
// Default i386 rt_sigreturn stub below 4 GiB, substituted only at delivery when SA_RESTORER is unset.
static uint32_t g_default_restorer32;

void emu_guest_set_default_restorer32(uint32_t restorer)
{
	__atomic_store_n(&g_default_restorer32, restorer, __ATOMIC_RELEASE);
}

uint32_t emu_guest_default_restorer32(void)
{
	return __atomic_load_n(&g_default_restorer32, __ATOMIC_ACQUIRE);
}

static void apply_default_restorer32(struct emu_guest_sigaction* action)
{
	if (!(action->flags & EMU_GUEST_SA_RESTORER)) {
		uint32_t stub = __atomic_load_n(&g_default_restorer32, __ATOMIC_ACQUIRE);
		if (stub) {
			action->flags |= EMU_GUEST_SA_RESTORER;
			action->restorer = stub;
		}
	}
}

static bool signal_owned_by_jit(int sig)
{
	return (EMU_BACKEND_SIGNALS & EMU_SIGBIT(sig)) != 0;
}

// The guest may block signals 32 and 33, which glibc's wrappers refuse to touch, so the host calls are raw.
#if defined(__x86_64__)
// The x86_64 kernel returns from a handler through the restorer the handler was installed with.
void emu_host_sigreturn(void);
__asm__(
	".text\n"
	".p2align 4\n"
	".hidden emu_host_sigreturn\n"
	".type emu_host_sigreturn, @function\n"
	"emu_host_sigreturn:\n"
	"	movl $15, %eax\n" // rt_sigreturn
	"	syscall\n"
	".size emu_host_sigreturn, .-emu_host_sigreturn\n");
#define HOST_SA_RESTORER 0x04000000UL
#endif

static long host_rt_sigaction(int sig, const struct host_ksigaction* act)
{
#if defined(__x86_64__)
	struct host_ksigaction with_restorer = *act;
	if (act->handler != (uint64_t)(uintptr_t)SIG_DFL && act->handler != (uint64_t)(uintptr_t)SIG_IGN) {
		with_restorer.flags |= HOST_SA_RESTORER;
		with_restorer.restorer = (uint64_t)(uintptr_t)emu_host_sigreturn;
	}
	act = &with_restorer;
#endif
	return raw_host_syscall(SYS_rt_sigaction, sig, (long)(uintptr_t)act, 0, sizeof(uint64_t), 0, 0);
}

static uint64_t host_context_mask(void* ucontext)
{
	uint64_t mask;
	memcpy(&mask, &((ucontext_t*)ucontext)->uc_sigmask, sizeof(mask));
	return mask;
}

static void set_host_context_mask(void* ucontext, uint64_t mask)
{
	mask &= ~(EMU_BACKEND_SIGNALS | EMU_SIGBIT(SIGKILL) | EMU_SIGBIT(SIGSTOP));
	memcpy(&((ucontext_t*)ucontext)->uc_sigmask, &mask, sizeof(mask));
}

// The table is read from signal handlers, so each field is loaded and stored whole.
static struct emu_guest_sigaction load_guest_action(int sig)
{
	struct emu_guest_sigaction a;
	a.handler = __atomic_load_n(&g_guest_sigactions[sig].handler, __ATOMIC_RELAXED);
	a.flags = __atomic_load_n(&g_guest_sigactions[sig].flags, __ATOMIC_RELAXED);
	a.restorer = __atomic_load_n(&g_guest_sigactions[sig].restorer, __ATOMIC_RELAXED);
	a.mask = __atomic_load_n(&g_guest_sigactions[sig].mask, __ATOMIC_RELAXED);
	return a;
}

static void store_guest_action(int sig, const struct emu_guest_sigaction* a)
{
	__atomic_store_n(&g_guest_sigactions[sig].flags, a->flags, __ATOMIC_RELAXED);
	__atomic_store_n(&g_guest_sigactions[sig].restorer, a->restorer, __ATOMIC_RELAXED);
	__atomic_store_n(&g_guest_sigactions[sig].mask, a->mask, __ATOMIC_RELAXED);
	__atomic_store_n(&g_guest_sigactions[sig].handler, a->handler, __ATOMIC_RELEASE);
}

static bool signal_ignored_by_default(int sig)
{
	return sig == SIGCHLD || sig == SIGCONT || sig == SIGURG || sig == SIGWINCH;
}

// A fault the kernel raised for the instruction being executed. Linux never ignores or holds one back.
static bool is_thread_fault(int sig, const siginfo_t* info)
{
	return signal_owned_by_jit(sig) && info->si_code > 0;
}

// The guest's blocked set as its rt_sigprocmask sees it: the host's, plus the JIT's signals the guest
// blocks (the host blocks those only for mldr's own purposes, as while a thread starts). The host never blocks those (a fault in generated code with its signal blocked would kill the
// process instead of being handled); one that arrives while the guest blocks it is held (t_pending).
static __thread uint64_t t_guest_blocked_jit_signals;

// Signals for this thread's guest code that wait for a syscall return: the thread was in host code, which
// may hold host locks a guest handler needs (malloc, for one), or the guest blocks the signal. Only one of
// each signal is kept, as Linux does for the standard ones (real-time ones are not queued here).
static __thread uint64_t t_pending;
static __thread siginfo_t t_pending_info[GUEST_NSIG];
// Outermost frame first, at most one per signal number. Only the common first one is in TLS, which every
// thread's stack pays for; the rest are allocated when a thread first needs them.
#define GUEST_MAX_REQUESTS (GUEST_NSIG - 1)
static __thread struct emu_signal_request t_request;
static __thread struct emu_signal_request* t_more_requests;
static pthread_key_t g_more_requests_key;
static pthread_once_t g_more_requests_once = PTHREAD_ONCE_INIT;
// A signal turned the guest's syscall into EINTR at its kernel entry; the syscall is to be made again.
static __thread bool t_restart_syscall;
// A signal ended a wait with a temporary blocked set (rt_sigsuspend, pselect6, ppoll, epoll_pwait): as on
// Linux, its handler runs with that set, and the caller's comes back when the handler returns.
static __thread bool t_wait_interrupted;
static __thread uint64_t t_wait_mask;
// What is left of an interrupted epoll_pwait's timeout in ms, for when it is made again (-1: nothing to
// update). The kernel updates ppoll's and pselect6's in memory, but epoll_pwait's is a value.
static __thread long t_wait_timeout_left = -1;

static uint64_t unblockable(uint64_t mask)
{
	return mask & ~(EMU_SIGBIT(SIGKILL) | EMU_SIGBIT(SIGSTOP));
}

static uint64_t guest_mask(void)
{
	uint64_t host = 0;
	raw_host_syscall(SYS_rt_sigprocmask, SIG_BLOCK, 0, (long)(uintptr_t)&host, sizeof(host), 0, 0);
	return (host & ~EMU_BACKEND_SIGNALS) | t_guest_blocked_jit_signals;
}

// The same from a host handler: the interrupted context's set, not the handler's (which blocks everything).
static uint64_t guest_mask_in_handler(void* ucontext)
{
	return (host_context_mask(ucontext) & ~EMU_BACKEND_SIGNALS) | t_guest_blocked_jit_signals;
}

// Outside a signal handler: the guest's new blocked set, and the host's to match.
static void set_guest_mask(uint64_t mask)
{
	t_guest_blocked_jit_signals = mask & EMU_BACKEND_SIGNALS;
	uint64_t host = unblockable(mask) & ~EMU_BACKEND_SIGNALS;
	raw_host_syscall(SYS_rt_sigprocmask, SIG_SETMASK, (long)(uintptr_t)&host, 0, sizeof(host), 0, 0);
}

static void pend_signal(int sig, const siginfo_t* info)
{
	// One already kept stays as it is, with its siginfo: Linux drops a standard signal sent while one is
	// pending. (A real-time one it would queue; the later ones are lost here.)
	if (__atomic_load_n(&t_pending, __ATOMIC_RELAXED) & EMU_SIGBIT(sig))
		return;
	t_pending_info[sig] = *info;
	__atomic_fetch_or(&t_pending, EMU_SIGBIT(sig), __ATOMIC_RELAXED);
}

// The guest's disposition is the default: let the host kernel apply it to the process. `ucontext` is the
// host handler's context, or null outside one (the signal is not blocked on the host then, unless a wait's
// temporary set let it in: the wait, made again with that set, lets the kernel apply the action).
static void take_default_action(int sig, void* ucontext)
{
	if (signal_ignored_by_default(sig))
		return;
	struct host_ksigaction dfl = { .handler = (uint64_t)(uintptr_t)SIG_DFL };
	host_rt_sigaction(sig, &dfl);
	if (ucontext)
		set_host_context_mask(ucontext, host_context_mask(ucontext) & ~EMU_SIGBIT(sig));
	raw_host_syscall(SYS_tgkill, raw_host_syscall(SYS_getpid, 0, 0, 0, 0, 0, 0),
		raw_host_syscall(SYS_gettid, 0, 0, 0, 0, 0, 0), sig, 0, 0, 0);
}

static void reset_after_one_delivery(int sig, const struct emu_guest_sigaction* action)
{
	if (!(action->flags & EMU_GUEST_SA_RESETHAND))
		return;
	// Not under g_guest_sigactions_lock: a host handler cannot take it. A concurrent rt_sigaction wins.
	__atomic_store_n(&g_guest_sigactions[sig].handler, (uint64_t)GUEST_SIG_DFL, __ATOMIC_RELEASE);
	if (!signal_owned_by_jit(sig)) {
		struct host_ksigaction dfl = { .handler = (uint64_t)(uintptr_t)SIG_DFL };
		host_rt_sigaction(sig, &dfl);
	}
}

// The blocked set while a guest handler runs, as Linux computes it.
static uint64_t handler_mask(int sig, const struct emu_guest_sigaction* action, uint64_t interrupted)
{
	uint64_t blocked = interrupted | action->mask;
	if (!(action->flags & EMU_GUEST_SA_NODEFER))
		blocked |= EMU_SIGBIT(sig);
	return unblockable(blocked);
}

// No guest code runs on this thread yet (a guest thread still starting) or at all (a thread of a host
// library): hold the signal here, blocked. A signal sent to this thread stays pending on it; one sent to the
// process goes back to the process, so that the kernel picks another thread. The thread's first guest
// syscall unblocks what was held (release_held_signals). Queueing with the original siginfo is refused for
// some senders on a thread other than the main one; then only the signal number survives.
static __thread uint64_t t_held_signals;

static void hold_signal(int sig, siginfo_t* info, void* ucontext)
{
	set_host_context_mask(ucontext, host_context_mask(ucontext) | EMU_SIGBIT(sig));
	t_held_signals |= EMU_SIGBIT(sig);
	long pid = raw_host_syscall(SYS_getpid, 0, 0, 0, 0, 0, 0);
	if (info->si_code == SI_TKILL) {
		long tid = raw_host_syscall(SYS_gettid, 0, 0, 0, 0, 0, 0);
		if (raw_host_syscall(SYS_rt_tgsigqueueinfo, pid, tid, sig, (long)(uintptr_t)info, 0, 0) != 0)
			raw_host_syscall(SYS_tgkill, pid, tid, sig, 0, 0, 0);
	} else if (raw_host_syscall(SYS_rt_sigqueueinfo, pid, sig, (long)(uintptr_t)info, 0, 0, 0) != 0) {
		raw_host_syscall(SYS_kill, pid, sig, 0, 0, 0, 0);
	}
}

static void release_held_signals(void)
{
	uint64_t held = t_held_signals;
	t_held_signals = 0;
	raw_host_syscall(SYS_rt_sigprocmask, SIG_UNBLOCK, (long)(uintptr_t)&held, 0, sizeof(held), 0, 0);
}

// The guest thread on this host thread is in emulated code: run its handler now.
static void deliver_now(int sig, siginfo_t* info, void* ucontext)
{
	struct emu_guest_sigaction action = load_guest_action(sig);
	bool fault = is_thread_fault(sig, info);
	uint64_t mask = guest_mask_in_handler(ucontext);
	if (fault && ((mask & EMU_SIGBIT(sig)) || action.handler <= GUEST_SIG_IGN)) {
		take_default_action(sig, ucontext);
		return;
	}
	if (mask & EMU_SIGBIT(sig)) {
		pend_signal(sig, info);
		return;
	}
	if (action.handler == GUEST_SIG_IGN)
		return;
	if (action.handler == GUEST_SIG_DFL) {
		take_default_action(sig, ucontext);
		return;
	}

	struct emu_guest_stack altstack = t_guest_altstack;
	struct emu_guest_sigaction deliver_act = action;
	apply_default_restorer32(&deliver_act);
	if (g_signal_deliver(sig, info, ucontext, &deliver_act, &altstack, mask) != EMU_SIGNAL_DELIVERED) {
		if (fault)
			take_default_action(sig, ucontext);
		else
			hold_signal(sig, info, ucontext);
		return;
	}
	uint64_t blocked = handler_mask(sig, &action, mask);
	t_guest_blocked_jit_signals = blocked & EMU_BACKEND_SIGNALS;
	set_host_context_mask(ucontext, blocked);
	reset_after_one_delivery(sig, &action);
}

#if defined(__aarch64__) || defined(__x86_64__)
extern const char emu_guest_svc_insn[];
extern const char emu_guest_exec_entry[];
extern const char emu_guest_exec_insn[];

// the length of the syscall instruction: svc #0 or syscall
#if defined(__aarch64__)
#define HOST_SYSCALL_INSN_SIZE 4
#else
#define HOST_SYSCALL_INSN_SIZE 2
#endif

// Where a guest syscall interrupted at its kernel entry returns EINTR from, or null when `pc` is not there.
static const char* guest_syscall_entry_return(const void* pc)
{
	if (pc == (const void*)emu_guest_svc || pc == (const void*)emu_guest_svc_insn)
		return emu_guest_svc_insn + HOST_SYSCALL_INSN_SIZE;
	if ((const char*)pc >= emu_guest_exec_entry && (const char*)pc <= emu_guest_exec_insn)
		return emu_guest_exec_insn + HOST_SYSCALL_INSN_SIZE;
	return NULL;
}
#endif

bool emu_at_guest_syscall_entry(const void* pc)
{
#if defined(__aarch64__) || defined(__x86_64__)
	return guest_syscall_entry_return(pc) != NULL;
#else
	(void)pc;
	return false;
#endif
}

// The guest thread is in host code: the handler runs when its syscall returns. If the thread is at the
// kernel entry of a guest syscall (about to make it, or rewound by the kernel to restart it), the syscall
// returns EINTR now and is made again after the handler, as Linux does with a signal that arrives there.
static void hold_for_syscall_return(int sig, siginfo_t* info, void* ucontext)
{
	struct emu_guest_sigaction action = load_guest_action(sig);
	uint64_t mask = guest_mask_in_handler(ucontext);
	if (action.handler == GUEST_SIG_IGN && !(mask & EMU_SIGBIT(sig)))
		return;
	if (action.handler == GUEST_SIG_DFL && !(mask & EMU_SIGBIT(sig))) {
		take_default_action(sig, ucontext);
		return;
	}
	pend_signal(sig, info);
	if (mask & EMU_SIGBIT(sig))
		return; // a JIT signal the guest blocks: it waits for the guest to unblock it
#if defined(__aarch64__)
	ucontext_t* uc = ucontext;
	const char* entry_return = guest_syscall_entry_return((const void*)(uintptr_t)uc->uc_mcontext.pc);
	if (entry_return) {
		uc->uc_mcontext.regs[0] = (uint64_t)-EINTR;
		uc->uc_mcontext.pc = (uintptr_t)entry_return;
		t_restart_syscall = true;
	}
#elif defined(__x86_64__)
	ucontext_t* uc = ucontext;
	const char* entry_return = guest_syscall_entry_return((const void*)(uintptr_t)uc->uc_mcontext.gregs[REG_RIP]);
	if (entry_return) {
		uc->uc_mcontext.gregs[REG_RAX] = (greg_t)-EINTR;
		uc->uc_mcontext.gregs[REG_RIP] = (greg_t)(uintptr_t)entry_return;
		t_restart_syscall = true;
	}
#endif
}

static void emu_host_signal_handler(int sig, siginfo_t* info, void* ucontext)
{
	int saved_errno = errno;
	uint64_t restored_mask = 0;
	switch (g_signal_preempt(&sig, info, ucontext, &restored_mask)) {
	case EMU_SIGNAL_RETURNED:
		// A guest handler returned: errno is the interrupted context's again.
		t_guest_blocked_jit_signals = restored_mask & EMU_BACKEND_SIGNALS;
		return;
	case EMU_SIGNAL_CONSUMED:
		break;
	case EMU_SIGNAL_FOR_GUEST:
		deliver_now(sig, info, ucontext);
		break;
	case EMU_SIGNAL_AT_SYSCALL_RETURN:
		hold_for_syscall_return(sig, info, ucontext);
		break;
	default: {
		struct emu_guest_sigaction action = load_guest_action(sig);
		if (is_thread_fault(sig, info) || action.handler == GUEST_SIG_DFL)
			take_default_action(sig, ucontext);
		else if (action.handler != GUEST_SIG_IGN)
			hold_signal(sig, info, ucontext);
		break;
	}
	}
	errno = saved_errno;
}

// Takes one of `set` from the signals kept here, if any; outside a signal handler.
static int take_kept_signal(uint64_t set, siginfo_t* info)
{
	uint64_t kept = __atomic_load_n(&t_pending, __ATOMIC_RELAXED) & set;
	if (!kept)
		return 0;
	int sig = __builtin_ctzll(kept) + 1;
	// A host handler may write the same slot meanwhile; nothing faults in between.
	uint64_t all = ~0ULL, old = 0;
	raw_host_syscall(SYS_rt_sigprocmask, SIG_BLOCK, (long)(uintptr_t)&all, (long)(uintptr_t)&old, sizeof(all), 0, 0);
	*info = t_pending_info[sig];
	__atomic_fetch_and(&t_pending, ~EMU_SIGBIT(sig), __ATOMIC_RELAXED);
	raw_host_syscall(SYS_rt_sigprocmask, SIG_SETMASK, (long)(uintptr_t)&old, 0, sizeof(old), 0, 0);
	return sig;
}

void emu_signals_after_fork_child(void)
{
	__atomic_store_n(&t_pending, 0, __ATOMIC_RELAXED);
	t_restart_syscall = false;
}

// A destructor of another key that runs later may still take signals and allocate the block again.
static void free_more_requests(void* block)
{
	free(block);
	t_more_requests = NULL;
}

static void make_more_requests_key(void)
{
	pthread_key_create(&g_more_requests_key, free_more_requests);
}

// The `i`th handler request of this thread; outside a signal handler.
static struct emu_signal_request* request_slot(size_t i)
{
	if (i == 0)
		return &t_request;
	if (!t_more_requests) {
		pthread_once(&g_more_requests_once, make_more_requests_key);
		t_more_requests = calloc(GUEST_MAX_REQUESTS - 1, sizeof(*t_more_requests));
		if (!t_more_requests) {
			fprintf(stderr, "[mldr/emu] fatal: out of memory for nested signal frames\n");
			abort();
		}
		pthread_setspecific(g_more_requests_key, t_more_requests);
	}
	return &t_more_requests[i - 1];
}

static void fill_request(struct emu_signal_request* request, int sig, const siginfo_t* info,
	const struct emu_guest_sigaction* action, uint64_t old_mask)
{
	memset(request, 0, sizeof(*request));
	request->sig = sig;
	request->old_mask = old_mask;
	request->action = *action;
	apply_default_restorer32(&request->action);
	request->altstack = t_guest_altstack;
	memcpy(request->info, info, sizeof(request->info));
}

// Linux takes every signal it can before returning to user mode, each frame on top of the last, so the last
// taken runs first; a wait's set lets in the first, and the caller's comes back with the outermost frame.
static bool take_pending_signal_into(const struct emu_signal_request** out_req)
{
	bool waited = t_wait_interrupted;
	t_wait_interrupted = false;
	// The common case costs no syscall.
	if (!__atomic_load_n(&t_pending, __ATOMIC_RELAXED))
		return false;
	uint64_t old_mask = guest_mask();
	uint64_t blocked = waited ? t_wait_mask : old_mask;
	struct emu_signal_request* outer = NULL;
	size_t taken = 0;
	while (taken < GUEST_MAX_REQUESTS) {
		siginfo_t info;
		int sig = take_kept_signal(~blocked, &info);
		if (!sig)
			break;

		pthread_mutex_lock(&g_guest_sigactions_lock);
		struct emu_guest_sigaction action = load_guest_action(sig);
		if (action.handler > GUEST_SIG_IGN)
			reset_after_one_delivery(sig, &action);
		pthread_mutex_unlock(&g_guest_sigactions_lock);
		if (action.handler == GUEST_SIG_IGN)
			continue;
		if (action.handler == GUEST_SIG_DFL) {
			take_default_action(sig, NULL);
			continue;
		}

		struct emu_signal_request* request = request_slot(taken++);
		fill_request(request, sig, &info, &action, old_mask);
		if (outer)
			outer->nested = request;
		else
			*out_req = request;
		outer = request;
		blocked = old_mask = handler_mask(sig, &action, blocked);
	}
	if (!outer)
		return false;
	set_guest_mask(blocked);
	return true;
}

#if DARLING_EMU_GUEST_X86_64
static bool take_pending_signal(struct emu_x86_64_state* state)
{
	return take_pending_signal_into(&state->signal_request);
}
#endif

static long install_host_handler(int sig, uint64_t guest_flags)
{
	// Runs on the backend's signal stack with every signal but the JIT's blocked; the mask the guest handler
	// runs with is set in the context it returns to.
	struct host_ksigaction act = {
		.handler = (uint64_t)(uintptr_t)emu_host_signal_handler,
		.flags = SA_SIGINFO | SA_ONSTACK | (guest_flags & (SA_RESTART | SA_NOCLDSTOP | SA_NOCLDWAIT)),
		.mask = ~EMU_BACKEND_SIGNALS,
	};
	return host_rt_sigaction(sig, &act);
}

bool emu_backend_abi_matches(emu_abi_version_fn_t backend_version)
{
	return backend_version && backend_version() == EMU_BACKEND_ABI_VERSION;
}

void emu_signals_set_hooks(emu_signal_preempt_fn_t preempt, emu_signal_deliver_fn_t deliver,
	emu_signal_return_fn_t sigreturn)
{
	g_signal_preempt = preempt;
	g_signal_deliver = deliver;
	g_signal_return = sigreturn;
	for (int sig = 1; sig < GUEST_NSIG; sig++) {
		if (signal_owned_by_jit(sig) && install_host_handler(sig, SA_RESTART) != 0) {
			fprintf(stderr, "[mldr/emu] fatal: cannot install the host handler for signal %d\n", sig);
			abort();
		}
	}
}

long emu_guest_rt_sigaction_struct(int sig, const struct emu_guest_sigaction* new_act,
	struct emu_guest_sigaction* old_act)
{
	if (sig <= 0 || sig >= GUEST_NSIG || (new_act && (sig == SIGKILL || sig == SIGSTOP)))
		return -EINVAL;
	if (new_act && new_act->handler > GUEST_SIG_IGN && !g_signal_deliver)
		return -ENOSYS;

	pthread_mutex_lock(&g_guest_sigactions_lock);
	struct emu_guest_sigaction previous = load_guest_action(sig);
	long ret = 0;
	if (new_act) {
		// The table first: a signal reaching the host handler must find the action it was installed for.
		store_guest_action(sig, new_act);
		if (!signal_owned_by_jit(sig)) {
			if (new_act->handler <= GUEST_SIG_IGN) {
				struct host_ksigaction host = {
					.handler = new_act->handler,
					.flags = new_act->flags & (SA_NOCLDSTOP | SA_NOCLDWAIT),
				};
				ret = host_rt_sigaction(sig, &host);
			} else {
				ret = install_host_handler(sig, new_act->flags);
			}
		}
		if (ret != 0)
			store_guest_action(sig, &previous);
	}
	pthread_mutex_unlock(&g_guest_sigactions_lock);

	if (ret == 0 && old_act)
		*old_act = previous;
	return ret;
}

#if DARLING_EMU_GUEST_X86_64
static long guest_rt_sigaction(long sig, uintptr_t new_action, uintptr_t old_action, long sigsetsize)
{
	if (sig <= 0 || sig >= GUEST_NSIG || (new_action && (sig == SIGKILL || sig == SIGSTOP)))
		return -EINVAL;
	if (sigsetsize != sizeof(uint64_t))
		return -EINVAL;

	struct emu_guest_sigaction requested, previous;
	if (new_action) {
		long rc = emu_copy_from_guest(&requested, (void*)new_action, sizeof(requested));
		if (rc != 0)
			return rc;
	}
	long ret = emu_guest_rt_sigaction_struct((int)sig, new_action ? &requested : NULL, old_action ? &previous : NULL);
	if (ret == 0 && old_action)
		ret = emu_copy_to_guest((void*)old_action, &previous, sizeof(previous));
	return ret;
}
#endif

// The guest's blocked set is kept here in full; the host blocks the same less the JIT's signals (a fault in
// generated code with its signal blocked would kill the process instead of being handled).
static long guest_rt_sigprocmask(long how, uintptr_t new_set, uintptr_t old_set, long sigsetsize)
{
	if (sigsetsize != sizeof(uint64_t))
		return -EINVAL;

	uint64_t old = guest_mask();
	if (new_set) {
		uint64_t mask;
		long rc = emu_copy_from_guest(&mask, (void*)new_set, sizeof(mask));
		if (rc != 0)
			return rc;
		if (how == SIG_BLOCK)
			mask = old | mask;
		else if (how == SIG_UNBLOCK)
			mask = old & ~mask;
		else if (how != SIG_SETMASK)
			return -EINVAL;
		set_guest_mask(mask);
	}
	if (old_set)
		return emu_copy_to_guest((void*)old_set, &old, sizeof(old));
	return 0;
}

// The host's pending set, and the signals waiting here for the guest.
static long guest_rt_sigpending(uintptr_t set, long sigsetsize)
{
	if (sigsetsize != sizeof(uint64_t))
		return -EINVAL;
	uint64_t pending = 0;
	long ret = raw_host_syscall(SYS_rt_sigpending, (long)(uintptr_t)&pending, sizeof(pending), 0, 0, 0, 0);
	if (ret != 0)
		return ret;
	pending |= __atomic_load_n(&t_pending, __ATOMIC_RELAXED);
	return emu_copy_to_guest((void*)set, &pending, sizeof(pending));
}

#if DARLING_EMU_GUEST_X86_64
static long read_guest_sigset(uintptr_t set, long sigsetsize, uint64_t* mask)
{
	if (sigsetsize != sizeof(uint64_t))
		return -EINVAL;
	return emu_copy_from_guest(mask, (const void*)set, sizeof(*mask));
}
#endif

// Makes the host syscall `nr`, which waits with a temporary blocked set: the guest's is `wait`, and the
// host's version of it goes to `*host_mask`, where `args` point. A signal kept here that `wait` lets in ends
// the wait at once, as a pending one does on Linux. Everything stays blocked on the host until the kernel
// installs the wait's set, so that no signal can be kept here unseen in between.
static long guest_masked_wait(long nr, const long args[6], uint64_t wait, uint64_t* host_mask)
{
	uint64_t old = guest_mask();
	uint64_t all = ~0ULL;
	raw_host_syscall(SYS_rt_sigprocmask, SIG_SETMASK, (long)(uintptr_t)&all, 0, sizeof(all), 0, 0);
	wait = unblockable(wait);
	t_guest_blocked_jit_signals = wait & EMU_BACKEND_SIGNALS;
	*host_mask = wait & ~EMU_BACKEND_SIGNALS;
	long ret = -EINTR;
	if (!(__atomic_load_n(&t_pending, __ATOMIC_RELAXED) & ~wait))
		ret = guest_host_syscall(nr, args[0], args[1], args[2], args[3], args[4], args[5]);
	if (ret == -EINTR) {
		// The host handler blocks everything, so the kernel ended the wait after one signal: let the others
		// the wait admits reach it too, so that each gets a frame before the wait returns, as on Linux.
		raw_host_syscall(SYS_rt_sigprocmask, SIG_SETMASK, (long)(uintptr_t)host_mask, 0, sizeof(*host_mask), 0, 0);
	}
	set_guest_mask(old);
	if (ret == -EINTR) {
		t_wait_interrupted = true;
		t_wait_mask = wait;
	}
	return ret;
}

// Pending signals survive execve: kept ones the guest blocks go back to the kernel, and those it can take
// run first. Everything stays blocked meanwhile, so a signal arriving now waits in the kernel, not here.
static long guest_execve(long path, long argv, long envp)
{
	uint64_t blocked = guest_mask();
	uint64_t host = unblockable(blocked) & ~EMU_BACKEND_SIGNALS;
	uint64_t all = ~0ULL;
	raw_host_syscall(SYS_rt_sigprocmask, SIG_SETMASK, (long)(uintptr_t)&all, 0, sizeof(all), 0, 0);
	if (__atomic_load_n(&t_pending, __ATOMIC_RELAXED) & ~blocked) {
		raw_host_syscall(SYS_rt_sigprocmask, SIG_SETMASK, (long)(uintptr_t)&host, 0, sizeof(host), 0, 0);
		t_restart_syscall = true;
		return -EINTR;
	}
	long pid = raw_host_syscall(SYS_getpid, 0, 0, 0, 0, 0, 0);
	long tid = raw_host_syscall(SYS_gettid, 0, 0, 0, 0, 0, 0);
	siginfo_t info;
	int sig;
	while ((sig = take_kept_signal(blocked & ~EMU_BACKEND_SIGNALS, &info)) != 0) {
		if (raw_host_syscall(SYS_rt_tgsigqueueinfo, pid, tid, sig, (long)(uintptr_t)&info, 0, 0) != 0)
			raw_host_syscall(SYS_tgkill, pid, tid, sig, 0, 0, 0);
	}
	return emu_guest_exec_svc(path, argv, envp, &host);
}

// Each guest thread's alternate signal stack, as Linux keeps it; `guest_sp` is the caller's stack pointer.
long emu_guest_sigaltstack_struct(const struct emu_guest_stack* new_ss, struct emu_guest_stack* old_ss, uint64_t guest_sp)
{
	struct emu_guest_stack* current = &t_guest_altstack;
	bool on_stack = !(current->flags & EMU_GUEST_SS_DISABLE)
		&& guest_sp > current->sp && guest_sp - current->sp <= current->size;
	struct emu_guest_stack old = *current;
	old.flags = on_stack ? EMU_GUEST_SS_ONSTACK : (current->flags & EMU_GUEST_SS_DISABLE);

	if (new_ss) {
		if (on_stack)
			return -EPERM;
		// SS_AUTODISARM is not implemented.
		int mode = new_ss->flags;
		if (mode != 0 && mode != EMU_GUEST_SS_ONSTACK && mode != EMU_GUEST_SS_DISABLE)
			return -EINVAL;
		if (mode == EMU_GUEST_SS_DISABLE) {
			memset(current, 0, sizeof(*current));
			current->flags = EMU_GUEST_SS_DISABLE;
		} else {
			if (new_ss->size < GUEST_MINSIGSTKSZ)
				return -ENOMEM;
			current->sp = new_ss->sp;
			current->size = new_ss->size;
			current->flags = 0;
		}
	}

	if (old_ss)
		*old_ss = old;
	return 0;
}

#if DARLING_EMU_GUEST_X86_64
static long guest_sigaltstack(uintptr_t new_stack, uintptr_t old_stack, uint64_t guest_sp)
{
	struct emu_guest_stack requested, old;
	if (new_stack) {
		long rc = emu_copy_from_guest(&requested, (const void*)new_stack, sizeof(requested));
		if (rc != 0)
			return rc;
	}
	long ret = emu_guest_sigaltstack_struct(new_stack ? &requested : NULL, old_stack ? &old : NULL, guest_sp);
	if (ret == 0 && old_stack)
		return emu_copy_to_guest((void*)old_stack, &old, sizeof(old));
	return ret;
}
#endif

// x86_64 and arm64 Linux number four of the open flags differently. The guest uses the x86_64 values.
#define X86_O_DIRECT     0040000L
#define X86_O_LARGEFILE  0100000L
#define X86_O_DIRECTORY  0200000L
#define X86_O_NOFOLLOW   0400000L
#define ARM64_O_DIRECTORY 0040000L
#define ARM64_O_NOFOLLOW  0100000L
#define ARM64_O_DIRECT    0200000L
#define ARM64_O_LARGEFILE 0400000L
#define OPEN_FLAGS_DIFFERENT (X86_O_DIRECT | X86_O_LARGEFILE | X86_O_DIRECTORY | X86_O_NOFOLLOW)

#if defined(__aarch64__)
static long open_flags_x86_to_host(long flags)
{
	long out = flags & ~OPEN_FLAGS_DIFFERENT;
	if (flags & X86_O_DIRECT)
		out |= ARM64_O_DIRECT;
	if (flags & X86_O_LARGEFILE)
		out |= ARM64_O_LARGEFILE;
	if (flags & X86_O_DIRECTORY)
		out |= ARM64_O_DIRECTORY;
	if (flags & X86_O_NOFOLLOW)
		out |= ARM64_O_NOFOLLOW;
	return out;
}

static long open_flags_host_to_x86(long flags)
{
	long out = flags & ~OPEN_FLAGS_DIFFERENT;
	if (flags & ARM64_O_DIRECT)
		out |= X86_O_DIRECT;
	if (flags & ARM64_O_LARGEFILE)
		out |= X86_O_LARGEFILE;
	if (flags & ARM64_O_DIRECTORY)
		out |= X86_O_DIRECTORY;
	if (flags & ARM64_O_NOFOLLOW)
		out |= X86_O_NOFOLLOW;
	return out;
}
#else
// an x86_64 host has the x86 values
static long open_flags_x86_to_host(long flags)
{
	return flags;
}

static long open_flags_host_to_x86(long flags)
{
	return flags;
}
#endif

long emu_guest_host_syscall(long nr, long a1, long a2, long a3, long a4, long a5, long a6)
{
	return guest_host_syscall(nr, a1, a2, a3, a4, a5, a6);
}

long emu_open_flags_x86_to_host(long flags)
{
	return open_flags_x86_to_host(flags);
}

long emu_host_syscall(long nr, long a1, long a2, long a3, long a4, long a5, long a6)
{
	return raw_host_syscall(nr, a1, a2, a3, a4, a5, a6);
}

long emu_open_flags_host_to_x86(long flags)
{
	return open_flags_host_to_x86(flags);
}

long emu_guest_rt_sigprocmask(long how, uintptr_t new_set, uintptr_t old_set, long sigsetsize)
{
	return guest_rt_sigprocmask(how, new_set, old_set, sigsetsize);
}

long emu_guest_rt_sigreturn(uint8_t* frame_restored)
{
	if (!g_signal_return)
		return -ENOSYS;
	uint64_t mask = 0;
	int restored = g_signal_return(&mask); // does not return for a handler of emulated code
	if (restored == 1) {
		set_guest_mask(mask);
		*frame_restored = 1;
		return 0;
	}
	// An unreadable frame: the kernel answers with SIGSEGV.
	siginfo_t info;
	memset(&info, 0, sizeof(info));
	info.si_signo = SIGSEGV;
	info.si_code = SI_KERNEL;
	pend_signal(SIGSEGV, &info);
	return restored;
}

long emu_guest_rt_sigpending(uintptr_t set, long sigsetsize)
{
	return guest_rt_sigpending(set, sigsetsize);
}

long emu_guest_rt_sigsuspend(uint64_t wait_mask)
{
	uint64_t host_mask;
	return guest_masked_wait(SYS_rt_sigsuspend, (long[6]){ (long)(uintptr_t)&host_mask, 8 }, wait_mask, &host_mask);
}

long emu_guest_masked_wait(long nr, const long args[6], uint64_t wait, uint64_t* host_mask)
{
	return guest_masked_wait(nr, args, wait, host_mask);
}

void emu_guest_set_wait_timeout_left(long timeout_ms)
{
	if (t_wait_interrupted)
		t_wait_timeout_left = timeout_ms;
}

long emu_guest_take_wait_timeout_left(void)
{
	long left = t_wait_timeout_left;
	t_wait_timeout_left = -1;
	return left;
}

int emu_guest_take_kept_signal(uint64_t set, siginfo_t* info)
{
	return take_kept_signal(set, info);
}

long emu_guest_execve(long path, long argv, long envp)
{
	return guest_execve(path, argv, envp);
}

void emu_guest_syscall_release_held(void)
{
	if (t_held_signals)
		release_held_signals();
}

void emu_guest_syscall_reset(void)
{
	t_restart_syscall = false;
	t_wait_interrupted = false;
	t_wait_timeout_left = -1;
}

bool emu_guest_syscall_finish(long ret, uint8_t unwind_thread, uint8_t frame_restored,
	const struct emu_signal_request** out_req)
{
	bool restart = t_restart_syscall && ret == -EINTR;
	bool waited = t_wait_interrupted;
	t_restart_syscall = false;
	if (unwind_thread) {
		t_wait_interrupted = false;
		return true;
	}
	if (take_pending_signal_into(out_req)) {
		t_request.restart_syscall = restart && !waited && !frame_restored;
		return true;
	}
	return !restart && !waited;
}

// A fault of the guest's own code that a backend that runs it without the host's signals found (an access of memory that
// is not there, an illegal instruction): `sig` with `info` is for the guest's handler, and the handler's request is
// made as for a signal taken at a syscall return. Like Linux, the fault is never held back: with no handler, an ignored
// signal or a blocked one, there is no request and the caller applies the default action.
bool emu_guest_fault_request(int sig, const siginfo_t* info, const struct emu_signal_request** out_req)
{
	uint64_t mask = guest_mask();
	pthread_mutex_lock(&g_guest_sigactions_lock);
	struct emu_guest_sigaction action = load_guest_action(sig);
	bool handled = action.handler > GUEST_SIG_IGN && !(mask & EMU_SIGBIT(sig));
	if (handled)
		reset_after_one_delivery(sig, &action);
	pthread_mutex_unlock(&g_guest_sigactions_lock);
	if (!handled)
		return false;
	struct emu_signal_request* request = request_slot(0);
	fill_request(request, sig, info, &action, mask);
	*out_req = request;
	set_guest_mask(handler_mask(sig, &action, mask));
	return true;
}

// The x86_64 guest's syscalls (an aarch64 host's FEX backend). The rest of this file, the guest signal layer, is
// shared with the 32-bit guests.
#if DARLING_EMU_GUEST_X86_64
static long dispatch_syscall(struct emu_x86_64_state* state)
{
	uint64_t nr = state->rax;

	if (nr >= DARLING_EMU_ELFCALL_SYSCALL_BASE &&
	    nr < DARLING_EMU_ELFCALL_SYSCALL_BASE + DARLING_EMU_ELFCALL_COUNT) {
		return emu_elfcalls_dispatch((uint32_t)(nr - DARLING_EMU_ELFCALL_SYSCALL_BASE), state);
	}

	if (nr >= DARLING_EMU_DLSYM_SYSCALL_BASE &&
	    nr < DARLING_EMU_DLSYM_SYSCALL_BASE + DARLING_EMU_DLSYM_MAX_SLOTS) {
		return emu_dlsym_dispatch((uint32_t)(nr - DARLING_EMU_DLSYM_SYSCALL_BASE), state);
	}

	long a1 = (long)state->rdi;
	long a2 = (long)state->rsi;
	long a3 = (long)state->rdx;
	long a4 = (long)state->r10;
	long a5 = (long)state->r8;
	long a6 = (long)state->r9;
	long ret = -ENOSYS;

	switch (nr) {
		case 13: // rt_sigaction
			ret = guest_rt_sigaction(a1, (uintptr_t)a2, (uintptr_t)a3, a4);
			break;

		case 14: // rt_sigprocmask
			ret = guest_rt_sigprocmask(a1, (uintptr_t)a2, (uintptr_t)a3, a4);
			break;

		case 15: // rt_sigreturn
			ret = emu_guest_rt_sigreturn(&state->frame_restored);
			break;

		case 128: { // rt_sigtimedwait: a signal kept here counts as pending
			uint64_t set;
			ret = a4 == sizeof(uint64_t) ? emu_copy_from_guest(&set, (void*)a1, sizeof(set)) : -EINVAL;
			if (ret != 0)
				break;
			siginfo_t info;
			int sig = take_kept_signal(set, &info);
			if (sig) {
				ret = a2 ? emu_copy_to_guest((void*)a2, &info, sizeof(info)) : 0;
				if (ret == 0)
					ret = sig;
			} else {
				ret = guest_host_syscall(SYS_rt_sigtimedwait, a1, a2, a3, a4, 0, 0);
			}
			break;
		}

		case 127: // rt_sigpending
			ret = guest_rt_sigpending((uintptr_t)a1, a2);
			break;

		case 130: { // rt_sigsuspend(mask, sigsetsize)
			uint64_t wait, host_mask;
			ret = read_guest_sigset((uintptr_t)a1, a2, &wait);
			if (ret == 0)
				ret = guest_masked_wait(SYS_rt_sigsuspend, (long[6]){ (long)(uintptr_t)&host_mask, 8 }, wait, &host_mask);
			break;
		}

		case 270: { // pselect6: the last argument points to { mask, sigsetsize }
			uint64_t data[2] = { 0, 0 };
			if (a6)
				ret = emu_copy_from_guest(data, (const void*)(uintptr_t)a6, sizeof(data));
			if (a6 && ret != 0)
				break;
			if (!data[0]) {
				ret = guest_host_syscall(SYS_pselect6, a1, a2, a3, a4, a5, a6);
				break;
			}
			uint64_t wait, host_mask;
			ret = read_guest_sigset((uintptr_t)data[0], (long)data[1], &wait);
			uint64_t host_data[2] = { (uint64_t)(uintptr_t)&host_mask, 8 };
			if (ret == 0)
				ret = guest_masked_wait(SYS_pselect6, (long[6]){ a1, a2, a3, a4, a5, (long)(uintptr_t)host_data }, wait, &host_mask);
			break;
		}

		case 271: { // ppoll(fds, nfds, timeout, mask, sigsetsize)
			if (!a4) {
				ret = guest_host_syscall(SYS_ppoll, a1, a2, a3, 0, a5, 0);
				break;
			}
			uint64_t wait, host_mask;
			ret = read_guest_sigset((uintptr_t)a4, a5, &wait);
			if (ret == 0)
				ret = guest_masked_wait(SYS_ppoll, (long[6]){ a1, a2, a3, (long)(uintptr_t)&host_mask, 8 }, wait, &host_mask);
			break;
		}

		case 59: // execve
			ret = guest_execve(a1, a2, a3);
			break;

		case 131: // sigaltstack
			ret = guest_sigaltstack((uintptr_t)a1, (uintptr_t)a2, state->rsp);
			break;

		case 158: // arch_prctl
			if (a1 == X86_ARCH_SET_GS) {
				state->gs_base = (uint64_t)a2;
				emu_set_current_thread_gs_base((uint64_t)a2);
				ret = 0;
			} else if (a1 == X86_ARCH_GET_GS) {
				ret = emu_copy_to_guest((void*)(uintptr_t)a2, &state->gs_base, sizeof(state->gs_base));
			} else if (a1 == X86_ARCH_SET_FS) {
				state->fs_base = (uint64_t)a2;
				ret = 0;
			} else if (a1 == X86_ARCH_GET_FS) {
				ret = emu_copy_to_guest((void*)(uintptr_t)a2, &state->fs_base, sizeof(state->fs_base));
			} else {
				ret = -EINVAL;
			}
			break;

		case 2: // open -> openat(AT_FDCWD, path, flags, mode)
			ret = guest_host_syscall(56, AT_FDCWD, a1, open_flags_x86_to_host(a2), a3, 0, 0);
			break;
		case 257: // openat
			ret = guest_host_syscall(56, a1, a2, open_flags_x86_to_host(a3), a4, 0, 0);
			break;
		case 72: // fcntl: the file status flags use the host numbering
			if (a2 == F_SETFL) {
				ret = raw_host_syscall(25, a1, a2, open_flags_x86_to_host(a3), 0, 0, 0);
			} else {
				ret = raw_host_syscall(25, a1, a2, a3, 0, 0, 0);
				if (a2 == F_GETFL && ret >= 0)
					ret = open_flags_host_to_x86(ret);
			}
			break;
		case 63: { // uname: the guest is an x86_64 program, so it is told so (`uname -m` comes from here)
			struct utsname host_name;
			ret = raw_host_syscall(160, (long)(uintptr_t)&host_name, 0, 0, 0, 0, 0);
			if (ret == 0) {
				memset(host_name.machine, 0, sizeof(host_name.machine));
				strcpy(host_name.machine, "x86_64");
				ret = emu_copy_to_guest((void*)(uintptr_t)a1, &host_name, sizeof(host_name));
			}
			break;
		}
		case 66: { // semctl(semid, semnum, cmd, arg)
			if ((int)a3 != IPC_STAT) {
				ret = guest_host_syscall(191, a1, a2, a3, a4, 0, 0);
				break;
			}
			struct arm64_semid_ds host_ds;
			ret = guest_host_syscall(191, a1, a2, a3, (long)(uintptr_t)&host_ds, 0, 0);
			if (ret == 0) {
				struct x86_64_semid_ds guest_ds = { .sem_otime = host_ds.sem_otime,
					.sem_ctime = host_ds.sem_ctime, .sem_nsems = host_ds.sem_nsems };
				memcpy(guest_ds.sem_perm, host_ds.sem_perm, sizeof(guest_ds.sem_perm));
				ret = emu_copy_to_guest((void*)(uintptr_t)a4, &guest_ds, sizeof(guest_ds));
			}
			break;
		}
		case 111: // getpgrp -> getpgid(0)
			ret = raw_host_syscall(155, 0, 0, 0, 0, 0, 0);
			break;
		case 253: // inotify_init -> inotify_init1(0)
			ret = raw_host_syscall(26, 0, 0, 0, 0, 0, 0);
			break;
		case 284: // eventfd(count) -> eventfd2(count, 0)
			ret = raw_host_syscall(19, a1, 0, 0, 0, 0, 0);
			break;
		case 289: { // signalfd4(fd, mask, sigsetsize, flags)
			uint64_t mask;
			ret = a3 == sizeof(mask) ? emu_copy_from_guest(&mask, (const void*)(uintptr_t)a2, sizeof(mask)) : -EINVAL;
			if (ret != 0)
				break;
			mask &= ~EMU_BACKEND_SIGNALS;
			ret = raw_host_syscall(74, a1, (long)(uintptr_t)&mask, sizeof(mask), a4, 0, 0);
			break;
		}
		case 300: // fanotify_init: the second argument holds open flags
			ret = raw_host_syscall(262, a1, open_flags_x86_to_host(a2), 0, 0, 0, 0);
			break;
		case 304: // open_by_handle_at
			ret = guest_host_syscall(265, a1, a2, open_flags_x86_to_host(a3), 0, 0, 0);
			break;
		case 85: // creat -> openat(AT_FDCWD, path, O_CREAT|O_WRONLY|O_TRUNC, mode)
			ret = guest_host_syscall(56, AT_FDCWD, a1, O_CREAT | O_WRONLY | O_TRUNC, a2, 0, 0);
			break;
		case 21: // access -> faccessat(AT_FDCWD, path, mode, 0)
			ret = raw_host_syscall(48, AT_FDCWD, a1, a2, 0, 0, 0);
			break;
		case 22: // pipe -> pipe2(fds, 0)
			ret = raw_host_syscall(59, a1, 0, 0, 0, 0, 0);
			break;
		case 33: // dup2(oldfd, newfd)
			if (a1 == a2) {
				long check = raw_host_syscall(25, a1, F_GETFD, 0, 0, 0, 0);
				ret = (check < 0) ? -EBADF : a1;
			} else {
				ret = raw_host_syscall(24, a1, a2, 0, 0, 0, 0);
			}
			break;
		case 7: { // poll(fds, nfds, timeout_ms) -> ppoll
			struct timespec ts;
			struct timespec* tsp = NULL;
			int timeout_ms = (int)a3;
			if (timeout_ms >= 0) {
				ts.tv_sec = timeout_ms / 1000;
				ts.tv_nsec = (long)(timeout_ms % 1000) * 1000000L;
				tsp = &ts;
			}
			ret = guest_host_syscall(73, a1, a2, (long)(uintptr_t)tsp, 0, 0, 0);
			break;
		}
		case 4: // stat(path, statbuf)
		case 6: { // lstat(path, statbuf)
			struct emu_host_kernel_stat host_st;
			int flags = (nr == 6) ? AT_SYMLINK_NOFOLLOW : 0;
			ret = raw_host_syscall(79, AT_FDCWD, a1, (long)(uintptr_t)&host_st, flags, 0, 0);
			if (ret == 0)
				ret = copy_host_stat_to_guest(&host_st, (uintptr_t)a2);
			break;
		}
		case 5: { // fstat(fd, statbuf)
			struct emu_host_kernel_stat host_st;
			ret = raw_host_syscall(80, a1, (long)(uintptr_t)&host_st, 0, 0, 0, 0);
			if (ret == 0)
				ret = copy_host_stat_to_guest(&host_st, (uintptr_t)a2);
			break;
		}
		case 262: { // newfstatat(dfd, path, statbuf, flag)
			struct emu_host_kernel_stat host_st;
			ret = raw_host_syscall(79, a1, a2, (long)(uintptr_t)&host_st, a4, 0, 0);
			if (ret == 0)
				ret = copy_host_stat_to_guest(&host_st, (uintptr_t)a3);
			break;
		}
		case 82: // rename -> renameat2(AT_FDCWD, old, AT_FDCWD, new, 0)
			ret = raw_host_syscall(276, AT_FDCWD, a1, AT_FDCWD, a2, 0, 0);
			break;
		case 83: // mkdir -> mkdirat(AT_FDCWD, path, mode)
			ret = raw_host_syscall(34, AT_FDCWD, a1, a2, 0, 0, 0);
			break;
		case 84: // rmdir -> unlinkat(AT_FDCWD, path, AT_REMOVEDIR)
			ret = raw_host_syscall(35, AT_FDCWD, a1, AT_REMOVEDIR, 0, 0, 0);
			break;
		case 86: // link -> linkat(AT_FDCWD, old, AT_FDCWD, new, 0)
			ret = raw_host_syscall(37, AT_FDCWD, a1, AT_FDCWD, a2, 0, 0);
			break;
		case 87: // unlink -> unlinkat(AT_FDCWD, path, 0)
			ret = raw_host_syscall(35, AT_FDCWD, a1, 0, 0, 0, 0);
			break;
		case 88: // symlink -> symlinkat(target, AT_FDCWD, linkpath)
			ret = raw_host_syscall(36, a1, AT_FDCWD, a2, 0, 0, 0);
			break;
		case 89: // readlink -> readlinkat(AT_FDCWD, path, buf, bufsiz)
			ret = raw_host_syscall(78, AT_FDCWD, a1, a2, a3, 0, 0);
			break;
		case 90: // chmod -> fchmodat(AT_FDCWD, path, mode, 0)
			ret = raw_host_syscall(53, AT_FDCWD, a1, a2, 0, 0, 0);
			break;
		case 92: // chown -> fchownat(AT_FDCWD, path, owner, group, 0)
			ret = raw_host_syscall(54, AT_FDCWD, a1, a2, a3, 0, 0);
			break;
		case 94: // lchown -> fchownat(AT_FDCWD, path, owner, group, AT_SYMLINK_NOFOLLOW)
			ret = raw_host_syscall(54, AT_FDCWD, a1, a2, a3, AT_SYMLINK_NOFOLLOW, 0);
			break;
		case 213: // epoll_create(size) -> epoll_create1(0)
			ret = (a1 <= 0) ? -EINVAL : raw_host_syscall(20, 0, 0, 0, 0, 0, 0);
			break;
		case 233: { // epoll_ctl(epfd, op, fd, event)
			struct epoll_event host_ev;
			struct epoll_event* host_ev_ptr = NULL;
			if (a2 != EPOLL_CTL_DEL) {
				struct x86_64_epoll_event guest_ev;
				int copy_rc = emu_copy_from_guest(&guest_ev, (const void*)(uintptr_t)a4, sizeof(guest_ev));
				if (copy_rc != 0) {
					ret = copy_rc;
					break;
				}
				host_ev.events = guest_ev.events;
				host_ev.data.u64 = guest_ev.data;
				host_ev_ptr = &host_ev;
			}
			ret = raw_host_syscall(21, a1, a2, a3, (long)(uintptr_t)host_ev_ptr, 0, 0);
			break;
		}
		case 56:  // clone
		case 435: // clone3
			// Thread creation in Darling is handled via the darling_thread_create ELF call
			// (bsdthread_create), and process fork via native_fork. Direct host clone/clone3
			// from emulated code cannot safely initialize the backend's execution context or Darling
			// Mach thread state. Return -ENOSYS so callers fail cleanly rather than creating
			// unmanaged host threads or corrupted state.
			ret = -ENOSYS;
			break;
		case 232: // epoll_wait
		case 281: { // epoll_pwait
			int maxevents = (int)a3;
			if (maxevents <= 0) {
				ret = -EINVAL;
				break;
			}
			struct epoll_event stack_evs[64];
			struct epoll_event* host_evs = stack_evs;
			size_t alloc_sz = 0;
			if (maxevents > 64) {
				alloc_sz = (size_t)maxevents * sizeof(struct epoll_event);
				host_evs = mmap(NULL, alloc_sz, PROT_READ | PROT_WRITE,
					MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
				if (host_evs == MAP_FAILED) {
					ret = -ENOMEM;
					break;
				}
			}
			if (nr == 281 && a5) {
				uint64_t wait, host_mask;
				ret = read_guest_sigset((uintptr_t)a5, a6, &wait);
				struct timespec start, end;
				clock_gettime(CLOCK_MONOTONIC, &start);
				if (ret == 0)
					ret = guest_masked_wait(22, (long[6]){ a1, (long)(uintptr_t)host_evs, maxevents, a4,
						(long)(uintptr_t)&host_mask, 8 }, wait, &host_mask);
				clock_gettime(CLOCK_MONOTONIC, &end);
				if (t_wait_interrupted && (int)a4 >= 0) {
					long long elapsed_ns = (end.tv_sec - start.tv_sec) * 1000000000LL + (end.tv_nsec - start.tv_nsec);
					long long left_ns = (long long)(int)a4 * 1000000LL - elapsed_ns;
					t_wait_timeout_left = left_ns > 0 ? (long)(left_ns / 1000000LL) : 0;
				}
			} else {
				ret = guest_host_syscall(22, a1, (long)(uintptr_t)host_evs, maxevents, a4, 0, 8);
			}
			if (ret > 0) {
				struct x86_64_epoll_event stack_guest_evs[64];
				struct x86_64_epoll_event* guest_evs = stack_guest_evs;
				size_t guest_alloc_sz = 0;
				if (ret > 64) {
					guest_alloc_sz = (size_t)ret * sizeof(struct x86_64_epoll_event);
					guest_evs = mmap(NULL, guest_alloc_sz, PROT_READ | PROT_WRITE,
						MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
					if (guest_evs == MAP_FAILED) {
						if (alloc_sz > 0)
							munmap(host_evs, alloc_sz);
						ret = -ENOMEM;
						break;
					}
				}
				for (long i = 0; i < ret; i++) {
					guest_evs[i].events = host_evs[i].events;
					guest_evs[i].data = host_evs[i].data.u64;
				}
				int copy_rc = emu_copy_to_guest((void*)(uintptr_t)a2, guest_evs,
					(size_t)ret * sizeof(struct x86_64_epoll_event));
				if (guest_alloc_sz > 0)
					munmap(guest_evs, guest_alloc_sz);
				if (copy_rc != 0)
					ret = copy_rc;
			}
			if (alloc_sz > 0)
				munmap(host_evs, alloc_sz);
			break;
		}
		default: {
			int arm64_nr = map_x86_64_nr_to_arm64(nr);
			if (arm64_nr >= 0) {
				long old_brk = (nr == 12 && a1) ? raw_host_syscall(arm64_nr, 0, 0, 0, 0, 0, 0) : 0;
				if (nr == 25) // mremap: restore original PROT_WRITE on SMC-tracked pages before moving
					emu_prepare_mremap_code_range((uint64_t)a1, (uint64_t)a2);
				ret = guest_host_syscall(arm64_nr, a1, a2, a3, a4, a5, a6);
				if (ret >= 0) {
					if (nr == 10 || nr == 11) // mprotect, munmap
						emu_invalidate_code_range((uint64_t)a1, (uint64_t)a2);
					else if (nr == 9 && ((a4 & MAP_FIXED) || (a3 & PROT_EXEC))) // mmap
						emu_invalidate_code_range((uint64_t)ret, (uint64_t)a2);
					else if (nr == 25) // mremap
						emu_invalidate_code_range((uint64_t)ret, (uint64_t)a3);
					else if (nr == 12 && a1 && old_brk > ret) { // brk shrink: invalidate only unmapped whole pages
						const uint64_t page = (uint64_t)sysconf(_SC_PAGESIZE);
						const uint64_t new_end = ((uint64_t)ret + page - 1) & ~(page - 1);
						const uint64_t old_end = ((uint64_t)old_brk + page - 1) & ~(page - 1);
						if (old_end > new_end)
							emu_invalidate_code_range(new_end, old_end - new_end);
					}
				}
			} else {
				ret = -ENOSYS;
			}
			break;
		}
	}

	state->rax = (uint64_t)ret;
	state->unwind_thread = emu_elfcalls_has_pending_terminate() ? 1 : 0;
	return ret;
}

long emu_linux_syscall_dispatch(struct emu_x86_64_state* state)
{
	if (!state)
		return -EINVAL;

	if (t_held_signals)
		release_held_signals();

	struct emu_x86_64_state entry = *state;
	for (;;) {
		t_restart_syscall = false;
		t_wait_interrupted = false;
		t_wait_timeout_left = -1;
		long ret = dispatch_syscall(state);
		bool restart = t_restart_syscall && ret == -EINTR;
		// A wait ended by a signal returns EINTR after its handler, never made again.
		bool waited = t_wait_interrupted;
		t_restart_syscall = false;
		if (state->unwind_thread) {
			t_wait_interrupted = false;
			return ret;
		}
		if (take_pending_signal(state)) {
			t_request.restart_syscall = restart && !waited && !state->frame_restored;
			return ret;
		}
		if (!restart && !waited)
			return ret;
		// Only signals without a handler interrupted it: the syscall goes on, as it would on Linux.
		if (waited && t_wait_timeout_left >= 0)
			entry.r10 = (uint64_t)t_wait_timeout_left;
		*state = entry;
	}
}
#endif // DARLING_EMU_GUEST_X86_64
