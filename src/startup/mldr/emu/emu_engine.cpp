#include "emu_bridge.h"
#include "emu_guest_alloc32.h"
#include "../loader.h"
#include <dlfcn.h>
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

extern "C" {

__attribute__((weak)) long emu_linux_syscall32_dispatch(struct emu_i386_state* state);

typedef int (*emu_backend_run_thread_fn)(
	struct emu_x86_64_state* state,
	emu_syscall_cb_t syscall_cb);

// The file name of the emulator backend library (src/startup/CMakeLists.txt); FEX's is the default.
#ifndef DARLING_EMU_BACKEND_LIB
#define DARLING_EMU_BACKEND_LIB "libdarling-fexcore.so"
#endif

// Builds without the x86_64 guest do not link its syscall translation; entering the 64-bit engine is then fatal.
#if DARLING_EMU_GUEST_X86_64
#define emu_engine_syscall_dispatch emu_linux_syscall_dispatch
#else
static long emu_engine_syscall_dispatch(struct emu_x86_64_state*)
{
	fprintf(stderr, "[mldr/emu] fatal: the 64-bit engine was entered but the x86_64 guest is not built\n");
	abort();
}
#endif

#define EMU_BACKEND_MAX_CANDIDATES 5
#define EMU_BACKEND_PATH_MAX 4096

static emu_backend_run_thread_fn g_run_thread_fn = nullptr;
static emu_backend_run_thread_fn g_run_callback_fn = nullptr;
static void* g_backend_handle = nullptr;
static pthread_once_t g_backend_init_once = PTHREAD_ONCE_INIT;
static uint8_t* g_initial_gs_zero_page = nullptr;

static void add_candidate(const char* path, char* buf, size_t buf_size, size_t* used,
	size_t* count, size_t max_paths, const char** out)
{
	if (*count >= max_paths) {
		return;
	}
	size_t len = strlen(path);
	if (*used + len + 1 > buf_size) {
		return;
	}
	char* dst = buf + *used;
	memcpy(dst, path, len + 1);
	out[*count] = dst;
	*used += len + 1;
	(*count)++;
}

// Fills `out` with the paths to try, in order, writing their text into `buf`; the
// entries alias `buf` and are only valid until the next call. An explicit
// DARLING_EMU_BACKEND overrides discovery entirely: falling back to an installed
// copy would hide a broken override.
extern "C" size_t emu_backend_candidate_paths(char* buf, size_t buf_size, size_t max_paths,
	const char** out, const char* self_exe)
{
	if (!buf || !out || max_paths == 0) {
		return 0;
	}
	size_t used = 0;
	size_t count = 0;

	const char* override_path = getenv("DARLING_EMU_BACKEND");
	if (override_path && override_path[0]) {
		add_candidate(override_path, buf, buf_size, &used, &count, max_paths, out);
		return count;
	}

	if (self_exe && self_exe[0]) {
		char dir[EMU_BACKEND_PATH_MAX];
		size_t len = strlen(self_exe);
		if (len < sizeof(dir)) {
			memcpy(dir, self_exe, len + 1);
			char* slash = strrchr(dir, '/');
			if (slash) {
				*slash = '\0';
			} else {
				memcpy(dir, ".", 2);
			}

			// mldr is installed both as <prefix>/libexec/darling/bin/mldr and as
			// <prefix>/libexec/darling/usr/libexec/darling/mldr, so the backend sits one and
			// three levels up from those directories respectively.
			char candidate[EMU_BACKEND_PATH_MAX];
			int written = snprintf(candidate, sizeof(candidate), "%s/../lib/" DARLING_EMU_BACKEND_LIB, dir);
			if (written >= 0 && static_cast<size_t>(written) < sizeof(candidate)) {
				add_candidate(candidate, buf, buf_size, &used, &count, max_paths, out);
			}
			written = snprintf(candidate, sizeof(candidate),
				"%s/../../../lib/" DARLING_EMU_BACKEND_LIB, dir);
			if (written >= 0 && static_cast<size_t>(written) < sizeof(candidate)) {
				add_candidate(candidate, buf, buf_size, &used, &count, max_paths, out);
			}
		}
	}

	add_candidate(INSTALL_PREFIX "/libexec/darling/lib/" DARLING_EMU_BACKEND_LIB,
		buf, buf_size, &used, &count, max_paths, out);
	// Last resort: the dynamic loader's own search path, for a distribution that installs
	// the backend outside Darling's prefix. The name is the backend's own, not the emulator's:
	// a stock emulator library (FEX's libFEXCore.so) lacks darling_emu_run_thread and could never be used.
	add_candidate(DARLING_EMU_BACKEND_LIB, buf, buf_size, &used, &count, max_paths, out);
	return count;
}

// Writes the fatal message printed when no candidate could be used. It has to say what
// to install or set: the backend is not part of the emulator it wraps and not part of a default
// Darling build.
extern "C" size_t emu_backend_not_found_message(char* buf, size_t buf_size, const char* override_path)
{
	if (!buf || buf_size == 0) {
		return 0;
	}
	int written;
	if (override_path && override_path[0]) {
		written = snprintf(buf, buf_size,
			"[mldr/emu] fatal: DARLING_EMU_BACKEND=%s cannot be used; cannot execute a Mach-O binary "
			"of an emulated architecture. Fix the path or unset DARLING_EMU_BACKEND to search the installed locations.\n",
			override_path);
	} else {
		written = snprintf(buf, buf_size,
			"[mldr/emu] fatal: no usable " DARLING_EMU_BACKEND_LIB "; cannot execute a Mach-O binary "
			"of an emulated architecture. Lines above tagged \"found but unusable\" name a backend that "
			"exists but could not be used (a missing dependency such as libfmt, or a backend that "
			"predates the fork or signal hooks).\n"
			"[mldr/emu] Install a Darling package that ships the emulator backend, build Darling with "
			"it (for FEX: -DWITH_FEXCORE=ON, see src/startup/mldr/CMakeLists.txt), or set "
			"DARLING_EMU_BACKEND to the backend's path.\n"
			"[mldr/emu] A stock emulator library (such as FEX's libFEXCore.so) is not enough: mldr needs "
			"the darling_emu_run_thread entry point that only the backend exports.\n");
	}
	if (written < 0) {
		buf[0] = '\0';
		return 0;
	}
	return static_cast<size_t>(written) < buf_size ? static_cast<size_t>(written) : buf_size - 1;
}

enum candidate_state {
	CANDIDATE_UNUSED,
	CANDIDATE_LOAD_FAILED,
	CANDIDATE_SYMBOL_MISSING,
};

struct candidate_result {
	enum candidate_state state;
	char reason[256];
};

static void init_backend_runtime(void)
{
	char self_exe[EMU_BACKEND_PATH_MAX] = "";
	ssize_t self_len = readlink("/proc/self/exe", self_exe, sizeof(self_exe) - 1);
	if (self_len > 0) {
		self_exe[self_len] = '\0';
	}

	char buf[EMU_BACKEND_MAX_CANDIDATES * EMU_BACKEND_PATH_MAX];
	const char* paths[EMU_BACKEND_MAX_CANDIDATES];
	size_t count = emu_backend_candidate_paths(buf, sizeof(buf), EMU_BACKEND_MAX_CANDIDATES, paths,
		self_len > 0 ? self_exe : nullptr);

	// A missing candidate is routine: only one of the discovery paths matches an
	// install layout. Diagnostics are held back and printed only when the search
	// fails or when a library that exists cannot be used.
	struct candidate_result results[EMU_BACKEND_MAX_CANDIDATES] = {};
	size_t first_broken = 0;

	for (size_t i = 0; i < count; i++) {
		void* handle = dlopen(paths[i], RTLD_NOW | RTLD_LOCAL);
		if (!handle) {
			results[i].state = CANDIDATE_LOAD_FAILED;
			snprintf(results[i].reason, sizeof(results[i].reason), "%s", dlerror());
			continue;
		}
		void* sym = dlsym(handle, "darling_emu_run_thread");
		void* callback_sym = dlsym(handle, "darling_emu_run_callback");
		void* lock_sym = dlsym(handle, "darling_emu_lock_before_fork");
		void* unlock_sym = dlsym(handle, "darling_emu_unlock_after_fork");
		void* preempt_sym = dlsym(handle, "darling_emu_signal_preempt");
		void* deliver_sym = dlsym(handle, "darling_emu_signal_deliver");
		void* return_sym = dlsym(handle, "darling_emu_signal_return");
		void* inv_sym = dlsym(handle, "darling_emu_invalidate_code_range");
		void* low_mem_sym = dlsym(handle, "darling_emu_set_low_mem_hooks");
		if (!sym || !callback_sym || !lock_sym || !unlock_sym || !preempt_sym || !deliver_sym || !return_sym || !inv_sym || !low_mem_sym) {
			results[i].state = CANDIDATE_SYMBOL_MISSING;
			snprintf(results[i].reason, sizeof(results[i].reason), "%s", dlerror());
			dlclose(handle);
			continue;
		}
		if (!emu_backend_abi_matches(reinterpret_cast<emu_abi_version_fn_t>(dlsym(handle, "darling_emu_abi_version")))) {
			fprintf(stderr, "[mldr/emu] fatal: %s: backend and mldr are from different builds (mldr needs bridge ABI %u)\n",
				paths[i], EMU_BACKEND_ABI_VERSION);
			abort();
		}
		g_backend_handle = handle;
		g_run_thread_fn = reinterpret_cast<emu_backend_run_thread_fn>(sym);
		g_run_callback_fn = reinterpret_cast<emu_backend_run_thread_fn>(callback_sym);
		emu_elfcalls_set_fork_hooks(
			reinterpret_cast<emu_fork_lock_fn_t>(lock_sym),
			reinterpret_cast<emu_fork_unlock_fn_t>(unlock_sym));
		emu_signals_set_hooks(
			reinterpret_cast<emu_signal_preempt_fn_t>(preempt_sym),
			reinterpret_cast<emu_signal_deliver_fn_t>(deliver_sym),
			reinterpret_cast<emu_signal_return_fn_t>(return_sym));
		emu_signals_set_invalidate_hook(reinterpret_cast<emu_invalidate_code_fn_t>(inv_sym));
		reinterpret_cast<void (*)(emu_low_mmap_fn_t, emu_low_munmap_fn_t)>(low_mem_sym)(
			emu_guest32_host_mmap, emu_guest32_host_munmap);
		break;
	}

	if (!g_run_thread_fn) {
		for (size_t i = 0; i < count; i++) {
			if (results[i].state == CANDIDATE_LOAD_FAILED) {
				// A candidate that exists but does not load (say, a missing libfmt) is not
				// routine, unlike an absent one, so it gets a distinct tag.
				bool exists = strchr(paths[i], '/') && access(paths[i], F_OK) == 0;
				fprintf(stderr, exists ? "[mldr/emu] found but unusable %s: %s\n"
						       : "[mldr/emu] cannot load %s: %s\n",
					paths[i], results[i].reason);
			} else if (results[i].state == CANDIDATE_SYMBOL_MISSING) {
				fprintf(stderr, "[mldr/emu] found but unusable %s: %s\n", paths[i], results[i].reason);
			}
		}
		char message[EMU_BACKEND_PATH_MAX + 1024];
		if (emu_backend_not_found_message(message, sizeof(message), getenv("DARLING_EMU_BACKEND")) > 0) {
			fputs(message, stderr);
		}
		exit(1);
	}

	while (first_broken < count && results[first_broken].state != CANDIDATE_SYMBOL_MISSING) {
		first_broken++;
	}
	if (first_broken < count) {
		fprintf(stderr, "[mldr/emu] skipped %s: %s\n", paths[first_broken],
			results[first_broken].reason);
	}

	size_t page_sz = static_cast<size_t>(sysconf(_SC_PAGESIZE));
	void* zero_page = mmap(nullptr, page_sz, PROT_READ | PROT_WRITE,
		MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (zero_page == MAP_FAILED) {
		fprintf(stderr, "[mldr/emu] fatal: failed to mmap initial gs zero page: %s\n", strerror(errno));
		exit(1);
	}
	g_initial_gs_zero_page = static_cast<uint8_t*>(zero_page);
}

static emu_backend_run_thread_fn ensure_backend_loaded(void)
{
	pthread_once(&g_backend_init_once, init_backend_runtime);
	return g_run_thread_fn;
}

int emu_run_thread32(struct emu_i386_state* state, emu_syscall32_cb_t syscall_cb)
{
	if (!ensure_backend_loaded()) {
		return -1;
	}
	// Optional in the backend: one built before i386 support still serves x86_64 guests.
	typedef int (*run_thread32_fn)(struct emu_i386_state*, emu_syscall32_cb_t);
	run_thread32_fn run_fn = reinterpret_cast<run_thread32_fn>(dlsym(g_backend_handle, "darling_emu_run_thread32"));
	if (!run_fn) {
		fprintf(stderr, "[mldr/emu] the backend has no darling_emu_run_thread32: it cannot run an i386 guest\n");
		return -1;
	}
	return run_fn(state, syscall_cb);
}

int emu_run_callback32(uint32_t guest_fn, const uint32_t* args, size_t nargs,
	uint32_t* ret_eax, emu_syscall32_cb_t syscall_cb)
{
	if (!ensure_backend_loaded()) {
		return -1;
	}
	typedef int (*run_callback32_fn)(uint32_t, const uint32_t*, size_t, uint32_t*, emu_syscall32_cb_t);
	run_callback32_fn run_fn = reinterpret_cast<run_callback32_fn>(
		dlsym(g_backend_handle, "darling_emu_run_callback32"));
	if (!run_fn) {
		fprintf(stderr, "[mldr/emu] the backend has no darling_emu_run_callback32: it cannot run an i386 callback\n");
		return -1;
	}
	return run_fn(guest_fn, args, nargs, ret_eax, syscall_cb);
}

__attribute__((weak)) uint32_t emu_invoke_guest_callback32(uint32_t guest_fn, const uint32_t* args, size_t nargs)
{
	if (!emu_linux_syscall32_dispatch) {
		fprintf(stderr, "[mldr/emu] fatal: no i386 syscall dispatcher linked for guest callback\n");
		abort();
	}
	uint32_t ret = 0;
	if (emu_run_callback32(guest_fn, args, nargs, &ret, emu_linux_syscall32_dispatch) != 0) {
		fprintf(stderr, "[mldr/emu] fatal: cannot run a 32-bit guest callback\n");
		abort();
	}
	return ret;
}

uint64_t emu_invoke_guest_callback_args(uintptr_t guest_fn, const uint64_t args[6])
{
	ensure_backend_loaded();

	struct emu_x86_64_state state;
	memset(&state, 0, sizeof(state));
	state.rip = static_cast<uint64_t>(guest_fn);
	state.rdi = args[0];
	state.rsi = args[1];
	state.rdx = args[2];
	state.rcx = args[3];
	state.r8 = args[4];
	state.r9 = args[5];
	state.gs_base = emu_get_current_thread_gs_base();

	if (g_run_callback_fn(&state, emu_engine_syscall_dispatch) != 0) {
		fprintf(stderr, "[mldr/emu] fatal: cannot run a guest callback\n");
		abort();
	}
	emu_set_current_thread_gs_base(state.gs_base);
	return state.rax;
}

uint64_t emu_invoke_guest_callback(uintptr_t guest_fn, uint64_t arg0, uint64_t arg1)
{
	const uint64_t args[6] = {arg0, arg1, 0, 0, 0, 0};
	return emu_invoke_guest_callback_args(guest_fn, args);
}

void emu_start_main_thread(struct load_results* lr)
{
	emu_backend_run_thread_fn run_fn = ensure_backend_loaded();

	uint64_t gs_base = reinterpret_cast<uint64_t>(g_initial_gs_zero_page);
	emu_set_current_thread_gs_base(gs_base);

	struct emu_x86_64_state state;
	memset(&state, 0, sizeof(state));
	state.rip = static_cast<uint64_t>(lr->entry_point);
	state.rsp = static_cast<uint64_t>(lr->stack_top);
	state.rflags = 0x202;
	state.gs_base = gs_base;

	int rc = run_fn(&state, emu_engine_syscall_dispatch);
	emu_elfcalls_flush_deferred_terminate();
	_exit(rc);
}

void emu_start_darling_thread(
	void* pth,
	int port,
	uintptr_t real_entry,
	uintptr_t arg1,
	uintptr_t arg2,
	uintptr_t arg3,
	uintptr_t entry_point,
	uintptr_t stack_ptr,
	uintptr_t gs_base)
{
	emu_backend_run_thread_fn run_fn = ensure_backend_loaded();

	uintptr_t rsp = (stack_ptr & ~uintptr_t(15)) - sizeof(uint64_t);
	*reinterpret_cast<uint64_t*>(rsp) = 0;

	emu_set_current_thread_gs_base(static_cast<uint64_t>(gs_base));

	struct emu_x86_64_state state;
	memset(&state, 0, sizeof(state));
	state.rdi = reinterpret_cast<uint64_t>(pth);
	state.rsi = static_cast<uint64_t>(static_cast<uint32_t>(port));
	state.rdx = static_cast<uint64_t>(real_entry);
	state.rcx = static_cast<uint64_t>(arg1);
	state.r8  = static_cast<uint64_t>(arg2);
	state.r9  = static_cast<uint64_t>(arg3);
	state.rip = static_cast<uint64_t>(entry_point);
	state.rsp = static_cast<uint64_t>(rsp);
	state.rflags = 0x202;
	state.gs_base = static_cast<uint64_t>(gs_base);

	int rc = run_fn(&state, emu_engine_syscall_dispatch);
	emu_elfcalls_flush_deferred_terminate();
	_exit(rc);
}

} // extern "C"
