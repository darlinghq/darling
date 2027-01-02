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
 * The public sandbox extension functions (declared as in WebKit's
 * SandboxSPI.h) sit on the "Sandbox" MAC policy calls, as on macOS: the
 * tokens they hand out have the fields macOS 26.7.3 x86_64 hands out
 * (black-box observation), and a token issued by them can be consumed
 * through the policy call directly and the other way round, so that a
 * process using another sandbox library (such as a simulator runtime's)
 * accepts tokens from a macOS process.
 *
 * QUIRK test: the token layout is undocumented; see sandbox_policy.c in
 * libsystem_kernel.
 *
 * Prints PASS and exits 0; the same checks pass on macOS 26.7.3.
 */
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <mach/mach.h>
#include <bsm/libbsm.h>

char *sandbox_extension_issue_file(const char *extension_class, const char *path, uint32_t flags);
char *sandbox_extension_issue_file_to_process(const char *extension_class, const char *path, uint32_t flags, audit_token_t);
char *sandbox_extension_issue_mach(const char *extension_class, const char *name, uint32_t flags);
char *sandbox_extension_issue_generic(const char *extension_class, uint32_t flags);
int64_t sandbox_extension_consume(const char *extension_token);
int sandbox_extension_release(int64_t extension_handle);
int sandbox_container_path_for_pid(pid_t, char *buffer, size_t bufsize);
extern int __mac_syscall(const char *policy, int call, void *arg);

typedef uintptr_t slot_t;
struct issue_args { const char *extension_class; slot_t type; const char *target; slot_t flags; char *token; slot_t pid; slot_t pidversion; };
struct consume_args { const char *token; slot_t token_size; int64_t *handle; };

static int failures;

#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); failures++; } } while (0)

static int is_hex(const char *s, size_t n)
{
	for (size_t i = 0; i < n; i++)
		if (!((s[i] >= '0' && s[i] <= '9') || (s[i] >= 'a' && s[i] <= 'f')))
			return 0;
	return 1;
}

// tag;type;flags;pid;pidversion;classlength;class -> what follows the class
static const char *token_rest(const char *token, unsigned type, unsigned flags, unsigned pid, const char *extension_class)
{
	char expect[160];
	if (token == NULL || strlen(token) < 65 || !is_hex(token, 64) || token[64] != ';')
		return NULL;
	snprintf(expect, sizeof(expect), ";%02x;%08x;%08x;", type, flags, pid);
	if (strncmp(token + 64, expect, strlen(expect)) != 0)
		return NULL;
	const char *p = token + 64 + strlen(expect);
	if (!is_hex(p, 8) || p[8] != ';')   // the ID version of the process
		return NULL;
	p += 9;
	snprintf(expect, sizeof(expect), "%016zx;%s", strlen(extension_class), extension_class);
	if (strncmp(p, expect, strlen(expect)) != 0)
		return NULL;
	return p + strlen(expect);
}

static int ends_with_path(const char *rest, const char *path)
{
	// ;01;<device>;<inode>;01;<path>
	size_t n = strlen(rest), m = strlen(path);
	return n == 33 + m && strncmp(rest, ";01;", 4) == 0 && strncmp(rest + 29, ";01;", 4) == 0 && strcasecmp(rest + 33, path) == 0;
}

int main(void)
{
	char tmp[] = "/tmp/sandbox_extension_token.XXXXXX";
	char path[1024], missing[1100];

	if (mkdtemp(tmp) == NULL || realpath(tmp, path) == NULL) {
		printf("FAIL mkdtemp: %s\n", strerror(errno));
		return 1;
	}
	snprintf(missing, sizeof(missing), "%s/absent", path);

	char *file = sandbox_extension_issue_file("com.apple.app-sandbox.read", path, 0);
	const char *rest = token_rest(file, 0, 0, 0, "com.apple.app-sandbox.read");
	CHECK(rest != NULL && ends_with_path(rest, path), "file token: %s", file ? file : "(null)");

	// an item that does not exist yet is marked 00; a missing folder has no token
	char *later = sandbox_extension_issue_file("com.apple.app-sandbox.read", missing, 0);
	rest = token_rest(later, 0, 0, 0, "com.apple.app-sandbox.read");
	CHECK(rest != NULL && strncmp(rest, ";00;", 4) == 0 && strcasecmp(rest + 33, missing) == 0, "token for a missing item: %s", later ? later : "(null)");
	free(later);
	snprintf(missing, sizeof(missing), "%s/absent/item", path);
	errno = 0;
	char *none = sandbox_extension_issue_file("com.apple.app-sandbox.read", missing, 0);
	CHECK(none == NULL && errno == ENOENT, "token in a missing folder: %s errno %d", none ? none : "(null)", errno);

	char *mach = sandbox_extension_issue_mach("com.apple.app-sandbox.mach", "com.example.service", 0);
	rest = token_rest(mach, 1, 0, 0, "com.apple.app-sandbox.mach");
	CHECK(rest != NULL && strcmp(rest, ";com.example.service") == 0, "mach token: %s", mach ? mach : "(null)");

	char *generic = sandbox_extension_issue_generic("com.apple.sandbox.application-group", 0);
	rest = token_rest(generic, 3, 0, 0, "com.apple.sandbox.application-group");
	CHECK(rest != NULL && *rest == '\0', "generic token: %s", generic ? generic : "(null)");

	// bound to a process: flags 0x30000 and the process ID
	audit_token_t self;
	mach_msg_type_number_t count = TASK_AUDIT_TOKEN_COUNT;
	task_info(mach_task_self(), TASK_AUDIT_TOKEN, (task_info_t) &self, &count);
	char *bound = sandbox_extension_issue_file_to_process("com.apple.app-sandbox.read", path, 0, self);
	rest = token_rest(bound, 0, 0x30000, (unsigned) getpid(), "com.apple.app-sandbox.read");
	CHECK(rest != NULL && ends_with_path(rest, path), "bound token: %s", bound ? bound : "(null)");

	// a token from the library, consumed through the policy call
	if (file != NULL) {
		int64_t handle = -2;
		struct consume_args consume = { file, strlen(file) + 1, &handle };
		int r = __mac_syscall("Sandbox", 6, &consume);
		CHECK(r == 0 && handle == 0, "policy consume of a library token: %d handle %lld errno %d", r, (long long) handle, errno);
		int64_t h = sandbox_extension_consume(file);
		CHECK(h == 0, "consume: %lld errno %d", (long long) h, errno);
		CHECK(sandbox_extension_release(h) == 0, "release: errno %d", errno);
	}

	// a token from the policy call, consumed by the library
	char issued[2048];
	struct issue_args issue = { "com.apple.app-sandbox.read-write", 0, path, 0, issued, 0, 0 };
	int r = __mac_syscall("Sandbox", 5, &issue);
	CHECK(r == 0, "policy issue: %d errno %d", r, errno);
	if (r == 0) {
		int64_t h = sandbox_extension_consume(issued);
		CHECK(h == 0, "consume of a policy token: %lld errno %d", (long long) h, errno);
	}

	errno = 0;
	CHECK(sandbox_extension_consume("garbage") == -1 && errno == EINVAL, "consume garbage: errno %d", errno);

	char buffer[256] = "untouched";
	errno = 0;
	r = sandbox_container_path_for_pid(getpid(), buffer, sizeof(buffer));
	CHECK(r == -1 && errno == ENOTSUP && strcmp(buffer, "untouched") == 0, "container path: %d errno %d", r, errno);

	free(file);
	free(mach);
	free(generic);
	free(bound);
	rmdir(tmp);

	if (failures) {
		printf("FAIL (%d)\n", failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
