#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "emu_elfcalls32.h"
#include "emu_syscall_shared.h"
#include "emu_dlsym32.h"
#include "emu_hostlib32.h"
#include "emu_guest_alloc32.h"
#include "emu_lowheap32.h"
#include "emu_hostobj32.h"
#include "emu_stub32.h"
#if DARLING_EMU_COMPAT32
#include "emu_compat32.h"
#endif
#include <dlfcn.h>
#include <errno.h>
#include <limits.h>
#include <pthread.h>
#include <semaphore.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/un.h>
#include <unistd.h>

_Static_assert(sizeof(struct elf_calls) == DARLING_EMU_ELFCALL_COUNT * sizeof(void*),
	"DARLING_EMU_ELFCALL_COUNT must match struct elf_calls field count");

// An entry's index in the table is its position in struct elf_calls, whose members are all pointers.
#define EC_INDEX(field) (offsetof(struct elf_calls, field) / sizeof(void*))

// The entries, by name, for the diagnostic of the ones that are not implemented.
#define EC_NAME(field) [EC_INDEX(field)] = #field
static const char* const g_names[DARLING_EMU_ELFCALL_COUNT] = {
	EC_NAME(dlopen), EC_NAME(dlclose), EC_NAME(dlsym), EC_NAME(dlerror), EC_NAME(darling_thread_create),
	EC_NAME(darling_thread_terminate), EC_NAME(darling_thread_get_stack), EC_NAME(dlopen_fatal), EC_NAME(dlclose_fatal),
	EC_NAME(dlsym_fatal), EC_NAME(get_errno), EC_NAME(sem_open), EC_NAME(sem_wait), EC_NAME(sem_trywait), EC_NAME(sem_post),
	EC_NAME(sem_close), EC_NAME(sem_unlink), EC_NAME(shm_open), EC_NAME(shm_unlink), EC_NAME(exit), EC_NAME(malloc),
	EC_NAME(free), EC_NAME(realloc), EC_NAME(sysconf), EC_NAME(dserver_socket_address), EC_NAME(dserver_per_thread_socket),
	EC_NAME(dserver_per_thread_socket_refresh), EC_NAME(dserver_close_socket), EC_NAME(dserver_get_process_lifetime_pipe),
	EC_NAME(dserver_process_lifetime_pipe_refresh), EC_NAME(dserver_close_process_lifetime_pipe), EC_NAME(native_fork),
	EC_NAME(inherited_nofile_limit), EC_NAME(postfork_child), EC_NAME(free_host_block), EC_NAME(linux_signal_syscall),
	EC_NAME(memory_written), EC_NAME(host_file), EC_NAME(host_file_close), EC_NAME(guest_file),
};

#define STUB_SIZE EMU_STUB32_SIZE
#define TABLE_OFFSET 1024 // after the stubs (40 * 16 bytes), in the same page
_Static_assert(DARLING_EMU_ELFCALL_COUNT * STUB_SIZE <= TABLE_OFFSET, "the stubs must end before the table");
_Static_assert(TABLE_OFFSET + DARLING_EMU_ELFCALL_COUNT * 4 <= 4096, "the stubs and the table must fit one page");

static struct elf_calls g_host;
static uint32_t g_table;
static pthread_mutex_t g_table_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t g_dl32_mutex = PTHREAD_MUTEX_INITIALIZER;
static unsigned char g_reported[DARLING_EMU_ELFCALL_COUNT];

#define DL32_MAX_HANDLES 1024U
struct dl32_slot {
	void* host_handle;
	uint32_t gen;
	uint32_t refcount;
	uint32_t busy;
	uint32_t defer_close;
};
static struct dl32_slot g_dl32_slots[DL32_MAX_HANDLES];
static pthread_key_t g_dlerror_key;
static pthread_once_t g_dlerror_once = PTHREAD_ONCE_INIT;
static __thread unsigned char t_dlerror_pending;

