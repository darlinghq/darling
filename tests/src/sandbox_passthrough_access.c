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
 * The "Sandbox" MAC policy's call 12, which sandbox_passthrough_access()
 * makes: an access check of an open descriptor. Its block has three
 * pointer-sized slots: the descriptor, the mode, and an audit token pointer
 * (may be NULL). The mode's low three bits are the access(2) bits, checked
 * with the caller's credentials; bit 8 leaves them unchecked; other bits are
 * EINVAL. A negative descriptor is EINVAL, one that is not open EBADF.
 * Observed the same on macOS 26.7.3 x86_64 for a process that is not
 * sandboxed.
 *
 * QUIRK test: the call is undocumented; see sandbox_policy.c in
 * libsystem_kernel.
 *
 * Run it as an ordinary (not root) user. Prints PASS and exits 0.
 */
#include <errno.h>
#include <fcntl.h>
#include <mach/mach.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

extern int __mac_syscall(const char *policy, int call, void *arg);

typedef uintptr_t slot_t;

static int failures;

static void expect(const char *what, int fd, slot_t mode, const void *token, int want_errno)
{
	slot_t block[3] = { (slot_t) (intptr_t) fd, mode, (slot_t) token };
	errno = 0;
	int r = __mac_syscall("Sandbox", 12, block);
	int got = r == 0 ? 0 : errno;
	if ((want_errno == 0 && r != 0) || (want_errno != 0 && (r != -1 || got != want_errno))) {
		printf("FAIL %s (mode %#lx): r=%d errno=%d, expected errno %d\n", what, (unsigned long) mode, r, got, want_errno);
		failures++;
	}
}

int main(void)
{
	char base[] = "/tmp/sandbox_passthrough_access.XXXXXX";
	char rw[256], ro[256], file[256], rofile[256];
	audit_token_t token, root;
	mach_msg_type_number_t count = TASK_AUDIT_TOKEN_COUNT;

	if (geteuid() == 0) {
		printf("SKIP: run as an ordinary user\n");
		return 0;
	}
	if (mkdtemp(base) == NULL) {
		printf("FAIL mkdtemp: %s\n", strerror(errno));
		return 1;
	}
	snprintf(rw, sizeof(rw), "%s/rw", base);
	snprintf(ro, sizeof(ro), "%s/ro", base);
	snprintf(file, sizeof(file), "%s/rw/file", base);
	snprintf(rofile, sizeof(rofile), "%s/rw/readonly", base);
	mkdir(rw, 0755);
	mkdir(ro, 0555);
	close(open(file, O_CREAT | O_WRONLY, 0644));
	close(open(rofile, O_CREAT | O_WRONLY, 0444));

	if (task_info(mach_task_self(), TASK_AUDIT_TOKEN, (task_info_t) &token, &count) != KERN_SUCCESS) {
		printf("FAIL task_info(TASK_AUDIT_TOKEN)\n");
		return 1;
	}
	root = token;
	root.val[1] = root.val[2] = root.val[3] = root.val[4] = 0;

	int drw = open(rw, O_RDONLY | O_DIRECTORY);
	int dro = open(ro, O_RDONLY | O_DIRECTORY);
	int frw = open(file, O_RDONLY);
	int fro = open(rofile, O_RDONLY);
	if (drw < 0 || dro < 0 || frw < 0 || fro < 0) {
		printf("FAIL open: %s\n", strerror(errno));
		return 1;
	}

	// The access bits, checked with the caller's credentials
	expect("writable dir, F_OK", drw, 0, &token, 0);
	expect("writable dir, W_OK", drw, 2, &token, 0);
	expect("writable dir, R|W|X", drw, 7, &token, 0);
	expect("read-only dir, R_OK", dro, 4, &token, 0);
	expect("read-only dir, X_OK", dro, 1, &token, 0);
	expect("read-only dir, W_OK", dro, 2, &token, EACCES);
	expect("writable file, W_OK", frw, 2, &token, 0);
	expect("writable file, X_OK", frw, 1, &token, EACCES);
	expect("read-only file, R_OK", fro, 4, &token, 0);
	expect("read-only file, W_OK", fro, 2, &token, EACCES);

	// The token does not change whose credentials are checked
	expect("read-only dir, W_OK, NULL token", dro, 2, NULL, EACCES);
	expect("read-only dir, W_OK, root token", dro, 2, &root, EACCES);
	expect("writable dir, W_OK, NULL token", drw, 2, NULL, 0);

	// Bit 8 leaves the access bits unchecked
	expect("read-only dir, W_OK|0x100", dro, 0x102, &token, 0);
	expect("read-only file, R|W|X|0x100", fro, 0x107, &token, 0);
	expect("writable file, 0x100", frw, 0x100, NULL, 0);

	// Other mode bits, and bad descriptors
	expect("mode 8", drw, 8, &token, EINVAL);
	expect("mode 0x200", drw, 0x200, &token, EINVAL);
	expect("mode 0x202", drw, 0x202, &token, EINVAL);
	expect("descriptor -1", -1, 0x102, &token, EINVAL);
	expect("descriptor not open", 900, 0x102, &token, EBADF);
	expect("descriptor not open, 0x100", 900, 0x100, &token, EBADF);

	close(drw);
	close(dro);
	close(frw);
	close(fro);
	unlink(file);
	unlink(rofile);
	rmdir(rw);
	chmod(ro, 0755);
	rmdir(ro);
	rmdir(base);

	if (failures) {
		printf("FAIL (%d)\n", failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
