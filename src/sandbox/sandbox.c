#include "sandbox.h"
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <darling/emulation/linux_premigration/ext/for-sandbox.h>

// Darling enforces no sandbox profile. What it keeps is the state macOS
// reports: whether a process applied a profile (held by darlingserver, so it
// is inherited by fork and kept across exec), and the extensions a process
// consumed (held by libsystem_kernel, which serves the Sandbox policy calls).
const enum sandbox_filter_type SANDBOX_CHECK_NO_REPORT = SANDBOX_FILTER_NONE;

static void sandbox_record_applied(void)
{
	/* Only the reported state depends on this. If darlingserver cannot
	 * record it, the process is reported as not sandboxed; applying the
	 * profile still succeeds, as nothing is enforced either way. */
	(void) __darling_sandbox_mark_applied();
}

/* Extensions and checks are calls of the "Sandbox" MAC policy, as on macOS:
 * libsystem_kernel serves them (see sandbox_policy.c there), keeps the
 * handles of a sandboxed process and issues the tokens, so that a token
 * issued here can be consumed by any process, whichever library it uses.
 * The argument blocks were observed on macOS 26.7.3 x86_64 (black-box: what
 * the public functions pass to __mac_syscall); each slot is pointer-sized.
 * Nothing is enforced. */
extern int __mac_syscall(const char *policy, int call, void *arg);

#define SANDBOX_POLICY "Sandbox"
#define SANDBOX_CALL_CHECK             2
#define SANDBOX_CALL_CONTAINER         4
#define SANDBOX_CALL_EXTENSION_ISSUE   5
#define SANDBOX_CALL_EXTENSION_CONSUME 6
#define SANDBOX_CALL_EXTENSION_RELEASE 7

enum sandbox_extension_type {
	SANDBOX_EXT_FILE = 0,
	SANDBOX_EXT_MACH = 1,
	SANDBOX_EXT_IOKIT = 2,
	SANDBOX_EXT_GENERIC = 3,
};

// Flag bits the library adds for a token bound to a process: the process ID
// alone (to self) or with its ID version (to another process).
#define SANDBOX_ISSUE_TARGET_PID        0x10000
#define SANDBOX_ISSUE_TARGET_PIDVERSION 0x20000
// A check made by audit token rather than by process ID
#define SANDBOX_CHECK_BY_AUDIT_TOKEN    0x40000000

typedef uintptr_t sandbox_slot_t;

struct sandbox_check_args {
	int *result;
	sandbox_slot_t pid;
	const char *operation;
	sandbox_slot_t filter_type;
	sandbox_slot_t filter_argument;
	sandbox_slot_t flags;
	sandbox_slot_t pidversion;
};

struct sandbox_container_args {
	sandbox_slot_t pid;
	sandbox_slot_t reserved;
	char *buffer;
	sandbox_slot_t size;
};

struct sandbox_issue_args {
	const char *extension_class;
	sandbox_slot_t type;
	const char *target;
	sandbox_slot_t flags;
	char *token;
	sandbox_slot_t target_pid;
	sandbox_slot_t target_pidversion;
};

struct sandbox_consume_args {
	const char *token;
	sandbox_slot_t token_size;
	int64_t *handle;
};

struct sandbox_release_args {
	int64_t handle;
};

// The longest token is the fixed fields, the class and the target
#define SANDBOX_TOKEN_FIXED_SIZE 256

static char *sandbox_extension_issue(enum sandbox_extension_type type, const char *extension_class, const char *target, uint32_t flags, const audit_token_t *process, bool self)
{
	if (extension_class == NULL || (target == NULL && type != SANDBOX_EXT_GENERIC)) {
		errno = EINVAL;
		return NULL;
	}

	size_t size = SANDBOX_TOKEN_FIXED_SIZE + strlen(extension_class) + (target != NULL ? strlen(target) : 0);
	char *token = calloc(1, size);
	if (token == NULL) {
		errno = ENOMEM;
		return NULL;
	}

	struct sandbox_issue_args args = {
		.extension_class = extension_class,
		.type = type,
		.target = target,
		.flags = flags,
		.token = token,
	};
	if (self) {
		args.flags |= SANDBOX_ISSUE_TARGET_PID;
		args.target_pid = getpid();
	} else if (process != NULL) {
		// The process ID and its version are words 5 and 7 of an audit token
		args.flags |= SANDBOX_ISSUE_TARGET_PID | SANDBOX_ISSUE_TARGET_PIDVERSION;
		args.target_pid = process->val[5];
		args.target_pidversion = process->val[7];
	}

	if (__mac_syscall(SANDBOX_POLICY, SANDBOX_CALL_EXTENSION_ISSUE, &args) != 0) {
		int error = errno;
		free(token);
		errno = error;
		return NULL;
	}
	return token;
}

