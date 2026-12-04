// Copyright (C) 2026 Lubos Dolezel
//
// os_fault_with_payload() (<os/reason_private.h>) reports a fault and returns to the caller; unlike
// abort_with_payload() it neither raises a signal nor exits. Contract: open-source XNU
// bsd/kern/kern_exit.c abort_with_payload_internal() and libkern/os/reason_private.h.
// The first 5 calls of a process return 0 and leave errno alone, whatever the namespace, payload and
// flags are; the 6th and later calls return -1 with errno EQFULL. A forked child starts with a fresh
// quota (XNU gives it a new zeroed proc).
// On macOS 26.7.3 and 10.14.4 a call made while the report of the previous call on the thread is still being
// handled fails with EBUSY instead (and still counts toward the five); that depends on timing, so within the
// quota both answers pass, while the quota itself (the 6th call is EQFULL) must hold everywhere.
//   clang -o /tmp/os-fault-with-payload tests/src/os-fault-with-payload.c   (run inside Darling)
// Exits non-zero on failure.
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

#if __has_include(<os/reason_private.h>)
#include <os/reason_private.h>
#else
int os_fault_with_payload(uint32_t reason_namespace, uint64_t reason_code,
		void *payload, uint32_t payload_size, const char *reason_string,
		uint64_t reason_flags);
#endif

#define QUOTA 5
#define SENTINEL_ERRNO 4242

static int failures;

#define CHECK(cond, ...) do { if (!(cond)) { failures++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)

// Calls os_fault_with_payload() and checks the result: 0 with errno untouched, or -1 with `want_errno`.
static void fault(const char *what, int want_errno, uint32_t ns, void *payload, uint32_t size, uint64_t flags)
{
	errno = SENTINEL_ERRNO;
	int ret = os_fault_with_payload(ns, 0, payload, size, "x", flags);
	if (want_errno == 0)
		CHECK((ret == 0 && errno == SENTINEL_ERRNO) || (ret == -1 && errno == EBUSY), "%s: ret=%d errno=%d, want 0 and errno unchanged (or EBUSY)", what, ret, errno);
	else
		CHECK(ret == -1 && errno == want_errno, "%s: ret=%d errno=%d, want -1 and errno %d", what, ret, errno, want_errno);
}

static void use_quota(const char *what)
{
	char buf[] = "abcd";
	char label[64];
	snprintf(label, sizeof(label), "%s: call 1 (NULL payload)", what);
	fault(label, 0, 31, NULL, 0, 0);
	snprintf(label, sizeof(label), "%s: call 2 (payload)", what);
	fault(label, 0, 31, buf, sizeof(buf), 0);
	snprintf(label, sizeof(label), "%s: call 3 (payload, size 0)", what);
	fault(label, 0, 31, buf, 0, 0);
	snprintf(label, sizeof(label), "%s: call 4 (flags outside the userspace mask)", what);
	fault(label, 0, 31, NULL, 0, ~0ull);
	snprintf(label, sizeof(label), "%s: call 5 (namespace 0xffffffff)", what);
	fault(label, 0, 0xffffffffu, NULL, 0, 0);
}

static int child_quota(void)
{
	use_quota("child");
	fault("child: call 6", EQFULL, 31, NULL, 0, 0);
	fault("child: call 7", EQFULL, 31, NULL, 0, 0);

	// A forked child of a process whose quota is spent has its own quota.
	pid_t pid = fork();
	if (pid == 0) {
		int ret = os_fault_with_payload(31, 0, NULL, 0, "x", 0);
		_exit(ret == 0 || (ret == -1 && errno == EBUSY) ? 0 : 1);
	}
	int status = 0;
	CHECK(pid > 0 && waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0,
			"grandchild: first call did not return 0 (status %#x)", status);

	fault("child: call 8, after the fork", EQFULL, 31, NULL, 0, 0);
	return failures ? 1 : 0;
}

// Runs fn in a forked process so that its quota starts at zero and the parent's is not used up.
static void run_in_child(const char *what, int (*fn)(void))
{
	fflush(stdout);
	pid_t pid = fork();
	if (pid == 0) {
		int rc = fn();
		fflush(stdout);
		_exit(rc);
	}
	int status = 0;
	CHECK(pid > 0 && waitpid(pid, &status, 0) == pid, "%s: waitpid failed", what);
	CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0, "%s: child status %#x (a signal means the process did not survive)", what, status);
}

static int child_quota_again(void)
{
	use_quota("second child");
	return failures ? 1 : 0;
}

int main(void)
{
	setvbuf(stdout, NULL, _IOLBF, 0);
	alarm(60);

	run_in_child("child", child_quota);
	run_in_child("second child", child_quota_again);

	// The children's calls do not count against this process.
	use_quota("parent");
	fault("parent: call 6", EQFULL, 31, NULL, 0, 0);

	printf(failures ? "FAILED\n" : "PASS\n");
	return failures ? 1 : 0;
}
