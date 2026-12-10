/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "emu_arm64.h"
#include "emu_arm64_backend.h"
#include "emu_arm64_vm.h"
#include "../../loader.h"
#include "../emu_bridge.h"

#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <linux/futex.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/random.h>
#include <sys/resource.h>
#include <sys/xattr.h>
#include <time.h>
#include <sys/socket.h>
#include <sys/syscall.h>
#include <sys/un.h>
#include <sys/uio.h>
#include <sys/sysinfo.h>
#include <sys/stat.h>
#include <unistd.h>
#if defined(SYS_openat2) && __has_include(<linux/openat2.h>)
#include <linux/openat2.h>
#define MLDR_HAS_OPENAT2 1
#endif

#define PRIVATE
#include <arm/cpu_capabilities.h>
#undef PRIVATE

#define BACKEND_LIB "libdarling-dynarmic.so"

static struct emu_arm64_vm guest_vm = EMU_ARM64_VM_INITIALIZER;

void emu_arm64_register_memory(uintptr_t start, size_t size, int prot)
{
	if (!emu_arm64_vm_register(&guest_vm, start, size, prot)) {
		fputs("mldr: invalid ARM64 guest mapping\n", stderr);
		exit(1);
	}
}

struct arm64_thread_memory {
	struct darling_emu_arm64* cpu;
	uintptr_t tsd_slot;
	__typeof__(darling_emu_arm64_publish_tsd)* publish_tsd;
};

static bool read_guest(void* context, uint64_t address, void* data, size_t size, bool execute)
{
	(void)context;
	return emu_arm64_vm_read(&guest_vm, address, data, size, execute);
}

static void publish_guest_tsd(struct arm64_thread_memory* thread, uintptr_t address, size_t size)
{
	const uintptr_t slot = thread->tsd_slot;
	if (!slot || address >= slot + sizeof(uint64_t) || address + size <= slot)
		return;
	uint64_t base;
	if (emu_arm64_vm_read(&guest_vm, slot, &base, sizeof(base), false))
		thread->publish_tsd(thread->cpu, base);
}

static bool write_guest(void* context, uint64_t address, const void* data, size_t size)
{
	if (!emu_arm64_vm_write(&guest_vm, address, data, size))
		return false;
	publish_guest_tsd(context, address, size);
	return true;
}

static enum darling_emu_arm64_exchange exchange_guest(void* context, uint64_t address,
	const void* expected, const void* replacement, size_t size)
{
	const enum darling_emu_arm64_exchange result = emu_arm64_vm_exchange(&guest_vm, address, expected, replacement, size);
	if (result == DARLING_EMU_ARM64_EXCHANGED)
		publish_guest_tsd(context, address, size);
	return result;
}

