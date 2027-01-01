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
 * The persona system call (494) for a process that has no persona and may
 * not manage personas, as observed on macOS 26: making or removing a persona
 * is EPERM, the caller's own persona is not found (ESRCH), asking about
 * another persona ID or another process is EPERM for a non-root caller
 * (ESRCH for root, as no persona exists), a search finds nothing (ESRCH,
 * count 0) unless it has no criterion (EINVAL, count unchanged), GETPATH
 * without a buffer is EINVAL and an unknown operation is ENOSYS.
 *
 * macOS 10.14 has no personas and answers every operation with ENOSYS; with
 * an argument the test accepts that instead ("mojave").
 *
 * Prints PASS and exits 0.
 */
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/param.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

#define SYS_PERSONA 494

struct kpersona_info_v1 {
	uint32_t persona_info_version;
	uid_t persona_id;
	int persona_type;
	gid_t persona_gid;
	uint32_t persona_ngroups;
	gid_t persona_groups[NGROUPS];
	uid_t persona_gmuid;
	char persona_name[MAXLOGNAME + 1];
};

static int failures;
static int no_personas_at_all;

static void expect(const char *what, int r, int expected_errno)
{
	int e = errno;
	if (no_personas_at_all)
		expected_errno = ENOSYS;
	if (r != -1 || e != expected_errno) {
		printf("FAIL: %s: got %d errno %d, expected -1 errno %d\n", what, r, r == -1 ? e : 0, expected_errno);
		failures++;
	}
}

static void expect_size(const char *what, size_t got, size_t expected)
{
	if (no_personas_at_all)
		return;
	if (got != expected) {
		printf("FAIL: %s: count %zu, expected %zu\n", what, got, expected);
		failures++;
	}
}

int main(int argc, char **argv)
{
	struct kpersona_info_v1 info;
	uid_t id, ids[4];
	size_t idlen;
	pid_t pid;
	char path[MAXPATHLEN];
	int root = geteuid() == 0;

	no_personas_at_all = argc > 1 && strcmp(argv[1], "mojave") == 0;

	memset(&info, 0, sizeof(info));
	info.persona_info_version = 1;
	id = 0;
	errno = 0;
	expect("alloc", syscall(SYS_PERSONA, 1, 0, &info, &id, NULL, NULL), EPERM);
	errno = 0;
	expect("palloc", syscall(SYS_PERSONA, 2, 0, &info, &id, NULL, "/"), EPERM);
	id = 12345;
	errno = 0;
	expect("dealloc", syscall(SYS_PERSONA, 3, 0, NULL, &id, NULL, NULL), EPERM);

	id = 777;
	errno = 0;
	expect("get", syscall(SYS_PERSONA, 4, 0, NULL, &id, NULL, NULL), ESRCH);
	if (id != 777) {
		printf("FAIL: get changed the ID to %u\n", id);
		failures++;
	}

	id = 0;
	errno = 0;
	expect("info of ID 0", syscall(SYS_PERSONA, 5, 0, &info, &id, NULL, NULL), ESRCH);
	id = (uid_t)-1;
	errno = 0;
	expect("info of no persona", syscall(SYS_PERSONA, 5, 0, &info, &id, NULL, NULL), ESRCH);
	id = 499;
	errno = 0;
	expect("info of another persona", syscall(SYS_PERSONA, 5, 0, &info, &id, NULL, NULL), root ? ESRCH : EPERM);

	pid = getpid();
	errno = 0;
	expect("pidinfo of itself", syscall(SYS_PERSONA, 6, 0, &info, &pid, NULL, NULL), ESRCH);
	pid = 1;
	errno = 0;
	expect("pidinfo of pid 1", syscall(SYS_PERSONA, 6, 0, &info, &pid, NULL, NULL), root ? ESRCH : EPERM);

	memset(&info, 0, sizeof(info));
	info.persona_info_version = 1;
	info.persona_id = (uid_t)-1;
	strcpy(info.persona_name, "nobody");
	idlen = 4;
	errno = 0;
	expect("find by name", syscall(SYS_PERSONA, 7, 0, &info, ids, &idlen, NULL), ESRCH);
	expect_size("find by name", idlen, 0);

	memset(&info, 0, sizeof(info));
	info.persona_info_version = 1;
	info.persona_id = (uid_t)-1;
	info.persona_type = 2;
	idlen = 4;
	errno = 0;
	expect("find by type", syscall(SYS_PERSONA, 9, 0, &info, ids, &idlen, NULL), ESRCH);
	expect_size("find by type", idlen, 0);

	memset(&info, 0, sizeof(info));
	info.persona_info_version = 1;
	info.persona_id = (uid_t)-1;
	idlen = 4;
	errno = 0;
	expect("find without criteria", syscall(SYS_PERSONA, 7, 0, &info, ids, &idlen, NULL), EINVAL);
	expect_size("find without criteria", idlen, 4);

	id = 0;
	errno = 0;
	expect("getpath of ID 0", syscall(SYS_PERSONA, 8, 0, NULL, &id, NULL, path), ESRCH);
	errno = 0;
	expect("getpath without a buffer", syscall(SYS_PERSONA, 8, 0, NULL, &id, NULL, NULL), EINVAL);
	id = 499;
	errno = 0;
	expect("getpath of another persona", syscall(SYS_PERSONA, 8, 0, NULL, &id, NULL, path), root ? ESRCH : EPERM);

	errno = 0;
	expect("unknown operation", syscall(SYS_PERSONA, 99, 0, NULL, NULL, NULL, NULL), ENOSYS);

	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
