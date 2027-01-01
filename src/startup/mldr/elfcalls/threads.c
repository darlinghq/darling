/*
This file is part of Darling.

Copyright (C) 2015-2018 Lubos Dolezel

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

#include "threads.h"
#include <pthread.h>
#include <sys/mman.h>
#include <semaphore.h>
#include <string.h>
#include <stdbool.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include <sys/syscall.h>
#include <setjmp.h>
#include <sys/syscall.h>
#include <sys/socket.h>
#include <stdio.h>
#include <fcntl.h>
#include <errno.h>
#include <limits.h>
#include <linux/futex.h>

#include "dthreads.h"
#include "../loader.h"
#if DARLING_EMU
#include "../emu/emu_bridge.h"
#include "../emu/emu_guest_alloc32.h"
// Which guest the program is (emulated_i386, emulated_ppc); every guest architecture uses it
extern struct load_results mldr_load_results;
#endif
#if DARLING_EMU_COMPAT32
#include "../emu/emu_compat32.h"
#endif
#include "thread_stack.h"
#if DARLING_EMU_GUEST_ARM64
#include "../emu/arm64/emu_arm64.h"
#endif
#if DARLING_EMU_GUEST_PPC
#include "../emu/ppc/emu_ppc.h"
#endif
#if defined(__aarch64__)
#include <stddef.h>
#include <linux/rseq.h>
#endif

#include <darlingserver/rpc.h>

extern int __mldr_create_rpc_socket(void);
extern void __mldr_close_rpc_socket(int socket);
extern int __dserver_main_thread_socket_fd;

// The point of this file is build macOS threads on top of native libc's threads,
// otherwise it would not be possible to make native calls from these threads.

static __thread jmp_buf t_jmpbuf;
static __thread void* t_freeaddr;
static __thread size_t t_freesize;
static __thread int t_server_socket = -1;
static __thread darling_thread_create_callbacks_t t_callbacks = NULL;

struct emu_arm64_thread;

typedef void (*thread_ep)(void**, int, ...);
struct arg_struct
{
	thread_ep entry_point;
	uintptr_t real_entry_point;
	uintptr_t arg1; // `user_arg` for normal threads; `keventlist` for workqueues
	uintptr_t arg2; // `stack_addr` for normal threads; `flags` for workqueues
	uintptr_t arg3; // `flags` for normal threads; `nkevents` for workqueues
	union {
		void* _backwards_compat; // kept around to avoid modifying assembly
		int port;
	};
	unsigned long pth_obj_size;
	void* pth;
	darling_thread_create_callbacks_t callbacks;
#if DARLING_EMU_GUEST_ARM64
	struct emu_arm64_thread* arm64;
	int arm64_start_error;
	uint64_t arm64_signal_mask;
#endif
	uintptr_t stack_bottom;
	uintptr_t stack_addr;
	bool is_workqueue;
	sigset_t sigmask; // the mask the new thread takes once it can handle signals
	int started; // futex: the new thread is done with this structure (its creator waits for that)
};

static void* darling_thread_entry(void* p);

// Lets the creator go on; `args` is on its stack and must not be used afterwards.
static void darling_thread_started(struct arg_struct* args)
{
	__atomic_store_n(&args->started, 1, __ATOMIC_RELEASE);
	// a wake of an address that has been reused meanwhile is a spurious wake-up, which futex waiters expect
	syscall(SYS_futex, &args->started, FUTEX_WAKE_PRIVATE, 1);
}

#ifndef PTHREAD_STACK_MIN
#	define PTHREAD_STACK_MIN 16384
#endif

static inline void *align_16(uintptr_t ptr) {
	return (void *) ((uintptr_t) ptr & ~(uintptr_t) 15);
}

static void* darling_thread_create(unsigned long stack_size, unsigned long pth_obj_size,
				void* entry_point, uintptr_t real_entry_point,
				uintptr_t arg1, uintptr_t arg2, uintptr_t arg3,
				darling_thread_create_callbacks_t callbacks, void* pth, struct emu_arm64_thread* arm64)
{
#if !DARLING_EMU_GUEST_ARM64
	(void)arm64;
#endif
	struct arg_struct args = {
		.entry_point      = (thread_ep)entry_point,
		.real_entry_point = real_entry_point,
		.arg1             = arg1,
		.arg2             = arg2,
		.arg3             = arg3,
		.port             = 0,
		.pth_obj_size     = pth_obj_size,
		.pth              = NULL, // set later on
		.callbacks        = callbacks,
#if DARLING_EMU_GUEST_ARM64
		.arm64            = arm64,
#endif
		.stack_addr       = 0, // set later on
		.is_workqueue     = real_entry_point == 0, // our `workq_kernreturn` sets `real_entry_point` to NULL; `bsdthread_create` actually passes a value
	};
	pthread_attr_t attr;
	pthread_t nativeLibcThread;

	int attr_error = pthread_attr_init(&attr);
	if (attr_error != 0) {
		errno = attr_error;
		return NULL;
	}
	// Guest threads are joined by the guest; the native bootstrap thread is
	// never joined, so it must release its own resources when it exits.
	attr_error = pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
	if (attr_error != 0) {
		pthread_attr_destroy(&attr);
		errno = attr_error;
		return NULL;
	}
	// pthread_attr_setstacksize(&attr, stack_size);

	// in some cases, we're already given a pthread object, stack, and guard page;
	// in those cases, just use what we're given (it also contains more information)
	//
	// otherwise, allocate them ourselves
	// ARM64 workqueue stacks are set up in the guest VM before this call.
	bool allocated_stack = !arm64 && (pth == NULL || args.is_workqueue);
#if DARLING_EMU_GUEST_PPC
	if (allocated_stack && mldr_load_results.emulated_ppc) {
		// The thread object would have to be made in the PowerPC layout of libpthread's: the ppc slice has no
		// workqueue threads, and libpthread passes the object of every other thread it creates.
		fprintf(stderr, "mldr: a PowerPC program cannot have workqueue threads\n");
		pthread_attr_destroy(&attr);
		errno = ENOTSUP;
		return NULL;
	}
#endif
	if (allocated_stack) {
#if DARLING_EMU_GUEST_I386
		if (mldr_load_results.emulated_i386)
			pth = dthread32_structure_allocate(stack_size, dthread_guard_size(), (void**)&args.stack_addr);
		else
#endif
			pth = dthread_structure_allocate(stack_size, dthread_guard_size(), (void**)&args.stack_addr);
		if (pth == NULL) {
			// no stack to run the thread on (errno is set by the allocation)
			pthread_attr_destroy(&attr);
			return NULL;
		}
	} else if (!args.is_workqueue) {
		// `arg2` is `stack_addr` for normal threads
		args.stack_addr = arg2;
	} else if (arm64) {
		args.stack_addr = (uintptr_t)pth;
	}

	args.stack_bottom = args.stack_addr - stack_size;

	// pthread_attr_setstack is buggy. The documentation states we should provide the lowest
	// address of the stack, yet some versions regard it as the highest address instead.
	// Therefore it's better to just make the pthread stack as small as possible and then switch
	// to our own stack instead.
	//pthread_attr_setstack(&attr, ((char*)pth) + pth_obj_size, stack_size - pth_obj_size - 0x1000);

	// std::cout << "Allocated stack at " << pth << ", size " << stack_size << std::endl;

	// Requesting less than PTHREAD_STACK_MIN fails and leaves the attribute at the libc
	// default (8 MB on glibc). This stack bootstraps the thread and handles its exit,
	// and glibc also runs the host libraries' TLS destructors on it at that point
	// (graphics drivers, for one), so keep headroom beyond the minimum. It only
	// reserves address space until it is touched.
	size_t host_stack_size = PTHREAD_STACK_MIN > 512 * 1024 ? PTHREAD_STACK_MIN : 512 * 1024;
	int stacksize_err = pthread_attr_setstacksize(&attr, host_stack_size);
	if (stacksize_err != 0)
		fprintf(stderr, "mldr: pthread_attr_setstacksize(%zu) failed: %s\n", host_stack_size, strerror(stacksize_err));

	args.pth = pth;

	// A signal sent to the process can be delivered to any thread that does not
	// block it, but a thread can only handle signals once it has checked in with
	// darlingserver. Start the thread with all signals blocked, so that until then
	// they go to other threads (or stay pending); it takes our mask afterwards.
#if DARLING_EMU_COMPAT32
	// called from guest code: its mask is the thread's, less the signals that wait to be delivered in guest code
	uint64_t guest_mask;
	const bool have_guest_mask = mldr_load_results.emulated_i386 && emu_compat32_guest_sigmask(&guest_mask);
#endif
#if DARLING_EMU_GUEST_ARM64
	if (arm64)
		args.arm64_signal_mask = emu_arm64_get_guest_signal_mask();
#endif
	sigset_t all;
	sigfillset(&all);
	pthread_sigmask(SIG_SETMASK, &all, &args.sigmask);
	const sigset_t own_mask = args.sigmask;
#if DARLING_EMU_COMPAT32
	if (have_guest_mask) {
		sigemptyset(&args.sigmask);
		for (int sig = 1; sig <= 64; sig++) {
			if (guest_mask & (1ULL << (sig - 1)))
				sigaddset(&args.sigmask, sig);
		}
	}
#endif
	int create_error = pthread_create(&nativeLibcThread, &attr, darling_thread_entry, &args);
	pthread_sigmask(SIG_SETMASK, &own_mask, NULL);
	pthread_attr_destroy(&attr);

	if (create_error != 0) {
		// The thread never started: release what was allocated for it, and
		// do not wait for a check-in that will not happen.
		if (allocated_stack) {
#if DARLING_EMU_GUEST_I386
			if (mldr_load_results.emulated_i386) {
				dthread32_t dthread32 = pth;
				emu_guest32_host_munmap((void*)(uintptr_t)dthread32->freeaddr, dthread32->freesize);
			} else
#endif
			{
				dthread_t dthread = pth;
				munmap(dthread->freeaddr, dthread->freesize);
			}
		}
		errno = create_error;
		return NULL;
	}

	// the new thread sets args.started (release) once it is done with the arguments
	while (!__atomic_load_n(&args.started, __ATOMIC_ACQUIRE))
		syscall(SYS_futex, &args.started, FUTEX_WAIT_PRIVATE, 0, NULL);

#if DARLING_EMU_GUEST_ARM64
	if (args.arm64_start_error) {
		errno = args.arm64_start_error;
		return NULL;
	}
#endif
	return pth;
}

void* __darling_thread_create(unsigned long stack_size, unsigned long pth_obj_size,
	void* entry_point, uintptr_t real_entry_point, uintptr_t arg1, uintptr_t arg2, uintptr_t arg3,
	darling_thread_create_callbacks_t callbacks, void* pth)
{
	return darling_thread_create(stack_size, pth_obj_size, entry_point, real_entry_point,
		arg1, arg2, arg3, callbacks, pth, NULL);
}

#if DARLING_EMU_GUEST_ARM64
void* emu_arm64_host_thread_create(unsigned long stack_size, unsigned long pth_obj_size,
	void* entry_point, uintptr_t real_entry_point, uintptr_t arg1, uintptr_t arg2, uintptr_t arg3,
	struct emu_arm64_thread* thread, void* pth)
{
	static const struct darling_thread_create_callbacks callbacks = {
		.thread_self_trap = emu_arm64_thread_self,
		.thread_set_tsd_base = emu_arm64_thread_set_tsd,
		.rpc_guard = emu_arm64_thread_rpc_guard,
	};
	return darling_thread_create(stack_size, pth_obj_size, entry_point, real_entry_point,
		arg1, arg2, arg3, &callbacks, pth, thread);
}
#endif

static void* darling_thread_entry(void* p)
{
	struct arg_struct* in_args = (struct arg_struct*) p;
	struct arg_struct args;

	memcpy(&args, in_args, sizeof(args));

	dthread_t dthread = args.pth;
	uintptr_t* flags = args.is_workqueue ? &args.arg2 : &args.arg3;

	// create a new dserver RPC socket
	int new_rpc_fd = __mldr_create_rpc_socket();
	if (new_rpc_fd < 0) {
		// we can't do anything if we don't get our own separate connection to darlingserver
		fprintf(stderr, "Failed to create socket\n");
		abort();
	}

	// guard the new RPC FD
	void* tsd_base = &dthread->tsd[0];
#if DARLING_EMU_GUEST32
	// the TSD is at the same offset in the i386 and the ppc thread object
	dthread32_t dthread32 = (dthread32_t)args.pth;
	if (mldr_emulated32(&mldr_load_results))
		tsd_base = &dthread32->tsd[0];
#endif
#if DARLING_EMU_GUEST_X86_64
	if (mldr_load_results.emulated_x86_64)
		emu_set_current_thread_gs_base((uint64_t)(uintptr_t)tsd_base);
#endif
#if DARLING_EMU_GUEST_ARM64
	if (args.arm64)
		emu_arm64_adopt_thread(args.arm64, (uintptr_t)align_16(args.stack_addr));
#endif
	args.callbacks->rpc_guard(new_rpc_fd);

	// the socket is ready; assign it now
	t_server_socket = new_rpc_fd;
	t_callbacks = args.callbacks;

	// libpthread now expects the kernel to set the TSD
	// so, since we're pretending to be the kernel handling threads...
	args.callbacks->thread_set_tsd_base(tsd_base, 0);
	*flags |= args.is_workqueue ? DWQ_FLAG_THREAD_TSD_BASE_SET : DTHREAD_START_TSD_BASE_SET;

	// let's check-in with darlingserver on this new thread
	int dummy_stack_variable;
	// the lifetime pipe fd is ignored as the process should already have been registered
	if (dserver_rpc_explicit_checkin(t_server_socket, false, 0, &dummy_stack_variable, -1) < 0) {
		// we can't do ANYTHING if darlingserver doesn't acknowledge us successfully
		abort();
	}

	int thread_self_port = args.callbacks->thread_self_trap();
#if DARLING_EMU_GUEST_ARM64
	if (args.arm64) {
		if (!emu_arm64_store_thread_port((uintptr_t)tsd_base, thread_self_port)) {
			dserver_rpc_explicit_checkout(t_server_socket, -1, false);
			__mldr_close_rpc_socket(t_server_socket);
			in_args->arm64_start_error = EFAULT;
			darling_thread_started(in_args);
			return NULL;
		}
	} else
#endif
#if DARLING_EMU_GUEST_PPC
	if (mldr_load_results.emulated_ppc)
		dthread32->tsd[DTHREAD_TSD_SLOT_MACH_THREAD_SELF] = __builtin_bswap32((uint32_t)thread_self_port);
	else
#endif
#if DARLING_EMU_GUEST_I386
	if (mldr_load_results.emulated_i386)
		dthread32->tsd[DTHREAD_TSD_SLOT_MACH_THREAD_SELF] = (uint32_t)thread_self_port;
	else
#endif
		dthread->tsd[DTHREAD_TSD_SLOT_MACH_THREAD_SELF] = (void*)(intptr_t)thread_self_port;
	args.port = thread_self_port;

#if DARLING_EMU_COMPAT32
	// args.sigmask is the mask of the thread's guest code, which keeps the C library's own signals blocked
	if (mldr_load_results.emulated_i386)
		emu_compat32_adopt_guest_sigmask(&args.sigmask);
#endif
#if DARLING_EMU_GUEST_ARM64
	if (args.arm64)
		emu_arm64_set_guest_signal_mask(args.arm64_signal_mask);
	else
#endif
		pthread_sigmask(SIG_SETMASK, &args.sigmask, NULL);

	darling_thread_started(in_args);

	if (setjmp(t_jmpbuf))
	{
		// Terminate the Linux thread.
#if DARLING_EMU_GUEST_ARM64
		if (args.arm64) {
			emu_arm64_release_guest_stack(t_freeaddr, t_freesize);
			return NULL;
		}
#endif
#if DARLING_EMU_GUEST32
		if (mldr_emulated32(&mldr_load_results))
			emu_guest32_host_munmap(t_freeaddr, t_freesize);
		else
#endif
			munmap(t_freeaddr, t_freesize);
		// the native thread was created detached
		return NULL;
	}

#if DARLING_EMU_GUEST_ARM64
	if (args.arm64)
		emu_arm64_run_thread((uintptr_t)args.entry_point, (uintptr_t)args.pth, args.port,
			args.is_workqueue ? args.stack_bottom : args.real_entry_point,
			args.arg1, args.arg2, args.arg3);
#endif
	void *stack_ptr = align_16(args.stack_addr);

#if DARLING_EMU_GUEST_X86_64
	// A guest thread runs in the emulator backend, whatever the host's own calling convention is.
	if (mldr_load_results.emulated_x86_64)
		emu_start_darling_thread(args.pth, args.port, args.real_entry_point, args.arg1, args.arg2, args.arg3,
			(uintptr_t)args.entry_point, (uintptr_t)stack_ptr, (uintptr_t)&dthread->tsd[0]);
#endif
#if DARLING_EMU_GUEST_I386
	if (mldr_load_results.emulated_i386)
		emu_start_darling_thread32(args.pth, args.port, args.real_entry_point, args.arg1, args.arg2, args.arg3,
			(uintptr_t)args.entry_point, (uintptr_t)stack_ptr);
#endif
#if DARLING_EMU_GUEST_PPC
	if (mldr_load_results.emulated_ppc)
		emu_ppc_start_darling_thread(args.pth, args.port, args.real_entry_point, args.arg1, args.arg2, args.arg3,
			(uintptr_t)args.entry_point, (uintptr_t)stack_ptr, (uintptr_t)tsd_base);
#endif

	// No additional function calls should occur beyond this point. Otherwise, we will risk our
	// registers being call-clobbered. I recommend reading the following doc for more details:
	// https://gcc.gnu.org/onlinedocs/gcc/Local-Register-Variables.html
#if __x86_64__
	register void*     arg1 asm("rdi") = args.pth;
	register int       arg2 asm("esi") = args.port;
	register uintptr_t arg3 asm("rdx") = args.real_entry_point;
	register uintptr_t arg4 asm("rcx") = args.arg1;
	register uintptr_t arg5 asm("r8")  = args.arg2;
	register uintptr_t arg6 asm("r9")  = args.arg3;
#elif __aarch64__
	register void*     arg1 asm("x0") = args.pth;
	register int       arg2 asm("w1") = args.port;
	register uintptr_t arg3 asm("x2") = args.real_entry_point;
	register uintptr_t arg4 asm("x3") = args.arg1;
	register uintptr_t arg5 asm("x4") = args.arg2;
	register uintptr_t arg6 asm("x5") = args.arg3;
#endif

	if (arg3 == 0) {
		arg3 = (long) args.stack_bottom;
	}

#ifdef __x86_64__
	asm volatile(
		// Zero out the frame base register.
		"xorq %%rbp, %%rbp\n"
		// Switch to the new stack.
		"movq %[stack_ptr], %%rsp\n"
		// Push a fake return address.
		"pushq $0\n"
		// Jump to the entry point.
		"jmp *%[entry_point]" ::

		// Function arguments
		"r"(arg1),"r"(arg2),"r"(arg3),"r"(arg4),"r"(arg5),"r"(arg6),

		[entry_point] "r"(args.entry_point),
		[stack_ptr] "r"(stack_ptr)
	);
#elif defined(__aarch64__)
	asm volatile(
		// Zero out the frame pointer.
		"mov x29, #0\n"
		// Switch to the new stack.
		"mov sp, %[stack_ptr]\n"
		// Jump to the entry point.
		"br %[entry_point]" ::

		// Function arguments in x0-x5
		"r"(arg1),"r"(arg2),"r"(arg3),"r"(arg4),"r"(arg5),"r"(arg6),

		[entry_point] "r"(args.entry_point),
		[stack_ptr] "r"(stack_ptr)
	);
#else
	#error Not implemented
	// args.entry_point(args.pth, args.port, args.real_entry_point, args.arg1, args.arg2, args.arg3);
#endif
	__builtin_unreachable();
}

int __darling_thread_terminate(void* stackaddr,
				unsigned long freesize, unsigned long pthobj_size)
{
	int checkout_result = 0;

	// Once checked out, this thread cannot handle signals any more. Block them
	// all, so that signals sent to the process go to the remaining threads.
	sigset_t all;
	sigfillset(&all);
	pthread_sigmask(SIG_SETMASK, &all, NULL);

	if (t_server_socket != -1) {
		checkout_result = dserver_rpc_explicit_checkout(t_server_socket, -1, false);
	} else {
		checkout_result = dserver_rpc_checkout(-1, false);
	}

	if (checkout_result < 0) {
		// failing to check-out is not fatal.
		// it's not ideal, but it's not fatal.
		#define CHECKOUT_FAILURE_MESSAGE "Failed to checkout"
		if (t_server_socket != -1) {
			dserver_rpc_explicit_kprintf(t_server_socket, CHECKOUT_FAILURE_MESSAGE, sizeof(CHECKOUT_FAILURE_MESSAGE) - 1);
		} else {
			dserver_rpc_kprintf(CHECKOUT_FAILURE_MESSAGE, sizeof(CHECKOUT_FAILURE_MESSAGE) - 1);
		}
	}

	// close the RPC FD (if necessary)
	// it should already have been unguarded by our caller
	if (t_server_socket != -1) {
		__mldr_close_rpc_socket(t_server_socket);
		// the descriptor number can now be taken by anything else (such as a kqueue channel), which
		// must never receive server calls meant for this connection: forget it, also as the main
		// thread's connection that a forked child would fall back to
		if (__dserver_main_thread_socket_fd == t_server_socket) {
			__dserver_main_thread_socket_fd = -1;
		}
		t_server_socket = -1;
	}

	if (getpid() == syscall(SYS_gettid))
	{
		// dispatch_main() calls pthread_exit(NULL) on the main thread,
		// which turns our process into a zombie on Linux.
		// Let's just hang around forever, with all signals still blocked:
		// they are for the threads that remain.
		while (1)
			sigsuspend(&all);
	}

	t_freeaddr = stackaddr;
	t_freesize = freesize;

	longjmp(t_jmpbuf, 1);

	__builtin_unreachable();
}

extern void* __mldr_main_stack_top;

void* __darling_thread_get_stack(void)
{
	return __mldr_main_stack_top;
}

int __darling_thread_rpc_socket(void) {
	if (t_server_socket == -1) {
		if (getpid() == syscall(SYS_gettid)) {
			// this is the main thread
			t_server_socket = __dserver_main_thread_socket_fd;
		} else {
			// threads created by native libraries have no darlingserver connection;
			// RPC wrappers report a negative socket as a broken pipe
			return -1;
		}
	}
	return t_server_socket;
};

void __mldr_thread_postfork_child(void) {
	t_server_socket = -1;
	// The parent's connections are not ours: until the child has its own (see
	// __darling_thread_rpc_socket_refresh), server calls fail instead of going out on a descriptor
	// inherited from the parent, which would speak for the parent or reach whatever has that number.
	__dserver_main_thread_socket_fd = -1;
	t_callbacks = NULL;
	t_freeaddr = NULL;
	t_freesize = 0;
}

void __darling_thread_rpc_socket_refresh(void) {
	int new_rpc_fd = __mldr_create_rpc_socket();
	if (new_rpc_fd < 0) {
		abort();
	}

	t_server_socket = new_rpc_fd;

	// if this is the main thread, also update the socket used by mldr
	if (getpid() == syscall(SYS_gettid)) {
		__dserver_main_thread_socket_fd = t_server_socket;
	}
};

#if defined(__aarch64__)
/* Holds the Darwin TSD base of the calling thread for guest code that reads it
 * from the native thread pointer (ARM64 only). Nothing else may use this
 * storage. The variable lives in the main executable's static TLS, so its
 * offset from the thread pointer is the same on every native thread. */
static __thread void* darwin_tsd_slot;

uintptr_t __darling_arm64_tsd_slot_offset(void) {
    return (uintptr_t)&darwin_tsd_slot - (uintptr_t)__builtin_thread_pointer();
}

/* The C library's restartable sequences area (glibc 2.35 and later, see
 * <sys/rseq.h>): __rseq_offset is its offset from the thread pointer, the same
 * on every thread, and __rseq_size is 0 when it was not registered with the
 * kernel. Weak, so that a C library without them leaves both undefined. */
extern const ptrdiff_t __rseq_offset __attribute__((weak));
extern const unsigned int __rseq_size __attribute__((weak));

/* Stores the thread-pointer-relative offset of the rseq cpu_id_start field,
 * which the kernel keeps equal to the CPU the thread runs on, and returns
 * true; false when the C library has no registered rseq area. */
bool __darling_arm64_rseq_cpu_offset(intptr_t* offset) {
    if (&__rseq_offset == NULL || &__rseq_size == NULL || __rseq_size == 0)
        return false;
    *offset = (intptr_t)__rseq_offset + (intptr_t)offsetof(struct rseq, cpu_id_start);
    return true;
}
#endif
