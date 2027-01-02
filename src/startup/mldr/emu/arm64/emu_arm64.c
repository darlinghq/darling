/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "emu_arm64_blocking.h"
#include "emu_arm64.h"
#include "emu_arm64_backend.h"
#include "emu_arm64_hostlib.h"
#include "emu_arm64_hostcall.h"
#include "emu_arm64_shared_cache.h"
#include "emu_arm64_signals.h"
#include "emu_arm64_syscalls.h"
#include "emu_arm64_vm.h"
#include "../../commpage.h"
#include "../../loader.h"
#include "../../elfcalls/thread_stack.h"
#include "../emu_bridge.h"

#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <linux/futex.h>
#include <linux/limits.h>
#include <malloc.h>
#include <poll.h>
#include <semaphore.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <sys/epoll.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/shm.h>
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
#include <sys/time.h>
#include <sys/utsname.h>
#include <sys/vfs.h>
#include <termios.h>
#include <unistd.h>

#ifndef CSIGNAL
#define CSIGNAL 0xff
#endif
#ifndef CLONE_PIDFD
#define CLONE_PIDFD 0x00001000
#endif
#ifndef CLONE_INTO_CGROUP
#define CLONE_INTO_CGROUP 0x200000000ULL
#endif
#if defined(SYS_openat2) && __has_include(<linux/openat2.h>)
#include <linux/openat2.h>
#define MLDR_HAS_OPENAT2 1
#endif

#define PRIVATE
#include <arm/cpu_capabilities.h>
#include <darling/commpage_caps.h>
#undef PRIVATE

#define BACKEND_LIB "libdarling-dynarmic.so"

// The Linux ARM64 HWCAP bits of the instructions the translator implements: FP, ASIMD,
// AES, PMULL, SHA1, SHA2, CRC32 and the ARMv8.1 atomics. The commpage reports the same set.
#define GUEST_ARM64_HWCAP ((UINT64_C(1) << 0) | (UINT64_C(1) << 1) | (UINT64_C(1) << 3) | \
	(UINT64_C(1) << 4) | (UINT64_C(1) << 5) | (UINT64_C(1) << 6) | (UINT64_C(1) << 7) | (UINT64_C(1) << 8))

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
};

struct emu_arm64_thread {
	struct arm64_thread_memory memory;
	uintptr_t tpidr;
	uintptr_t sp;
	uint64_t tpidrro;
	struct darling_thread_create_callbacks callbacks;
	struct emu_arm64_signals signals;
	// A callback from host code ended with a single step; the thread stops when the call that ran it is done.
	bool stepped_callback;
	// What get_errno returns: errno after the last elfcall. The guest asks for it with a second call, and a signal
	// handler of the guest can run in between; host calls made to deliver the signal change the host's errno.
	int call_errno;
	bool worker;
};

static __thread struct emu_arm64_thread* current_thread;
static struct darling_emu_arm64_process* process;
static __typeof__(darling_emu_arm64_create)* create_cpu;
static __typeof__(darling_emu_arm64_run)* run_cpu;
static __typeof__(darling_emu_arm64_interrupt)* interrupt_cpu;
static __typeof__(darling_emu_arm64_destroy)* destroy_cpu;
static __typeof__(darling_emu_arm64_invalidate)* invalidate_cpu;
static __typeof__(darling_emu_arm64_set_debug_registers)* set_cpu_debug_registers;
static __typeof__(darling_emu_arm64_fork_prepare)* prepare_cpu_fork;
static __typeof__(darling_emu_arm64_fork_lock)* lock_cpu_fork;
static __typeof__(darling_emu_arm64_fork_finish)* finish_cpu_fork;
static __typeof__(darling_emu_arm64_cache_open)* open_code_cache;
static __typeof__(darling_emu_arm64_map_image)* map_code_image;
static __typeof__(darling_emu_arm64_cache_save)* save_code_cache;
static __typeof__(darling_emu_arm64_aot_open)* open_aot_store;
static __typeof__(darling_emu_arm64_shared_cache_open)* open_shared_cache_store;
static __typeof__(darling_emu_arm64_map_shared_cache)* map_shared_cache;
static __typeof__(darling_emu_arm64_shared_cache_remember_file)* remember_shared_cache_file;

// The loader's executable mappings (the main executable and dyld), reported to the backend once it is loaded.
#define EARLY_IMAGES 8
static struct darling_emu_arm64_image early_images[EARLY_IMAGES];
static size_t early_image_count;
static bool code_cache_open;
static bool aot_store_open;
static bool shared_cache_open;

// Describes an executable mapping of a file for the persistent translation cache: the file's identity, and the UUID
// and CPU type of the Mach-O header at the start of the mapping (a mapping of an image's __TEXT starts with it).
// False when the mapping has no such header with a UUID: its translations are never kept.
static bool describe_image(uintptr_t start, size_t size, int fd, off_t offset, struct darling_emu_arm64_image* image)
{
	struct stat st;
	if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode))
		return false;
	uint8_t buffer[16384];
	const ssize_t length = pread(fd, buffer, sizeof(buffer), offset);
	struct mach_header_64 header;
	if (length < (ssize_t)sizeof(header))
		return false;
	memcpy(&header, buffer, sizeof(header));
	if (header.magic != MH_MAGIC_64 || header.cputype != CPU_TYPE_ARM64 ||
		header.sizeofcmds > (size_t)length - sizeof(header))
		return false;
	memset(image, 0, sizeof(*image));
	for (uint32_t i = 0, p = sizeof(header); i < header.ncmds && p + sizeof(struct load_command) <= sizeof(header) + header.sizeofcmds; i++) {
		struct load_command lc;
		memcpy(&lc, buffer + p, sizeof(lc));
		if (lc.cmdsize < sizeof(lc) || lc.cmdsize > sizeof(header) + header.sizeofcmds - p)
			return false;
		if (lc.cmd == LC_UUID && lc.cmdsize >= sizeof(struct uuid_command)) {
			struct uuid_command uuid;
			memcpy(&uuid, buffer + p, sizeof(uuid));
			memcpy(image->uuid, uuid.uuid, sizeof(image->uuid));
			break;
		}
		p += lc.cmdsize;
	}
	static const uint8_t no_uuid[16];
	if (memcmp(image->uuid, no_uuid, sizeof(no_uuid)) == 0)
		return false;
	image->address = start;
	image->size = size;
	image->cputype = (uint32_t)header.cputype;
	image->cpusubtype = (uint32_t)header.cpusubtype;
	image->file_offset = (uint64_t)offset;
	image->inode = st.st_ino;
	image->file_size = (uint64_t)st.st_size;
	image->mtime_sec = st.st_mtim.tv_sec;
	image->mtime_nsec = st.st_mtim.tv_nsec;
	return true;
}

// The process ends: what it translated is kept for the next time the program runs.
static void exit_process(int status) __attribute__((noreturn));
static void exit_process(int status)
{
	if (code_cache_open)
		save_code_cache(process);
	_exit(status);
}

void emu_arm64_note_image(uintptr_t start, size_t size, int fd, off_t offset)
{
	if (early_image_count < EARLY_IMAGES && describe_image(start, size, fd, offset, &early_images[early_image_count]))
		early_image_count++;
}
static pthread_mutex_t fork_lock = PTHREAD_MUTEX_INITIALIZER;

static bool read_guest(void* context, uint64_t address, void* data, size_t size, bool execute)
{
	(void)context;
	return emu_arm64_vm_read(&guest_vm, address, data, size, execute);
}

static bool write_guest(void* context, uint64_t address, const void* data, size_t size)
{
	(void)context;
	return emu_arm64_vm_write(&guest_vm, address, data, size);
}

static enum darling_emu_arm64_exchange exchange_guest(void* context, uint64_t address,
	void* expected, const void* replacement, size_t size)
{
	(void)context;
	return emu_arm64_vm_exchange(&guest_vm, address, expected, replacement, size);
}

static bool fast_svc(void* context, uint64_t address, uint32_t immediate, uint64_t x[9]);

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

	// The counts hw.ncpu and hw.activecpu report: libdispatch, for one, takes the width of dispatch_apply() from here.
	const uint8_t cpus = commpage_cpu_count(sysconf(_SC_NPROCESSORS_CONF));
	// What the translator implements (GUEST_ARM64_HWCAP). Host x86 feature
	// bits do not describe it.
	const uint64_t caps = kHasNeon | kHasVfp | kHasFMA | kHasARMv8Crypto | kHasARMv81Atomics |
		kHasARMv8Crc32 | kCache64 | (cpus == 1 ? kUP : 0) | ((uint64_t)cpus << kNumCPUsShift);
	const uint32_t caps32 = (uint32_t)caps;
	const uint16_t version = _COMM_PAGE_THIS_VERSION;
#define FIELD(name) (page + (_COMM_PAGE_##name - _COMM_PAGE64_BASE_ADDRESS))
	memcpy(FIELD(SIGNATURE), "commpage 64-bit", sizeof("commpage 64-bit"));
	memcpy(FIELD(VERSION), &version, sizeof(version));
	memcpy(FIELD(CPU_CAPABILITIES64), &caps, sizeof(caps));
	memcpy(FIELD(CPU_CAPABILITIES), &caps32, sizeof(caps32));
#if DARLING_EMU_GUEST_PPC
	// the other architectures here are the x86-64 host's own, so nothing of them is ruled out
	page[DARLING_COMMPAGE_ARM64_GUESTS_OFFSET] = DARLING_COMMPAGE_ARM64_PPC_GUEST;
#endif
	*FIELD(ACTIVE_CPUS) = commpage_active_cpu_count();
	*FIELD(PHYSICAL_CPUS) = *FIELD(LOGICAL_CPUS) = cpus;
	*FIELD(CACHE_LINESIZE) = 64;
	*FIELD(USER_PAGE_SHIFT_64) = *FIELD(KERNEL_PAGE_SHIFT) = page_shift;
	// User space reads the backend's counter, which counts mach time (ABI 11), and adds TIMEBASE_OFFSET (zero).
	*FIELD(USER_TIMEBASE) = USER_TIMEBASE_SPEC;
	struct sysinfo info;
	if (sysinfo(&info) == 0) {
		const uint64_t bytes = (uint64_t)info.totalram * info.mem_unit;
		memcpy(FIELD(MEMORY_SIZE), &bytes, sizeof(bytes));
	}
	const uint64_t boottime = commpage_boottime_usec();
	memcpy(FIELD(BOOTTIME_USEC), &boottime, sizeof(boottime));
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

const char* emu_arm64_missing_backend(void)
{
	void* handle = open_backend();
	if (handle == NULL)
		return "no backend library " BACKEND_LIB;
	dlclose(handle);
	return NULL;
}

#define ELFCALL_INDEX(member) (offsetof(struct elf_calls, member) / sizeof(void*))
#define ELFCALL_BASE DARLING_EMU_ELFCALL_SYSCALL_BASE
#define ELFCALL_COUNT (sizeof(struct arm64_elf_calls) / sizeof(void*))
#define ELFCALL_GUEST_HWCAP (offsetof(struct arm64_elf_calls, guest_hwcap) / sizeof(void*))

struct arm64_elfcall_page {
	uintptr_t table[ELFCALL_COUNT];
	struct sockaddr_un socket_address;
	uint32_t stubs[ELFCALL_COUNT][4];
	uint32_t callback_return;
	uint32_t signal_return[2];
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
		const uint32_t number = ELFCALL_BASE + i;
		emu_arm64_write_call_stub(elfcalls->stubs[i], number);
		elfcalls->table[i] = (uintptr_t)elfcalls->stubs[i];
	}

	elfcalls->callback_return = 0xd4000001; // svc #0
	elfcalls->signal_return[0] = 0xd2801168; // mov x8, #139 (rt_sigreturn)
	elfcalls->signal_return[1] = 0xd4000001; // svc #0

	long error = emu_arm64_vm_protect(&guest_vm, guest, size, PROT_READ | PROT_EXEC);
	if (error < 0) {
		fprintf(stderr, "mldr: cannot protect ARM64 elf_calls: %s\n", strerror(-error));
		exit(1);
	}
	return (uintptr_t)elfcalls->table;
}