char *sandbox_extension_issue_file(const char *extension_class, const char *path, uint32_t flags)
{
	return sandbox_extension_issue(SANDBOX_EXT_FILE, extension_class, path, flags, NULL, false);
}

char *sandbox_extension_issue_file_to_process(const char *extension_class, const char *path, uint32_t flags, audit_token_t target)
{
	return sandbox_extension_issue(SANDBOX_EXT_FILE, extension_class, path, flags, &target, false);
}

char *sandbox_extension_issue_file_to_self(const char *extension_class, const char *path, uint32_t flags)
{
	return sandbox_extension_issue(SANDBOX_EXT_FILE, extension_class, path, flags, NULL, true);
}

char *sandbox_extension_issue_mach(const char *extension_class, const char *name, uint32_t flags)
{
	return sandbox_extension_issue(SANDBOX_EXT_MACH, extension_class, name, flags, NULL, false);
}

char *sandbox_extension_issue_mach_to_process(const char *extension_class, const char *name, uint32_t flags, audit_token_t target)
{
	return sandbox_extension_issue(SANDBOX_EXT_MACH, extension_class, name, flags, &target, false);
}

char *sandbox_extension_issue_generic(const char *extension_class, uint32_t flags)
{
	return sandbox_extension_issue(SANDBOX_EXT_GENERIC, extension_class, NULL, flags, NULL, false);
}

char *sandbox_extension_issue_iokit_registry_entry_class(const char *extension_class, const char *registry_entry_class, uint32_t flags)
{
	return sandbox_extension_issue(SANDBOX_EXT_IOKIT, extension_class, registry_entry_class, flags, NULL, false);
}

char *sandbox_extension_issue_iokit_registry_entry_class_to_process(const char *extension_class, const char *registry_entry_class, uint32_t flags, audit_token_t target)
{
	return sandbox_extension_issue(SANDBOX_EXT_IOKIT, extension_class, registry_entry_class, flags, &target, false);
}

int64_t sandbox_extension_consume(const char *extension_token)
{
	int64_t handle = -1;

	if (extension_token == NULL) {
		errno = EINVAL;
		return -1;
	}

	// QUIRK: a process that is not sandboxed gets handle 0 for any valid
	// token (the policy call answers so). Not documented. Evidence:
	// black-box observation on macOS 27.0.1 arm64 (tier 2;
	// lol-upstream/impl/P95.md) and on macOS 26.7.3 x86_64.
	// Test: quirk_unsandboxed_consume_gives_handle_0 in
	// tests/src/sandbox_state.c.
	struct sandbox_consume_args args = {
		.token = extension_token,
		.token_size = strlen(extension_token) + 1,
		.handle = &handle,
	};
	if (__mac_syscall(SANDBOX_POLICY, SANDBOX_CALL_EXTENSION_CONSUME, &args) != 0) {
		return -1;
	}
	return handle;
}

int sandbox_extension_release(int64_t extension_handle)
{
	// QUIRK: releasing any handle succeeds in a process that is not
	// sandboxed; in a sandboxed one, handle 0 succeeds and a handle that is
	// not held fails with EINVAL. Not documented. Evidence: black-box
	// observation on macOS 27.0.1 arm64 (tier 2; lol-upstream/impl/P95.md)
	// and on macOS 26.7.3 x86_64. The policy call answers so.
	// Test: checkSandboxedExtensions in tests/src/sandbox_state.c.
	struct sandbox_release_args args = { .handle = extension_handle };
	return __mac_syscall(SANDBOX_POLICY, SANDBOX_CALL_EXTENSION_RELEASE, &args) != 0 ? -1 : 0;
}

int sandbox_container_path_for_pid(pid_t pid, char *buffer, size_t bufsize)
{
	// No process has an app container here: the call fails with ENOTSUP,
	// as macOS 26.7.3 answers for a process without one
	struct sandbox_container_args args = {
		.pid = pid,
		.buffer = buffer,
		.size = bufsize,
	};
	return __mac_syscall(SANDBOX_POLICY, SANDBOX_CALL_CONTAINER, &args) != 0 ? -1 : 0;
}