uintptr_t emu_arm64_setup_commpage(void)
{
	const uint8_t page_shift = 14; // Darwin ARM64 ABI uses 16 KiB guest pages.
	uint8_t* const address = (void*)_COMM_PAGE64_BASE_ADDRESS;
	const size_t size = _COMM_PAGE64_AREA_LENGTH;
	uint8_t* page = mmap(address, size, PROT_READ | PROT_WRITE,
		MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	if (page != address) {
		fputs("mldr: cannot map ARM64 commpage at its ABI address\n", stderr);
		exit(1);
	}

	// ARM64 baseline instruction set only. Host x86 feature bits do not
	// describe what the translator supports.
	const uint64_t caps = kHasNeon | kHasVfp | kHasFMA | kCache64 | kUP | (1 << kNumCPUsShift);
	const uint32_t caps32 = (uint32_t)caps;
	const uint16_t version = _COMM_PAGE_THIS_VERSION;
#define FIELD(name) (page + (_COMM_PAGE_##name - _COMM_PAGE64_BASE_ADDRESS))
	memcpy(FIELD(SIGNATURE), "commpage 64-bit", sizeof("commpage 64-bit"));
	memcpy(FIELD(VERSION), &version, sizeof(version));
	memcpy(FIELD(CPU_CAPABILITIES64), &caps, sizeof(caps));
	memcpy(FIELD(CPU_CAPABILITIES), &caps32, sizeof(caps32));
	*FIELD(ACTIVE_CPUS) = *FIELD(PHYSICAL_CPUS) = *FIELD(LOGICAL_CPUS) = 1;
	*FIELD(CACHE_LINESIZE) = 64;
	*FIELD(USER_PAGE_SHIFT_64) = *FIELD(KERNEL_PAGE_SHIFT) = page_shift;
	struct sysinfo info;
	if (sysinfo(&info) == 0) {
		const uint64_t bytes = (uint64_t)info.totalram * info.mem_unit;
		memcpy(FIELD(MEMORY_SIZE), &bytes, sizeof(bytes));
	}
#undef FIELD

	if (mprotect(page, size, PROT_READ) != 0) {
		perror("mldr: cannot protect ARM64 commpage");
		exit(1);
	}
	emu_arm64_register_memory((uintptr_t)page, size, PROT_READ);
	return (uintptr_t)page;
}

static char** copy_strings(char* const* strings, size_t count, uintptr_t* top, uintptr_t limit)
{
	char** copy = calloc(count + 1, sizeof(*copy));
	if (!copy) {
		perror("mldr: copying ARM64 guest arguments");
		exit(1);
	}
	for (size_t i = 0; i < count; ++i) {
		const size_t len = strlen(strings[i]) + 1;
		if (len > *top - limit) {
			fputs("mldr: ARM64 guest argument list exceeds its initial stack\n", stderr);
			exit(1);
		}
		*top -= len;
		copy[i] = memcpy((void*)*top, strings[i], len);
	}
	return copy;
}

void emu_arm64_copy_arguments(struct load_results* lr)
{
	const uintptr_t bottom = lr->stack_top - lr->stack_map_size;
	// Reserve space for the common stack builder's pointer and apple vectors.
	const uintptr_t vectors = (lr->argc + lr->envc) * sizeof(uintptr_t) + 2 * PATH_MAX;
	if (vectors >= lr->stack_map_size) {
		fputs("mldr: ARM64 guest argument vectors exceed its initial stack\n", stderr);
		exit(1);
	}
	const uintptr_t limit = bottom + vectors;
	lr->argv = copy_strings(lr->argv, lr->argc, &lr->stack_top, limit);
	lr->envp = copy_strings(lr->envp, lr->envc, &lr->stack_top, limit);
}

static void* open_backend(void)
{
	const char* override = getenv("DARLING_EMU_BACKEND_ARM64");
	if (override && *override)
		return dlopen(override, RTLD_LOCAL | RTLD_NOW);

	// Both installed mldr paths share the library directory, as for PPC.
	char self[PATH_MAX];
	const ssize_t len = readlink("/proc/self/exe", self, sizeof(self) - 1);
	if (len > 0) {
		self[len] = '\0';
		char* slash = strrchr(self, '/');
		if (slash) {
			*slash = '\0';
			const char* relative[] = {"../lib/" BACKEND_LIB, "../../../lib/" BACKEND_LIB};
			for (size_t i = 0; i < sizeof(relative) / sizeof(relative[0]); ++i) {
				char path[PATH_MAX];
				const int n = snprintf(path, sizeof(path), "%s/%s", self, relative[i]);
				if (n > 0 && (size_t)n < sizeof(path)) {
					void* handle = dlopen(path, RTLD_LOCAL | RTLD_NOW);
					if (handle)
						return handle;
				}
			}
		}
	}
	return dlopen(BACKEND_LIB, RTLD_LOCAL | RTLD_NOW);
}

#define ELFCALL_INDEX(member) (offsetof(struct elf_calls, member) / sizeof(void*))
#define ELFCALL_BASE DARLING_EMU_ELFCALL_SYSCALL_BASE
#define ELFCALL_COUNT (sizeof(struct elf_calls) / sizeof(void*))

struct arm64_elfcall_page {
	uintptr_t table[ELFCALL_COUNT];
	struct sockaddr_un socket_address;
	uint32_t stubs[ELFCALL_COUNT][4];
};

static const struct elf_calls* host_elfcalls;
static struct arm64_elfcall_page* elfcalls;

uintptr_t emu_arm64_elfcalls(const struct elf_calls* calls)
{
	const size_t size = EMU_ARM64_PAGE_SIZE;
	_Static_assert(sizeof(*elfcalls) <= EMU_ARM64_PAGE_SIZE, "elf calls must fit in one page");
	long guest = emu_arm64_vm_map(&guest_vm, 0, size, PROT_READ | PROT_WRITE,
		MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (guest < 0) {
		fprintf(stderr, "mldr: cannot allocate ARM64 elf_calls: %s\n", strerror(-guest));
		exit(1);
	}

	host_elfcalls = calls;
	elfcalls = (void*)guest;
	memcpy(&elfcalls->socket_address, calls->dserver_socket_address(), sizeof(elfcalls->socket_address));
	for (size_t i = 0; i < ELFCALL_COUNT; ++i) {
		// Native ELF symbol addresses cannot be called by the ARM64 CPU
		// until the host-call bridge supports their signatures. The guest
		// libsystem_kernel tests these slots before opting into vDSO calls.
		if (i == ELFCALL_INDEX(dlopen) || i == ELFCALL_INDEX(dlsym))
			continue;
		const uint32_t number = ELFCALL_BASE + i;
		uint32_t* code = elfcalls->stubs[i];
		code[0] = 0xd2800008 | ((number & 0xffff) << 5); // movz x8, lo16
		code[1] = 0xf2a00008 | ((number >> 16) << 5);    // movk x8, hi16, lsl #16
		code[2] = 0xd4000001;                           // svc #0
		code[3] = 0xd65f03c0;                           // ret
		elfcalls->table[i] = (uintptr_t)code;
	}

	long error = emu_arm64_vm_protect(&guest_vm, guest, size, PROT_READ | PROT_EXEC);
	if (error < 0) {
		fprintf(stderr, "mldr: cannot protect ARM64 elf_calls: %s\n", strerror(-error));
		exit(1);
	}
	return (uintptr_t)elfcalls->table;
}

static long dispatch_elfcall(uint32_t index, const uint64_t* x)
{
	switch (index) {
	case ELFCALL_INDEX(get_errno):
		return host_elfcalls->get_errno();
	case ELFCALL_INDEX(dserver_socket_address):
		return (uintptr_t)&elfcalls->socket_address;
	case ELFCALL_INDEX(dserver_per_thread_socket):
		return host_elfcalls->dserver_per_thread_socket();
	case ELFCALL_INDEX(dserver_get_process_lifetime_pipe):
		return host_elfcalls->dserver_get_process_lifetime_pipe();
	case ELFCALL_INDEX(darling_thread_get_stack):
		return (uintptr_t)host_elfcalls->darling_thread_get_stack();
	case ELFCALL_INDEX(exit):
		_exit((int)x[0]);
	case ELFCALL_INDEX(inherited_nofile_limit): {
		unsigned int limits[2];
		if (!emu_arm64_vm_access(&guest_vm, x[0], sizeof(limits), PROT_WRITE))
			return -1;
		const int result = host_elfcalls->inherited_nofile_limit(limits);
		if (result == 0)
			memcpy((void*)x[0], limits, sizeof(limits));
		return result;
	}
	case ELFCALL_INDEX(sysconf):
		return host_elfcalls->sysconf((int)x[0]);
	default:
		fprintf(stderr, "mldr: ARM64 elf_calls slot %u is unsupported\n", index);
		_exit(1);
	}
}

static long io_result(long result)
{
	return result == -1 ? -errno : result;
}

static long socket_message(const uint64_t* x, bool receive)
{
	struct msghdr msg;
	const int data_prot = receive ? PROT_WRITE : PROT_READ;
	const int header_prot = PROT_READ | (receive ? PROT_WRITE : 0);
	if (!emu_arm64_vm_access(&guest_vm, x[1], sizeof(msg), header_prot))
		return -EFAULT;
	memcpy(&msg, (const void*)x[1], sizeof(msg));
	if (msg.msg_iovlen > IOV_MAX)
		return -EMSGSIZE;
	if (!emu_arm64_vm_access(&guest_vm, (uintptr_t)msg.msg_iov,
			msg.msg_iovlen * sizeof(*msg.msg_iov), PROT_READ) ||
		!emu_arm64_vm_access(&guest_vm, (uintptr_t)msg.msg_name, msg.msg_namelen, data_prot) ||
		!emu_arm64_vm_access(&guest_vm, (uintptr_t)msg.msg_control, msg.msg_controllen, data_prot))
		return -EFAULT;
	for (size_t i = 0; i < msg.msg_iovlen; ++i) {
		struct iovec iov;
		memcpy(&iov, (const char*)msg.msg_iov + i * sizeof(iov), sizeof(iov));
		if (!emu_arm64_vm_access(&guest_vm, (uintptr_t)iov.iov_base, iov.iov_len, data_prot))
			return -EFAULT;
	}
	return io_result(syscall(receive ? SYS_recvmsg : SYS_sendmsg, (int)x[0], (void*)x[1], (int)x[2]));
}

// These four flag bits differ between AArch64 and x86 Linux.
static uint64_t host_open_flags(uint64_t guest)
{
	uint64_t flags = guest & ~UINT64_C(0740000);
	if (guest & 0040000) flags |= 0200000; // O_DIRECTORY
	if (guest & 0100000) flags |= 0400000; // O_NOFOLLOW
	if (guest & 0200000) flags |= 0040000; // O_DIRECT
	if (guest & 0400000) flags |= 0100000; // O_LARGEFILE
	return flags;
}

static int check_guest_path(uintptr_t address)
{
	for (size_t i = 0; i < PATH_MAX; ++i) {
		if (i > UINTPTR_MAX - address || !emu_arm64_vm_access(&guest_vm, address + i, 1, PROT_READ))
			return -EFAULT;
		if (*(const char*)(address + i) == '\0')
			return 0;
	}
	return -ENAMETOOLONG;
}

// The Linux asm-generic/stat.h LP64 wire layout used by AArch64.
struct arm64_linux_stat {
	uint64_t dev, ino;
	uint32_t mode, nlink, uid, gid;
	uint64_t rdev, pad1;
	int64_t size;
	int32_t blksize, pad2;
	int64_t blocks, atime_sec, atime_nsec, mtime_sec, mtime_nsec, ctime_sec, ctime_nsec;
	uint32_t unused[2];
};
_Static_assert(sizeof(struct arm64_linux_stat) == 128, "AArch64 stat layout");

static long file_stat(const uint64_t* x, bool by_fd)
{
	const uint64_t dest = by_fd ? x[1] : x[2];
	if (!emu_arm64_vm_access(&guest_vm, dest, sizeof(struct arm64_linux_stat), PROT_WRITE))
		return -EFAULT;
	struct stat st;
	if (by_fd) {
		if (fstat((int)x[0], &st) < 0)
			return -errno;
	} else {
		int error = check_guest_path(x[1]);
		if (error)
			return error;
		if (fstatat((int)x[0], (const char*)x[1], &st, (int)x[3]) < 0)
			return -errno;
	}
	if (st.st_nlink > UINT32_MAX || st.st_blksize > INT32_MAX)
		return -EOVERFLOW;
	const struct arm64_linux_stat guest = {
		.dev = st.st_dev, .ino = st.st_ino, .mode = st.st_mode, .nlink = st.st_nlink,
		.uid = st.st_uid, .gid = st.st_gid, .rdev = st.st_rdev, .size = st.st_size,
		.blksize = st.st_blksize, .blocks = st.st_blocks,
		.atime_sec = st.st_atim.tv_sec, .atime_nsec = st.st_atim.tv_nsec,
		.mtime_sec = st.st_mtim.tv_sec, .mtime_nsec = st.st_mtim.tv_nsec,
		.ctime_sec = st.st_ctim.tv_sec, .ctime_nsec = st.st_ctim.tv_nsec,
	};
	memcpy((void*)dest, &guest, sizeof(guest));
	return 0;
}

static long guest_futex(const uint64_t* x)
{
	const int flags = x[1] & FUTEX_PRIVATE_FLAG;
	switch (x[1] & ~FUTEX_PRIVATE_FLAG) {
	case FUTEX_WAKE:
		return emu_arm64_vm_futex_wake(&guest_vm, x[0], flags, (int)x[2]);
	case FUTEX_WAIT: {
		struct timespec absolute;
		if (x[3]) {
			struct timespec timeout;
			if (!emu_arm64_vm_read(&guest_vm, x[3], &timeout, sizeof(timeout), false))
				return -EFAULT;
			if (timeout.tv_sec < 0 || timeout.tv_nsec < 0 || timeout.tv_nsec >= 1000000000)
				return -EINVAL;
			if (clock_gettime(CLOCK_MONOTONIC, &absolute) < 0)
				return -errno;
			absolute.tv_nsec += timeout.tv_nsec;
			const time_t seconds = absolute.tv_sec + absolute.tv_nsec / 1000000000;
			absolute.tv_nsec %= 1000000000;
			if (__builtin_add_overflow(seconds, timeout.tv_sec, &absolute.tv_sec))
				return -EOVERFLOW;
		}
		return emu_arm64_vm_futex_wait(&guest_vm, x[0], flags, x[2], x[3] ? &absolute : NULL);
	}
	default:
		return -ENOSYS;
	}
}

static long linux_syscall(struct darling_emu_arm64_state* state)
{
	// AArch64 Linux UAPI uses asm-generic/unistd.h. Arguments and result
	// are x0..x5 and x0 respectively, with x8 naming the call.
	const uint64_t* x = state->x;
	if (elfcalls && x[8] >= ELFCALL_BASE && x[8] - ELFCALL_BASE < ELFCALL_COUNT)
		return dispatch_elfcall(x[8] - ELFCALL_BASE, x);
	switch (x[8]) {
	case 8: { // getxattr
		int error = check_guest_path(x[0]);
		if (!error)
			error = check_guest_path(x[1]);
		if (error)
			return error;
		if (!emu_arm64_vm_access(&guest_vm, x[2], x[3], PROT_WRITE))
			return -EFAULT;
		return io_result(getxattr((const char*)x[0], (const char*)x[1], (void*)x[2], x[3]));
	}
	case 56: { // openat
		int error = check_guest_path(x[1]);
		if (error)
			return error;
		return io_result(syscall(SYS_openat, (int)x[0], (const char*)x[1], host_open_flags(x[2]), x[3]));
	}
	case 57: // close
		return io_result(close((int)x[0]));
	case 62: // lseek
		return io_result(lseek((int)x[0], (off_t)x[1], (int)x[2]));
	case 63: // read
	case 67: // pread64
		if (!emu_arm64_vm_access(&guest_vm, x[1], x[2], PROT_WRITE))
			return -EFAULT;
		return io_result(x[8] == 63 ? read((int)x[0], (void*)x[1], x[2]) :
			pread((int)x[0], (void*)x[1], x[2], (off_t)x[3]));
	case 64: // write
		if (!emu_arm64_vm_access(&guest_vm, x[1], x[2], PROT_READ))
			return -EFAULT;
		return io_result(write((int)x[0], (const void*)x[1], x[2]));
	case 78: { // readlinkat
		int error = check_guest_path(x[1]);
		if (error)
			return error;
		if (!emu_arm64_vm_access(&guest_vm, x[2], x[3], PROT_WRITE))
			return -EFAULT;
		return io_result(readlinkat((int)x[0], (const char*)x[1], (void*)x[2], x[3]));
	}
	case 79: // newfstatat
	case 80: // fstat
		return file_stat(x, x[8] == 80);
	case 93: // exit
	case 94: // exit_group
		_exit((int)x[0]);
	case 98: // futex
		return guest_futex(x);
	case 113: // clock_gettime (64-bit time)
		if (!emu_arm64_vm_access(&guest_vm, x[1], sizeof(struct timespec), PROT_WRITE))
			return -EFAULT;
		return io_result(syscall(SYS_clock_gettime, (int)x[0], (void*)x[1]));
	case 135: // rt_sigprocmask, Linux LP64 mask (kernel ABI, not libc sigset_t)
		if (x[3] != sizeof(uint64_t))
			return -EINVAL;
		if ((x[1] && !emu_arm64_vm_access(&guest_vm, x[1], x[3], PROT_READ)) ||
			(x[2] && !emu_arm64_vm_access(&guest_vm, x[2], x[3], PROT_WRITE)))
			return -EFAULT;
		return io_result(syscall(SYS_rt_sigprocmask, (int)x[0], (const void*)x[1], (void*)x[2], x[3]));
	case 172: // getpid
		return getpid();
	case 178: // gettid
		return io_result(syscall(SYS_gettid));
	case 211: // sendmsg
	case 212: // recvmsg
		return socket_message(x, x[8] == 212);
	case 215: // munmap
		return emu_arm64_vm_unmap(&guest_vm, x[0], x[1]);
	case 222: // mmap
		return emu_arm64_vm_map(&guest_vm, x[0], x[1], x[2], x[3], x[4], x[5]);
	case 226: // mprotect
		return emu_arm64_vm_protect(&guest_vm, x[0], x[1], x[2]);
	case 261: // prlimit64
		if ((x[2] && !emu_arm64_vm_access(&guest_vm, x[2], sizeof(struct rlimit64), PROT_READ)) ||
			(x[3] && !emu_arm64_vm_access(&guest_vm, x[3], sizeof(struct rlimit64), PROT_WRITE)))
			return -EFAULT;
		return io_result(syscall(SYS_prlimit64, (pid_t)x[0], (int)x[1], (const void*)x[2], (void*)x[3]));
	case 278: // getrandom
		if (!emu_arm64_vm_access(&guest_vm, x[0], x[1], PROT_WRITE))
			return -EFAULT;
		return io_result(getrandom((void*)x[0], x[1], (unsigned)x[2]));
#ifdef MLDR_HAS_OPENAT2
	case 437: { // openat2
		int error = check_guest_path(x[1]);
		if (error)
			return error;
		struct open_how how;
		if (x[3] < sizeof(how))
			return -EINVAL;
		if (x[3] > (size_t)sysconf(_SC_PAGESIZE))
			return -E2BIG;
		if (!emu_arm64_vm_access(&guest_vm, x[2], x[3], PROT_READ))
			return -EFAULT;
		memcpy(&how, (const void*)x[2], sizeof(how));
		for (size_t i = sizeof(how); i < x[3]; ++i) {
			if (((const uint8_t*)x[2])[i])
				return -E2BIG;
		}
		how.flags = host_open_flags(how.flags);
		return io_result(syscall(SYS_openat2, (int)x[0], (const char*)x[1], &how, sizeof(how)));
	}
#endif
	default:
		return -ENOSYS;
	}
}

struct arm64_code_cache {
	struct darling_emu_arm64_process* process;
	__typeof__(darling_emu_arm64_invalidate)* invalidate;
};

static void invalidate_code(void* context, uint64_t address, size_t size)
{
	struct arm64_code_cache* cache = context;
	cache->invalidate(cache->process, address, size);
}

void emu_arm64_start_main_thread(struct load_results* lr)
{
	void* backend = open_backend();
	if (!backend) {
		fprintf(stderr, "mldr: cannot open %s: %s\n", BACKEND_LIB, dlerror());
		exit(1);
	}
	__typeof__(darling_emu_arm64_abi_version)* version = dlsym(backend, "darling_emu_arm64_abi_version");
	__typeof__(darling_emu_arm64_create_process)* create_process = dlsym(backend, "darling_emu_arm64_create_process");
	__typeof__(darling_emu_arm64_destroy_process)* destroy_process = dlsym(backend, "darling_emu_arm64_destroy_process");
	__typeof__(darling_emu_arm64_create)* create = dlsym(backend, "darling_emu_arm64_create");
	__typeof__(darling_emu_arm64_run)* run = dlsym(backend, "darling_emu_arm64_run");
	__typeof__(darling_emu_arm64_destroy)* destroy = dlsym(backend, "darling_emu_arm64_destroy");
	__typeof__(darling_emu_arm64_invalidate)* invalidate = dlsym(backend, "darling_emu_arm64_invalidate");
	__typeof__(darling_emu_arm64_publish_tsd)* publish_tsd = dlsym(backend, "darling_emu_arm64_publish_tsd");
	if (!version || version() != DARLING_EMU_ARM64_ABI_VERSION ||
		!create_process || !destroy_process || !create || !run || !destroy || !invalidate || !publish_tsd) {
		fprintf(stderr, "mldr: %s needs ARM64 backend ABI %u\n", BACKEND_LIB, DARLING_EMU_ARM64_ABI_VERSION);
		exit(1);
	}

	uintptr_t tpidr = 0;
	if (lr->has_dylinker) {
		const long address = emu_arm64_vm_map(&guest_vm, 0, EMU_ARM64_PAGE_SIZE, PROT_READ | PROT_WRITE,
			MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
		if (address < 0) {
			fprintf(stderr, "mldr: cannot allocate ARM64 TLS: %s\n", strerror(-address));
			exit(1);
		}
		tpidr = (uintptr_t)address;
	}

	struct arm64_thread_memory thread = {
		.tsd_slot = tpidr ? tpidr + EMU_ARM64_TSD_SLOT_OFFSET : 0,
		.publish_tsd = publish_tsd,
	};
	const struct darling_emu_arm64_memory memory = {&thread, read_guest, write_guest, exchange_guest};
	struct darling_emu_arm64_process* process = create_process(1);
	struct darling_emu_arm64* cpu = create(process, &memory);
	thread.cpu = cpu;
	if (!cpu) {
		fputs("mldr: cannot create ARM64 virtual CPU\n", stderr);
		exit(1);
	}

	struct darling_emu_arm64_state state = {.pc = lr->entry_point, .sp = lr->stack_top, .tpidr = tpidr};
	struct arm64_code_cache cache = {process, invalidate};
	guest_vm.context = &cache;
	guest_vm.invalidate = invalidate_code;
	struct darling_emu_arm64_exit stop;
	for (;;) {
		stop = run(cpu, &state);
		if (stop.reason != DARLING_EMU_ARM64_SVC || stop.immediate != 0)
			break;
		state.x[0] = linux_syscall(&state);
	}
	destroy(cpu);
	destroy_process(process);
	switch (stop.reason) {
	case DARLING_EMU_ARM64_SVC:
		// ARM64 Darwin BSD trap ABI: x16 is the syscall number and x0
		// holds argument one. See XNU bsd/dev/arm/systemcalls.c and
		// bsd/kern/syscalls.master for SYS_exit (1).
		if (stop.immediate == 0x80 && state.x[16] == 1)
			_exit((int)state.x[0]);
		fprintf(stderr, "mldr: unsupported ARM64 SVC #%u, x16=%lu, x8=%lu\n",
			stop.immediate, (unsigned long)state.x[16], (unsigned long)state.x[8]);
		break;
	case DARLING_EMU_ARM64_FETCH_FAULT:
	case DARLING_EMU_ARM64_READ_FAULT:
	case DARLING_EMU_ARM64_WRITE_FAULT:
		raise(SIGSEGV);
		break;
	case DARLING_EMU_ARM64_BREAKPOINT:
		raise(SIGTRAP);
		break;
	case DARLING_EMU_ARM64_ILLEGAL:
		raise(SIGILL);
		break;
	}
	_exit(1);
}
