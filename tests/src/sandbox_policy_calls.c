/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */


/*
 * The "Sandbox" MAC policy calls that libsystem_sandbox makes through
 * __mac_syscall(), with the argument blocks observed on macOS 26.7.3 x86_64
 * (black-box; numbers as listed in public third-party write-ups: check 2,
 * container 4, extension issue 5, consume 6, release 7). This is what a
 * library that does not come with Darling (such as a simulator runtime's
 * libsystem_sandbox) sends; every call here behaves the same on macOS 26.7.3
 * for a process that is not sandboxed. Each slot of a block is pointer-sized.
 *
 * QUIRK test: the calls are undocumented; see sandbox_policy.c in
 * libsystem_kernel.
 *
 * Prints PASS and exits 0.
 */
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

extern int __mac_syscall(const char *policy, int call, void *arg);

typedef uintptr_t slot_t;

struct check_args { int *result; slot_t pid; const char *operation; slot_t filter_type; slot_t filter_argument; slot_t flags; slot_t pidversion; };
struct container_args { slot_t pid; slot_t reserved; char *buffer; slot_t size; };
struct issue_args { const char *extension_class; slot_t type; const char *target; slot_t flags; char *token; slot_t pid; slot_t pidversion; };
struct consume_args { const char *token; slot_t token_size; int64_t *handle; };
struct release_args { int64_t handle; };

static int failures;

#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); failures++; } } while (0)

static int is_hex(const char *s, size_t n)
{
	for (size_t i = 0; i < n; i++)
		if (!((s[i] >= '0' && s[i] <= '9') || (s[i] >= 'a' && s[i] <= 'f')))
			return 0;
	return 1;
}

// Checks the fixed fields of a token: tag;type;flags;pid;pidversion;classlength;class
// and returns what follows the class (or NULL).
static const char *check_token_head(const char *token, unsigned type, const char *extension_class)
{
	char expect[128];
	if (strlen(token) < 64 + 1 || !is_hex(token, 64) || token[64] != ';')
		return NULL;
	snprintf(expect, sizeof(expect), ";%02x;00000000;00000000;00000000;%016zx;%s", type, strlen(extension_class), extension_class);
	if (strncmp(token + 64, expect, strlen(expect)) != 0)
		return NULL;
	return token + 64 + strlen(expect);
}

