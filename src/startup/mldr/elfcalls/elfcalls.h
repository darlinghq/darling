#ifndef _ELFCALLS_H_
#define _ELFCALLS_H_

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#define DARLING_ELFCALLS_HAS_ARM64_GUEST_HWCAP 1

struct darling_thread_create_callbacks {
	unsigned int (*thread_self_trap)(void);
	void (*thread_set_tsd_base)(void*, int);
	void (*rpc_guard)(int);
	void (*rpc_unguard)(int);
};

typedef const struct darling_thread_create_callbacks* darling_thread_create_callbacks_t;

// What a host FILE that stands for a guest's asks the guest to do with its FILE (host_file)
enum elf_file_operation {
	ELF_FILE_READ,          // up to size bytes into data: the count, 0 at the end, -1 on an error
	ELF_FILE_WRITE,         // size bytes from data: the count, a smaller one on an error
	ELF_FILE_WRITE_THROUGH, // the same, and nothing of it stays in the FILE's buffer
	ELF_FILE_SEEK_SET,      // to the int64_t offset at data, which becomes the new position: 0, or -1 on an error
	ELF_FILE_SEEK_CUR,
	ELF_FILE_SEEK_END,
};

typedef int (*elf_file_transfer_t)(void* file, int operation, void* data, int size);

struct elf_calls
{
	// ELF dynamic loader access
	void* (*dlopen)(const char* name);
	int (*dlclose)(void* lib);
	void* (*dlsym)(void* lib, const char* name);
	char* (*dlerror)(void);

	// pthread wrapping
	void* (*darling_thread_create)(unsigned long stack_size, unsigned long pthobj_size,
                void* entry_point, uintptr_t arg3,
                uintptr_t arg4, uintptr_t arg5, uintptr_t arg6,
                darling_thread_create_callbacks_t callbacks, void* dthread);
	int (*darling_thread_terminate)(void* stackaddr,
				unsigned long freesize, unsigned long pthobj_size);

	// this returns the address of the main thread's stack
	void* (*darling_thread_get_stack)(void);

	// The same as above, except they abort() in case of failure
	void* (*dlopen_fatal)(const char* name);
	int (*dlclose_fatal)(void* lib);
	void* (*dlsym_fatal)(void* lib, const char* name);

	// POSIX semaphore APIs
	int (*get_errno)(void);
	int* (*sem_open)(const char* name, int oflag, unsigned short mode, unsigned int value);
	int (*sem_wait)(int* sem);
	int (*sem_trywait)(int* sem);
	int (*sem_post)(int* sem);
	int (*sem_close)(int* sem);
	int (*sem_unlink)(const char* name);

	// POSIX SHM APIs
	int (*shm_open)(const char* name, int oflag, unsigned short mode);
	int (*shm_unlink)(const char* name);

	void (*exit)(int ec);

	// Memory allocation
	void* (*malloc)(size_t size);
	void (*free)(void *ptr);
	void* (*realloc)(void *ptr, size_t size);

	// POSIX sysconf
	long (*sysconf)(int name);

	// darlingserver RPC info
	const void* (*dserver_socket_address)(void);
	int (*dserver_per_thread_socket)(void);
	void (*dserver_per_thread_socket_refresh)(void);
	void (*dserver_close_socket)(int socket);

	// darlingserver process lifetime pipe info
	int (*dserver_get_process_lifetime_pipe)(void);
	int (*dserver_process_lifetime_pipe_refresh)(void);
	void (*dserver_close_process_lifetime_pipe)(int fd);

	// fork() through the host libc; returns the child's PID, 0 in the child,
	// or a negative Linux errno
	int (*native_fork)(void);

	// The Darwin RLIMIT_NOFILE soft and hard limits passed on by the Darling
	// process that exec'd this one. Returns 0 and fills limits, or -1 if
	// there are none (the Linux limit applies).
	int (*inherited_nofile_limit)(unsigned int limits[2]);

	// First thing in a fork's child that does not go through the host libc:
	// reinitialize mldr's locks before the child closes the parent's descriptors
	// through the socket bitmap.
	void (*postfork_child)(void);

	// Frees `ptr` and returns 1 when it is a block of the host heap that the
	// host libraries a 32-bit guest calls allocate from (below 4 GiB, see
	// emu/emu_lowheap32.h); returns 0 and leaves `ptr` alone otherwise. For a
	// Darwin free() given a pointer that no malloc zone owns: a block a host
	// library allocated for its caller to release, such as jpeg_mem_dest's
	// buffer. NULL when this mldr runs no such guest.
	int (*free_host_block)(void* ptr);