static int sandbox_check_call(pid_t pid, uint32_t pidversion, bool by_audit_token, const char *operation, enum sandbox_filter_type type, va_list ap)
{
	int result = 0;
	int saved_errno = errno;
	struct sandbox_check_args args = {
		.result = &result,
		.pid = pid,
		.operation = operation,
		.filter_type = type,
	};

	if (operation != NULL && (type) != SANDBOX_FILTER_NONE) {
		args.filter_argument = (sandbox_slot_t) va_arg(ap, void *);
	}
	if (by_audit_token) {
		args.flags = SANDBOX_CHECK_BY_AUDIT_TOKEN;
		args.pidversion = pidversion;
	}

	if (__mac_syscall(SANDBOX_POLICY, SANDBOX_CALL_CHECK, &args) != 0) {
		// QUIRK: for a pid that names no process (none, an exited one, or
		// a negative one), sandbox_check returns 1 and leaves errno alone,
		// with or without an operation. Not documented. Evidence: black-box
		// observation on macOS 27.0.1 arm64 (tier 2; lol-upstream/impl/P95.md).
		// Test: quirk_unknown_pid_reports_1 in tests/src/sandbox_state.c.
		errno = saved_errno;
		return 1;
	}

	// 1 for a sandboxed process (NULL operation) or a denied operation
	return result;
}

int sandbox_init(const char *profile, uint64_t flags, char **errorbuf)
{
	/* Darling does not enforce seatbelt profiles: this succeeds and only
	 * records that the process is sandboxed (see sandbox_check). errorbuf
	 * may be NULL, and a successful call reports no error. */
	sandbox_record_applied();
	if (errorbuf != NULL) {
		*errorbuf = NULL;
	}
	return 0;
}

const char kSBXProfileNoInternet[] = "no_internet";

const char kSBXProfileNoNetwork[] = "no_network";

const char kSBXProfileNoWrite[] = "no_write";

const char kSBXProfileNoWriteExceptTemporary[] = "no_write_except_temporary";

const char kSBXProfilePureComputation[] = "pure_computation";

// The extension classes are pointers to the names, not arrays (callers declare
// them as const char *const; observed on macOS 26.7.3, test:
// tests/sandbox-extension-classes.c).
const char *const APP_SANDBOX_IOKIT_CLIENT = "com.apple.app-sandbox.iokit-client";
const char *const APP_SANDBOX_MACH = "com.apple.app-sandbox.mach";
const char *const APP_SANDBOX_READ = "com.apple.app-sandbox.read";
const char *const APP_SANDBOX_READ_WRITE = "com.apple.app-sandbox.read-write";
const char *const IOS_SANDBOX_APPLICATION_GROUP = "com.apple.sandbox.application-group";
const char *const IOS_SANDBOX_CONTAINER = "com.apple.sandbox.container";

// Assuming these are 64-bit only because at least one has a value
// that can't be stored in a 32-bit integer.
#ifdef __LP64__

const uint64_t SANDBOX_EXTENSION_CANONICAL = 0x0000001000000002;
const uint64_t SANDBOX_EXTENSION_DEFAULT = 0x0000000400000000;
const uint64_t SANDBOX_EXTENSION_MAGIC = 0x0000000000000001;
const uint64_t SANDBOX_EXTENSION_NO_REPORT = 0x0000000100000010;
const uint64_t SANDBOX_EXTENSION_PREFIXMATCH = 0x0000000200000004;
const uint64_t SANDBOX_EXTENSION_UNRESOLVED = 0x0000000100000001;

#endif

// A sandbox extension issued because the user chose the item. The value was
// read from the exported constant on macOS 26.7.3 (black-box observation).
const uint32_t SANDBOX_EXTENSION_USER_INTENT = 0x4000;

// Identifies this build of the sandbox library, so that profiles compiled by
// one build are not used with another (WebKit keys its cache of them on it).
const char *const SANDBOX_BUILD_ID = "Darling";

void sandbox_free_error(char *errorbuf)
{
	free(errorbuf);
}

int sandbox_init_with_parameters(const char *profile, uint64_t flags, const char *const parameters[], char **errorbuf)
{
	/* No enforcement; see sandbox_init. */
	sandbox_record_applied();
	if (errorbuf != NULL) {
		*errorbuf = NULL;
	}
	return 0;
}

int sandbox_init_with_extensions(const char *profile, uint64_t flags, const char *const extensions[], char **errorbuf)
{
	/* No enforcement; see sandbox_init. Extensions are accepted and ignored. */
	sandbox_record_applied();
	if (errorbuf != NULL) {
		*errorbuf = NULL;
	}
	return 0;
}