int main(void)
{
	char tmp[] = "/tmp/sandbox_policy_calls.XXXXXX";
	char path[1024];
	char token[2048];
	int64_t handle;
	int result;

	// The canonical path, as a token names the item by its real path
	if (mkdtemp(tmp) == NULL || realpath(tmp, path) == NULL) {
		printf("FAIL mkdtemp: %s\n", strerror(errno));
		return 1;
	}

	// 5: a file extension
	memset(token, 0x55, sizeof(token));
	struct issue_args issue = { "com.apple.app-sandbox.read", 0, path, 0, token, 0, 0 };
	int r = __mac_syscall("Sandbox", 5, &issue);
	CHECK(r == 0, "issue file: %d errno %d", r, errno);
	if (r == 0) {
		const char *rest = check_token_head(token, 0, "com.apple.app-sandbox.read");
		CHECK(rest != NULL, "file token head: %.200s", token);
		// ;01;<device 8>;<inode 16>;01;<path>
		if (rest != NULL) {
			CHECK(strlen(rest) == 4 + 8 + 1 + 16 + 4 + strlen(path) &&
				strncmp(rest, ";01;", 4) == 0 && is_hex(rest + 4, 8) && rest[12] == ';' &&
				is_hex(rest + 13, 16) && strncmp(rest + 29, ";01;", 4) == 0 && strcasecmp(rest + 33, path) == 0,
				"file token tail: %s", rest);
		}
	}

	// 5: an item that does not exist yet gets a token marked 00; one whose
	// folder does not exist gets none
	char missing[sizeof(path) + 16];
	char token2[2048];
	snprintf(missing, sizeof(missing), "%s/absent", path);
	struct issue_args issue_missing = { "com.apple.app-sandbox.read", 0, missing, 0, token2, 0, 0 };
	r = __mac_syscall("Sandbox", 5, &issue_missing);
	const char *rest = r == 0 ? check_token_head(token2, 0, "com.apple.app-sandbox.read") : NULL;
	CHECK(rest != NULL && strncmp(rest, ";00;", 4) == 0 && strcasecmp(rest + 33, missing) == 0,
		"token for a missing item: %d errno %d %.300s", r, errno, r == 0 ? token2 : "");
	snprintf(missing, sizeof(missing), "%s/absent/item", path);
	errno = 0;
	r = __mac_syscall("Sandbox", 5, &issue_missing);
	CHECK(r == -1 && errno == ENOENT, "issue in a missing folder: %d errno %d", r, errno);

	// 5: service, I/O Registry class and generic extensions
	struct issue_args issue_mach = { "com.apple.app-sandbox.mach", 1, "com.example.service", 0, token2, 0, 0 };
	r = __mac_syscall("Sandbox", 5, &issue_mach);
	rest = r == 0 ? check_token_head(token2, 1, "com.apple.app-sandbox.mach") : NULL;
	CHECK(rest != NULL && strcmp(rest, ";com.example.service") == 0, "mach token: %d %.200s", r, token2);

	struct issue_args issue_iokit = { "com.apple.app-sandbox.iokit-client", 2, "IOExampleClass", 0, token2, 0, 0 };
	r = __mac_syscall("Sandbox", 5, &issue_iokit);
	rest = r == 0 ? check_token_head(token2, 2, "com.apple.app-sandbox.iokit-client") : NULL;
	CHECK(rest != NULL && strcmp(rest, ";IOExampleClass") == 0, "iokit token: %d %.200s", r, token2);

	struct issue_args issue_generic = { "com.apple.sandbox.application-group", 3, NULL, 0, token2, 0, 0 };
	r = __mac_syscall("Sandbox", 5, &issue_generic);
	rest = r == 0 ? check_token_head(token2, 3, "com.apple.sandbox.application-group") : NULL;
	CHECK(rest != NULL && *rest == '\0', "generic token: %d %.200s", r, token2);

	// 6: a process that is not sandboxed gets handle 0
	handle = -2;
	struct consume_args consume = { token, strlen(token) + 1, &handle };
	r = __mac_syscall("Sandbox", 6, &consume);
	CHECK(r == 0 && handle == 0, "consume: %d handle %lld errno %d", r, (long long) handle, errno);

	// 6: something that is no token
	handle = -2;
	struct consume_args consume_bad = { "garbage", 8, &handle };
	errno = 0;
	r = __mac_syscall("Sandbox", 6, &consume_bad);
	CHECK(r == -1 && errno == EINVAL, "consume garbage: %d errno %d", r, errno);

	// 7: releasing succeeds (any handle, in a process that is not sandboxed)
	struct release_args release = { 0 };
	r = __mac_syscall("Sandbox", 7, &release);
	CHECK(r == 0, "release 0: %d errno %d", r, errno);
	release.handle = 12345;
	r = __mac_syscall("Sandbox", 7, &release);
	CHECK(r == 0, "release 12345: %d errno %d", r, errno);

	// 2: the process is not sandboxed, and an operation is allowed
	result = -1;
	struct check_args check = { &result, (slot_t) getpid(), NULL, 0, 0, 0, 0 };
	r = __mac_syscall("Sandbox", 2, &check);
	CHECK(r == 0 && result == 0, "check sandboxed: %d result %d", r, result);
	result = -1;
	struct check_args check_op = { &result, (slot_t) getpid(), "file-read-data", 1, (slot_t) path, 0, 0 };
	r = __mac_syscall("Sandbox", 2, &check_op);
	CHECK(r == 0 && result == 0, "check file-read-data: %d result %d", r, result);

	// 4: no app container
	char buffer[256] = "untouched";
	struct container_args container = { (slot_t) getpid(), 0, buffer, sizeof(buffer) };
	errno = 0;
	r = __mac_syscall("Sandbox", 4, &container);
	CHECK(r == -1 && errno == ENOTSUP && strcmp(buffer, "untouched") == 0, "container: %d errno %d", r, errno);

	rmdir(tmp);

	if (failures) {
		printf("FAIL (%d)\n", failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
