#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "fex/fex_bridge.h"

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

	if (failures) {
		printf("%d check(s) failed\n", failures);
		return 1;
	}
	printf("all checks passed\n");
	return 0;
}