	// For a 32-bit x86 guest whose code runs in the processor's compatibility
	// mode inside this 64-bit mldr (emu/emu_compat32.h): makes the guest's
	// Linux syscall `nr` (its i386 number) that changes how signals are
	// handled, rt_sigaction, rt_sigprocmask or sigaltstack, with that syscall's
	// arguments. mldr keeps the guest's handlers and alternate signal stack, so
	// these must not reach the kernel. Returns what the syscall would: a
	// negative errno on failure. NULL when the guest's syscalls go to the
	// kernel as they are.
	long (*linux_signal_syscall)(int nr, long a1, long a2, long a3, long a4);

	// Whether the pages that hold [address, address + length) of this process's memory were written since the last call
	// that covered them: 1 if they were (and on the first call for a range), 0 if not, -1 if it cannot be told (a kernel
	// without asynchronous userfaultfd write protection, Linux 6.7), when the caller has to look at the memory itself.
	// The record is one per range a caller asks about: a range that shares pages with another (two buffers next to each
	// other) still sees every write into it, whoever looked since. Callers that ask about the very same range share its
	// record. For private memory of this process: writes made through another mapping of the same memory are not seen.
	int (*memory_written)(const void* address, size_t length);

	// A host FILE for a host library function that takes one, standing for the guest's FILE `file`, whose operations
	// `transfer` carries out. NULL if there is no memory for it. host_file_close closes it after the call, without closing
	// the guest's. With `kept` the function keeps the FILE: it stays, and the same one is returned the next time for
	// `file`. With a `descriptor` other than -1 the function wants the descriptor itself (to map the file): the host
	// FILE is then one on a duplicate of it, and NULL if that cannot be had.
	void* (*host_file)(void* file, elf_file_transfer_t transfer, int kept, int descriptor);
	void (*host_file_close)(void* host_file);

	// The guest's FILE if `pointer` is a host FILE made for keeping, otherwise `pointer`
	void* (*guest_file)(void* pointer);
};

// Only the emulated ARM64 loader publishes this extension and its full size.
struct arm64_elf_calls {
	struct elf_calls common;
	// Linux guest HWCAP (word 0) and HWCAP2 (word 1).
	uint64_t (*guest_hwcap)(unsigned int word);
};

#if defined(__APPLE__) && defined(__arm64__)
#ifdef __cplusplus
extern "C"
#endif
size_t elfcalls_get_size(void);

// Whether host functions are reached through the emulated loader's bridge (an x86_64 host), which reads the arguments
// on the stack the Apple way: packed to their size. Otherwise the arm64 host's own functions are called, which read
// each from an 8-byte slot (AAPCS64). Only known at run time: the Mach-O packages are built once for all hosts.
// A macro, because some files include this header inside a function.
#define elfcalls_bridged() (elfcalls_get_size() >= sizeof(struct arm64_elf_calls))
#endif

/* Table entries and dlsym results are raw host addresses, but arm64e
 * callers authenticate function pointers before calling. ELFCALL signs
 * a table member for a call, ELFCALLS_SIGN signs a dlsym result before
 * it is stored in a typed pointer, ELFCALLS_STRIP hands an arm64e
 * callback to host code. All three are the identity on arm64 and ELF.
 * They assume discriminator 0 (Apple's default arm64e C ABI), so
 * -fptrauth-function-pointer-type-discrimination would break them. */
#if defined(__has_feature)
# if __has_feature(ptrauth_calls)
#  define ELFCALL(tbl, member) ((__typeof__((tbl)->member)) \
	__builtin_ptrauth_sign_unauthenticated( \
		*(void* const*)&(tbl)->member, 0, 0))
#  define ELFCALLS_SIGN(raw) \
	__builtin_ptrauth_sign_unauthenticated((void*)(raw), 0, 0)
#  define ELFCALLS_STRIP(fn) \
	((__typeof__(&*(fn)))__builtin_ptrauth_strip((void*)(fn), 0))
# endif
#endif
#ifndef ELFCALL
# define ELFCALL(tbl, member) ((tbl)->member)
# define ELFCALLS_SIGN(raw)   ((void*)(raw))
# define ELFCALLS_STRIP(fn)   (fn)
#endif

#endif
