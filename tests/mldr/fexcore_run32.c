#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include "fex/fex_bridge.h"
#include "fex/fex_guest_alloc32.h"
#include "fex/fex_syscall32.h"

// mldr's engine entry for an i386 guest: it finds darling_fexcore_run_thread32 in the shim, hands it the state
// and the syscall callback, and fails loudly when the shim has none. The engine loads a shim once per process, so
// each case runs in a child. FEXCORE_FAKE_SHIM_DIR holds fake_shim32.so (with the entry) and fake_shim.so (without).

static int failures = 0;

static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

static struct fex_i386_state* g_seen;
static uint32_t g_expect_sp;
static int g_stack_ok;

static int on_flush_terminate(void* stackaddr, unsigned long freesize, unsigned long pthobj_size)
{
	int ok = g_stack_ok && stackaddr == (void*)0xdead0000 && freesize == 0x4000 &&
		pthobj_size == 3248 && !fex_elfcalls_has_pending_terminate();
	_exit(ok ? 0 : 5);
}

long fex_linux_syscall32_dispatch(struct fex_i386_state* state)
{
	const uint32_t* sp = (const uint32_t*)(uintptr_t)state->esp;
	g_stack_ok = state->eip == 0x401234u && state->eflags == 0x202u &&
		state->esp == g_expect_sp && (state->esp & 15u) == 12u &&
		sp[0] == 0 && sp[1] == 0x11110000u && sp[2] == 0x22u &&
		sp[3] == 0x33330000u && sp[4] == 0x44u && sp[5] == 0x55u && sp[6] == 0x66u;
	fex_elfcalls_defer_terminate_fn(on_flush_terminate, (void*)0xdead0000, 0x4000, 3248);
	return 0;
}

static long syscall_cb(struct fex_i386_state* state)
{
	g_seen = state;
	return 100 + state->ebx;
}

// Runs the engine entry in a child with the shim `name`; fills in its exit code and what it wrote to stderr.
static void run_case(const char* name, int* code, char* err, size_t err_size)
{
	char path[4096];
	const char* dir = getenv("FEXCORE_FAKE_SHIM_DIR");
	snprintf(path, sizeof(path), "%s/%s", dir ? dir : ".", name);
	int pipefd[2];
	if (pipe(pipefd) != 0)
		exit(2);
	fflush(stdout);
	pid_t pid = fork();
	if (pid == 0) {
		dup2(pipefd[1], 2);
		setenv("DARLING_FEXCORE_LIB", path, 1);
		struct fex_i386_state state;
		memset(&state, 0, sizeof(state));
		state.ebx = 7;
		int rc = fex_run_thread32(&state, syscall_cb);
		int thread_seen = (g_seen == &state);
		uint32_t cb_args[2] = { 9, 11 };
		uint32_t cb_ret = 0;
		int cb_rc = fex_run_callback32(0x1234, cb_args, 2, &cb_ret, syscall_cb);
		if (rc < 0 && cb_rc < 0)
			_exit(3);
		_exit(rc == 111 && thread_seen && cb_rc == 0 && cb_ret == 111 ? 0 : 4);
	}
	close(pipefd[1]);
	size_t len = 0;
	ssize_t n;
	while (len < err_size - 1 && (n = read(pipefd[0], err + len, err_size - 1 - len)) > 0)
		len += (size_t)n;
	err[len] = '\0';
	close(pipefd[0]);
	int status = 0;
	waitpid(pid, &status, 0);
	*code = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

int main(void)
{
	if (!getenv("FEXCORE_FAKE_SHIM_DIR")) {
		printf("FAIL: FEXCORE_FAKE_SHIM_DIR is not set\n");
		return 1;
	}
	char err[2048];
	int code;

	run_case("fake_shim32.so", &code, err, sizeof(err));
	check(code == 0, "the i386 entry of the shim runs with the state and the callback it was given");
	check(strstr(err, "darling_fexcore_run_thread32") == NULL, "a shim with the entry produces no diagnostic");

	run_case("fake_shim.so", &code, err, sizeof(err));
	check(code == 3, "a shim without the i386 entries makes fex_run_thread32 and fex_run_callback32 return -1");
	check(strstr(err, "no darling_fexcore_run_thread32") != NULL &&
		strstr(err, "no darling_fexcore_run_callback32") != NULL && strstr(err, "i386") != NULL,
		"and both missing i386 entries are reported on stderr");

	char shim32[4096];
	snprintf(shim32, sizeof(shim32), "%s/fake_shim32.so", getenv("FEXCORE_FAKE_SHIM_DIR"));
	pid_t pid = fork();
	if (pid == 0) {
		setenv("DARLING_FEXCORE_LIB", shim32, 1);
		void* pg = fex_guest32_host_mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
		if (pg == MAP_FAILED)
			_exit(2);
		uintptr_t stack_ptr = (uintptr_t)pg + 4096 - 4;
		g_expect_sp = (uint32_t)(((stack_ptr & ~(uintptr_t)15) - 36));
		fex_start_darling_thread32((void*)0x11110000, 0x22, 0x33330000, 0x44, 0x55, 0x66, 0x401234, stack_ptr);
	}
	int status = 0;
	waitpid(pid, &status, 0);
	check(WIFEXITED(status) && WEXITSTATUS(status) == 0,
		"fex_start_darling_thread32 builds (stack_ptr & ~15) - 36 cdecl frame and flushes deferred terminate");

	pid = fork();
	if (pid == 0) {
		freopen("/dev/null", "w", stderr);
		fex_start_darling_thread32(NULL, 0, 0, 0, 0, 0, 0x401234, 0x100000000ULL);
	}
	waitpid(pid, &status, 0);
	check(WIFEXITED(status) && WEXITSTATUS(status) == 1,
		"fex_start_darling_thread32 rejects stack_ptr >= 4 GiB");

	if (failures) {
		printf("%d check(s) failed\n", failures);
		return 1;
	}
	printf("all checks passed\n");
	return 0;
}
