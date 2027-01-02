#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <sys/mman.h>
#include <semaphore.h>
#include <locale.h>
#include <unistd.h>
#include "elfcalls.h"
#include "threads.h"
#include "native_fork.h"
#include "dlopen_host.h"
#include "../loader.h"
#include <sys/un.h>
#include <sys/socket.h>
#include <fcntl.h>
#include <limits.h>

#include <darlingserver/rpc.h>

static void* dlopen_simple(const char* name)
{
	return dlopen_host(name);
}

static void* dlopen_fatal(const char* name)
{
	void* rv = dlopen_simple(name);
	if (!rv)
	{
		fprintf(stderr, "Cannot load %s (ELF): %s\n", name, dlerror());
		abort();
	}
	return rv;
}

static void* dlsym_fatal(void* handle, const char* sym)
{
	void* addr = dlsym(handle, sym);
	if (!addr)
	{
		fprintf(stderr, "Failed to lookup symbol %s (ELF): %s\n", sym, dlerror());
		abort();
	}
	return addr;
}

static int dlclose_fatal(void* handle)
{
	if (dlclose(handle) != 0)
	{
		fprintf(stderr, "Cannot dlclose library (ELF): %s\n", dlerror());
		abort();
	}
	return 0;
}

static int get_errno(void)
{
	return errno;
}

extern struct sockaddr_un __dserver_socket_address_data[];

static const void* __dserver_socket_address(void) {
	return &__dserver_socket_address_data;
};

extern void __mldr_close_rpc_socket(int socket);

extern int __mldr_create_process_lifetime_pipe(int* fds);
extern void __mldr_close_process_lifetime_pipe(int fd);
extern int __mldr_inherited_nofile_limit(unsigned int limits[2]);
extern int __dserver_process_lifetime_pipe_fd;

static int __dserver_get_process_lifetime_pipe() {
	return __dserver_process_lifetime_pipe_fd;
}

static int __dserver_process_lifetime_pipe_refresh() {
	int pipe[2];

	if (__mldr_create_process_lifetime_pipe(pipe) == -1) {
		fprintf(stderr, "Failed to create process lifetime pipe: %d (%s)\n", errno, strerror(errno));
		abort();
	}

	__dserver_process_lifetime_pipe_fd = pipe[1];
	return pipe[0];
}

extern void __mldr_socket_bitmap_postfork_child(void);
#include "write_watch.h"
#include "host_file.h"

#if DARLING_EMU_GUEST32
#include "../emu/emu_lowheap32.h"

static int free_host_block(void* ptr)
{
	if (!emu_lowheap32_enabled() || !emu_lowheap32_owns(ptr))
		return 0;
	free(ptr); // mldr's free, which returns it to the low heap
	return 1;
}
#endif

// Host libraries run with the guest's environment but see the real Linux file
// system, so the guest's HOME (/Users/<name>) does not exist for them and Mesa
// (OpenGL through EGL, host Vulkan drivers such as the one under Metal) cannot
// create its shader cache under it. Unless the user chose a cache location or
// turned the cache off, point Mesa at the guest user's cache directory inside
// the prefix, as seen from the host. Mesa derives all its cache layouts
// (multi-file, single-file, database) from this directory. Only the host C
// library's environment is changed: the guest gets the original environment
// array, which setenv leaves untouched.
static void set_host_shader_cache_dir(void)
{
	static const char *const user_choices[] = {
		"MESA_SHADER_CACHE_DIR", "MESA_SHADER_CACHE_DISABLE",
		"MESA_GLSL_CACHE_DIR", "MESA_GLSL_CACHE_DISABLE", "XDG_CACHE_HOME",
	};
	for (size_t i = 0; i < sizeof(user_choices) / sizeof(user_choices[0]); i++)
		if (getenv(user_choices[i]))
			return;
	const char *prefix = getenv("DARLING_PREFIX");
	const char *home = getenv("HOME");
	if (!prefix || prefix[0] != '/' || !home || home[0] != '/')
		return;
	char dir[PATH_MAX];
	int n = snprintf(dir, sizeof(dir), "%s%s/Library/Caches/Mesa", prefix, home);
	if (n > 0 && (size_t) n < sizeof(dir))
		setenv("MESA_SHADER_CACHE_DIR", dir, 0);
}

void elfcalls_make(struct elf_calls* calls)
{
	set_host_shader_cache_dir();

	calls->dlopen = dlopen_simple;
	calls->dlclose = dlclose;
	calls->dlsym = dlsym;
	calls->dlerror = dlerror;

	calls->dlopen_fatal = dlopen_fatal;
	calls->dlsym_fatal = dlsym_fatal;
	calls->dlclose_fatal = dlclose_fatal;

	calls->darling_thread_create = __darling_thread_create;
	calls->darling_thread_terminate = __darling_thread_terminate;
	calls->darling_thread_get_stack = __darling_thread_get_stack;

	calls->get_errno = get_errno;
	// The guest has already run its own atexit handlers by the time it exits.
	// Host atexit handlers, such as those of native libraries loaded into the
	// process, must not run as well: in a forked child they can wait forever
	// for threads that only existed in the parent.
	calls->exit = _exit;

	calls->malloc = malloc;
	calls->free = free;
	calls->realloc = realloc;

	calls->sysconf = sysconf;

	*((void**)&calls->sem_open) = sem_open;
	*((void**)&calls->sem_wait) = sem_wait;
	*((void**)&calls->sem_trywait) = sem_trywait;
	*((void**)&calls->sem_post) = sem_post;
	*((void**)&calls->sem_close) = sem_close;
	*((void**)&calls->sem_unlink) = sem_unlink;

	*((void**)&calls->shm_open) = shm_open;
	*((void**)&calls->shm_unlink) = shm_unlink;

	calls->dserver_socket_address = __dserver_socket_address;
	calls->dserver_per_thread_socket = __darling_thread_rpc_socket;
	calls->dserver_per_thread_socket_refresh = __darling_thread_rpc_socket_refresh;
	calls->dserver_close_socket = __mldr_close_rpc_socket;

	calls->dserver_get_process_lifetime_pipe = __dserver_get_process_lifetime_pipe;
	calls->dserver_process_lifetime_pipe_refresh = __dserver_process_lifetime_pipe_refresh;
	calls->dserver_close_process_lifetime_pipe = __mldr_close_process_lifetime_pipe;

	calls->native_fork = __mldr_native_fork;

	calls->inherited_nofile_limit = __mldr_inherited_nofile_limit;
	calls->postfork_child = __mldr_socket_bitmap_postfork_child;
	calls->memory_written = __mldr_memory_written;
	calls->host_file = __mldr_host_file;
	calls->host_file_close = __mldr_host_file_close;
	calls->guest_file = __mldr_guest_file;
#if DARLING_EMU_GUEST32
	calls->free_host_block = free_host_block;
#endif
}