int sandbox_check(pid_t pid, const char *operation, enum sandbox_filter_type type, ...)
{
	va_list ap;
	va_start(ap, type);
	int result = sandbox_check_call(pid, 0, false, operation, type, ap);
	va_end(ap);
	return result;
}

int sandbox_note(const char *note)
{
	printf("%s\n", note);
	return 0;
}

int sandbox_suspend(pid_t pid)
{
	return -1;
}

int sandbox_unsuspend(void)
{
	return -1;
}

int sandbox_issue_extension(const char *path, char **ext_token)
{
	/* No enforcement: hand out a placeholder token that callers can consume
	 * and release. */
	if (ext_token != NULL) {
		*ext_token = strdup("darling-sandbox-stub");
	}
	return 0;
}

int sandbox_issue_fs_extension(const char *path, uint64_t flags, char **ext_token)
{
	if (ext_token != NULL) {
		*ext_token = strdup("darling-sandbox-stub");
	}
	return 0;
}

int sandbox_issue_fs_rw_extension(const char *path, char **ext_token)
{
	if (ext_token != NULL) {
		*ext_token = strdup("darling-sandbox-stub");
	}
	return 0;
}

int sandbox_issue_mach_extension(const char *name, char **ext_token)
{
	if (ext_token != NULL) {
		*ext_token = strdup("darling-sandbox-stub");
	}
	return 0;
}

int sandbox_consume_extension(const char *path, const char *ext_token)
{
	return 0;
}

int sandbox_consume_fs_extension(const char *ext_token, char **path)
{
	return 0;
}

int sandbox_consume_mach_extension(const char *ext_token, char **name)
{
	return 0;
}

int sandbox_release_fs_extension(const char *ext_token)
{
	return 0;
}

int sandbox_wakeup_daemon(char **errorbuf)
{
	/* There is no sandbox daemon to wake, so this fails, and a failure
	 * comes with a message for sandbox_free_error. */
	if (errorbuf != NULL) {
		*errorbuf = strdup("Not implemented");
	}
	return -1;
}

const char *_amkrtemp(const char *path)
{
	size_t len = strlen(path);
	const char suffix[] = ".amkrtempXXXXXX";
	char *template = malloc(len + sizeof(suffix));
	memcpy(template, path, len);
	memcpy(template + len, suffix, sizeof(suffix));
	return mktemp(template);
}

int rootless_allows_task_for_pid(pid_t pid) {
	return 1;
}

int sandbox_check_by_audit_token(audit_token_t tok, const char* operation, enum sandbox_filter_type filt, ...) {
	// The process ID and its version are words 5 and 7 of an audit token (see audit_token_to_au32(3))
	va_list ap;
	va_start(ap, filt);
	int result = sandbox_check_call((pid_t) tok.val[5], tok.val[7], true, operation, filt, ap);
	va_end(ap);
	return result;
}

int rootless_check_trusted(const char* path) {
	// also unimplemented
	// Darling doesn't have rootless anyways so just return a value indicating trust
	return 0;
};

int rootless_restricted_environment() {
	// also unimplemented
	// Darling doesn't have rootless anyways, so just return a value indicating an unrestricted environment
	return 0;
};

int rootless_check_datavault_flag(const char* path, const char* storage_class) {
	// also unimplemented
	// not quite sure what a "data vault" is here, but its usage in `JSScript.mm` in JavaScriptCore seems to indicate that we should return `0`
	return 0;
};

// QUIRK: rootless_protected_volume(path) answers 1 when the volume holding `path` is a rootless-protected one, 0 when it is
// not, and -1 with errno set when the path cannot be examined (ENOENT for a missing or empty path, EFAULT for NULL).
// Not documented (no public header). Evidence: black-box observation of the function through dlsym on macOS 26.7.3 and
// 10.14.4 (tier 2): 1 for existing paths on the boot volume, 0 for a path on a freshly attached disk image, -1/ENOENT for
// "" and a missing path, -1/EFAULT for NULL. Darling has no rootless protection (see rootless_check_trusted above), so no
// volume is protected and an existing path answers 0.
// Test: tests/src/sandbox_rootless_protected_volume.c
int rootless_protected_volume(const char* path) {
	struct stat st;
	if (path == NULL) {
		errno = EFAULT;
		return -1;
	}
	if (stat(path, &st) != 0) {
		return -1;
	}
	return 0;
}

int sandbox_query_approval_policy_for_path(const char* query, const char* path, char **approval) {
	return -1;
}