static struct emu_arm64_thread* make_thread(bool tls)
{
	struct emu_arm64_thread* thread = calloc(1, sizeof(*thread));
	if (!thread)
		return NULL;
	if (tls) {
		const long address = emu_arm64_vm_map(&guest_vm, 0, EMU_ARM64_PAGE_SIZE, PROT_READ | PROT_WRITE,
			MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
		if (address < 0) {
			free(thread);
			errno = -address;
			return NULL;
		}
		thread->tpidr = (uintptr_t)address;
		thread->memory.tsd_slot = thread->tpidr + EMU_ARM64_TSD_SLOT_OFFSET;
		// The guest reads its CPU number here (darling_rseq_cpu_offset), as a native thread reads its rseq area,
		// so _os_cpu_number(), which libmalloc calls for every allocation, needs no system call. It is always 0,
		// what getcpu answers: the commpage describes one guest CPU.
		int32_t* const cpu_id = (int32_t*)(thread->tpidr + EMU_ARM64_RSEQ_CPU_OFFSET);
		cpu_id[0] = cpu_id[1] = 0;
	}

	// libsystem_kernel publishes the Darwin TSD base in the thread's slot; TPIDRRO_EL0 reads it from there.
	const struct darling_emu_arm64_memory memory = {&thread->memory, read_guest, write_guest, exchange_guest,
		thread->memory.tsd_slot, fast_svc};
	thread->memory.cpu = create_cpu(process, &memory);
	if (thread->memory.cpu) {
		atomic_init(&thread->signals.captured, 0);
		thread->signals.cpu = thread->memory.cpu;
		thread->signals.interrupt = interrupt_cpu;
		return thread;
	}
	if (thread->memory.tsd_slot)
		emu_arm64_vm_unmap(&guest_vm, thread->memory.tsd_slot - EMU_ARM64_TSD_SLOT_OFFSET, EMU_ARM64_PAGE_SIZE);
	free(thread);
	errno = EAGAIN;
	return NULL;
}

static void release_thread(struct emu_arm64_thread* thread)
{
	destroy_cpu(thread->memory.cpu);
	if (thread->memory.tsd_slot)
		emu_arm64_vm_unmap(&guest_vm, thread->memory.tsd_slot - EMU_ARM64_TSD_SLOT_OFFSET, EMU_ARM64_PAGE_SIZE);
	free(thread);
}

static long allocate_workqueue_thread(size_t stack_size, size_t object_size,
	uintptr_t* guest_pth, size_t* mapping_size)
{
	const size_t guard_size = EMU_ARM64_PAGE_SIZE;
	if (!stack_size || (stack_size & (guard_size - 1)))
		return -EINVAL;
	if (stack_size > SIZE_MAX - guard_size || object_size > SIZE_MAX - stack_size - guard_size)
		return -ENOMEM;
	*mapping_size = guard_size + stack_size + object_size;
	long base = emu_arm64_vm_map(&guest_vm, 0, *mapping_size, PROT_READ | PROT_WRITE,
		MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (base < 0)
		return base;
	long result = emu_arm64_vm_protect(&guest_vm, (uintptr_t)base, guard_size, PROT_NONE);
	if (!result) {
		*guest_pth = (uintptr_t)base + guard_size + stack_size;
		struct _dthread state = {0};
		dthread_structure_init(&state, (dthread_t)*guest_pth, guard_size, (void*)*guest_pth,
			stack_size, (void*)base, *mapping_size);
		if (emu_arm64_vm_write(&guest_vm, *guest_pth, &state, sizeof(state)))
			return base;
		result = -EFAULT;
	}
	emu_arm64_vm_unmap(&guest_vm, (uintptr_t)base, *mapping_size);
	return result;
}

static long create_thread(const struct darling_emu_arm64_state* state)
{
	const uint64_t* x = state->x;
	uintptr_t guest_pth;
	if (!emu_arm64_vm_read(&guest_vm, state->sp, &guest_pth, sizeof(guest_pth), false)) {
		errno = EFAULT;
		return 0;
	}
	const bool workqueue = !x[3];
	if ((!workqueue && !guest_pth) || (workqueue && guest_pth)) {
		errno = ENOTSUP;
		return 0;
	}
	if (x[1] < sizeof(struct _dthread) || !emu_arm64_vm_access(&guest_vm, x[2], 4, PROT_EXEC)) {
		errno = EFAULT;
		return 0;
	}
	// Ordinary pthreads supply their object and stack. The first and sixth
	// arguments both hold the stack's upper bound in that case.
	size_t stack_size = x[0];
	if (!workqueue) {
		uintptr_t bottom;
		if (!emu_arm64_vm_access(&guest_vm, guest_pth, x[1], PROT_READ | PROT_WRITE) ||
			!emu_arm64_vm_read(&guest_vm, guest_pth + offsetof(struct _dthread, stackbottom),
				&bottom, sizeof(bottom), false) ||
			bottom >= x[5] || !emu_arm64_vm_access(&guest_vm, bottom, x[5] - bottom, PROT_WRITE)) {
			errno = EFAULT;
			return 0;
		}
		stack_size = x[5] - bottom;
	}
	struct darling_thread_create_callbacks callbacks;
	if (!emu_arm64_vm_read(&guest_vm, x[7], &callbacks, sizeof(callbacks), false)) {
		errno = EFAULT;
		return 0;
	}
	struct emu_arm64_thread* thread = make_thread(true);
	if (!thread)
		return 0;
	thread->worker = true;
	thread->callbacks = callbacks;
	long mapping = 0;
	size_t mapping_size = 0;
	if (workqueue) {
		mapping = allocate_workqueue_thread(stack_size, x[1], &guest_pth, &mapping_size);
		if (mapping < 0) {
			release_thread(thread);
			errno = -mapping;
			return 0;
		}
	}
	void* pth = emu_arm64_host_thread_create(stack_size, x[1], (void*)x[2],
		x[3], x[4], x[5], x[6], thread, (void*)guest_pth);
	if (!pth) {
		const int error = errno;
		if (mapping)
			emu_arm64_vm_unmap(&guest_vm, (uintptr_t)mapping, mapping_size);
		release_thread(thread);
		errno = error;
	}
	return (uintptr_t)pth;
}

static long fork_guest(void)
{
	pthread_mutex_lock(&fork_lock);
	if (!emu_arm64_signal_fork_lock()) {
		const int error = errno;
		pthread_mutex_unlock(&fork_lock);
		return -error;
	}

	// Drain JIT callbacks before freezing the mappings. VM invalidation
	// takes the backend lock, so take it only after locking the VM.
	prepare_cpu_fork(process);
	emu_arm64_hostlib_fork_lock();
	emu_arm64_vm_fork_lock(&guest_vm);
	lock_cpu_fork(process);
	const long result = host_elfcalls->native_fork();
	const bool child = result == 0;
	finish_cpu_fork(current_thread->memory.cpu, child);
	emu_arm64_vm_fork_finish(&guest_vm, child);
	emu_arm64_hostlib_fork_unlock(child);
	if (child)
		fork_lock = (pthread_mutex_t)PTHREAD_MUTEX_INITIALIZER;
	else
		pthread_mutex_unlock(&fork_lock);
	emu_arm64_signal_fork_finish(&current_thread->signals, child);
	return result;
}

static void abort_host_lookup(const char* operation, uintptr_t address)
{
	char name[PATH_MAX];
	if (emu_arm64_vm_read_string(&guest_vm, address, name, sizeof(name)) != 0)
		strcpy(name, "<invalid guest string>");
	fprintf(stderr, "mldr: ARM64 ELF %s failed for %s\n", operation, name);
	abort();
}

// sem_wait() on a host semaphore. The host C library restarts its wait after a signal, before the guest's handler has
// run (see emu_arm64_blocking.h), so the wait is taken in short pieces and ends when a signal for the guest is there.
static long wait_semaphore(sem_t* semaphore)
{
	enum { PIECE_NS = 50 * 1000 * 1000 };
	for (;;) {
		struct timespec until;
		if (clock_gettime(CLOCK_REALTIME, &until) < 0)
			return -1;
		until.tv_nsec += PIECE_NS;
		until.tv_sec += until.tv_nsec / 1000000000;
		until.tv_nsec %= 1000000000;
		if (sem_timedwait(semaphore, &until) == 0)
			return 0;
		if (errno != ETIMEDOUT && errno != EINTR)
			return -1;
		switch (emu_arm64_signal_waiting(&current_thread->signals)) {
		case EMU_ARM64_SIGNAL_RESTARTS:
			return -EMU_ARM64_RESTART;
		case EMU_ARM64_SIGNAL_INTERRUPTS:
			errno = EINTR;
			return -1;
		case EMU_ARM64_SIGNAL_NONE:
			break;
		}
	}
}

static long dispatch_elfcall(uint32_t index, struct darling_emu_arm64_state* state)
{
	const uint64_t* x = state->x;
	switch (index) {
	case ELFCALL_INDEX(dlopen):
		return emu_arm64_hostlib_open(&guest_vm, x[0]);
	case ELFCALL_INDEX(dlsym):
		return emu_arm64_hostlib_symbol(&guest_vm, x[0], x[1]);
	case ELFCALL_INDEX(dlclose):
		return emu_arm64_hostlib_close(x[0]);
	case ELFCALL_INDEX(dlclose_fatal):
		if (emu_arm64_hostlib_close(x[0]) != 0) {
			fprintf(stderr, "mldr: ARM64 ELF dlclose of an unknown handle %#llx\n", (unsigned long long)x[0]);
			abort();
		}
		return 0;
	case ELFCALL_INDEX(dlerror):
		return emu_arm64_hostlib_error(&guest_vm);
	case ELFCALL_INDEX(dlopen_fatal): {
		const uintptr_t token = emu_arm64_hostlib_open(&guest_vm, x[0]);
		if (!token)
			abort_host_lookup("library load", x[0]);
		return token;
	}
	case ELFCALL_INDEX(dlsym_fatal): {
		const uintptr_t stub = emu_arm64_hostlib_symbol(&guest_vm, x[0], x[1]);
		if (!stub)
			abort_host_lookup("symbol lookup", x[1]);
		return stub;
	}
	case ELFCALL_INDEX(darling_thread_create):
		return create_thread(state);
	case ELFCALL_INDEX(darling_thread_terminate):
		if (current_thread->worker) {
			emu_arm64_signal_adopt(NULL);
			release_thread(current_thread);
			current_thread = NULL;
		}
		return host_elfcalls->darling_thread_terminate((void*)x[0], x[1], x[2]);
	case ELFCALL_INDEX(get_errno):
		return current_thread->call_errno;
	case ELFCALL_INDEX(shm_open):
	case ELFCALL_INDEX(shm_unlink): {
		// libsystem_kernel already converted the flags and scoped the name.
		char name[PATH_MAX];
		const int error = emu_arm64_vm_read_string(&guest_vm, x[0], name, sizeof(name));
		if (error) {
			errno = -error;
			return -1;
		}
		if (index == ELFCALL_INDEX(shm_open))
			return host_elfcalls->shm_open(name, (int)x[1], (unsigned short)x[2]);
		return host_elfcalls->shm_unlink(name);
	}
	case ELFCALL_INDEX(sem_open):
	case ELFCALL_INDEX(sem_unlink): {
		// libsystem_kernel already converted the flags and scoped the name.
		char name[PATH_MAX];
		const int error = emu_arm64_vm_read_string(&guest_vm, x[0], name, sizeof(name));
		if (error) {
			errno = -error;
			return index == ELFCALL_INDEX(sem_open) ? 0 : -1; // SEM_FAILED is null here
		}
		// The guest only passes the semaphore's host address back to the calls below.
		if (index == ELFCALL_INDEX(sem_open))
			return (long)(uintptr_t)host_elfcalls->sem_open(name, (int)x[1], (unsigned short)x[2], (unsigned int)x[3]);
		return host_elfcalls->sem_unlink(name);
	}
	case ELFCALL_INDEX(sem_wait):
		return wait_semaphore((sem_t*)x[0]);
	case ELFCALL_INDEX(sem_trywait):
		return host_elfcalls->sem_trywait((int*)x[0]);
	case ELFCALL_INDEX(sem_post):
		return host_elfcalls->sem_post((int*)x[0]);
	case ELFCALL_INDEX(sem_close):
		return host_elfcalls->sem_close((int*)x[0]);
	case ELFCALL_INDEX(dserver_socket_address):
		return (uintptr_t)&elfcalls->socket_address;
	case ELFCALL_INDEX(dserver_per_thread_socket):
		return host_elfcalls->dserver_per_thread_socket();
	case ELFCALL_INDEX(dserver_per_thread_socket_refresh):
		host_elfcalls->dserver_per_thread_socket_refresh();
		return 0;
	case ELFCALL_INDEX(dserver_close_socket):
		host_elfcalls->dserver_close_socket((int)x[0]);
		return 0;
	case ELFCALL_INDEX(dserver_get_process_lifetime_pipe):
		return host_elfcalls->dserver_get_process_lifetime_pipe();
	case ELFCALL_INDEX(dserver_process_lifetime_pipe_refresh):
		return host_elfcalls->dserver_process_lifetime_pipe_refresh();
	case ELFCALL_INDEX(dserver_close_process_lifetime_pipe):
		host_elfcalls->dserver_close_process_lifetime_pipe((int)x[0]);
		return 0;
	case ELFCALL_INDEX(native_fork):
		return fork_guest();
	case ELFCALL_INDEX(postfork_child):
		host_elfcalls->postfork_child();
		return 0;
	case ELFCALL_INDEX(memory_written): // not offered: the caller looks at its memory itself
		return -1;
	case ELFCALL_INDEX(host_file): {
		const elf_file_transfer_t transfer = emu_arm64_vm_access(&guest_vm, x[1], 4, PROT_EXEC)
			? (elf_file_transfer_t)emu_arm64_callback_for(NULL, -1, x[1]) : NULL;
		return transfer ? (long)(uintptr_t)host_elfcalls->host_file((void*)x[0], transfer, (int)x[2], (int)x[3]) : 0;
	}
	case ELFCALL_INDEX(host_file_close):
		host_elfcalls->host_file_close((void*)x[0]);
		return 0;
	case ELFCALL_INDEX(guest_file):
		return (long)(uintptr_t)host_elfcalls->guest_file((void*)x[0]);
	case ELFCALL_INDEX(darling_thread_get_stack):
		return (uintptr_t)host_elfcalls->darling_thread_get_stack();
	case ELFCALL_INDEX(exit):
		exit_process((int)x[0]);
	case ELFCALL_INDEX(inherited_nofile_limit): {
		unsigned int limits[2];
		if (!emu_arm64_vm_access(&guest_vm, x[0], sizeof(limits), PROT_WRITE))
			return -1;
		const int result = host_elfcalls->inherited_nofile_limit(limits);
		if (result == 0 && !emu_arm64_vm_write(&guest_vm, x[0], limits, sizeof(limits)))
			return -1;
		return result;
	}
	case ELFCALL_INDEX(sysconf):
		return host_elfcalls->sysconf((int)x[0]);
	case ELFCALL_GUEST_HWCAP:
		return x[0] == 0 ? GUEST_ARM64_HWCAP : 0;
	default:
		fprintf(stderr, "mldr: ARM64 elf_calls slot %u is unsupported\n", index);
		_exit(1);
	}
}

static long io_result(long result)
{
	return result == -1 ? -errno : result;
}

static long fd_pair_result(int result, uintptr_t address, const int fds[2])
{
	_Static_assert(sizeof(int[2]) == 8, "Linux AArch64 descriptor pair");
	if (result < 0)
		return -errno;
	if (emu_arm64_vm_write(&guest_vm, address, fds, sizeof(int[2])))
		return 0;
	close(fds[0]);
	close(fds[1]);
	return -EFAULT;
}

enum arm64_file_op { ARM64_READ, ARM64_PREAD, ARM64_WRITE, ARM64_PWRITE, ARM64_GETDENTS64 };

static size_t max_rw_count(void)
{
	return INT_MAX & ~((size_t)sysconf(_SC_PAGESIZE) - 1);
}

static long file_io(enum arm64_file_op operation, const uint64_t* x)
{
	const int fd = (int)x[0];
	// Linux caps a single read or write at the largest page-aligned int.
	const size_t max_io = max_rw_count();
	const uint64_t count = operation == ARM64_GETDENTS64 ? (uint32_t)x[2] : x[2];
	const size_t size = count > max_io ? max_io : (size_t)count;
	const bool writing = operation == ARM64_WRITE || operation == ARM64_PWRITE;
	if (!emu_arm64_vm_access(&guest_vm, x[1], size, writing ? PROT_READ : PROT_WRITE))
		return -EFAULT;

	// An I/O syscall may block. Use a host-owned buffer so other guest
	// CPUs can change their mappings while the kernel has the buffer.
	// Keep the guest pointer's page offset for direct I/O alignment checks.
	void* storage = NULL;
	char* buffer = NULL;
	if (size) {
		const size_t offset = x[1] & (EMU_ARM64_PAGE_SIZE - 1);
		const int error = posix_memalign(&storage, EMU_ARM64_PAGE_SIZE, size + offset);
		if (error)
			return -error;
		buffer = (char*)storage + offset;
	}
	long result;
	if (writing) {
		if (!emu_arm64_vm_read(&guest_vm, x[1], buffer, size, false))
			result = -EFAULT;
		else
			result = operation == ARM64_WRITE ?
				emu_arm64_blocking_call(SYS_write, fd, (long)buffer, (long)size, 0, 0, 0) :
				io_result(pwrite(fd, buffer, size, (off_t)x[3]));
	} else {
		if (operation == ARM64_GETDENTS64) {
			// The two Linux ABIs share the linux_dirent64 layout.
			// The kernel can leave record padding unwritten.
			if (size)
				memset(buffer, 0, size);
			result = io_result(syscall(SYS_getdents64, fd, buffer, (unsigned int)size));
		} else {
			result = operation == ARM64_READ ?
				emu_arm64_blocking_call(SYS_read, fd, (long)buffer, (long)size, 0, 0, 0) :
				io_result(pread(fd, buffer, size, (off_t)x[3]));
		}
		if (result > 0 && !emu_arm64_vm_write(&guest_vm, x[1], buffer, (size_t)result))
			result = -EFAULT;
	}
	free(storage);
	return result;
}

static void close_received_descriptors(struct msghdr* msg)
{
	for (struct cmsghdr* cmsg = CMSG_FIRSTHDR(msg); cmsg; cmsg = CMSG_NXTHDR(msg, cmsg)) {
		if (cmsg->cmsg_level != SOL_SOCKET || cmsg->cmsg_len < CMSG_LEN(0))
			continue;
		if (cmsg->cmsg_type == SCM_RIGHTS
#ifdef SCM_PIDFD
			|| cmsg->cmsg_type == SCM_PIDFD
#endif
		) {
			const int* fds = (const int*)CMSG_DATA(cmsg);
			const size_t count = (cmsg->cmsg_len - CMSG_LEN(0)) / sizeof(*fds);
			for (size_t i = 0; i < count; ++i)
				close(fds[i]);
		}
	}
}

static long socket_message(const uint64_t* x, bool receive)
{
	// AArch64 and x86_64 use the same Linux LP64 message and iovec layouts.
	struct msghdr guest;
	if (!emu_arm64_vm_read(&guest_vm, x[1], &guest, sizeof(guest), false))
		return -EFAULT;
	if (guest.msg_iovlen > IOV_MAX || guest.msg_controllen > INT_MAX)
		return -EMSGSIZE;
	struct sockaddr_storage name;
	if (guest.msg_name && ((int32_t)guest.msg_namelen < 0 ||
		(!receive && guest.msg_namelen > sizeof(name))))
		return -EINVAL;
	const size_t name_size = !guest.msg_name ? 0 :
		guest.msg_namelen > sizeof(name) ? sizeof(name) : guest.msg_namelen;
	const size_t count = guest.msg_iovlen;
	struct iovec guest_iov[count ? count : 1], host_iov[count ? count : 1];
	if (!emu_arm64_vm_read(&guest_vm, (uintptr_t)guest.msg_iov, guest_iov,
			count * sizeof(*guest_iov), false))
		return -EFAULT;
	const int data_prot = receive ? PROT_WRITE : PROT_READ;
	const size_t limit = max_rw_count();
	size_t total = 0;
	for (size_t i = 0; i < count; ++i) {
		const size_t size = guest_iov[i].iov_len;
		if (size > SSIZE_MAX)
			return -EINVAL;
		host_iov[i].iov_len = size > limit - total ? limit - total : size;
		total += host_iov[i].iov_len;
		if (!emu_arm64_vm_access(&guest_vm, (uintptr_t)guest_iov[i].iov_base,
				host_iov[i].iov_len, data_prot))
			return -EFAULT;
	}
	if (!emu_arm64_vm_access(&guest_vm, (uintptr_t)guest.msg_name, name_size, data_prot) ||
		!emu_arm64_vm_access(&guest_vm, (uintptr_t)guest.msg_control, guest.msg_controllen, data_prot))
		return -EFAULT;

	// The kernel can block in the socket syscall while another guest CPU
	// protects or unmaps its original buffers.
	char* payload = total ? malloc(total) : NULL;
	void* control = guest.msg_controllen ? calloc(1, guest.msg_controllen) : NULL;
	long result = -ENOMEM;
	if ((total && !payload) || (guest.msg_controllen && !control))
		goto done;
	struct msghdr host = guest;
	host.msg_name = guest.msg_name ? &name : NULL;
	host.msg_namelen = name_size;
	host.msg_iov = host_iov;
	host.msg_control = control;
	result = -EFAULT;
	if (!receive &&
		(!emu_arm64_vm_read(&guest_vm, (uintptr_t)guest.msg_name, &name, name_size, false) ||
		 !emu_arm64_vm_read(&guest_vm, (uintptr_t)guest.msg_control, control, guest.msg_controllen, false)))
		goto done;

	size_t offset = 0;
	for (size_t i = 0; i < count; ++i) {
		host_iov[i].iov_base = payload ? payload + offset : NULL;
		offset += host_iov[i].iov_len;
		if (!receive && !emu_arm64_vm_read(&guest_vm, (uintptr_t)guest_iov[i].iov_base,
				host_iov[i].iov_base, host_iov[i].iov_len, false))
			goto done;
	}

	result = emu_arm64_blocking_call(receive ? SYS_recvmsg : SYS_sendmsg, (int)x[0], (long)&host, (int)x[2], 0, 0, 0);
	if (receive && result >= 0) {
		struct emu_arm64_vm_output outputs[count + 5];
		size_t remaining = result;
		for (size_t i = 0; i < count; ++i) {
			const size_t copied = remaining < host_iov[i].iov_len ? remaining : host_iov[i].iov_len;
			outputs[i] = (struct emu_arm64_vm_output) {
				(uintptr_t)guest_iov[i].iov_base, host_iov[i].iov_base, copied,
			};
			remaining -= copied;
		}
		outputs[count] = (struct emu_arm64_vm_output) {
			(uintptr_t)guest.msg_name, &name, host.msg_namelen < name_size ? host.msg_namelen : name_size,
		};
		outputs[count + 1] = (struct emu_arm64_vm_output) {
			(uintptr_t)guest.msg_control, control, host.msg_controllen,
		};
		outputs[count + 2] = (struct emu_arm64_vm_output) {
			x[1] + offsetof(struct msghdr, msg_namelen), &host.msg_namelen, sizeof(host.msg_namelen),
		};
		outputs[count + 3] = (struct emu_arm64_vm_output) {
			x[1] + offsetof(struct msghdr, msg_controllen), &host.msg_controllen, sizeof(host.msg_controllen),
		};
		outputs[count + 4] = (struct emu_arm64_vm_output) {
			x[1] + offsetof(struct msghdr, msg_flags), &host.msg_flags, sizeof(host.msg_flags),
		};
		if (!emu_arm64_vm_write_outputs(&guest_vm, outputs, count + 5)) {
			close_received_descriptors(&host);
			result = -EFAULT;
		}
	}

done:
	free(control);
	free(payload);
	return result;
}

static long socket_sendto(const uint64_t* x)
{
	struct sockaddr_storage address;
	const socklen_t address_size = (socklen_t)x[5];
	if (x[4] && address_size > sizeof(address))
		return -EINVAL;
	if (x[4] && !emu_arm64_vm_read(&guest_vm, x[4], &address, address_size, false))
		return -EFAULT;

	const size_t limit = max_rw_count();
	const size_t size = x[2] > limit ? limit : (size_t)x[2];
	if (!emu_arm64_vm_access(&guest_vm, x[1], size, PROT_READ))
		return -EFAULT;
	// Keep the datagram in host memory while sendto may block.
	void* payload = size ? malloc(size) : NULL;
	if (size && !payload)
		return -ENOMEM;
	long result = -EFAULT;
	if (emu_arm64_vm_read(&guest_vm, x[1], payload, size, false))
		result = emu_arm64_blocking_call(SYS_sendto, (int)x[0], (long)payload, (long)size, (int)x[3],
			x[4] ? (long)&address : 0, address_size);
	free(payload);
	return result;
}

static long socket_recvfrom(const uint64_t* x)
{
	struct sockaddr_storage address;
	socklen_t address_size = sizeof(address);
	socklen_t guest_address_size = 0;
	if (x[4]) {
		if (!emu_arm64_vm_read(&guest_vm, x[5], &guest_address_size, sizeof(guest_address_size), false) ||
			!emu_arm64_vm_access(&guest_vm, x[5], sizeof(guest_address_size), PROT_WRITE))
			return -EFAULT;
		if (guest_address_size > INT_MAX)
			return -EINVAL;
	}

	const size_t limit = max_rw_count();
	const size_t size = x[2] > limit ? limit : (size_t)x[2];
	if (!emu_arm64_vm_access(&guest_vm, x[1], size, PROT_WRITE))
		return -EFAULT;
	void* payload = size ? malloc(size) : NULL;
	if (size && !payload)
		return -ENOMEM;

	long result = emu_arm64_blocking_call(SYS_recvfrom, (int)x[0], (long)payload, (long)size, (int)x[3],
		x[4] ? (long)&address : 0, x[4] ? (long)&address_size : 0);
	if (result >= 0) {
		size_t copied = address_size < guest_address_size ? address_size : guest_address_size;
		const struct emu_arm64_vm_output outputs[] = {
			{x[1], payload, (size_t)result < size ? (size_t)result : size},
			{x[4], &address, copied < sizeof(address) ? copied : sizeof(address)},
			{x[5], &address_size, x[4] ? sizeof(address_size) : 0},
		};
		if (!emu_arm64_vm_write_outputs(&guest_vm, outputs, 3))
			result = -EFAULT;
	}
	free(payload);
	return result;
}

// The AArch64 and x86 Linux encodings swap these two pairs in either direction.
static uint64_t swap_open_flags(uint64_t flags)
{
	uint64_t translated = flags & ~UINT64_C(0740000);
	if (flags & 0040000) translated |= 0200000;
	if (flags & 0100000) translated |= 0400000;
	if (flags & 0200000) translated |= 0040000;
	if (flags & 0400000) translated |= 0100000;
	return translated;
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
		char path[PATH_MAX];
		int error = emu_arm64_vm_read_string(&guest_vm, x[1], path, sizeof(path));
		if (error)
			return error;
		if (fstatat((int)x[0], path, &st, (int)x[3]) < 0)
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
	return emu_arm64_vm_write(&guest_vm, dest, &guest, sizeof(guest)) ? 0 : -EFAULT;
}

// Linux asm-generic/statfs.h with 64-bit words and the AArch64 alignment rules.
struct arm64_linux_statfs {
	int64_t type, bsize;
	uint64_t blocks, bfree, bavail, files, ffree;
	int32_t fsid[2];
	int64_t namelen, frsize, flags, spare[4];
};
_Static_assert(sizeof(struct arm64_linux_statfs) == 120, "AArch64 statfs layout");

// fstatfs of fd, or statfs of path when path is not NULL.
static long file_statfs(int fd, const char* path, uint64_t dest)
{
	if (!emu_arm64_vm_access(&guest_vm, dest, sizeof(struct arm64_linux_statfs), PROT_WRITE))
		return -EFAULT;

	struct statfs info;
	if ((path ? statfs(path, &info) : fstatfs(fd, &info)) < 0)
		return -errno;

	const struct arm64_linux_statfs guest = {
		.type = info.f_type, .bsize = info.f_bsize, .blocks = info.f_blocks,
		.bfree = info.f_bfree, .bavail = info.f_bavail, .files = info.f_files,
		.ffree = info.f_ffree, .fsid = { info.f_fsid.__val[0], info.f_fsid.__val[1] },
		.namelen = info.f_namelen, .frsize = info.f_frsize, .flags = info.f_flags,
	};
	return emu_arm64_vm_write(&guest_vm, dest, &guest, sizeof(guest)) ? 0 : -EFAULT;
}

// FUTEX_WAIT takes a timeout relative to now, FUTEX_WAIT_BITSET an absolute time on CLOCK_MONOTONIC, or on
// CLOCK_REALTIME with FUTEX_CLOCK_REALTIME. Both kinds of wait and wake are served (the bit-set forms are what
// FUTEX_WAIT and FUTEX_WAKE are with every bit set); other operations fail with ENOSYS.
static long guest_futex(const uint64_t* x)
{
	const int flags = x[1] & FUTEX_PRIVATE_FLAG;
	const bool realtime = x[1] & FUTEX_CLOCK_REALTIME;
	const int op = x[1] & FUTEX_CMD_MASK;
	switch (op) {
	case FUTEX_WAKE:
	case FUTEX_WAKE_BITSET: {
		const uint32_t bitset = op == FUTEX_WAKE ? FUTEX_BITSET_MATCH_ANY : (uint32_t)x[5];
		if (realtime)
			return -ENOSYS;
		if (!bitset)
			return -EINVAL;
		return emu_arm64_vm_futex_wake(&guest_vm, x[0], flags, (int)x[2], bitset);
	}
	case FUTEX_WAIT:
	case FUTEX_WAIT_BITSET: {
		if (op == FUTEX_WAIT_BITSET && !(uint32_t)x[5])
			return -EINVAL;
		struct timespec absolute;
		if (x[3]) {
			struct timespec timeout;
			if (!emu_arm64_vm_read(&guest_vm, x[3], &timeout, sizeof(timeout), false))
				return -EFAULT;
			if (timeout.tv_sec < 0 || timeout.tv_nsec < 0 || timeout.tv_nsec >= 1000000000)
				return -EINVAL;
			if (op == FUTEX_WAIT_BITSET) {
				absolute = timeout;
			} else {
				if (clock_gettime(CLOCK_MONOTONIC, &absolute) < 0)
					return -errno;
				absolute.tv_nsec += timeout.tv_nsec;
				const time_t seconds = absolute.tv_sec + absolute.tv_nsec / 1000000000;
				absolute.tv_nsec %= 1000000000;
				if (__builtin_add_overflow(seconds, timeout.tv_sec, &absolute.tv_sec))
					return -EOVERFLOW;
			}
		}
		// A relative timeout is measured the same on either clock.
		const clockid_t clock = op == FUTEX_WAIT_BITSET && realtime ? CLOCK_REALTIME : CLOCK_MONOTONIC;
		const long result = emu_arm64_vm_futex_wait(&guest_vm, x[0], flags, x[2], x[3] ? &absolute : NULL, clock);
		// A handler ends a wait with a timeout even with SA_RESTART (only the kernel itself could go on with what is left of
		// it); futex_waitv, which waits here, would start again.
		return result == -EMU_ARM64_RESTART && x[3] ? -EINTR : result;
	}
	default:
		return -ENOSYS;
	}
}

struct arm64_linux_epoll_event {
	uint32_t events;
	uint32_t padding;
	uint64_t data;
};

_Static_assert(sizeof(struct arm64_linux_epoll_event) == 16 &&
	offsetof(struct arm64_linux_epoll_event, data) == 8, "Linux ARM64 epoll_event layout");

static long epoll_ctl_guest(const uint64_t* x)
{
	const int operation = (int)x[1];
	struct epoll_event host;
	if (operation == EPOLL_CTL_ADD || operation == EPOLL_CTL_MOD) {
		struct arm64_linux_epoll_event guest;
		if (!emu_arm64_vm_read(&guest_vm, x[3], &guest, sizeof(guest), false))
			return -EFAULT;
		host.events = guest.events;
		host.data.u64 = guest.data;
		return io_result(epoll_ctl((int)x[0], operation, (int)x[2], &host));
	}
	return io_result(epoll_ctl((int)x[0], operation, (int)x[2], NULL));
}

static long epoll_wait_events(const uint64_t* x, struct epoll_event* events,
	struct emu_arm64_signals* thread, struct emu_arm64_sigaction* action, siginfo_t* info)
{
	uint64_t mask;
	if (!x[4])
		return emu_arm64_blocking_call(SYS_epoll_wait, (int)x[0], (long)events, (int)x[2], (int)x[3], 0, 0);
	if (x[5] != sizeof(mask))
		return -EINVAL;
	if (!emu_arm64_vm_read(&guest_vm, x[4], &mask, sizeof(mask), false))
		return -EFAULT;

	// Use a single host wait with the temporary mask. Keep signals already
	// captured by the emulator blocked in the kernel until they are consumed.
	const uint64_t previous = thread->mask;
	const uint64_t all = UINT64_MAX;
	if (syscall(SYS_rt_sigprocmask, SIG_SETMASK, &all, NULL, sizeof(all)) < 0)
		return -errno;
	thread->mask = mask & ~((UINT64_C(1) << (SIGKILL - 1)) | (UINT64_C(1) << (SIGSTOP - 1)));
	const uint64_t captured = atomic_load(&thread->captured);
	const uint64_t host_mask = thread->mask | captured;
	long result = -EINTR;
	if (!(captured & ~thread->mask))
		result = io_result(syscall(SYS_epoll_pwait, (int)x[0], events, (int)x[2],
			(int)x[3], &host_mask, sizeof(host_mask)));

	if (result == -EINTR) {
		while (emu_arm64_signal_pending(thread, info)) {
			if (emu_arm64_signal_get_action(info->si_signo, action))
				return result;
			if (!action->handler)
				emu_arm64_signal_default(info->si_signo);
		}
	}
	return emu_arm64_signal_set_mask(thread, previous) ? result : -errno;
}

// epoll_pwait2's timespec timeout as epoll_pwait's milliseconds, rounded up;
// a null timeout waits indefinitely. A negative errno for a bad timeout.
static long epoll_timeout_ms(uint64_t address)
{
	if (!address)
		return -1;
	struct timespec timeout;
	if (!emu_arm64_vm_read(&guest_vm, address, &timeout, sizeof(timeout), false))
		return -EFAULT;
	if (timeout.tv_sec < 0 || timeout.tv_nsec < 0 || timeout.tv_nsec >= 1000000000)
		return -EINVAL;
	if (timeout.tv_sec >= INT_MAX / 1000)
		return INT_MAX;
	return timeout.tv_sec * 1000 + (timeout.tv_nsec + 999999) / 1000000;
}

static long epoll_pwait_guest(const uint64_t* x, struct emu_arm64_signals* thread,
	struct emu_arm64_sigaction* action, siginfo_t* info)
{
	const int count = (int)x[2];
	if (count <= 0 || count > INT_MAX / (int)sizeof(struct arm64_linux_epoll_event))
		return -EINVAL;
	if (!emu_arm64_vm_access(&guest_vm, x[1], count * sizeof(struct arm64_linux_epoll_event), PROT_WRITE))
		return -EFAULT;

	struct epoll_event* host = malloc(count * sizeof(*host));
	if (!host)
		return -ENOMEM;
	long result = epoll_wait_events(x, host, thread, action, info);
	if (result > 0) {
		const size_t size = result * sizeof(struct arm64_linux_epoll_event);
		struct arm64_linux_epoll_event* guest = malloc(size);
		if (!guest) {
			result = -ENOMEM;
		} else {
			for (long i = 0; i < result; i++) {
				guest[i] = (struct arm64_linux_epoll_event){
					.events = host[i].events,
					.data = host[i].data.u64,
				};
			}
			if (!emu_arm64_vm_write(&guest_vm, x[1], guest, size))
				result = -EFAULT;
			free(guest);
		}
	}
	free(host);
	return result;
}

// process_vm_readv (write false) and process_vm_writev (write true) within this process: x[1] and x[3] are the guest
// addresses of the local and the remote vectors. process_vm_writev copies from the local buffers to the remote ones.
static long process_vm_guest(const uint64_t* x, bool write)
{
	if (x[5] || x[2] > IOV_MAX || x[4] > IOV_MAX)
		return -EINVAL;
	// Other host processes have no guest VM ownership information here.
	if ((pid_t)x[0] != getpid())
		return -ENOSYS;

	const size_t local_count = x[2], remote_count = x[4];
	struct iovec local[local_count ? local_count : 1];
	if (!emu_arm64_vm_read(&guest_vm, x[1], local, local_count * sizeof(*local), false))
		return -EFAULT;
	bool has_data = false;
	for (size_t i = 0; i < local_count; i++) {
		if (local[i].iov_len > SSIZE_MAX)
			return -EINVAL;
		has_data |= local[i].iov_len != 0;
	}
	if (!has_data)
		return 0;

	struct iovec remote[remote_count ? remote_count : 1];
	if (!emu_arm64_vm_read(&guest_vm, x[3], remote, remote_count * sizeof(*remote), false))
		return -EFAULT;
	for (size_t i = 0; i < remote_count; i++) {
		if (remote[i].iov_len > SSIZE_MAX)
			return -EINVAL;
	}
	// Both sides are this process, so a write is a read with the vectors' roles exchanged.
	return write ?
		emu_arm64_vm_read_vectors(&guest_vm, remote, remote_count, local, local_count, max_rw_count()) :
		emu_arm64_vm_read_vectors(&guest_vm, local, local_count, remote, remote_count, max_rw_count());
}

struct arm64_exec_vector {
	char** entries;
	size_t count;
};

static void free_exec_vector(struct arm64_exec_vector* vector)
{
	for (size_t i = 0; i < vector->count; ++i)
		free(vector->entries[i]);
	free(vector->entries);
}

static long copy_exec_vector(uintptr_t address, char* scratch, size_t max_string,
	size_t* remaining, struct arm64_exec_vector* vector)
{
	size_t capacity = 0;
	if (!address)
		return 0;
	for (;;) {
		uintptr_t item;
		if (!emu_arm64_vm_read(&guest_vm, address, &item, sizeof(item), false))
			return -EFAULT;
		if (!item)
			return 0;
		if (*remaining <= sizeof(item))
			return -E2BIG;
		size_t limit = *remaining - sizeof(item);
		if (limit > max_string)
			limit = max_string;
		const int error = emu_arm64_vm_read_string(&guest_vm, item, scratch, limit);
		if (error)
			return error == -ENAMETOOLONG ? -E2BIG : error;
		if (vector->count + 1 >= capacity) {
			const size_t new_capacity = capacity ? capacity * 2 : 16;
			char** entries = realloc(vector->entries, new_capacity * sizeof(*entries));
			if (!entries)
				return -ENOMEM;
			vector->entries = entries;
			capacity = new_capacity;
		}
		const size_t bytes = strlen(scratch) + 1;
		char* entry = malloc(bytes);
		if (!entry)
			return -ENOMEM;
		memcpy(entry, scratch, bytes);
		vector->entries[vector->count++] = entry;
		vector->entries[vector->count] = NULL;
		*remaining -= sizeof(item) + bytes;
		address += sizeof(item);
	}
}

static long exec_guest_path(const char* path, uint64_t argv_address, uint64_t envp_address)
{
	const size_t max_string = 32 * (size_t)getpagesize();
	// Linux caps the argument and environment area at three quarters of its
	// 8 MiB stack limit. The host still applies the current stack rlimit.
	size_t remaining = 6 * 1024 * 1024;
	char* scratch = malloc(max_string);
	if (!scratch)
		return -ENOMEM;
	struct arm64_exec_vector argv = {0}, envp = {0};
	long result = copy_exec_vector(argv_address, scratch, max_string, &remaining, &argv);
	if (!result)
		result = copy_exec_vector(envp_address, scratch, max_string, &remaining, &envp);
	free(scratch);
	if (!result)
		result = emu_arm64_signal_exec(&current_thread->signals, path, argv.entries, envp.entries);
	free_exec_vector(&envp);
	free_exec_vector(&argv);
	return result;
}

static long exec_guest(const uint64_t* x)
{
	char path[PATH_MAX];
	const int error = emu_arm64_vm_read_string(&guest_vm, x[0], path, sizeof(path));
	if (error)
		return error;
	return exec_guest_path(path, x[1], x[2]);
}

static long file_getxattr(const uint64_t* x)
{
	char path[PATH_MAX], name[XATTR_NAME_MAX + 1];
	const bool by_fd = x[8] == 10;
	int error = emu_arm64_vm_read_string(&guest_vm, x[1], name, sizeof(name));
	if (error)
		return error == -ENAMETOOLONG ? -ERANGE : error;
	if (!by_fd) {
		error = emu_arm64_vm_read_string(&guest_vm, x[0], path, sizeof(path));
		if (error)
			return error;
	}

	const size_t size = x[3] > XATTR_SIZE_MAX ? XATTR_SIZE_MAX : x[3];
	void* value = size ? malloc(size) : NULL;
	if (size && !value)
		return -ENOMEM;
	long result;
	if (by_fd)
		result = io_result(fgetxattr((int)x[0], name, value, size));
	else if (x[8] == 9)
		result = io_result(lgetxattr(path, name, value, size));
	else
		result = io_result(getxattr(path, name, value, size));
	if (size && result > 0 && !emu_arm64_vm_write(&guest_vm, x[2], value, result))
		result = -EFAULT;
	free(value);
	return result;
}

// Copies the guest path at address into a PATH_MAX buffer.
static int guest_path(uintptr_t address, char* path)
{
	return emu_arm64_vm_read_string(&guest_vm, address, path, PATH_MAX);
}

// The path calls whose arguments are descriptors, flags and modes around one or two
// paths; both Linux ABIs give the AT_* and RENAME_* flags the same values.
static long path_call(const uint64_t* x)
{
	char path[PATH_MAX], other[PATH_MAX];
	int error;
	switch (x[8]) {
	case 36: // symlinkat(target, newdirfd, linkpath)
	case 37: // linkat(olddirfd, oldpath, newdirfd, newpath, flags)
	case 38: // renameat(olddirfd, oldpath, newdirfd, newpath)
	case 276: { // renameat2(olddirfd, oldpath, newdirfd, newpath, flags)
		const bool target_first = x[8] == 36;
		if ((error = guest_path(target_first ? x[0] : x[1], path)) ||
			(error = guest_path(target_first ? x[2] : x[3], other)))
			return error;
		if (x[8] == 36)
			return io_result(syscall(SYS_symlinkat, path, (int)x[1], other));
		if (x[8] == 37)
			return io_result(syscall(SYS_linkat, (int)x[0], path, (int)x[2], other, (int)x[4]));
		if (x[8] == 38)
			return io_result(syscall(SYS_renameat, (int)x[0], path, (int)x[2], other));
		return io_result(syscall(SYS_renameat2, (int)x[0], path, (int)x[2], other, (unsigned int)x[4]));
	}
	}

	const uintptr_t address = (x[8] == 39 || x[8] == 43 || x[8] == 45 || x[8] == 49 || x[8] == 51) ? x[0] : x[1];
	if ((error = guest_path(address, path)))
		return error;
	switch (x[8]) {
	case 33: // mknodat
		return io_result(syscall(SYS_mknodat, (int)x[0], path, (mode_t)x[2], (dev_t)x[3]));
	case 34: // mkdirat
		return io_result(syscall(SYS_mkdirat, (int)x[0], path, (mode_t)x[2]));
	case 35: // unlinkat
		return io_result(syscall(SYS_unlinkat, (int)x[0], path, (int)x[2]));
	case 39: // umount2
		return io_result(syscall(SYS_umount2, path, (int)x[1]));
	case 43: // statfs
		return file_statfs(-1, path, x[1]);
	case 45: // truncate
		return io_result(truncate(path, (off_t)x[1]));
	case 49: // chdir
		return io_result(chdir(path));
	case 51: // chroot
		return io_result(chroot(path));
	case 53: // fchmodat(dirfd, path, mode): the system call has no flags
		return io_result(syscall(SYS_fchmodat, (int)x[0], path, (mode_t)x[2]));
	case 54: // fchownat
		return io_result(syscall(SYS_fchownat, (int)x[0], path, (uid_t)x[2], (gid_t)x[3], (int)x[4]));
	default:
		return -ENOSYS;
	}
}

// utimensat(dirfd, path, times, flags): the path may be NULL to name dirfd itself, and
// times may be NULL for the current time. Both ABIs use two 16-byte timespecs.
static long file_utimens(const uint64_t* x)
{
	char path[PATH_MAX];
	struct timespec times[2];
	_Static_assert(sizeof(times) == 32, "Linux LP64 utimensat times");
	if (x[1]) {
		const int error = guest_path(x[1], path);
		if (error)
			return error;
	}
	if (x[2] && !emu_arm64_vm_read(&guest_vm, x[2], times, sizeof(times), false))
		return -EFAULT;
	return io_result(syscall(SYS_utimensat, (int)x[0], x[1] ? path : NULL, x[2] ? times : NULL, (int)x[3]));
}

// nanosleep(request, remaining) and clock_nanosleep(clock, flags, request, remaining).
static long guest_sleep(const uint64_t* x)
{
	const bool clock = x[8] == 115;
	const uint64_t request = clock ? x[2] : x[0], remaining = clock ? x[3] : x[1];
	struct timespec wanted, left;
	if (!emu_arm64_vm_read(&guest_vm, request, &wanted, sizeof(wanted), false))
		return -EFAULT;
	if (remaining && !emu_arm64_vm_access(&guest_vm, remaining, sizeof(left), PROT_WRITE))
		return -EFAULT;
	const long result = clock ?
		emu_arm64_blocking_call(SYS_clock_nanosleep, (clockid_t)x[0], (int)x[1], (long)&wanted, remaining ? (long)&left : 0, 0, 0) :
		emu_arm64_blocking_call(SYS_nanosleep, (long)&wanted, remaining ? (long)&left : 0, 0, 0, 0, 0);
	// The time left is reported for an interrupted relative sleep.
	if (result == -EINTR && remaining && !(clock && (x[1] & TIMER_ABSTIME)) &&
		!emu_arm64_vm_write(&guest_vm, remaining, &left, sizeof(left)))
		return -EFAULT;
	return result;
}

// ppoll(fds, nfds, timeout, sigmask, sigsetsize). The pollfd and timespec layouts are the
// same in both ABIs. A signal mask would have to be applied to the emulated mask of the
// thread; callers in Darling's libsystem_kernel pass none.
static long guest_ppoll(const uint64_t* x)
{
	if (x[3])
		return -ENOSYS;
	struct rlimit limit;
	if (getrlimit(RLIMIT_NOFILE, &limit) == 0 && x[1] > limit.rlim_cur)
		return -EINVAL;
	const size_t count = x[1];
	const size_t size = count * sizeof(struct pollfd);
	_Static_assert(sizeof(struct pollfd) == 8, "Linux pollfd layout");
	struct pollfd* fds = count ? malloc(size) : NULL;
	if (count && !fds)
		return -ENOMEM;
	struct timespec timeout;
	long result;
	if ((count && !emu_arm64_vm_read(&guest_vm, x[0], fds, size, false)) ||
		(x[2] && !emu_arm64_vm_read(&guest_vm, x[2], &timeout, sizeof(timeout), false)))
		result = -EFAULT;
	else {
		result = emu_arm64_blocking_call(SYS_ppoll, (long)fds, (long)count, x[2] ? (long)&timeout : 0, 0, 0, 0);
		// The kernel updates the descriptors' events and the time left.
		const struct emu_arm64_vm_output outputs[] = {
			{x[0], fds, result >= 0 ? size : 0},
			{x[2], &timeout, x[2] ? sizeof(timeout) : 0},
		};
		if ((result >= 0 || result == -EINTR) && !emu_arm64_vm_write_outputs(&guest_vm, outputs, 2))
			result = -EFAULT;
	}
	free(fds);
	return result;
}

// bind(fd, address, size).
static long socket_bind(const uint64_t* x)
{
	struct sockaddr_storage address;
	const socklen_t size = (socklen_t)x[2];
	if (size > sizeof(address))
		return -EINVAL;
	if (!emu_arm64_vm_read(&guest_vm, x[1], &address, size, false))
		return -EFAULT;
	return io_result(bind((int)x[0], (const struct sockaddr*)&address, size));
}

// accept, accept4, getsockname and getpeername: an optional address buffer whose size
// is passed in and returned through a socklen_t.
static long socket_address_out(const uint64_t* x)
{
	struct sockaddr_storage address;
	socklen_t size = 0;
	if (x[1]) {
		if (!emu_arm64_vm_read(&guest_vm, x[2], &size, sizeof(size), false))
			return -EFAULT;
		if ((int)size < 0)
			return -EINVAL;
		if (!emu_arm64_vm_access(&guest_vm, x[1], size < sizeof(address) ? size : sizeof(address), PROT_WRITE))
			return -EFAULT;
	}
	socklen_t returned = sizeof(address);
	struct sockaddr* host = x[1] ? (struct sockaddr*)&address : NULL;
	long result;
	switch (x[8]) {
	case 202: // accept
		result = emu_arm64_blocking_call(SYS_accept, (int)x[0], (long)host, x[1] ? (long)&returned : 0, 0, 0, 0);
		break;
	case 242: // accept4: SOCK_NONBLOCK and SOCK_CLOEXEC have the same values in both ABIs
		result = emu_arm64_blocking_call(SYS_accept4, (int)x[0], (long)host, x[1] ? (long)&returned : 0, (int)x[3], 0, 0);
		break;
	case 204: // getsockname
		result = io_result(getsockname((int)x[0], host, &returned));
		break;
	default: // 205, getpeername
		result = io_result(getpeername((int)x[0], host, &returned));
		break;
	}
	if (result < 0 || !x[1])
		return result;
	// The address is truncated to the guest's buffer; the full size is reported.
	const struct emu_arm64_vm_output outputs[] = {
		{x[1], &address, returned < size ? returned : size},
		{x[2], &returned, sizeof(returned)},
	};
	if (!emu_arm64_vm_write_outputs(&guest_vm, outputs, 2)) {
		if (x[8] == 202 || x[8] == 242)
			close((int)result);
		return -EFAULT;
	}
	return result;
}

// setsockopt(fd, level, name, value, size) and getsockopt(fd, level, name, value, &size).
// The option values are plain integers and structures of the same layout in both LP64
// ABIs, so the bytes are passed through.
static long socket_option(const uint64_t* x, bool get)
{
	unsigned char value[512];
	socklen_t size;
	if (get) {
		if (!emu_arm64_vm_read(&guest_vm, x[4], &size, sizeof(size), false))
			return -EFAULT;
		if ((int)size < 0)
			return -EINVAL;
		if (size > sizeof(value))
			size = sizeof(value);
		long result = io_result(getsockopt((int)x[0], (int)x[1], (int)x[2], value, &size));
		const struct emu_arm64_vm_output outputs[] = {
			{x[3], value, result == 0 ? size : 0},
			{x[4], &size, result == 0 ? sizeof(size) : 0},
		};
		if (result == 0 && !emu_arm64_vm_write_outputs(&guest_vm, outputs, 2))
			return -EFAULT;
		return result;
	}
	size = (socklen_t)x[4];
	if (size > sizeof(value))
		return -EINVAL;
	if (size && !emu_arm64_vm_read(&guest_vm, x[3], value, size, false))
		return -EFAULT;
	return io_result(setsockopt((int)x[0], (int)x[1], (int)x[2], size ? value : NULL, size));
}

static long guest_uname(uint64_t dest)
{
	struct utsname name;
	_Static_assert(sizeof(name) == 390, "Linux new_utsname layout");
	if (uname(&name) < 0)
		return -errno;
	// The guest is a Linux AArch64 program.
	strncpy(name.machine, "aarch64", sizeof(name.machine));
	return emu_arm64_vm_write(&guest_vm, dest, &name, sizeof(name)) ? 0 : -EFAULT;
}

// sysinfo and getrusage fill structures of longs, the same in both LP64 ABIs.
static long guest_sysinfo(uint64_t dest)
{
	struct sysinfo info;
	_Static_assert(sizeof(info) == 112, "Linux LP64 sysinfo layout");
	if (sysinfo(&info) < 0)
		return -errno;
	return emu_arm64_vm_write(&guest_vm, dest, &info, sizeof(info)) ? 0 : -EFAULT;
}

static long guest_rusage(int who, uint64_t dest)
{
	struct rusage usage;
	_Static_assert(sizeof(usage) == 144, "Linux LP64 rusage layout");
	if (getrusage(who, &usage) < 0)
		return -errno;
	return emu_arm64_vm_write(&guest_vm, dest, &usage, sizeof(usage)) ? 0 : -EFAULT;
}

// pselect6(n, in, out, except, timeout, sigmask). The descriptor sets and the
// timespec have the same layout in both ABIs. Like ppoll, the call does not
// take a temporary signal mask: ARM64 signal masks are emulated.
static long guest_pselect(const uint64_t* x)
{
	if (x[5]) {
		uint64_t mask[2];
		if (!emu_arm64_vm_read(&guest_vm, x[5], mask, sizeof(mask), false))
			return -EFAULT;
		if (mask[0])
			return -ENOSYS;
	}
	if ((int)x[0] < 0)
		return -EINVAL;
	const int count = (int)x[0] > FD_SETSIZE * 64 ? FD_SETSIZE * 64 : (int)x[0];
	const size_t size = (size_t)(count + 63) / 64 * 8;
	uint64_t* sets[3] = { NULL, NULL, NULL };
	struct timespec timeout;
	long result = 0;
	for (int i = 0; i < 3 && !result; ++i) {
		if (!x[1 + i] || !size)
			continue;
		sets[i] = malloc(size);
		if (!sets[i])
			result = -ENOMEM;
		else if (!emu_arm64_vm_read(&guest_vm, x[1 + i], sets[i], size, false) ||
			!emu_arm64_vm_access(&guest_vm, x[1 + i], size, PROT_WRITE))
			result = -EFAULT;
	}
	if (!result && x[4] && !emu_arm64_vm_read(&guest_vm, x[4], &timeout, sizeof(timeout), false))
		result = -EFAULT;
	if (!result) {
		result = emu_arm64_blocking_call(SYS_pselect6, count, (long)sets[0], (long)sets[1], (long)sets[2],
			x[4] ? (long)&timeout : 0, 0);
		const struct emu_arm64_vm_output outputs[] = {
			{x[1], sets[0], result >= 0 && sets[0] ? size : 0},
			{x[2], sets[1], result >= 0 && sets[1] ? size : 0},
			{x[3], sets[2], result >= 0 && sets[2] ? size : 0},
			{x[4], &timeout, x[4] && (result >= 0 || result == -EINTR) ? sizeof(timeout) : 0},
		};
		if (!emu_arm64_vm_write_outputs(&guest_vm, outputs, 4))
			result = -EFAULT;
	}
	for (int i = 0; i < 3; ++i)
		free(sets[i]);
	return result;
}

// prctl(option, ...): the options that concern the calling process or thread
// without changing how mldr runs it. AArch64-only options (vector lengths,
// pointer authentication, tagged addresses, memory tagging) fail as on a CPU
// without those features.
static long guest_prctl(const uint64_t* x)
{
	switch ((int)x[0]) {
	case PR_SET_NAME: {
		char name[16];
		const int error = emu_arm64_vm_read_string(&guest_vm, x[1], name, sizeof(name));
		if (error == -ENAMETOOLONG) {
			// Linux truncates the name to 15 bytes.
			if (!emu_arm64_vm_read(&guest_vm, x[1], name, sizeof(name) - 1, false))
				return -EFAULT;
			name[sizeof(name) - 1] = '\0';
		} else if (error)
			return error;
		return io_result(prctl(PR_SET_NAME, name));
	}
	case PR_GET_NAME: {
		char name[16];
		const long result = io_result(prctl(PR_GET_NAME, name));
		if (result == 0 && !emu_arm64_vm_write(&guest_vm, x[1], name, sizeof(name)))
			return -EFAULT;
		return result;
	}
	case PR_GET_PDEATHSIG:
	case PR_GET_CHILD_SUBREAPER: {
		int value;
		const long result = io_result(prctl((int)x[0], &value));
		if (result == 0 && !emu_arm64_vm_write(&guest_vm, x[1], &value, sizeof(value)))
			return -EFAULT;
		return result;
	}
	case PR_SET_PDEATHSIG:
	case PR_SET_DUMPABLE:
	case PR_GET_DUMPABLE:
	case PR_SET_KEEPCAPS:
	case PR_GET_KEEPCAPS:
	case PR_SET_TIMERSLACK:
	case PR_GET_TIMERSLACK:
	case PR_SET_CHILD_SUBREAPER:
	case PR_SET_NO_NEW_PRIVS:
	case PR_GET_NO_NEW_PRIVS:
	case PR_CAPBSET_READ:
	case PR_CAPBSET_DROP:
	case PR_CAP_AMBIENT:
	case PR_SET_THP_DISABLE:
	case PR_GET_THP_DISABLE:
	case PR_GET_SECUREBITS:
	case PR_SET_SECUREBITS:
	case PR_SET_PTRACER:
		return io_result(prctl((int)x[0], x[1], x[2], x[3], x[4]));
#ifdef PR_SET_VMA
	case PR_SET_VMA:
		// naming an anonymous range of guest memory
		if (x[1] != PR_SET_VMA_ANON_NAME || !emu_arm64_vm_is_guest(&guest_vm, x[2], x[3]))
			return -EINVAL;
		if (x[4]) {
			char name[80];
			const int error = emu_arm64_vm_read_string(&guest_vm, x[4], name, sizeof(name));
			if (error)
				return error == -ENAMETOOLONG ? -EINVAL : error;
			return io_result(prctl(PR_SET_VMA, PR_SET_VMA_ANON_NAME, x[2], x[3], name));
		}
		return io_result(prctl(PR_SET_VMA, PR_SET_VMA_ANON_NAME, x[2], x[3], NULL));
#endif
	default:
		return -EINVAL;
	}
}

// mremap(old, old_size, new_size, flags, new). The ARM64 address-space table
// follows a mapping that shrinks in place. Growing one would need a new range
// of the same kind of mapping, so it fails as a mapping that cannot grow does.
static long guest_mremap(const uint64_t* x)
{
	const size_t page = (size_t)sysconf(_SC_PAGESIZE);
	const uintptr_t old = x[0];
	// Moving to a given address (MREMAP_FIXED, MREMAP_DONTUNMAP) is not offered.
	if ((old & (page - 1)) || (x[3] & ~(uint64_t)MREMAP_MAYMOVE))
		return -EINVAL;
	if (!x[2] || x[1] > SIZE_MAX - page || x[2] > SIZE_MAX - page)
		return -EINVAL;
	const size_t old_size = (x[1] + page - 1) & ~(page - 1);
	const size_t new_size = (x[2] + page - 1) & ~(page - 1);
	if (!old_size || !emu_arm64_vm_is_guest(&guest_vm, old, old_size))
		return -EFAULT;
	if (new_size > old_size)
		return -ENOMEM;
	if (new_size < old_size) {
		const long result = emu_arm64_vm_unmap(&guest_vm, old + new_size, old_size - new_size);
		if (result < 0)
			return result;
	}
	return (long)old;
}

// clone(flags, stack, parent_tid, tls, child_tid) and clone3 for a new process.
// ARM64 threads come from the threads interface of the elf calls page; a
// clone that shares the address space is only honoured as vfork, as a fork
// whose parent goes on at once.
static long guest_clone(struct darling_emu_arm64_state* state, uint64_t flags, uint64_t exit_signal, uint64_t stack,
	uint64_t parent_tid, uint64_t tls, uint64_t child_tid)
{
	const uint64_t allowed = CLONE_VM | CLONE_VFORK | CLONE_PARENT_SETTID | CLONE_CHILD_SETTID |
		CLONE_CHILD_CLEARTID | CLONE_SETTLS;
	if (flags & ~allowed)
		return (flags & (CLONE_THREAD | CLONE_SIGHAND)) ? -ENOSYS : -EINVAL;
	if ((flags & CLONE_VM) && !(flags & CLONE_VFORK))
		return -ENOSYS;
	if (exit_signal != SIGCHLD)
		return -EINVAL;
	if ((flags & CLONE_PARENT_SETTID) && !emu_arm64_vm_access(&guest_vm, parent_tid, sizeof(pid_t), PROT_WRITE))
		return -EFAULT;
	const long result = fork_guest();
	if (result < 0)
		return result;
	if (result == 0) {
		// The child's thread ID clears when it exits, in memory no other process shares.
		if (stack)
			state->sp = stack;
		if (flags & CLONE_SETTLS) {
			state->tpidr = tls;
			current_thread->tpidr = tls;
		}
		if (flags & CLONE_CHILD_SETTID) {
			const pid_t self = getpid();
			emu_arm64_vm_write(&guest_vm, child_tid, &self, sizeof(self));
		}
		return 0;
	}
	if (flags & CLONE_PARENT_SETTID) {
		const pid_t child = (pid_t)result;
		emu_arm64_vm_write(&guest_vm, parent_tid, &child, sizeof(child));
	}
	return result;
}

static long guest_clone3(struct darling_emu_arm64_state* state, const uint64_t* x)
{
	// struct clone_args: flags, pidfd, child_tid, parent_tid, exit_signal,
	// stack, stack_size, tls, set_tid, set_tid_size, cgroup
	uint64_t args[11] = { 0 };
	if (x[1] < 64)
		return -EINVAL;
	if (x[1] > EMU_ARM64_PAGE_SIZE)
		return -E2BIG;
	const size_t known = x[1] < sizeof(args) ? x[1] : sizeof(args);
	if (!emu_arm64_vm_read(&guest_vm, x[0], args, known, false))
		return -EFAULT;
	for (uint64_t offset = sizeof(args); offset < x[1]; offset += sizeof(uint64_t)) {
		uint64_t extra = 0;
		const size_t size = x[1] - offset < sizeof(extra) ? x[1] - offset : sizeof(extra);
		if (!emu_arm64_vm_read(&guest_vm, x[0] + offset, &extra, size, false))
			return -EFAULT;
		if (extra)
			return -E2BIG;
	}
	if (args[8] || args[9] || (args[0] & (CLONE_PIDFD | CLONE_INTO_CGROUP)))
		return -EINVAL;
	if (!args[5] != !args[6])
		return -EINVAL;
	return guest_clone(state, args[0], args[4], args[5] ? args[5] + args[6] : 0, args[3], args[7], args[2]);
}

// execveat(dirfd, path, argv, envp, flags) through the path it names.
static long guest_execveat(const uint64_t* x)
{
	if (x[4] & ~(uint64_t)(AT_EMPTY_PATH | AT_SYMLINK_NOFOLLOW))
		return -EINVAL;
	char path[PATH_MAX];
	int error = emu_arm64_vm_read_string(&guest_vm, x[1], path, sizeof(path));
	if (error)
		return error;
	char resolved[PATH_MAX];
	const int dirfd = (int)x[0];
	if (!path[0]) {
		if (!(x[4] & AT_EMPTY_PATH))
			return -ENOENT;
		snprintf(resolved, sizeof(resolved), "/proc/self/fd/%d", dirfd);
	} else if (path[0] == '/' || dirfd == AT_FDCWD) {
		memcpy(resolved, path, strlen(path) + 1);
	} else if (snprintf(resolved, sizeof(resolved), "/proc/self/fd/%d/%s", dirfd, path) >= (int)sizeof(resolved)) {
		return -ENAMETOOLONG;
	}
	if (x[4] & AT_SYMLINK_NOFOLLOW) {
		struct stat st;
		if (lstat(resolved, &st) == 0 && S_ISLNK(st.st_mode))
			return -ELOOP;
	}
	return exec_guest_path(resolved, x[2], x[3]);
}

// The largest attribute structure accepted from the guest, a page as Linux
// does for these extensible structures.
#define ARM64_MAX_ATTR EMU_ARM64_PAGE_SIZE

// An extensible structure whose size is a 32-bit field at an offset in it,
// read in and written back (the kernel reports its own size on E2BIG).
static long sized_attr_call(uint64_t address, size_t size_offset, uint32_t default_size, long (*call)(void* attr,
	const uint64_t* x), const uint64_t* x)
{
	uint32_t size;
	if (!emu_arm64_vm_read(&guest_vm, address + size_offset, &size, sizeof(size), false))
		return -EFAULT;
	if (!size)
		size = default_size;
	if (size < default_size)
		return -EINVAL;
	if (size > ARM64_MAX_ATTR)
		return -E2BIG;
	void* attr = malloc(size);
	if (!attr)
		return -ENOMEM;
	long result;
	if (!emu_arm64_vm_read(&guest_vm, address, attr, size, false))
		result = -EFAULT;
	else {
		result = call(attr, x);
		if (result == -E2BIG && !emu_arm64_vm_write(&guest_vm, address, attr, size))
			result = -EFAULT;
	}
	free(attr);
	return result;
}

static long perf_event_open_host(void* attr, const uint64_t* x)
{
	return io_result(syscall(SYS_perf_event_open, attr, (pid_t)x[1], (int)x[2], (int)x[3], (unsigned long)x[4]));
}

static long sched_setattr_host(void* attr, const uint64_t* x)
{
	return io_result(syscall(SYS_sched_setattr, (pid_t)x[0], attr, (unsigned int)x[2]));
}

// sendmmsg(fd, vector, count, flags) and recvmmsg(fd, vector, count, flags,
// timeout): one message at a time through sendmsg and recvmsg. A message
// header is a msghdr followed by the 32-bit length transferred.
struct arm64_linux_mmsghdr {
	struct msghdr header;
	uint32_t length;
};
_Static_assert(sizeof(struct arm64_linux_mmsghdr) == 64, "Linux LP64 mmsghdr");

static long socket_messages(const uint64_t* x, bool receive)
{
	const unsigned count = (unsigned)x[2] > UIO_MAXIOV ? UIO_MAXIOV : (unsigned)x[2];
	int flags = (int)x[3];
	struct timespec deadline;
	if (receive && x[4]) {
		struct timespec timeout;
		if (!emu_arm64_vm_read(&guest_vm, x[4], &timeout, sizeof(timeout), false))
			return -EFAULT;
		if (timeout.tv_sec < 0 || timeout.tv_nsec < 0 || timeout.tv_nsec >= 1000000000)
			return -EINVAL;
		clock_gettime(CLOCK_MONOTONIC, &deadline);
		deadline.tv_sec += timeout.tv_sec + (deadline.tv_nsec + timeout.tv_nsec) / 1000000000;
		deadline.tv_nsec = (deadline.tv_nsec + timeout.tv_nsec) % 1000000000;
	}
	const bool wait_for_one = receive && (flags & MSG_WAITFORONE);
	flags &= ~MSG_WAITFORONE;
	unsigned done = 0;
	long error = 0;
	while (done < count) {
		const uintptr_t entry = x[1] + done * sizeof(struct arm64_linux_mmsghdr);
		const uint64_t call[3] = { x[0], entry, (uint64_t)(unsigned)flags };
		const long result = socket_message(call, receive);
		if (result < 0) {
			error = result;
			break;
		}
		const uint32_t length = (uint32_t)result;
		if (!emu_arm64_vm_write(&guest_vm, entry + offsetof(struct arm64_linux_mmsghdr, length), &length,
				sizeof(length))) {
			error = -EFAULT;
			break;
		}
		++done;
		if (wait_for_one)
			flags |= MSG_DONTWAIT;
		if (receive && x[4]) {
			struct timespec now;
			clock_gettime(CLOCK_MONOTONIC, &now);
			if (now.tv_sec > deadline.tv_sec || (now.tv_sec == deadline.tv_sec && now.tv_nsec >= deadline.tv_nsec))
				break;
		}
	}
	return done ? (long)done : error;
}

// System V shared memory attached into the ARM64 address space.
struct arm64_shm_attachment {
	uintptr_t address;
	size_t size;
};
static struct arm64_shm_attachment shm_attachments[64];
static pthread_mutex_t shm_lock = PTHREAD_MUTEX_INITIALIZER;

static long guest_shmat(const uint64_t* x)
{
	const size_t page = (size_t)sysconf(_SC_PAGESIZE);
	struct shmid_ds info;
	if (shmctl((int)x[0], IPC_STAT, &info) < 0)
		return -errno;
	const size_t size = (info.shm_segsz + page - 1) & ~(page - 1);
	int flags = (int)x[2];
	uintptr_t address = x[1];
	// SHMLBA is four pages on AArch64.
	if (address && (flags & SHM_RND))
		address &= ~(uintptr_t)(4 * page - 1);
	pthread_mutex_lock(&shm_lock);
	size_t slot = 0;
	while (slot < sizeof(shm_attachments) / sizeof(shm_attachments[0]) && shm_attachments[slot].size)
		++slot;
	long result = -EMFILE;
	if (slot < sizeof(shm_attachments) / sizeof(shm_attachments[0])) {
		// SHM_REMAP may replace guest memory only.
		if (address && (flags & SHM_REMAP)) {
			result = emu_arm64_vm_is_guest(&guest_vm, address, size) ?
				emu_arm64_vm_unmap(&guest_vm, address, size) : -EINVAL;
			flags &= ~SHM_REMAP;
		} else
			result = 0;
	}
	if (result == 0) {
		void* mapped = shmat((int)x[0], (void*)address, flags);
		const int prot = PROT_READ | ((flags & SHM_RDONLY) ? 0 : PROT_WRITE) | ((flags & SHM_EXEC) ? PROT_EXEC : 0);
		if (mapped == (void*)-1)
			result = -errno;
		else if (!emu_arm64_vm_register(&guest_vm, (uintptr_t)mapped, size, prot)) {
			shmdt(mapped);
			result = -ENOMEM;
		} else {
			shm_attachments[slot] = (struct arm64_shm_attachment){ (uintptr_t)mapped, size };
			result = (long)(uintptr_t)mapped;
		}
	}
	pthread_mutex_unlock(&shm_lock);
	return result;
}

static long guest_shmdt(uintptr_t address)
{
	pthread_mutex_lock(&shm_lock);
	long result = -EINVAL;
	for (size_t i = 0; i < sizeof(shm_attachments) / sizeof(shm_attachments[0]); ++i) {
		if (!shm_attachments[i].size || shm_attachments[i].address != address)
			continue;
		result = io_result(shmdt((void*)address));
		// The segment is gone from the host; unmapping the range only updates the table.
		if (result == 0)
			emu_arm64_vm_unmap(&guest_vm, address, shm_attachments[i].size);
		shm_attachments[i] = (struct arm64_shm_attachment){ 0 };
		break;
	}
	pthread_mutex_unlock(&shm_lock);
	return result;
}

// fcntl commands whose arguments are scalars or structures of the same layout
// in both ABIs (struct flock, struct f_owner_ex, a 64-bit hint).
static long guest_fcntl_struct(const uint64_t* x, size_t size, bool output)
{
	unsigned char buffer[32];
	if (size > sizeof(buffer))
		return -EINVAL;
	if (!emu_arm64_vm_read(&guest_vm, x[2], buffer, size, false))
		return -EFAULT;
	const long result = emu_arm64_blocking_call(SYS_fcntl, (int)x[0], (int)x[1], (long)buffer, 0, 0, 0);
	if (result >= 0 && output && !emu_arm64_vm_write(&guest_vm, x[2], buffer, size))
		return -EFAULT;
	return result;
}

// The kernel's struct termios, which the C library's adds speed fields to.
#define ARM64_LINUX_TERMIOS_SIZE 36

// ioctl requests: an _IOC request describes its argument's size and direction,
// the same in both ABIs, and the classic terminal requests take structures of
// the same layout. Other requests are not known to this device.
static long guest_ioctl(const uint64_t* x)
{
	const uint32_t request = (uint32_t)x[1];
	size_t size = 0;
	bool in = false, out = false;
	switch (request) {
	case FIOCLEX:
	case FIONCLEX:
	case TIOCSCTTY:
	case TIOCNOTTY:
	case TCSBRK:
	case TCSBRKP:
	case TCXONC:
	case TCFLSH:
	case TIOCEXCL:
	case TIOCNXCL:
		return io_result(ioctl((int)x[0], request, x[2]));
	case FIONREAD:
	case TIOCOUTQ:
	case TIOCGPGRP:
	case TIOCGSID:
	case TIOCMGET:
	case TIOCGETD:
	case TIOCGSOFTCAR:
		size = sizeof(int);
		out = true;
		break;
	case FIONBIO:
	case FIOASYNC:
	case TIOCSPGRP:
	case TIOCMSET:
	case TIOCMBIS:
	case TIOCMBIC:
	case TIOCSETD:
	case TIOCSSOFTCAR:
	case TIOCPKT:
		size = sizeof(int);
		in = true;
		break;
	case TCGETS:
		size = ARM64_LINUX_TERMIOS_SIZE;
		out = true;
		break;
	case TCSETS:
	case TCSETSW:
	case TCSETSF:
		size = ARM64_LINUX_TERMIOS_SIZE;
		in = true;
		break;
	case TIOCGWINSZ:
		size = sizeof(struct winsize);
		out = true;
		break;
	case TIOCSWINSZ:
		size = sizeof(struct winsize);
		in = true;
		break;
	case TIOCSTI:
		size = 1;
		in = true;
		break;
	default:
		// A request that does not describe its argument gets it as it is,
		// a pointer into guest memory, which is the host's at the same address.
		size = _IOC_SIZE(request);
		in = _IOC_DIR(request) & _IOC_WRITE;
		out = _IOC_DIR(request) & _IOC_READ;
		if (!in && !out)
			return io_result(ioctl((int)x[0], request, x[2]));
		break;
	}
	_Static_assert(sizeof(struct winsize) == 8, "Linux window size layout");
	void* buffer = calloc(1, size ? size : 1);
	if (!buffer)
		return -ENOMEM;
	long result;
	if ((in && !emu_arm64_vm_read(&guest_vm, x[2], buffer, size, false)) ||
		(out && !emu_arm64_vm_access(&guest_vm, x[2], size, PROT_WRITE)))
		result = -EFAULT;
	else {
		result = io_result(ioctl((int)x[0], request, buffer));
		if (result >= 0 && out && !emu_arm64_vm_write(&guest_vm, x[2], buffer, size))
			result = -EFAULT;
	}
	free(buffer);
	return result;
}

static long linux_syscall(struct darling_emu_arm64_state* state)
{
	// AArch64 Linux UAPI uses asm-generic/unistd.h. Arguments and result
	// are x0..x5 and x0 respectively, with x8 naming the call.
	const uint64_t* x = state->x;
	if (elfcalls && x[8] >= ELFCALL_BASE && x[8] - ELFCALL_BASE < ELFCALL_COUNT)
	{
		const long result = dispatch_elfcall(x[8] - ELFCALL_BASE, state);
		if (current_thread && x[8] - ELFCALL_BASE != ELFCALL_INDEX(get_errno))
			current_thread->call_errno = errno;
		return result;
	}
	switch (x[8]) {
	case 8: // getxattr
	case 9: // lgetxattr
	case 10: // fgetxattr
		return file_getxattr(x);
	case 33: // mknodat
	case 34: // mkdirat
	case 35: // unlinkat
	case 36: // symlinkat
	case 37: // linkat
	case 38: // renameat
	case 39: // umount2
	case 43: // statfs
	case 45: // truncate
	case 49: // chdir
	case 51: // chroot
	case 53: // fchmodat
	case 54: // fchownat
	case 276: // renameat2
		return path_call(x);
	case 47: // fallocate
		return io_result(fallocate((int)x[0], (int)x[1], (off_t)x[2], (off_t)x[3]));
	case 50: // fchdir
		return io_result(fchdir((int)x[0]));
	case 52: // fchmod
		return io_result(fchmod((int)x[0], (mode_t)x[1]));
	case 55: // fchown
		return io_result(fchown((int)x[0], (uid_t)x[1], (gid_t)x[2]));
	case 73: // ppoll
		return guest_ppoll(x);
	case 81: // sync
		sync();
		return 0;
	case 82: // fsync
		return io_result(fsync((int)x[0]));
	case 83: // fdatasync
		return io_result(fdatasync((int)x[0]));
	case 88: // utimensat
		return file_utimens(x);
	case 101: // nanosleep
	case 115: // clock_nanosleep
		return guest_sleep(x);
	case 124: // sched_yield
		return io_result(syscall(SYS_sched_yield));
	case 140: // setpriority
		return io_result(syscall(SYS_setpriority, (int)x[0], (id_t)x[1], (int)x[2]));
	case 141: // getpriority: the raw call returns 20 minus the nice value
		return io_result(syscall(SYS_getpriority, (int)x[0], (id_t)x[1]));
	case 160: // uname
		return guest_uname(x[0]);
	case 165: // getrusage
		return guest_rusage((int)x[0], x[1]);
	case 166: // umask
		return umask((mode_t)x[0]);
	case 173: // getppid
		return getppid();
	case 174: // getuid
		return getuid();
	case 175: // geteuid
		return geteuid();
	case 176: // getgid
		return getgid();
	case 177: // getegid
		return getegid();
	case 179: // sysinfo
		return guest_sysinfo(x[0]);
	case 200: // bind
		return socket_bind(x);
	case 201: // listen
		return io_result(listen((int)x[0], (int)x[1]));
	case 202: // accept
	case 204: // getsockname
	case 205: // getpeername
	case 242: // accept4
		return socket_address_out(x);
	case 208: // setsockopt
	case 209: // getsockopt
		return socket_option(x, x[8] == 209);
	case 210: // shutdown
		return io_result(shutdown((int)x[0], (int)x[1]));
	case 267: // syncfs
		return io_result(syncfs((int)x[0]));
	case 23: // dup
		return io_result(dup((int)x[0]));
	case 24: // dup3
		return io_result(syscall(SYS_dup3, (int)x[0], (int)x[1], (int)x[2]));
	case 19: // eventfd2
		return io_result(syscall(SYS_eventfd2, (unsigned int)x[0], (int)x[1]));
	case 20: // epoll_create1
		return io_result(epoll_create1((int)x[0]));
	case 21: // epoll_ctl
		return epoll_ctl_guest(x);
	case 25: // fcntl
		switch ((int)x[1]) {
		case F_GETFL: {
			const long flags = io_result(syscall(SYS_fcntl, (int)x[0], F_GETFL));
			return flags < 0 ? flags : (long)swap_open_flags((unsigned long)flags);
		}
		case F_SETFL:
			return io_result(syscall(SYS_fcntl, (int)x[0], F_SETFL, swap_open_flags((unsigned int)x[2])));
		case F_DUPFD:
		case F_DUPFD_CLOEXEC:
		case F_GETFD:
		case F_SETFD:
		case F_ADD_SEALS:
		case F_GET_SEALS:
		case F_GETOWN:
		case F_SETOWN:
		case F_GETSIG:
		case F_SETSIG:
		case F_GETLEASE:
		case F_SETLEASE:
		case F_NOTIFY:
		case F_GETPIPE_SZ:
		case F_SETPIPE_SZ:
			return io_result(syscall(SYS_fcntl, (int)x[0], (int)x[1], (unsigned int)x[2]));
		case F_GETLK:
		case F_OFD_GETLK:
			return guest_fcntl_struct(x, sizeof(struct flock), true);
		case F_SETLK:
		case F_SETLKW:
		case F_OFD_SETLK:
		case F_OFD_SETLKW:
			return guest_fcntl_struct(x, sizeof(struct flock), false);
		case F_GETOWN_EX:
			return guest_fcntl_struct(x, sizeof(struct f_owner_ex), true);
		case F_SETOWN_EX:
			return guest_fcntl_struct(x, sizeof(struct f_owner_ex), false);
#ifdef F_GET_RW_HINT
		case F_GET_RW_HINT:
		case F_GET_FILE_RW_HINT:
			return guest_fcntl_struct(x, sizeof(uint64_t), true);
		case F_SET_RW_HINT:
		case F_SET_FILE_RW_HINT:
			return guest_fcntl_struct(x, sizeof(uint64_t), false);
#endif
		default:
			return -EINVAL;
		}
	case 29: // ioctl
		return guest_ioctl(x);
	case 32: // flock
		return emu_arm64_blocking_call(SYS_flock, (int)x[0], (int)x[1], 0, 0, 0, 0);
	case 44: // fstatfs
		return file_statfs((int)x[0], NULL, x[1]);
	case 46: // ftruncate
		return io_result(ftruncate((int)x[0], (off_t)x[1]));
	case 48: { // faccessat
		char path[PATH_MAX];
		int error = emu_arm64_vm_read_string(&guest_vm, x[1], path, sizeof(path));
		if (error)
			return error;
		return io_result(syscall(SYS_faccessat, (int)x[0], path, (int)x[2]));
	}
	case 56: { // openat
		char path[PATH_MAX];
		int error = emu_arm64_vm_read_string(&guest_vm, x[1], path, sizeof(path));
		if (error)
			return error;
		return emu_arm64_blocking_call(SYS_openat, (int)x[0], (long)path, swap_open_flags(x[2]), (long)x[3], 0, 0);
	}
	case 57: // close
		return io_result(close((int)x[0]));
	case 59: { // pipe2
		int fds[2];
		if (!emu_arm64_vm_access(&guest_vm, x[0], sizeof(fds), PROT_WRITE))
			return -EFAULT;
		return fd_pair_result(pipe2(fds, (int)swap_open_flags((uint32_t)x[1])), x[0], fds);
	}
	case 61: // getdents64
		return file_io(ARM64_GETDENTS64, x);
	case 62: // lseek
		return io_result(lseek((int)x[0], (off_t)x[1], (int)x[2]));
	case 63: // read
		return file_io(ARM64_READ, x);
	case 64: // write
		return file_io(ARM64_WRITE, x);
	case 67: // pread64
		return file_io(ARM64_PREAD, x);
	case 68: // pwrite64
		return file_io(ARM64_PWRITE, x);
	case 78: { // readlinkat
		char path[PATH_MAX];
		int error = emu_arm64_vm_read_string(&guest_vm, x[1], path, sizeof(path));
		if (error)
			return error;
		const int size = (int)x[3];
		if (size <= 0)
			return -EINVAL;
		if (!emu_arm64_vm_access(&guest_vm, x[2], size, PROT_WRITE))
			return -EFAULT;
		char* buffer = malloc(size);
		if (!buffer)
			return -ENOMEM;
		long result = io_result(readlinkat((int)x[0], path, buffer, size));
		if (result > 0 && !emu_arm64_vm_write(&guest_vm, x[2], buffer, result))
			result = -EFAULT;
		free(buffer);
		return result;
	}
	case 79: // newfstatat
	case 80: // fstat
		return file_stat(x, x[8] == 80);
	case 93: // exit
	case 94: // exit_group
		exit_process((int)x[0]);
	case 98: // futex
		return guest_futex(x);
	case 102: { // getitimer
		struct itimerval timer;
		long result = io_result(syscall(SYS_getitimer, (int)x[0], &timer));
		if (result == 0 && !emu_arm64_vm_write(&guest_vm, x[1], &timer, sizeof(timer)))
			return -EFAULT;
		return result;
	}
	case 103: { // setitimer
		struct itimerval timer, previous;
		_Static_assert(sizeof(struct itimerval) == 32, "Linux ARM64 interval timer layout");
		if (x[1] && !emu_arm64_vm_read(&guest_vm, x[1], &timer, sizeof(timer), false))
			return -EFAULT;
		if (x[2] && !emu_arm64_vm_access(&guest_vm, x[2], sizeof(previous), PROT_WRITE))
			return -EFAULT;
		long result = io_result(syscall(SYS_setitimer, (int)x[0], x[1] ? &timer : NULL,
			x[2] ? &previous : NULL));
		if (result == 0 && x[2] && !emu_arm64_vm_write(&guest_vm, x[2], &previous, sizeof(previous)))
			return -EFAULT;
		return result;
	}
	case 113: { // clock_gettime (64-bit time)
		struct timespec time;
		// The C library's clock_gettime reads the common clocks in the vDSO, without entering the kernel; it makes the
		// system call for the others, with the same result.
		long result = io_result(clock_gettime((clockid_t)x[0], &time));
		if (result == 0 && !emu_arm64_vm_write(&guest_vm, x[1], &time, sizeof(time)))
			return -EFAULT;
		return result;
	}
	case 129: // kill
		return io_result(kill((pid_t)x[0], (int)x[1]));
	case 131: // tgkill
		return io_result(syscall(SYS_tgkill, (pid_t)x[0], (pid_t)x[1], (int)x[2]));
	case 132: // sigaltstack
		return emu_arm64_signal_stack(&guest_vm, &current_thread->signals.stack,
			state->sp, x[0], x[1]);
	case 134: // rt_sigaction
		return emu_arm64_signal_action(&guest_vm, (int)x[0], x[1], x[2], x[3]);
	case 135: // rt_sigprocmask
		return emu_arm64_signal_procmask(&guest_vm, &current_thread->signals,
			(int)x[0], x[1], x[2], x[3]);
	case 136: // rt_sigpending
		return emu_arm64_signal_pending_mask(&guest_vm, &current_thread->signals, x[0], x[1]);
	case 137: // rt_sigtimedwait
		return emu_arm64_signal_timedwait(&guest_vm, &current_thread->signals, x[0], x[1], x[2], x[3]);
	case 154: // setpgid
		return io_result(syscall(SYS_setpgid, (pid_t)x[0], (pid_t)x[1]));
	case 155: // getpgid
		return io_result(syscall(SYS_getpgid, (pid_t)x[0]));
	case 156: // getsid
		return io_result(syscall(SYS_getsid, (pid_t)x[0]));
	case 157: // setsid
		return io_result(syscall(SYS_setsid));
	case 168: { // getcpu
		// The ARM64 commpage describes one guest CPU. Guest pthreads
		// can move between host CPUs without changing that topology.
		const unsigned int zero = 0;
		const struct emu_arm64_vm_output outputs[] = {
			{x[0], &zero, x[0] ? sizeof(zero) : 0},
			{x[1], &zero, x[1] ? sizeof(zero) : 0},
		};
		return emu_arm64_vm_write_outputs(&guest_vm, outputs, 2) ? 0 : -EFAULT;
	}
	case 169: { // gettimeofday
		struct timeval time;
		/* The Linux timezone wire type is two signed 32-bit integers. */
		int32_t zone[2];
		_Static_assert(sizeof(struct timeval) == 16, "Linux ARM64 timeval layout");
		const struct emu_arm64_vm_output outputs[] = {
			{x[0], &time, x[0] ? sizeof(time) : 0},
			{x[1], &zone, x[1] ? sizeof(zone) : 0},
		};
		// Without a time zone, the C library's gettimeofday reads the clock in the vDSO; the system call also reports
		// the kernel's time zone.
		long result = x[1] ? io_result(syscall(SYS_gettimeofday, x[0] ? &time : NULL, &zone))
			: x[0] ? io_result(gettimeofday(&time, NULL)) : 0;
		if (result == 0 && !emu_arm64_vm_write_outputs(&guest_vm, outputs, 2))
			return -EFAULT;
		return result;
	}
	case 172: // getpid
		return getpid();
	case 178: // gettid
		return io_result(syscall(SYS_gettid));
	case 198: // socket
		return io_result(socket((int)x[0], (int)x[1], (int)x[2]));
	case 199: { // socketpair
		int fds[2];
		if (!emu_arm64_vm_access(&guest_vm, x[3], sizeof(fds), PROT_WRITE))
			return -EFAULT;
		return fd_pair_result(socketpair((int)x[0], (int)x[1], (int)x[2], fds), x[3], fds);
	}
	case 203: { // connect
		struct sockaddr_storage address;
		const socklen_t size = (socklen_t)x[2];
		if (size > sizeof(address))
			return -EINVAL;
		if (!emu_arm64_vm_read(&guest_vm, x[1], &address, size, false))
			return -EFAULT;
		return emu_arm64_blocking_call(SYS_connect, (int)x[0], (long)&address, size, 0, 0, 0);
	}
	case 206: // sendto
		return socket_sendto(x);
	case 207: // recvfrom
		return socket_recvfrom(x);
	case 211: // sendmsg
	case 212: // recvmsg
		return socket_message(x, x[8] == 212);
	case 215: // munmap
		return emu_arm64_vm_unmap(&guest_vm, x[0], x[1]);
	case 221: // execve
		return exec_guest(x);
	case 222: // mmap
		return emu_arm64_vm_map(&guest_vm, x[0], x[1], x[2], x[3], x[4], x[5]);
	case 226: // mprotect
		return emu_arm64_vm_protect(&guest_vm, x[0], x[1], x[2]);
	case 233: // madvise
		return emu_arm64_vm_advise(&guest_vm, x[0], x[1], (int)x[2]);
	case 260: { // wait4
		int status;
		struct rusage usage;
		// Both Linux LP64 ABIs use an int status and 18 longs for rusage,
		// including the two timeval fields.
		_Static_assert(sizeof(status) == 4 && sizeof(usage) == 144, "Linux LP64 wait4 output");
		if ((x[1] && !emu_arm64_vm_access(&guest_vm, x[1], sizeof(status), PROT_WRITE)) ||
			(x[3] && !emu_arm64_vm_access(&guest_vm, x[3], sizeof(usage), PROT_WRITE)))
			return -EFAULT;
		long result = emu_arm64_blocking_call(SYS_wait4, (pid_t)x[0], x[1] ? (long)&status : 0,
			(int)x[2], x[3] ? (long)&usage : 0, 0, 0);
		const struct emu_arm64_vm_output outputs[] = {
			{x[1], &status, x[1] ? sizeof(status) : 0},
			{x[3], &usage, x[3] ? sizeof(usage) : 0},
		};
		if (result > 0 && !emu_arm64_vm_write_outputs(&guest_vm, outputs, 2))
			return -EFAULT;
		return result;
	}
	case 261: { // prlimit64
		struct rlimit64 limit, old;
		if ((x[2] && !emu_arm64_vm_read(&guest_vm, x[2], &limit, sizeof(limit), false)) ||
			(x[3] && !emu_arm64_vm_access(&guest_vm, x[3], sizeof(old), PROT_WRITE)))
			return -EFAULT;
		long result = io_result(syscall(SYS_prlimit64, (pid_t)x[0], (int)x[1],
			x[2] ? &limit : NULL, x[3] ? &old : NULL));
		if (result == 0 && x[3] && !emu_arm64_vm_write(&guest_vm, x[3], &old, sizeof(old)))
			return -EFAULT;
		return result;
	}
	case 270: // process_vm_readv
		return process_vm_guest(x, false);
	case 271: // process_vm_writev
		return process_vm_guest(x, true);
	case 278: { // getrandom
		const size_t max_io = max_rw_count();
		const size_t size = x[1] > max_io ? max_io : (size_t)x[1];
		if (!emu_arm64_vm_access(&guest_vm, x[0], size, PROT_WRITE))
			return -EFAULT;
		void* buffer = size ? malloc(size) : NULL;
		if (size && !buffer)
			return -ENOMEM;
		long result = io_result(getrandom(buffer, size, (unsigned)x[2]));
		if (result > 0 && !emu_arm64_vm_write(&guest_vm, x[0], buffer, result))
			result = -EFAULT;
		free(buffer);
		return result;
	}
	case 279: { // memfd_create
		// Linux allows at most 249 name bytes before the terminator.
		char name[250];
		const int error = emu_arm64_vm_read_string(&guest_vm, x[0], name, sizeof(name));
		if (error)
			return error == -ENAMETOOLONG ? -EINVAL : error;
		return io_result(syscall(SYS_memfd_create, name, (unsigned int)x[1]));
	}
#ifdef MLDR_HAS_OPENAT2
	case 437: { // openat2
		char path[PATH_MAX];
		int error = emu_arm64_vm_read_string(&guest_vm, x[1], path, sizeof(path));
		if (error)
			return error;
		struct open_how how;
		unsigned char bytes[EMU_ARM64_PAGE_SIZE];
		if (x[3] < sizeof(how))
			return -EINVAL;
		if (x[3] > (size_t)sysconf(_SC_PAGESIZE) || x[3] > sizeof(bytes))
			return -E2BIG;
		if (!emu_arm64_vm_read(&guest_vm, x[2], bytes, x[3], false))
			return -EFAULT;
		memcpy(&how, bytes, sizeof(how));
		for (size_t i = sizeof(how); i < x[3]; ++i) {
			if (bytes[i])
				return -E2BIG;
		}
		how.flags = swap_open_flags(how.flags);
		return io_result(syscall(SYS_openat2, (int)x[0], path, &how, sizeof(how)));
	}

#endif
	case 72: // pselect6
		return guest_pselect(x);
	case 96: // set_tid_address
		// The host C library keeps the host thread's clear-on-exit address for
		// mldr. The call returns the thread ID; the guest's address is not cleared.
		return io_result(syscall(SYS_gettid));
	case 167: // prctl
		return guest_prctl(x);
	case 196: // shmat
		return guest_shmat(x);
	case 197: // shmdt
		return guest_shmdt(x[0]);
	case 214: // brk
		// ARM64 memory comes from mmap; the host's program break belongs to mldr.
		// Linux brk reports a break it cannot move by returning the old one: none.
		return 0;
	case 216: // mremap
		return guest_mremap(x);
	case 220: // clone
		return guest_clone(state, x[0] & ~(uint64_t)CSIGNAL, x[0] & CSIGNAL, x[1], x[2], x[3], x[4]);
	case 435: // clone3
		return guest_clone3(state, x);
	case 241: // perf_event_open
		// PERF_ATTR_SIZE_VER0, with the size at offset 4
		return sized_attr_call(x[0], 4, 64, perf_event_open_host, x);
	case 243: // recvmmsg
		return socket_messages(x, true);
	case 269: // sendmmsg
		return socket_messages(x, false);
	case 274: // sched_setattr
		// SCHED_ATTR_SIZE_VER0, with the size first
		return sized_attr_call(x[1], 0, 48, sched_setattr_host, x);
	case 281: // execveat
		return guest_execveat(x);
	case 288: // pkey_mprotect
		// The translated CPU has no protection keys; key -1 means none.
		if ((int)x[3] != -1)
			return -EINVAL;
		return emu_arm64_vm_protect(&guest_vm, x[0], x[1], x[2]);
	case 289: // pkey_alloc
		return x[0] || x[1] > 3 ? -EINVAL : -ENOSPC;
	case 290: // pkey_free
		return -EINVAL;
	default: {
		long result;
		if (emu_arm64_syscall_forward(&guest_vm, x, swap_open_flags, &result))
			return result;
		return -ENOSYS;
	}
	}
}

// Linux system calls that only read their arguments and write their result (and output buffers), that cannot block,
// and that touch neither signal state nor mappings: the CPU does them without leaving translated code, which saves
// the round trip through run_guest (the time calls are what mach_absolute_time() and gettimeofday() come down to).
// Every other call, and the SVC that returns from a callback into guest code, stops the CPU as usual.
static bool fast_svc(void* context, uint64_t address, uint32_t immediate, uint64_t x[9])
{
	(void)context;
	if (immediate != 0 || (elfcalls && address == (uintptr_t)&elfcalls->callback_return))
		return false;
	switch (x[8]) {
	case 113: // clock_gettime
	case 168: // getcpu
	case 169: // gettimeofday
	case 172: // getpid
	case 173: // getppid
	case 174: // getuid
	case 175: // geteuid
	case 176: // getgid
	case 177: // getegid
	case 178: // gettid
		break;
	default:
		return false;
	}
	// These cases of linux_syscall read only x0-x8 of the state.
	struct darling_emu_arm64_state state;
	memcpy(state.x, x, 9 * sizeof(uint64_t));
	x[0] = (uint64_t)linux_syscall(&state);
	return true;
}

static void invalidate_code(void* context, uint64_t address, size_t size)
{
	invalidate_cpu(context, address, size);
}

static void map_code(void* context, uint64_t address, size_t size, int fd, off_t offset)
{
	struct darling_emu_arm64_image image;
	if ((code_cache_open || aot_store_open) && describe_image(address, size, fd, offset, &image))
		map_code_image(context, &image);
	// All of the code of a shared cache file where the cache was built to be. dyld also maps the header alone, to check it.
	else if (shared_cache_open && offset == 0 && emu_arm64_describe_shared_cache(fd, &image) &&
		image.address == address && image.size == size) {
		map_shared_cache(context, &image);
		if (remember_shared_cache_file)
			remember_shared_cache_file(context, &image, fd);
	} else
		invalidate_cpu(context, address, size);
}

// Translations of the program's code and of the libraries it maps are kept in a file under the prefix
// (/private/var/db/darling-jit/<uid>), one per program, like Rosetta keeps its translations in /var/db/oah.
// DARLING_ARM64_PERSISTENT_CACHE=0 turns this off.
static bool translation_cache_enabled(void)
{
	const char* setting = getenv("DARLING_ARM64_PERSISTENT_CACHE");
	return !setting || strcmp(setting, "0") != 0;
}

// Ahead-of-time translations of Darling's own libraries (tools/darling-aot, run when Darling is installed), in
// /private/var/db/darling-aot under the root: like Rosetta's translations of the system libraries, they are made once,
// not by every program. DARLING_ARM64_AOT=0 turns them off.
static bool aot_enabled(void)
{
	const char* setting = getenv("DARLING_ARM64_AOT");
	return !setting || strcmp(setting, "0") != 0;
}

// The translations of dyld's code are only used where they were made: with the cache or the ahead-of-time
// translations, dyld goes to the same address in every process when that is free (as the shared region goes to the
// same address in every process on macOS). The address is in the range the ObjC runtime can address (below 2^47) and
// far from where Linux maps. tools/darling-aot translates dyld for this address.
uintptr_t emu_arm64_dylinker_address(void)
{
	return translation_cache_enabled() || aot_enabled() ? 0x200000000000ULL : 0;
}

static void open_aot_translations(const struct load_results* lr)
{
	if (!aot_enabled() || !lr->root_path || !open_aot_store)
		return;
	char directory[PATH_MAX];
	int length = snprintf(directory, sizeof(directory), "%.*s/private/var/db/darling-aot",
		(int)lr->root_path_length, lr->root_path);
	if (length <= 0 || (size_t)length >= sizeof(directory))
		return;
	aot_store_open = open_aot_store(process, directory) == 0;
}

static void open_translation_cache(const struct load_results* lr)
{
	open_aot_translations(lr);
	if (!translation_cache_enabled() || !lr->root_path) {
		for (size_t i = 0; aot_store_open && i < early_image_count; i++)
			map_code_image(process, &early_images[i]);
		return;
	}
	const struct darling_emu_arm64_image* main_image = NULL;
	for (size_t i = 0; i < early_image_count; i++) {
		if (early_images[i].address == lr->mh)
			main_image = &early_images[i];
	}
	if (!main_image)
		goto early;
	char parent[PATH_MAX], directory[PATH_MAX];
	int length = snprintf(parent, sizeof(parent), "%.*s/private/var/db/darling-jit",
		(int)lr->root_path_length, lr->root_path);
	if (length <= 0 || (size_t)length >= sizeof(parent) || (mkdir(parent, 0755) != 0 && errno != EEXIST))
		goto early;
	length = snprintf(directory, sizeof(directory), "%s/%u", parent, (unsigned)geteuid());
	if (length <= 0 || (size_t)length >= sizeof(directory))
		goto early;
	struct stat st;
	if ((mkdir(directory, 0700) != 0 && errno != EEXIST) || lstat(directory, &st) != 0 || !S_ISDIR(st.st_mode) ||
		st.st_uid != geteuid() || (st.st_mode & 077))
		goto early;
	if (open_code_cache(process, directory, main_image) >= 0)
		code_cache_open = true;
	// The blocks the user's programs need from a shared cache are recorded and translated once for all of them,
	// unless TranslateSharedCaches is false: then nothing is recorded and existing translations are not used either.
	if (code_cache_open && aot_store_open && open_shared_cache_store && map_shared_cache &&
		mldr_translate_shared_caches())
		shared_cache_open = open_shared_cache_store(process, directory) == 0;
early:
	for (size_t i = 0; (code_cache_open || aot_store_open) && i < early_image_count; i++)
		map_code_image(process, &early_images[i]);
}

// Translating takes large scratch allocations on whichever thread meets new code. By default the C library keeps such
// memory for the thread's own heap after it is freed (and raises its thresholds the more is freed), several megabytes
// per thread in every process. Fixed thresholds give it back, and few heaps leave less behind.
static void limit_translator_heap(void)
{
	mallopt(M_MMAP_THRESHOLD, 128 * 1024);
	mallopt(M_TRIM_THRESHOLD, 128 * 1024);
	mallopt(M_ARENA_MAX, 2);
}

static void load_backend(void)
{
	void* backend = open_backend();
	if (!backend) {
		fprintf(stderr, "mldr: cannot open %s: %s\n", BACKEND_LIB, dlerror());
		exit(1);
	}
	__typeof__(darling_emu_arm64_abi_version)* version = dlsym(backend, "darling_emu_arm64_abi_version");
	__typeof__(darling_emu_arm64_create_process)* create_process = dlsym(backend, "darling_emu_arm64_create_process");
	create_cpu = dlsym(backend, "darling_emu_arm64_create");
	run_cpu = dlsym(backend, "darling_emu_arm64_run");
	interrupt_cpu = dlsym(backend, "darling_emu_arm64_interrupt");
	destroy_cpu = dlsym(backend, "darling_emu_arm64_destroy");
	invalidate_cpu = dlsym(backend, "darling_emu_arm64_invalidate");
	set_cpu_debug_registers = dlsym(backend, "darling_emu_arm64_set_debug_registers");
	prepare_cpu_fork = dlsym(backend, "darling_emu_arm64_fork_prepare");
	lock_cpu_fork = dlsym(backend, "darling_emu_arm64_fork_lock");
	finish_cpu_fork = dlsym(backend, "darling_emu_arm64_fork_finish");
	open_code_cache = dlsym(backend, "darling_emu_arm64_cache_open");
	map_code_image = dlsym(backend, "darling_emu_arm64_map_image");
	save_code_cache = dlsym(backend, "darling_emu_arm64_cache_save");
	// Optional: a backend without ahead-of-time translations still runs everything.
	open_aot_store = dlsym(backend, "darling_emu_arm64_aot_open");
	open_shared_cache_store = dlsym(backend, "darling_emu_arm64_shared_cache_open");
	map_shared_cache = dlsym(backend, "darling_emu_arm64_map_shared_cache");
	remember_shared_cache_file = dlsym(backend, "darling_emu_arm64_shared_cache_remember_file");
	if (!version || version() != DARLING_EMU_ARM64_ABI_VERSION ||
		!create_process || !create_cpu || !run_cpu || !interrupt_cpu || !destroy_cpu || !invalidate_cpu ||
		!set_cpu_debug_registers || !prepare_cpu_fork || !lock_cpu_fork || !finish_cpu_fork || !open_code_cache || !map_code_image ||
		!save_code_cache) {
		fprintf(stderr, "mldr: %s needs ARM64 backend ABI %u\n", BACKEND_LIB, DARLING_EMU_ARM64_ABI_VERSION);
		exit(1);
	}

	// The backend's fault handler must find these installed when it chains to them.
	emu_arm64_signal_install_fault_handlers();

	// Guest addresses are host addresses, and guest mappings carry their guest protections on the host
	// (emu_arm64_vm.c), so translated loads and stores can go to memory directly. DARLING_ARM64_DIRECT_MEMORY=0
	// sends every access through the VM callbacks instead.
	const char* direct = getenv("DARLING_ARM64_DIRECT_MEMORY");
	uint32_t flags = direct && strcmp(direct, "0") == 0 ? 0 : DARLING_EMU_ARM64_DIRECT_MEMORY;
	// All threads share one translation cache. DARLING_ARM64_SHARED_CODE=0 gives each thread its own instead.
	const char* shared = getenv("DARLING_ARM64_SHARED_CODE");
	if (shared && strcmp(shared, "0") == 0)
		flags |= DARLING_EMU_ARM64_PRIVATE_CODE;
	// Cold code runs in the interpreter for its first runs. DARLING_ARM64_INTERPRET=0 translates every block at once.
	const char* interpret = getenv("DARLING_ARM64_INTERPRET");
	if (!interpret || strcmp(interpret, "0") != 0)
		flags |= DARLING_EMU_ARM64_INTERPRET_COLD;

	// Dynarmic fixes the size of its shared reservation table when it
	// constructs the process. A full table makes pthread creation fail.
	limit_translator_heap();
	process = create_process(128, flags, 0);
	if (!process) {
		fputs("mldr: cannot create ARM64 process state\n", stderr);
		exit(1);
	}
	guest_vm.context = process;
	guest_vm.invalidate = invalidate_code;
	guest_vm.map_code = map_code;
}

static bool deliver_signal(struct emu_arm64_thread* thread, struct darling_emu_arm64_state* state,
	const struct emu_arm64_sigaction* action, const siginfo_t* info, uint64_t return_mask)
{
	const uint64_t old_mask = thread->signals.mask;
	const uint64_t bit = UINT64_C(1) << (info->si_signo - 1);
	if (old_mask & bit)
		return false;
	if (!emu_arm64_signal_frame(&guest_vm, &thread->signals.stack, state, action, info,
		return_mask, (uintptr_t)elfcalls->signal_return, thread->call_errno))
		return false;
	uint64_t new_mask = old_mask | action->mask;
	if (!(action->flags & SA_NODEFER))
		new_mask |= bit;
	return emu_arm64_signal_set_mask(&thread->signals, new_mask);
}

static int guest_fault_signal(const struct darling_emu_arm64_exit* stop, siginfo_t* info)
{
	switch (stop->reason) {
	case DARLING_EMU_ARM64_FETCH_FAULT:
	case DARLING_EMU_ARM64_READ_FAULT:
	case DARLING_EMU_ARM64_WRITE_FAULT:
		info->si_signo = SIGSEGV;
		info->si_code = emu_arm64_vm_access(&guest_vm, stop->address, 1, PROT_NONE)
			? SEGV_ACCERR : SEGV_MAPERR;
		break;
	case DARLING_EMU_ARM64_BREAKPOINT:
		info->si_signo = SIGTRAP;
		info->si_code = TRAP_BRKPT;
		break;
	case DARLING_EMU_ARM64_STEPPED:
		info->si_signo = SIGTRAP;
		info->si_code = TRAP_TRACE;
		break;
	case DARLING_EMU_ARM64_DEBUG_HIT:
		info->si_signo = SIGTRAP;
		info->si_code = TRAP_HWBKPT;
		break;
	case DARLING_EMU_ARM64_ILLEGAL:
		info->si_signo = SIGILL;
		info->si_code = ILL_ILLOPC;
		break;
	default:
		return 0;
	}
	info->si_addr = (void*)stop->address;
	return info->si_signo;
}

static bool run_hostlib_callback(const struct darling_emu_arm64_state* caller, struct darling_emu_arm64_state* call);

// A supervisor call or a call of a host function is done. True, and the stop of a single step in stop, if the thread
// steps: over this instruction, or over the end of guest code that the call ran.
static bool end_step(struct emu_arm64_thread* thread, struct darling_emu_arm64_state* state, bool step,
	struct darling_emu_arm64_exit* stop)
{
	if (!step && !thread->stepped_callback)
		return false;
	thread->stepped_callback = false;
	state->pstate &= ~DARLING_EMU_ARM64_PSTATE_SS;
	*stop = (struct darling_emu_arm64_exit){ DARLING_EMU_ARM64_STEPPED, 0, state->pc };
	return true;
}

static struct darling_emu_arm64_exit run_guest(struct darling_emu_arm64_state* state, bool callback)
{
	struct emu_arm64_thread* thread = current_thread;
	state->tpidr = thread->tpidr;
	state->tpidrro = thread->tpidrro;
	for (;;) {
		struct emu_arm64_sigaction action;
		siginfo_t info = {0};
		if (emu_arm64_signal_pending(&thread->signals, &info)) {
			if (!emu_arm64_signal_get_action(info.si_signo, &action)) {
				if (!action.handler)
					emu_arm64_signal_default(info.si_signo);
				emu_arm64_signal_set_mask(&thread->signals, thread->signals.mask);
				continue;
			}
			if (!deliver_signal(thread, state, &action, &info, thread->signals.mask))
				return (struct darling_emu_arm64_exit) { DARLING_EMU_ARM64_WRITE_FAULT, 0, state->sp };
		}
		// PSTATE.SS, which a debugger sets through the signal frame (or a handler finds in it): run one instruction, then
		// raise SIGTRAP with TRAP_TRACE, as Linux does for a stepped thread.
		const bool step = state->pstate & DARLING_EMU_ARM64_PSTATE_SS;
		// A breakpoint or watchpoint could not be reported while SIGTRAP is blocked, and would end the process.
		const uint32_t held = thread->signals.mask & UINT64_C(1) << (SIGTRAP - 1)
			? state->pstate & DARLING_EMU_ARM64_PSTATE_DEBUG : 0;
		state->pstate &= ~held;
		struct darling_emu_arm64_exit stop = run_cpu(thread->memory.cpu, state);
		state->pstate |= held;
		thread->tpidr = state->tpidr;
		thread->tpidrro = state->tpidrro;
		if (stop.reason == DARLING_EMU_ARM64_INTERRUPTED)
			continue;
		// Dynarmic can advance its PC before reporting an instruction exception.
		// The AArch64 signal frame needs the faulting instruction's address.
		if (stop.reason == DARLING_EMU_ARM64_BREAKPOINT ||
			stop.reason == DARLING_EMU_ARM64_ILLEGAL ||
			stop.reason == DARLING_EMU_ARM64_FETCH_FAULT)
			state->pc = stop.address;
		// A branch to a host function the guest holds a pointer to (one a host library gave it)
		if (stop.reason == DARLING_EMU_ARM64_FETCH_FAULT &&
			emu_arm64_hostcall_enter_host(&guest_vm, state, run_hostlib_callback, stop.address)) {
			if (!end_step(thread, state, step, &stop))
				continue;
		}
		const int signum = guest_fault_signal(&stop, &info);
		if (signum && emu_arm64_signal_get_action(signum, &action) &&
			deliver_signal(thread, state, &action, &info, thread->signals.mask))
			continue;
		const bool returns = callback && stop.address == (uintptr_t)&elfcalls->callback_return;
		if (stop.reason != DARLING_EMU_ARM64_SVC || stop.immediate != 0 || returns) {
			// the step goes on in the code that made the host call
			if (returns && step)
				thread->stepped_callback = true;
			return stop;
		}
		bool restart = false;
		if (state->x[8] - DARLING_EMU_DLSYM_SYSCALL_BASE < DARLING_EMU_DLSYM_MAX_SLOTS) {
			uintptr_t fault_address;
			const int error = emu_arm64_hostlib_dispatch(&guest_vm, state, stop.address, &fault_address,
				run_hostlib_callback);
			if (error == -EFAULT)
				return (struct darling_emu_arm64_exit){ DARLING_EMU_ARM64_READ_FAULT, 0, fault_address };
			if (error)
				return (struct darling_emu_arm64_exit){ DARLING_EMU_ARM64_ILLEGAL, 0, stop.address };
		} else if (state->x[8] == 22 || state->x[8] == 441) { // epoll_pwait, epoll_pwait2
			const uint64_t return_mask = thread->signals.mask;
			action = (struct emu_arm64_sigaction){0};
			uint64_t args[6];
			memcpy(args, state->x, sizeof(args));
			const long timeout = state->x[8] == 441 ? epoll_timeout_ms(args[3]) : 0;
			if (state->x[8] == 441)
				args[3] = (uint64_t)timeout;
			state->x[0] = timeout < -1 ? timeout : epoll_pwait_guest(args, &thread->signals, &action, &info);
			if (action.handler > 1 && !deliver_signal(thread, state, &action, &info, return_mask))
				return (struct darling_emu_arm64_exit) { DARLING_EMU_ARM64_WRITE_FAULT, 0, state->sp };
		} else if (state->x[8] == 133) { // rt_sigsuspend
			const uint64_t return_mask = thread->signals.mask;
			long error = emu_arm64_signal_suspend(&guest_vm, &thread->signals,
				state->x[0], state->x[1], &action, &info);
			state->x[0] = error ? error : -EINTR;
			if (!error && !deliver_signal(thread, state, &action, &info, return_mask))
				return (struct darling_emu_arm64_exit) { DARLING_EMU_ARM64_WRITE_FAULT, 0, state->sp };
		} else if (state->x[8] == 139) { // rt_sigreturn
			uint64_t mask;
			struct darling_emu_arm64_debug_registers debug;
			bool has_debug;
			if (!emu_arm64_signal_restore(&guest_vm, &thread->signals.stack, state, &mask,
					&thread->call_errno, &debug, &has_debug) ||
				!emu_arm64_signal_set_mask(&thread->signals, mask))
				return (struct darling_emu_arm64_exit) { DARLING_EMU_ARM64_READ_FAULT, 0, state->sp };
			if (has_debug)
				set_cpu_debug_registers(thread->memory.cpu, &debug);
		} else {
			const long result = linux_syscall(state);
			// execve and a call that a signal ended before the guest's handler ran start again after it.
			restart = ((state->x[8] == 221 || state->x[8] == 281) && result == -EINTR) || result == -EMU_ARM64_RESTART;
			if (restart)
				state->pc = stop.address;
			else
				state->x[0] = result;
		}
		if (restart) {
			if (step)
				state->pstate |= DARLING_EMU_ARM64_PSTATE_SS;
		} else if (end_step(thread, state, step, &stop)) {
			info = (siginfo_t){0};
			if (!emu_arm64_signal_get_action(guest_fault_signal(&stop, &info), &action) ||
				!deliver_signal(thread, state, &action, &info, thread->signals.mask))
				return stop;
		}
	}
}

static bool run_hostlib_callback(const struct darling_emu_arm64_state* caller, struct darling_emu_arm64_state* call)
{
	// The bridge puts the callback's stack below the caller's red zone.
	if (call->sp >= caller->sp || (call->sp & 15) ||
		!emu_arm64_vm_access(&guest_vm, call->pc, sizeof(uint32_t), PROT_EXEC))
		return false;
	call->x[30] = (uintptr_t)&elfcalls->callback_return;
	const struct darling_emu_arm64_exit stop = run_guest(call, true);
	return stop.reason == DARLING_EMU_ARM64_SVC && stop.address == (uintptr_t)&elfcalls->callback_return;
}

void emu_arm64_adopt_thread(struct emu_arm64_thread* thread, uintptr_t sp)
{
	current_thread = thread;
	emu_arm64_signal_adopt(&thread->signals);
	thread->sp = sp;
}

static uint64_t invoke_thread_callback(uintptr_t entry, uintptr_t arg1, uintptr_t arg2)
{
	struct darling_emu_arm64_state state = {
		.x = {arg1, arg2, [30] = (uintptr_t)&elfcalls->callback_return},
		.pc = entry, .sp = current_thread->sp,
	};
	const struct darling_emu_arm64_exit stop = run_guest(&state, true);
	if (stop.reason != DARLING_EMU_ARM64_SVC || stop.address != (uintptr_t)&elfcalls->callback_return) {
		fputs("mldr: ARM64 thread bootstrap callback failed\n", stderr);
		_exit(1);
	}
	return state.x[0];
}

uint64_t emu_arm64_get_guest_signal_mask(void)
{
	return current_thread->signals.mask;
}

void emu_arm64_set_guest_signal_mask(uint64_t mask)
{
	if (!emu_arm64_signal_set_mask(&current_thread->signals, mask))
		abort();
}

void emu_arm64_thread_rpc_guard(int fd)
{
	invoke_thread_callback((uintptr_t)current_thread->callbacks.rpc_guard, (uint32_t)fd, 0);
}

void emu_arm64_thread_set_tsd(void* base, int flags)
{
	invoke_thread_callback((uintptr_t)current_thread->callbacks.thread_set_tsd_base, (uintptr_t)base, (uint32_t)flags);
}

unsigned int emu_arm64_thread_self(void)
{
	return (unsigned int)invoke_thread_callback((uintptr_t)current_thread->callbacks.thread_self_trap, 0, 0);
}

bool emu_arm64_store_thread_port(uintptr_t tsd, int port)
{
	const uint64_t value = (uint64_t)(intptr_t)port;
	const uintptr_t address = tsd + DTHREAD_TSD_SLOT_MACH_THREAD_SELF * sizeof(value);
	return emu_arm64_vm_write(&guest_vm, address, &value, sizeof(value));
}

void emu_arm64_release_guest_stack(void* base, size_t size)
{
	if (size)
		emu_arm64_vm_unmap(&guest_vm, (uintptr_t)base, size);
}

static void stop_thread(struct darling_emu_arm64_state state) __attribute__((noreturn));

static void stop_thread(struct darling_emu_arm64_state state)
{
	const struct darling_emu_arm64_exit stop = run_guest(&state, false);
	switch (stop.reason) {
	case DARLING_EMU_ARM64_SVC:
		// ARM64 Darwin BSD trap ABI: x16 is the syscall number and x0
		// holds argument one. See XNU bsd/dev/arm/systemcalls.c and
		// bsd/kern/syscalls.master for SYS_exit (1).
		if (stop.immediate == 0x80 && state.x[16] == 1)
			exit_process((int)state.x[0]);
		fprintf(stderr, "mldr: unsupported ARM64 SVC #%u, x16=%lu, x8=%lu\n",
			stop.immediate, (unsigned long)state.x[16], (unsigned long)state.x[8]);
		break;
	case DARLING_EMU_ARM64_FETCH_FAULT:
	case DARLING_EMU_ARM64_READ_FAULT:
	case DARLING_EMU_ARM64_WRITE_FAULT:
		emu_arm64_signal_fatal(SIGSEGV);
	case DARLING_EMU_ARM64_BREAKPOINT:
	case DARLING_EMU_ARM64_STEPPED:
		emu_arm64_signal_fatal(SIGTRAP);
	case DARLING_EMU_ARM64_ILLEGAL:
		emu_arm64_signal_fatal(SIGILL);
	case DARLING_EMU_ARM64_INTERRUPTED:
		// run_guest handles interruptions before returning.
		break;
	}
	_exit(1);
}

void emu_arm64_run_thread(uintptr_t entry, uintptr_t pth, int port, uintptr_t real_entry,
	uintptr_t arg1, uintptr_t arg2, uintptr_t arg3)
{
	struct darling_emu_arm64_state state = {
		.x = {pth, (uint32_t)port, real_entry, arg1, arg2, arg3},
		.pc = entry, .sp = current_thread->sp,
	};
	stop_thread(state);
}

void emu_arm64_start_main_thread(struct load_results* lr)
{
	load_backend();
	open_translation_cache(lr);
	struct emu_arm64_thread* thread = make_thread(lr->has_dylinker);
	if (!thread) {
		perror("mldr: cannot create ARM64 thread");
		exit(1);
	}
	emu_arm64_adopt_thread(thread, lr->stack_top);
	const struct darling_emu_arm64_state state = {.pc = lr->entry_point, .sp = lr->stack_top};
	stop_thread(state);
}