static uint32_t build_table(const struct elf_calls* host, bool ppc)
{
	pthread_mutex_lock(&g_table_lock);
	if (!g_table) {
		const size_t page = (size_t)sysconf(_SC_PAGESIZE);
		void* base = emu_guest32_host_mmap(NULL, page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
		if (base == MAP_FAILED) {
			fprintf(stderr, "[mldr/emu32] cannot map the page of the guest's elf_calls table: %s\n", strerror(errno));
			abort();
		}
		uint32_t* table = (uint32_t*)((uint8_t*)base + TABLE_OFFSET);
		for (uint32_t i = 0; i < DARLING_EMU_ELFCALL_COUNT; i++) {
			const uint32_t stub = (uint32_t)((uintptr_t)base + i * STUB_SIZE);
			if (ppc) {
				emu_write_stub_ppc((uint8_t*)base + i * STUB_SIZE, DARLING_EMU_ELFCALL_SYSCALL_BASE + i);
				table[i] = __builtin_bswap32(stub);
			} else {
				emu_write_stub32((uint8_t*)base + i * STUB_SIZE, DARLING_EMU_ELFCALL_SYSCALL_BASE + i);
				table[i] = stub;
			}
		}
#if !DARLING_EMU_COMPAT32
		// the guest's signal syscalls go to mldr's syscall emulation (emu_syscall32.c) as they are
		table[EC_INDEX(linux_signal_syscall)] = 0;
#endif
		if (mprotect(base, page, PROT_READ | PROT_EXEC) != 0) {
			fprintf(stderr, "[mldr/emu32] cannot make the guest's elf_calls table executable: %s\n", strerror(errno));
			abort();
		}
		emu_protect_code_range((uint64_t)(uintptr_t)base, page, PROT_READ | PROT_EXEC);
		g_table = (uint32_t)((uintptr_t)base + TABLE_OFFSET);
	}
	if (host)
		g_host = *host;
	const uint32_t table = g_table;
	pthread_mutex_unlock(&g_table_lock);
	return table;
}

uint32_t emu_elfcalls32_table(const struct elf_calls* host)
{
	return build_table(host, false);
}

uint32_t emu_elfcalls32_ppc_table(const struct elf_calls* host)
{
	return build_table(host, true);
}

// What a call that cannot be served returns, as the host function would on failure: NULL for the entries that return a
// pointer (a caller that checks sees the failure, one that does not faults at address 0, where a -ENOSYS would look like a
// valid handle), -1 for the int ones (the host's dl*, sem_* and shm_* return -1 when they fail), a negative errno for
// native_fork (whose contract that is), 0 for the void ones.
static long failure_value(uint32_t index)
{
	switch (index) {
	case EC_INDEX(dlopen): case EC_INDEX(dlsym): case EC_INDEX(dlerror): case EC_INDEX(darling_thread_create):
	case EC_INDEX(darling_thread_get_stack): case EC_INDEX(dlopen_fatal): case EC_INDEX(dlsym_fatal):
	case EC_INDEX(sem_open): case EC_INDEX(malloc): case EC_INDEX(realloc): case EC_INDEX(dserver_socket_address):
	case EC_INDEX(free): case EC_INDEX(postfork_child): case EC_INDEX(exit): case EC_INDEX(free_host_block):
	case EC_INDEX(host_file): case EC_INDEX(host_file_close): case EC_INDEX(guest_file):
		return 0;
	case EC_INDEX(dlclose): case EC_INDEX(dlclose_fatal): case EC_INDEX(darling_thread_terminate):
	case EC_INDEX(sem_wait): case EC_INDEX(sem_trywait): case EC_INDEX(sem_post): case EC_INDEX(sem_close):
	case EC_INDEX(sem_unlink): case EC_INDEX(shm_open): case EC_INDEX(shm_unlink): case EC_INDEX(memory_written):
		return -1;
	default:
		return -ENOSYS;
	}
}

// One stderr line per entry, the first time the guest calls it. The entries that abort when they fail (the _fatal ones)
// abort here too: a caller that relies on that never sees a result it did not ask for.
static long unsupported(uint32_t index, const char* why)
{
	if (!__atomic_exchange_n(&g_reported[index], 1, __ATOMIC_RELAXED))
		dprintf(2, "[mldr/emu32] i386 elf_calls %s is not translated (%s)\n", g_names[index], why);
	if (index == EC_INDEX(dlopen_fatal) || index == EC_INDEX(dlsym_fatal) || index == EC_INDEX(dlclose_fatal))
		abort();
	errno = ENOSYS; // a guest that follows the -1 or NULL with get_errno reads why
	return failure_value(index);
}

#define NOT_YET "not implemented for i386 guests"

// malloc, free and realloc for the guest: memory from the guest space, below 4 GiB (the host's malloc returns pointers
// above it on aarch64). One mapping per allocation, with a 16-byte header that holds the size: simple and exact, but it
// costs a page at least, so a guest that allocates a lot of small blocks through elf_calls will use more than it needs.
// libsystem_kernel calls it for a few long-lived objects, not for its own malloc.
#define MALLOC_HEADER 16

static uint64_t page_size(void)
{
	return (uint64_t)sysconf(_SC_PAGESIZE);
}

static uint32_t low_malloc(uint32_t size)
{
	const uint64_t page = page_size();
	if ((uint64_t)size + MALLOC_HEADER + page > EMU_GUEST32_TOP) {
		errno = ENOMEM;
		return 0;
	}
	const uint64_t total = ((uint64_t)size + MALLOC_HEADER + page - 1) & ~(page - 1);
	void* base = emu_guest32_host_mmap(NULL, (size_t)total, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (base == MAP_FAILED)
		return 0;
	memcpy(base, &size, sizeof(size));
	return (uint32_t)((uintptr_t)base + MALLOC_HEADER);
}

// The size in the header of a block the guest passes back. The header is guest memory the guest can overwrite, so it is
// not trusted: the pointer must be one malloc could have returned (its header at a page boundary) and the header must
// be readable and name a block that fits below 4 GiB. A bad one is reported on stderr and the call does nothing. The
// allocator refuses to unmap a range that covers a host mapping, so what a forged header can still do is unmap other
// memory of the guest's own, which the guest can do with munmap anyway.
static int block_size(uint32_t ptr, uint32_t* size)
{
	const uint64_t page = page_size();
	const uint64_t base = (uint64_t)ptr - MALLOC_HEADER;
	if (ptr < MALLOC_HEADER || (base & (page - 1)) != 0) {
		dprintf(2, "[mldr/emu32] i386 elf_calls: 0x%x was not returned by malloc: ignored\n", ptr);
		return -1;
	}
	if (emu_copy_from_guest(size, (const void*)(uintptr_t)base, sizeof(*size)) != 0 ||
	    (uint64_t)*size + MALLOC_HEADER + page > EMU_GUEST32_TOP) {
		dprintf(2, "[mldr/emu32] i386 elf_calls: the header of the block at 0x%x is unreadable or has a size that cannot be: ignored\n", ptr);
		return -1;
	}
	return 0;
}

static void low_free(uint32_t ptr)
{
	uint32_t size;
	if (!ptr || block_size(ptr, &size) != 0)
		return;
	const uint64_t page = page_size();
	if (emu_guest32_host_munmap((void*)(uintptr_t)(ptr - MALLOC_HEADER),
		    (size_t)(((uint64_t)size + MALLOC_HEADER + page - 1) & ~(page - 1))) != 0)
		dprintf(2, "[mldr/emu32] i386 elf_calls: the block at 0x%x could not be unmapped: %s\n", ptr, strerror(errno));
}

static uint32_t low_realloc(uint32_t ptr, uint32_t size)
{
	if (!ptr)
		return low_malloc(size);
	uint32_t old;
	if (block_size(ptr, &old) != 0)
		return 0;
	if (size == 0) {
		low_free(ptr);
		return 0;
	}
	const uint32_t fresh = low_malloc(size);
	if (!fresh)
		return 0; // the old block stays valid, as with realloc
	// fault-safe: a header that names more than the block holds must not crash the host
	if (emu_copy_from_guest((void*)(uintptr_t)fresh, (const void*)(uintptr_t)ptr, old < size ? old : size) != 0) {
		dprintf(2, "[mldr/emu32] i386 elf_calls: the block at 0x%x is shorter than its header says: realloc fails\n", ptr);
		low_free(fresh);
		return 0;
	}
	low_free(ptr);
	return fresh;
}

// The darlingserver socket's address: the host hands out a pointer to its own struct sockaddr_un, which the guest cannot
// reach, so the guest gets a copy in its memory, made once (the address does not change).
static pthread_mutex_t g_socket_addr_lock = PTHREAD_MUTEX_INITIALIZER;

static uint32_t socket_address(uint32_t index)
{
	static uint32_t copy;
	pthread_mutex_lock(&g_socket_addr_lock);
	if (!copy && g_host.dserver_socket_address) {
		copy = low_malloc(sizeof(struct sockaddr_un));
		if (copy)
			memcpy((void*)(uintptr_t)copy, g_host.dserver_socket_address(), sizeof(struct sockaddr_un));
	} else if (!g_host.dserver_socket_address) {
		unsupported(index, "the host has none");
	}
	const uint32_t result = copy;
	pthread_mutex_unlock(&g_socket_addr_lock);
	return result;
}

// The operations of a host FILE that stands for one of the guest's (host_file). `cookie` holds the guest's FILE in its low
// half and the guest's function in the high one. The data is copied through memory the guest can reach, as the host
// library's may be on its stack; an offset is in the guest's byte order there.
static int transfer_guest_file32(void* cookie, int operation, void* data, int size)
{
	const bool seek = operation >= ELF_FILE_SEEK_SET;
	const bool big_endian = emu_hostlib32_guest_abi() == EMU_HL_ABI_PPC32;
	const uint64_t packed = (uintptr_t)cookie;
	uint8_t* const lent = malloc(size > 0 ? (size_t)size : 1);
	if (!lent || (uintptr_t)lent + (size_t)size > EMU_GUEST32_TOP) {
		free(lent);
		return operation == ELF_FILE_WRITE || operation == ELF_FILE_WRITE_THROUGH ? 0 : -1;
	}
	if (seek) {
		uint64_t offset;
		memcpy(&offset, data, sizeof(offset));
		emu_hostlib32_store32(lent, (uint32_t)(big_endian ? offset >> 32 : offset));
		emu_hostlib32_store32(lent + 4, (uint32_t)(big_endian ? offset : offset >> 32));
	} else if (operation != ELF_FILE_READ) {
		memcpy(lent, data, (size_t)size);
	}
	const uint32_t args[4] = { (uint32_t)packed, (uint32_t)operation, (uint32_t)(uintptr_t)lent, (uint32_t)size };
	const int result = (int)emu_hostlib32_invoke_guest((uint32_t)(packed >> 32), args, 4);
	if (seek && result == 0) {
		const uint64_t first = emu_hostlib32_load32(lent), second = emu_hostlib32_load32(lent + 4);
		const uint64_t offset = big_endian ? first << 32 | second : second << 32 | first;
		memcpy(data, &offset, sizeof(offset));
	} else if (operation == ELF_FILE_READ && result > 0 && result <= size) {
		memcpy(data, lent, (size_t)result);
	}
	free(lent);
	return result;
}

static uint32_t host_file32(uint32_t file, uint32_t transfer, int kept, int descriptor)
{
	void* const host = g_host.host_file((void*)(uintptr_t)((uint64_t)transfer << 32 | file), transfer_guest_file32, kept,
		descriptor);
	if ((uintptr_t)host < EMU_GUEST32_TOP)
		return (uint32_t)(uintptr_t)host;
	if (!kept)
		g_host.host_file_close(host);
	return 0;
}

#define MAX_CBS32_SLOTS 8u
struct i386_thread_callbacks { bool used; uint32_t fn[4]; };
static struct i386_thread_callbacks g_cbs32_slots[MAX_CBS32_SLOTS];
static pthread_mutex_t g_thread_create32_lock = PTHREAD_MUTEX_INITIALIZER;

static unsigned int cbs32_self_trap(unsigned s)
{
	uint32_t fn = __atomic_load_n(&g_cbs32_slots[s].fn[0], __ATOMIC_ACQUIRE);
	return fn ? emu_invoke_guest_callback32(fn, NULL, 0) : 0;
}
static void cbs32_set_tsd(unsigned s, void* tsd_base, int unk)
{
	if ((uintptr_t)tsd_base >= EMU_GUEST32_TOP) abort();
	uint32_t fn = __atomic_load_n(&g_cbs32_slots[s].fn[1], __ATOMIC_ACQUIRE);
	uint32_t a[2] = { (uint32_t)(uintptr_t)tsd_base, (uint32_t)unk };
	if (fn) emu_invoke_guest_callback32(fn, a, 2);
}
static void cbs32_fd_call(unsigned s, unsigned idx, int fd)
{
	uint32_t fn = __atomic_load_n(&g_cbs32_slots[s].fn[idx], __ATOMIC_ACQUIRE), a = (uint32_t)fd;
	if (fn) emu_invoke_guest_callback32(fn, &a, 1);
}
#define DEFINE_CBS32_SLOT(N) \
	static unsigned int cb32_self_##N(void) { return cbs32_self_trap(N); } \
	static void cb32_tsd_##N(void* b, int u) { cbs32_set_tsd(N, b, u); } \
	static void cb32_grd_##N(int fd) { cbs32_fd_call(N, 2, fd); } \
	static void cb32_ungrd_##N(int fd) { cbs32_fd_call(N, 3, fd); }
DEFINE_CBS32_SLOT(0) DEFINE_CBS32_SLOT(1) DEFINE_CBS32_SLOT(2) DEFINE_CBS32_SLOT(3)
DEFINE_CBS32_SLOT(4) DEFINE_CBS32_SLOT(5) DEFINE_CBS32_SLOT(6) DEFINE_CBS32_SLOT(7)
#define CBS32_ENTRY(N) { cb32_self_##N, cb32_tsd_##N, cb32_grd_##N, cb32_ungrd_##N }
static const struct darling_thread_create_callbacks g_wrapped_cbs32[MAX_CBS32_SLOTS] = {
	CBS32_ENTRY(0), CBS32_ENTRY(1), CBS32_ENTRY(2), CBS32_ENTRY(3),
	CBS32_ENTRY(4), CBS32_ENTRY(5), CBS32_ENTRY(6), CBS32_ENTRY(7),
};

static emu_elfcalls32_wrap_callbacks_fn g_wrap_callbacks;

void emu_elfcalls32_set_thread_callbacks_wrapper(emu_elfcalls32_wrap_callbacks_fn wrap)
{
	g_wrap_callbacks = wrap;
}

static darling_thread_create_callbacks_t wrap_cbs32(const uint32_t raw[4])
{
	pthread_mutex_lock(&g_thread_create32_lock);
	for (unsigned i = 0; i < MAX_CBS32_SLOTS; i++) {
		if (!g_cbs32_slots[i].used) {
			for (unsigned j = 0; j < 4; j++)
				__atomic_store_n(&g_cbs32_slots[i].fn[j], raw[j], __ATOMIC_RELEASE);
			g_cbs32_slots[i].used = true;
			pthread_mutex_unlock(&g_thread_create32_lock);
			return &g_wrapped_cbs32[i];
		}
		if (memcmp(g_cbs32_slots[i].fn, raw, sizeof(uint32_t) * 4) == 0) {
			pthread_mutex_unlock(&g_thread_create32_lock);
			return &g_wrapped_cbs32[i];
		}
	}
	pthread_mutex_unlock(&g_thread_create32_lock);
	dprintf(2, "[mldr/emu32] i386 darling_thread_create callback table full (%u slots)\n", MAX_CBS32_SLOTS);
	errno = ENOMEM;
	return NULL;
}

#define SEM32_MAX_SLOTS 1024u
struct sem32_slot { int* sem; uint32_t refs, gen; };
static struct sem32_slot g_sem_slots[SEM32_MAX_SLOTS];
static pthread_mutex_t g_sem_lock = PTHREAD_MUTEX_INITIALIZER;

// Global fork lock DAG: emu_hostlib32 -> emu_elfcalls32 (the arena lock, then the handle-table lock, last) -> emu_guest32 ->
// emu_elfcalls -> backend. With the low heap, emu_guest32 comes last instead, after the heap's lock (emu_lowheap32.c).
void emu_elfcalls32_fork_lock(void)
{
	emu_hostlib32_fork_lock();
	emu_dlsym32_fork_lock();
	pthread_mutex_lock(&g_dl32_mutex);
	pthread_mutex_lock(&g_table_lock);
	pthread_mutex_lock(&g_socket_addr_lock);
	pthread_mutex_lock(&g_thread_create32_lock);
	pthread_mutex_lock(&g_sem_lock);
	emu_hostobj32_fork_lock();
}

void emu_elfcalls32_fork_unlock_parent(void)
{
	emu_hostobj32_fork_unlock(false);
	pthread_mutex_unlock(&g_sem_lock);
	pthread_mutex_unlock(&g_thread_create32_lock);
	pthread_mutex_unlock(&g_socket_addr_lock);
	pthread_mutex_unlock(&g_table_lock);
	pthread_mutex_unlock(&g_dl32_mutex);
	emu_dlsym32_fork_unlock(false);
	emu_hostlib32_fork_unlock(false);
}

void emu_elfcalls32_fork_reset_child(void)
{
	emu_hostobj32_fork_reset();
	g_sem_lock = (pthread_mutex_t)PTHREAD_MUTEX_INITIALIZER;
	g_thread_create32_lock = (pthread_mutex_t)PTHREAD_MUTEX_INITIALIZER;
	g_socket_addr_lock = (pthread_mutex_t)PTHREAD_MUTEX_INITIALIZER;
	g_table_lock = (pthread_mutex_t)PTHREAD_MUTEX_INITIALIZER;
	g_dl32_mutex = (pthread_mutex_t)PTHREAD_MUTEX_INITIALIZER;
	emu_dlsym32_fork_reset();
	emu_hostlib32_fork_unlock(true);
}

static int copy_stack_args(uint32_t esp, uint32_t* dst, size_t n)
{
	const size_t bytes = n * sizeof(uint32_t);
	if ((uint64_t)esp + 4 + bytes > EMU_GUEST32_TOP ||
	    emu_copy_from_guest(dst, (const void*)(uintptr_t)((uint64_t)esp + 4), bytes) != 0) {
		errno = EFAULT;
		return -1;
	}
	return 0;
}

static int copy_guest_path(uint32_t addr, char* out, size_t cap)
{
	if (out && cap)
		out[0] = '\0';
	if (!addr || !cap) {
		errno = EFAULT;
		return -1;
	}
	size_t len = 0;
	while (len < cap) {
		uint64_t pos = (uint64_t)addr + len;
		if (pos >= EMU_GUEST32_TOP) {
			out[0] = '\0';
			errno = EFAULT;
			return -1;
		}
		size_t chunk = cap - len;
		size_t to_page = 4096u - (size_t)(pos & 4095u);
		if (chunk > to_page)
			chunk = to_page;
		if (pos + chunk > EMU_GUEST32_TOP)
			chunk = (size_t)(EMU_GUEST32_TOP - pos);
		if (emu_copy_from_guest(out + len, (const void*)(uintptr_t)pos, chunk) != 0) {
			out[0] = '\0';
			errno = EFAULT;
			return -1;
		}
		if (memchr(out + len, '\0', chunk) != NULL)
			return 0;
		len += chunk;
	}
	out[0] = '\0';
	errno = (uint64_t)addr + len >= EMU_GUEST32_TOP ? EFAULT : ENAMETOOLONG;
	return -1;
}

static void free_dlerror_page(void* page)
{
	t_dlerror_pending = 0;
	if (page)
		(void)emu_guest32_host_munmap(page, (size_t)page_size());
}

static void init_dlerror_key(void)
{
	if (pthread_key_create(&g_dlerror_key, free_dlerror_page) != 0) {
		fprintf(stderr, "[mldr/emu32] cannot create dlerror TLS key\n");
		abort();
	}
}

static void set_dlerror(const char* msg)
{
	pthread_once(&g_dlerror_once, init_dlerror_key);
	const size_t cap = (size_t)page_size();
	char* buf = pthread_getspecific(g_dlerror_key);
	if (!buf) {
		void* mapped = emu_guest32_host_mmap(NULL, cap, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
		if (mapped == MAP_FAILED)
			return;
		if (pthread_setspecific(g_dlerror_key, mapped) != 0) {
			(void)emu_guest32_host_munmap(mapped, cap);
			return;
		}
		buf = mapped;
	}
	snprintf(buf, cap, "%s", (msg && msg[0]) ? msg : "dynamic loader error");
	t_dlerror_pending = 1;
}

static const char* peek_dlerror(void)
{
	pthread_once(&g_dlerror_once, init_dlerror_key);
	const char* buf = pthread_getspecific(g_dlerror_key);
	return (t_dlerror_pending && buf) ? buf : "dynamic loader error";
}

static uint32_t take_dlerror(void)
{
	pthread_once(&g_dlerror_once, init_dlerror_key);
	char* buf = pthread_getspecific(g_dlerror_key);
	const unsigned char had = t_dlerror_pending;
	t_dlerror_pending = 0;
	return (had && buf) ? (uint32_t)(uintptr_t)buf : 0;
}

static uint32_t dl32_encode(uint32_t idx, uint32_t gen)
{
	return (((gen & 0x7ffffu) + 1u) << 12) | (idx + 1u);
}

static uint32_t dl32_open(uint32_t name_addr, bool arg_ok, bool fatal)
{
	char path[PATH_MAX] = "";
	if (!arg_ok) {
		set_dlerror("unreadable guest stack");
		goto out;
	}
	if (name_addr != 0 && copy_guest_path(name_addr, path, sizeof(path)) != 0) {
		set_dlerror(errno == ENAMETOOLONG ? "library path too long" : "invalid library path");
		goto out;
	}
	if (g_host.dlerror)
		(void)g_host.dlerror();
	void* host_h = g_host.dlopen(name_addr ? path : NULL);
	if (!host_h) {
		const char* err = g_host.dlerror ? g_host.dlerror() : NULL;
		set_dlerror(err ? err : "dlopen failed");
		goto out;
	}
	pthread_mutex_lock(&g_dl32_mutex);
	uint32_t free_idx = DL32_MAX_HANDLES;
	for (uint32_t i = 0; i < DL32_MAX_HANDLES; i++) {
		struct dl32_slot* s = &g_dl32_slots[i];
		if (s->refcount > 0 && s->host_handle == host_h) {
			if (s->refcount == UINT32_MAX) {
				free_idx = DL32_MAX_HANDLES + 1u;
				break;
			}
			s->refcount++;
			const uint32_t h32 = dl32_encode(i, s->gen);
			pthread_mutex_unlock(&g_dl32_mutex);
			return h32;
		}
		if (free_idx == DL32_MAX_HANDLES && s->refcount == 0 && s->busy == 0 && s->defer_close == 0)
			free_idx = i;
	}
	if (free_idx >= DL32_MAX_HANDLES) {
		pthread_mutex_unlock(&g_dl32_mutex);
		if (g_host.dlclose)
			(void)g_host.dlclose(host_h);
		set_dlerror(free_idx > DL32_MAX_HANDLES ? "dlopen reference count overflow" : "dlopen handle table exhausted");
		goto out;
	}
	struct dl32_slot* slot = &g_dl32_slots[free_idx];
	slot->host_handle = host_h;
	slot->refcount = 1;
	slot->defer_close = 0;
	const uint32_t h32 = dl32_encode(free_idx, slot->gen);
	pthread_mutex_unlock(&g_dl32_mutex);
	return h32;
out:
	if (fatal) {
		fprintf(stderr, "Cannot load %s (ELF): %s\n", name_addr ? (path[0] ? path : "(invalid)") : "(main)", peek_dlerror());
		abort();
	}
	return 0;
}

static void dl32_unpin_slot(uint32_t idx)
{
	pthread_mutex_lock(&g_dl32_mutex);
	struct dl32_slot* slot = &g_dl32_slots[idx];
	if (--slot->busy == 0 && slot->refcount == 0) {
		if (slot->defer_close) {
			void* const host_h = slot->host_handle;
			slot->defer_close = 0;
			slot->busy = 1;
			pthread_mutex_unlock(&g_dl32_mutex);
			if (g_host.dlclose)
				(void)g_host.dlclose(host_h);
			pthread_mutex_lock(&g_dl32_mutex);
			slot->busy--;
		}
		if (slot->busy == 0 && slot->refcount == 0) {
			slot->host_handle = NULL;
			slot->gen++;
		}
	}
	pthread_mutex_unlock(&g_dl32_mutex);
}

static long dl32_close(uint32_t h32, bool arg_ok, bool fatal)
{
	int rc = -1;
	const uint32_t raw_idx = h32 & 0xfffu;
	if (!arg_ok || raw_idx == 0 || raw_idx > DL32_MAX_HANDLES) {
		set_dlerror(arg_ok ? "invalid dynamic library handle" : "unreadable guest stack");
		goto out;
	}
	const uint32_t idx = raw_idx - 1u;
	pthread_mutex_lock(&g_dl32_mutex);
	struct dl32_slot* slot = &g_dl32_slots[idx];
	if (slot->refcount == 0 || dl32_encode(idx, slot->gen) != h32) {
		pthread_mutex_unlock(&g_dl32_mutex);
		set_dlerror("invalid dynamic library handle");
		goto out;
	}
	if (--slot->refcount == 0 && slot->busy > 0) {
		slot->defer_close = 1;
		pthread_mutex_unlock(&g_dl32_mutex);
		return 0;
	}
	slot->busy++;
	void* const host_h = slot->host_handle;
	pthread_mutex_unlock(&g_dl32_mutex);
	if (g_host.dlerror)
		(void)g_host.dlerror();
	rc = g_host.dlclose(host_h);
	if (rc != 0) {
		const char* err = g_host.dlerror ? g_host.dlerror() : NULL;
		set_dlerror(err ? err : "dlclose failed");
	}
	dl32_unpin_slot(idx);
out:
	if (rc != 0 && fatal) {
		fprintf(stderr, "Cannot dlclose library (ELF): %s\n", peek_dlerror());
		abort();
	}
	return rc;
}

static uint32_t dl32_sym(uint32_t h32, uint32_t sym_addr, bool args_ok, bool fatal)
{
	char sym[1024] = "";
	if (!args_ok) {
		set_dlerror("unreadable guest stack");
		goto out;
	}
	if (copy_guest_path(sym_addr, sym, sizeof(sym)) != 0) {
		set_dlerror(errno == ENAMETOOLONG ? "symbol name too long" : "invalid symbol name");
		goto out;
	}
	void* host_h = NULL;
	uint32_t pinned_idx = DL32_MAX_HANDLES;
	if (h32 == 0 || h32 == (uint32_t)-2) {
		host_h = RTLD_DEFAULT;
	} else if (h32 == 0xffffffffu) {
		host_h = RTLD_NEXT;
	} else {
		const uint32_t raw_idx = h32 & 0xfffu;
		if (raw_idx == 0 || raw_idx > DL32_MAX_HANDLES) {
			set_dlerror("invalid dynamic library handle");
			goto out;
		}
		const uint32_t idx = raw_idx - 1u;
		pthread_mutex_lock(&g_dl32_mutex);
		struct dl32_slot* slot = &g_dl32_slots[idx];
		if (slot->refcount == 0 || dl32_encode(idx, slot->gen) != h32) {
			pthread_mutex_unlock(&g_dl32_mutex);
			set_dlerror("invalid dynamic library handle");
			goto out;
		}
		slot->busy++;
		host_h = slot->host_handle;
		pinned_idx = idx;
		pthread_mutex_unlock(&g_dl32_mutex);
	}
	if (g_host.dlerror)
		(void)g_host.dlerror();
	void* resolved = g_host.dlsym(host_h, sym);
	char wrap_err[256] = "";
	const uint32_t guest_sym = emu_dlsym32_wrap(resolved, sym, wrap_err, sizeof(wrap_err));
	if (!resolved && !guest_sym) {
		const char* err = g_host.dlerror ? g_host.dlerror() : NULL;
		set_dlerror(err ? err : "symbol not found");
	}
	if (pinned_idx < DL32_MAX_HANDLES)
		dl32_unpin_slot(pinned_idx);
	if (!guest_sym) {
		if (resolved || wrap_err[0])
			set_dlerror(wrap_err[0] ? wrap_err : "cannot wrap host symbol for i386 guest");
		goto out;
	}
	return guest_sym;
out:
	if (fatal) {
		fprintf(stderr, "Failed to lookup symbol %s (ELF): %s\n", sym[0] ? sym : "(invalid)", peek_dlerror());
		abort();
	}
	return 0;
}

static uint32_t sem32_register(int* sem)
{
	if (!sem || sem == (int*)SEM_FAILED)
		return 0;
	pthread_mutex_lock(&g_sem_lock);
	uint32_t free_idx = SEM32_MAX_SLOTS;
	for (uint32_t i = 0; i < SEM32_MAX_SLOTS; i++) {
		if (g_sem_slots[i].refs > 0 && g_sem_slots[i].sem == sem) {
			if (g_sem_slots[i].refs == UINT32_MAX) {
				pthread_mutex_unlock(&g_sem_lock);
				if (g_host.sem_close) g_host.sem_close(sem);
				errno = EMFILE;
				return 0;
			}
			g_sem_slots[i].refs++;
			uint32_t tok = (g_sem_slots[i].gen << 12) | (i + 1u);
			pthread_mutex_unlock(&g_sem_lock);
			return tok;
		}
		if (g_sem_slots[i].refs == 0 && free_idx == SEM32_MAX_SLOTS)
			free_idx = i;
	}
	if (free_idx == SEM32_MAX_SLOTS) {
		pthread_mutex_unlock(&g_sem_lock);
		if (g_host.sem_close) g_host.sem_close(sem);
		errno = EMFILE;
		return 0;
	}
	uint32_t gen = (g_sem_slots[free_idx].gen + 1u) & 0x7ffu;
	if (!gen) gen = 1u;
	g_sem_slots[free_idx] = (struct sem32_slot){ sem, 1u, gen };
	pthread_mutex_unlock(&g_sem_lock);
	return (gen << 12) | (free_idx + 1u);
}

static int* sem32_lookup(uint32_t tok)
{
	uint32_t idx = tok & 0xfffu, gen = tok >> 12;
	if (idx == 0 || idx > SEM32_MAX_SLOTS || gen == 0)
		return NULL;
	pthread_mutex_lock(&g_sem_lock);
	struct sem32_slot* s = &g_sem_slots[idx - 1u];
	int* sem = (s->refs > 0 && s->gen == gen) ? s->sem : NULL;
	pthread_mutex_unlock(&g_sem_lock);
	return sem;
}

static int sem32_close(uint32_t tok)
{
	uint32_t idx = tok & 0xfffu, gen = tok >> 12;
	if (idx == 0 || idx > SEM32_MAX_SLOTS || gen == 0) {
		errno = EINVAL;
		return -1;
	}
	pthread_mutex_lock(&g_sem_lock);
	struct sem32_slot* s = &g_sem_slots[idx - 1u];
	if (s->refs == 0 || s->gen != gen) {
		pthread_mutex_unlock(&g_sem_lock);
		errno = EINVAL;
		return -1;
	}
	int* sem = s->sem;
	if (--s->refs == 0)
		s->sem = NULL;
	pthread_mutex_unlock(&g_sem_lock);
	return g_host.sem_close(sem);
}

// Calls the host's function of an entry, or reports the entry if the host has none (an unset member is not an error
// here: the call is reported like an untranslated one). CALL_VOID is for the entries that return nothing.
#define CALL(field, ...) (g_host.field ? (long)g_host.field(__VA_ARGS__) : unsupported(index, "the host has none"))
#define CALL_VOID(field, ...) (g_host.field ? (g_host.field(__VA_ARGS__), 0L) : unsupported(index, "the host has none"))

long emu_elfcalls32_dispatch(uint32_t index, struct emu_i386_state* state)
{
	if (index >= DARLING_EMU_ELFCALL_COUNT)
		return -ENOSYS;

	uint32_t arg[2] = { 0, 0 };
	const uint64_t arg_base = (uint64_t)state->esp + 4;
	const bool arg0_ok = arg_base + sizeof(arg[0]) <= EMU_GUEST32_TOP &&
		emu_copy_from_guest(&arg[0], (const void*)(uintptr_t)arg_base, sizeof(arg[0])) == 0;
	const bool arg1_ok = arg0_ok && arg_base + sizeof(arg) <= EMU_GUEST32_TOP &&
		emu_copy_from_guest(&arg[1], (const void*)(uintptr_t)(arg_base + 4), sizeof(arg[1])) == 0;

	long ret;
	switch (index) {
	case EC_INDEX(dlopen):
		ret = g_host.dlopen ? (long)dl32_open(arg[0], arg0_ok, false) : unsupported(index, "the host has none");
		break;
	case EC_INDEX(dlopen_fatal):
		ret = g_host.dlopen ? (long)dl32_open(arg[0], arg0_ok, true) : unsupported(index, "the host has none");
		break;
	case EC_INDEX(dlclose):
		ret = g_host.dlclose ? dl32_close(arg[0], arg0_ok, false) : unsupported(index, "the host has none");
		break;
	case EC_INDEX(dlclose_fatal):
		ret = g_host.dlclose ? dl32_close(arg[0], arg0_ok, true) : unsupported(index, "the host has none");
		break;
	case EC_INDEX(dlsym):
		ret = g_host.dlsym ? (long)dl32_sym(arg[0], arg[1], arg1_ok, false) : unsupported(index, "the host has none");
		break;
	case EC_INDEX(dlsym_fatal):
		ret = g_host.dlsym ? (long)dl32_sym(arg[0], arg[1], arg1_ok, true) : unsupported(index, "the host has none");
		break;
	case EC_INDEX(dlerror):
		ret = g_host.dlerror ? (long)take_dlerror() : unsupported(index, "the host has none");
		break;
	case EC_INDEX(exit):
		ret = CALL_VOID(exit, (int)arg[0]);
		break;
	case EC_INDEX(get_errno):
		ret = CALL(get_errno);
		break;
	case EC_INDEX(sysconf):
		ret = CALL(sysconf, (int)arg[0]);
		break;
	case EC_INDEX(dserver_per_thread_socket):
		ret = CALL(dserver_per_thread_socket);
		break;
	case EC_INDEX(dserver_per_thread_socket_refresh):
		ret = CALL_VOID(dserver_per_thread_socket_refresh);
		break;
	case EC_INDEX(dserver_close_socket):
		ret = CALL_VOID(dserver_close_socket, (int)arg[0]);
		break;
	case EC_INDEX(dserver_get_process_lifetime_pipe):
		ret = CALL(dserver_get_process_lifetime_pipe);
		break;
	case EC_INDEX(dserver_process_lifetime_pipe_refresh):
		ret = CALL(dserver_process_lifetime_pipe_refresh);
		break;
	case EC_INDEX(dserver_close_process_lifetime_pipe):
		ret = CALL_VOID(dserver_close_process_lifetime_pipe, (int)arg[0]);
		break;
	case EC_INDEX(inherited_nofile_limit): { // the host fills a local pair, which is copied out fault-safely
		unsigned int limits[2] = { 0, 0 };
		ret = CALL(inherited_nofile_limit, limits);
		if (ret == 0 && ((uint64_t)arg[0] + sizeof(limits) > EMU_GUEST32_TOP ||
		    emu_copy_to_guest((void*)(uintptr_t)arg[0], limits, sizeof(limits)) != 0))
			ret = -EFAULT;
		break;
	}
	case EC_INDEX(darling_thread_create): {
		if (!g_host.darling_thread_create) {
			ret = unsupported(index, "the host has none");
			break;
		}
		uint32_t targs[9];
		if ((uint64_t)state->esp + 4 + sizeof(targs) > EMU_GUEST32_TOP ||
		    emu_copy_from_guest(targs, (const void*)(uintptr_t)((uint64_t)state->esp + 4), sizeof(targs)) != 0) {
			errno = EFAULT;
			ret = 0;
			break;
		}
		darling_thread_create_callbacks_t wrapped = NULL;
		if (targs[7] != 0 && g_wrap_callbacks != NULL) {
			wrapped = g_wrap_callbacks(targs[7]);
			if (!wrapped) {
				ret = 0;
				break;
			}
		} else if (targs[7] != 0) {
			uint32_t raw_cbs[4];
			if ((uint64_t)targs[7] + sizeof(raw_cbs) > EMU_GUEST32_TOP ||
			    emu_copy_from_guest(raw_cbs, (const void*)(uintptr_t)targs[7], sizeof(raw_cbs)) != 0) {
				errno = EFAULT;
				ret = 0;
				break;
			}
			wrapped = wrap_cbs32(raw_cbs);
			if (!wrapped) {
				ret = 0;
				break;
			}
		}
		void* pth = g_host.darling_thread_create(targs[0], targs[1], (void*)(uintptr_t)targs[2],
			targs[3], targs[4], targs[5], targs[6], wrapped, (void*)(uintptr_t)targs[8]);
		// Allocated threads return `dthread32` and custom-stack threads return `targs[8]`; either must fit 32 bits.
		if ((uintptr_t)pth >= EMU_GUEST32_TOP) {
			dprintf(2, "[mldr/emu32] darling_thread_create returned 0x%lx >= 4 GiB\n", (unsigned long)(uintptr_t)pth);
			errno = ENOMEM;
			ret = 0;
		} else {
			ret = (long)(uintptr_t)pth;
		}
		break;
	}
	case EC_INDEX(darling_thread_terminate): {
		if (!g_host.darling_thread_terminate) {
			ret = unsupported(index, "the host has none");
			break;
		}
		uint32_t targs[3];
		if ((uint64_t)state->esp + 4 + sizeof(targs) > EMU_GUEST32_TOP ||
		    emu_copy_from_guest(targs, (const void*)(uintptr_t)((uint64_t)state->esp + 4), sizeof(targs)) != 0) {
			errno = EFAULT;
			ret = -1;
			break;
		}
		emu_elfcalls_defer_terminate_fn(g_host.darling_thread_terminate,
			(void*)(uintptr_t)targs[0], targs[1], targs[2]);
		ret = 0;
		break;
	}
	case EC_INDEX(darling_thread_get_stack): { // the main thread's stack, which is in guest memory
		void* stack = g_host.darling_thread_get_stack ? g_host.darling_thread_get_stack() : NULL;
		if (!g_host.darling_thread_get_stack)
			ret = unsupported(index, "the host has none");
		else if ((uintptr_t)stack >= EMU_GUEST32_TOP)
			ret = unsupported(index, "the stack is not below 4 GiB");
		else
			ret = (long)(uintptr_t)stack;
		break;
	}
	case EC_INDEX(sem_open): {
		if (!g_host.sem_open) { ret = unsupported(index, "the host has none"); break; }
		uint32_t sa[4];
		char path[PATH_MAX];
		if (copy_stack_args(state->esp, sa, 4) != 0 || copy_guest_path(sa[0], path, sizeof(path)) != 0)
			ret = 0;
		else
			ret = (long)sem32_register(g_host.sem_open(path, (int)sa[1], (unsigned short)sa[2], sa[3]));
		break;
	}
	case EC_INDEX(sem_wait):
	case EC_INDEX(sem_trywait):
	case EC_INDEX(sem_post): {
		int (*fn)(int*) = index == EC_INDEX(sem_wait) ? g_host.sem_wait :
			index == EC_INDEX(sem_trywait) ? g_host.sem_trywait : g_host.sem_post;
		if (!fn) { ret = unsupported(index, "the host has none"); break; }
		uint32_t tok = 0;
		if (copy_stack_args(state->esp, &tok, 1) != 0) { ret = -1; break; }
		int* sem = sem32_lookup(tok);
		if (!sem) { errno = EINVAL; ret = -1; }
		else ret = fn(sem);
		break;
	}
	case EC_INDEX(sem_close): {
		if (!g_host.sem_close) { ret = unsupported(index, "the host has none"); break; }
		uint32_t tok = 0;
		ret = copy_stack_args(state->esp, &tok, 1) != 0 ? -1 : sem32_close(tok);
		break;
	}
	case EC_INDEX(sem_unlink):
	case EC_INDEX(shm_unlink): {
		int (*fn)(const char*) = index == EC_INDEX(sem_unlink) ? g_host.sem_unlink : g_host.shm_unlink;
		if (!fn) { ret = unsupported(index, "the host has none"); break; }
		uint32_t pa = 0;
		char path[PATH_MAX];
		ret = (copy_stack_args(state->esp, &pa, 1) != 0 || copy_guest_path(pa, path, sizeof(path)) != 0) ? -1 : fn(path);
		break;
	}
	case EC_INDEX(shm_open): {
		if (!g_host.shm_open) { ret = unsupported(index, "the host has none"); break; }
		uint32_t sa[3];
		char path[PATH_MAX];
		if (copy_stack_args(state->esp, sa, 3) != 0 || copy_guest_path(sa[0], path, sizeof(path)) != 0)
			ret = -1;
		else
			ret = g_host.shm_open(path, (int)sa[1], (unsigned short)sa[2]);
		break;
	}
	case EC_INDEX(malloc):
		ret = low_malloc(arg[0]);
		break;
	case EC_INDEX(free):
		low_free(arg[0]);
		ret = 0;
		break;
	case EC_INDEX(realloc):
		ret = low_realloc(arg[0], arg[1]);
		break;
	case EC_INDEX(dserver_socket_address):
		ret = socket_address(index);
		break;
	case EC_INDEX(native_fork): {
		if (!g_host.native_fork) {
			ret = unsupported(index, "the host has none");
			break;
		}
		emu_elfcalls32_fork_lock();
		emu_lowheap32_fork_lock();
		emu_elfcalls_fork_lock();
		int fork_ret = g_host.native_fork();
		bool is_child = (fork_ret == 0);
		if (is_child)
			emu_signals_after_fork_child();
		emu_elfcalls_fork_unlock(is_child);
		emu_lowheap32_fork_unlock(is_child);
		if (is_child)
			emu_elfcalls32_fork_reset_child();
		else
			emu_elfcalls32_fork_unlock_parent();
		ret = fork_ret;
		break;
	}
	case EC_INDEX(postfork_child):
		emu_elfcalls32_fork_reset_child();
		ret = CALL_VOID(postfork_child);
		break;
	case EC_INDEX(free_host_block): // a guest address is the host's
		ret = CALL(free_host_block, (void*)(uintptr_t)arg[0]);
		break;
	case EC_INDEX(memory_written):
		ret = CALL(memory_written, (const void*)(uintptr_t)arg[0], (size_t)arg[1]);
		break;
	case EC_INDEX(host_file): {
		uint32_t a[4];
		ret = !g_host.host_file || copy_stack_args(state->esp, a, 4) != 0 ? 0 :
			(long)host_file32(a[0], a[1], (int)a[2], (int)a[3]);
		break;
	}
	case EC_INDEX(host_file_close):
		ret = CALL_VOID(host_file_close, (void*)(uintptr_t)arg[0]);
		break;
	case EC_INDEX(guest_file): // the low half of what host_file32 gave as the guest's FILE
		ret = CALL(guest_file, (void*)(uintptr_t)arg[0]);
		break;
#if DARLING_EMU_COMPAT32
	case EC_INDEX(linux_signal_syscall): { // nr and the syscall's first four arguments
		uint32_t a[5] = { 0 };
		if (arg_base + sizeof(a) > EMU_GUEST32_TOP || emu_copy_from_guest(a, (const void*)(uintptr_t)arg_base, sizeof(a)) != 0) {
			ret = -EFAULT;
			break;
		}
		ret = emu_compat32_signal_syscall(a[0], a[1], a[2], a[3], a[4]);
		break;
	}
#endif
	default:
		ret = unsupported(index, NOT_YET);
		break;
	}
	state->eax = (uint32_t)ret;
	state->unwind_thread = emu_elfcalls_has_pending_terminate() ? 1 : 0;
	return ret;
}

bool emu_stub32_dispatch(struct emu_i386_state* state, long* ret)
{
	const uint32_t nr = state->eax;
	if (nr >= DARLING_EMU_ELFCALL_SYSCALL_BASE && nr - DARLING_EMU_ELFCALL_SYSCALL_BASE < DARLING_EMU_ELFCALL_COUNT) {
		*ret = emu_elfcalls32_dispatch(nr - DARLING_EMU_ELFCALL_SYSCALL_BASE, state);
		return true;
	}
	if (nr >= DARLING_EMU_DLSYM_SYSCALL_BASE && nr - DARLING_EMU_DLSYM_SYSCALL_BASE < DARLING_EMU_DLSYM_MAX_SLOTS) {
		*ret = emu_dlsym32_dispatch(nr - DARLING_EMU_DLSYM_SYSCALL_BASE, state);
		return true;
	}
	return false;
}
