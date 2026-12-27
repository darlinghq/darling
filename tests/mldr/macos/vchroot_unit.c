/* SPDX-License-Identifier: GPL-3.0-only */
/* Host unit tests for libsystem_vchroot.c (-DVCHROOT_HOST_UNIT). Uses a temporary directory passed as argv[1]. */
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "libsystem_vchroot.h"

static void touch(const char *p)
{
	int fd = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	assert(fd >= 0);
	close(fd);
}

static void join2(char *out, const char *a, const char *b)
{
	int n = snprintf(out, PATH_MAX, "%s%s", a, b);
	assert(n > 0 && n < PATH_MAX);
}

int main(int argc, char **argv)
{
	assert(argc == 2);
	char root[PATH_MAX], p[PATH_MAX], out[VCHROOT_MAX], want[PATH_MAX];
	assert(realpath(argv[1], root) != NULL);

	/* Build fixture tree inside root. */
	join2(p, root, "/sub"); assert(mkdir(p, 0755) == 0);
	join2(p, root, "/sub/deep"); assert(mkdir(p, 0755) == 0);
	join2(p, root, "/file.txt"); touch(p);
	join2(p, root, "/sub/in.txt"); touch(p);
	join2(p, root, "/sub/deep/link_sib"); assert(symlink("../in.txt", p) == 0);
	join2(p, root, "/link_rel"); assert(symlink("sub/in.txt", p) == 0);
	join2(p, root, "/link_abs"); assert(symlink("/sub/in.txt", p) == 0);
	join2(p, root, "/link_esc"); assert(symlink("../../../../../../etc/passwd", p) == 0);
	join2(p, root, "/etc"); assert(mkdir(p, 0755) == 0);
	join2(p, root, "/etc/passwd"); touch(p);
	join2(p, root, "/sub/link_up"); assert(symlink("../../../file.txt", p) == 0);
	join2(p, root, "/link_dangling"); assert(symlink("/no/such/target", p) == 0);
	join2(p, root, "/link_dir"); assert(symlink("/sub", p) == 0);
	join2(p, root, "/link_dir_slash"); assert(symlink("/sub/", p) == 0);
	join2(p, root, "/loop_a"); assert(symlink("/loop_b", p) == 0);
	join2(p, root, "/loop_b"); assert(symlink("/loop_a", p) == 0);
	join2(p, root, "/chain0"); assert(symlink("/file.txt", p) == 0);
	for (int i = 1; i <= 32; i++) {
		char c1[PATH_MAX], c2[32];
		snprintf(c1, sizeof(c1), "%s/chain%d", root, i);
		snprintf(c2, sizeof(c2), "/chain%d", i - 1);
		assert(symlink(c2, c1) == 0);
	}

	/* Inactive before init. */
	char *none[] = { NULL };
	libsystem_vchroot_init(none);
	assert(!vchroot_active());
	assert(vchroot_unexpand(root, out, sizeof(out)) == -1);

	/* Init with trailing slash normalized away. */
	char initbuf[PATH_MAX + 32];
	snprintf(initbuf, sizeof(initbuf), "darling_vchroot=%s///", root);
	char *apple[] = { "executable_path=/x", initbuf, NULL };
	libsystem_vchroot_init(apple);
	assert(vchroot_active());

	int err = 0;
	/* Basic root and absolute remapping. */
	assert(vchroot_test_resolve("/", 1, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, root) == 0);
	join2(want, root, "/file.txt");
	assert(vchroot_test_resolve("/file.txt", 1, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);

	/* Dot and dotdot clamping at root, plus deep non-root pop_component checks. */
	assert(vchroot_test_resolve("/../../../file.txt", 1, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);
	assert(vchroot_test_resolve("/sub/./deep/../../file.txt", 1, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);
	assert(vchroot_test_resolve("/..", 1, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, root) == 0);
	join2(want, root, "/sub/in.txt");
	assert(vchroot_test_resolve("/sub/deep/../in.txt", 1, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);
	assert(vchroot_test_resolve("/sub/deep/link_sib", 1, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);

	/* Directory checks on .. and trailing-slash preservation. */
	assert(vchroot_test_resolve("/file.txt/../etc/passwd", 1, 1, -2, out, sizeof(out), &err) == -1 && err == 20);
	assert(vchroot_test_resolve("/missing/../file.txt", 1, 1, -2, out, sizeof(out), &err) == -1 && err == 2);
	join2(want, root, "/file.txt/");
	assert(vchroot_test_resolve("/file.txt/", 1, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);
	assert(vchroot_test_resolve("/file.txt/.", 1, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);

	/* Symlinks: relative, absolute, escape-clamped, follow_last=0 vs trailing slash, target trailing slash. */
	join2(want, root, "/sub/in.txt");
	assert(vchroot_test_resolve("/link_rel", 1, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);
	assert(vchroot_test_resolve("/link_abs", 1, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);
	join2(want, root, "/etc/passwd");
	assert(vchroot_test_resolve("/link_esc", 1, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);
	join2(want, root, "/file.txt");
	assert(vchroot_test_resolve("/sub/link_up", 1, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);
	join2(want, root, "/link_abs");
	assert(vchroot_test_resolve("/link_abs", 0, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);
	join2(want, root, "/sub/in.txt");
	assert(vchroot_test_resolve("/link_dir/in.txt", 0, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);
	assert(vchroot_test_resolve("/link_dir_slash/in.txt", 1, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);
	join2(want, root, "/sub/");
	assert(vchroot_test_resolve("/link_dir/", 0, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);
	assert(vchroot_test_resolve("/link_dir_slash", 1, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);
	join2(want, root, "/no/such/target");
	assert(vchroot_test_resolve("/link_dangling", 1, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);
	join2(want, root, "/link_dangling");
	assert(vchroot_test_resolve("/link_dangling", 0, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);

	/* Symlink loop and depth > 32 -> ELOOP (62). chain0->file is 1 hop, chain31 is 32, chain32 is 33. */
	assert(vchroot_test_resolve("/loop_a", 1, 1, -2, out, sizeof(out), &err) == -1 && err == 62);
	assert(vchroot_test_resolve("/chain32", 1, 1, -2, out, sizeof(out), &err) == -1 && err == 62);
	join2(want, root, "/file.txt");
	assert(vchroot_test_resolve("/chain31", 1, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);

	/* Safe /dev entries pass through when absent and allow_dev=1, never when allow_dev=0. */
	assert(vchroot_test_resolve("/dev/null", 1, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, "/dev/null") == 0);
	assert(vchroot_test_resolve("/dev/null/", 1, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, "/dev/null/") == 0);
	join2(want, root, "/dev/null");
	assert(vchroot_test_resolve("/dev/null", 0, 0, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);
	join2(want, root, "/dev/null/");
	assert(vchroot_test_resolve("/dev/null/", 0, 0, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);

	/* mkdir/rmdir/rename/readlink mode (follow_last=0, allow_dev=0): no-follow, trailing slash, clamp, dual buffers.
	 * Note: resolve_path collapses trailing "." (e.g. "/sub/.") to "/sub/" rather than rejecting it. */
	char out2[VCHROOT_MAX];
	join2(want, root, "/sub/newdir");
	assert(vchroot_test_resolve("/sub/newdir", 0, 0, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);
	join2(want, root, "/sub/newdir/");
	assert(vchroot_test_resolve("/sub/newdir/", 0, 0, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);
	join2(want, root, "/newdir");
	assert(vchroot_test_resolve("/../../../newdir", 0, 0, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);
	join2(want, root, "/sub/newdir");
	assert(vchroot_test_resolve("/link_dir/newdir", 0, 0, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);
	join2(want, root, "/link_dir");
	assert(vchroot_test_resolve("/link_dir", 0, 0, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);
	join2(want, root, "/sub/");
	assert(vchroot_test_resolve("/link_dir/", 0, 0, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);
	assert(vchroot_test_resolve("/sub/.", 0, 0, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);
	join2(want, root, "/link_dangling");
	assert(vchroot_test_resolve("/link_dangling", 0, 0, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);
	join2(want, root, "/link_abs");
	assert(vchroot_test_resolve("/link_abs", 0, 0, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);
	assert(vchroot_test_resolve("/sub/in.txt", 0, 0, -2, out2, sizeof(out2), &err) == 0);
	assert(strcmp(out, out2) != 0 && strcmp(out, want) == 0);
	/* All root-collapsing forms emit exact g_root (no trailing slash), matching the rmdir/rename root guard. */
	assert(vchroot_test_resolve("/", 0, 0, -2, out, sizeof(out), &err) == 0 && strcmp(out, root) == 0);
	assert(vchroot_test_resolve("/.", 0, 0, -2, out, sizeof(out), &err) == 0 && strcmp(out, root) == 0);
	assert(vchroot_test_resolve("/..", 0, 0, -2, out, sizeof(out), &err) == 0 && strcmp(out, root) == 0);
	assert(vchroot_test_resolve("/../../../", 0, 0, -2, out, sizeof(out), &err) == 0 && strcmp(out, root) == 0);
	assert(vchroot_test_resolve("/sub/..", 0, 0, -2, out, sizeof(out), &err) == 0 && strcmp(out, root) == 0);
	assert(vchroot_test_resolve("/dev/zero", 1, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, "/dev/zero") == 0);
	assert(vchroot_test_resolve("/dev/urandom", 1, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, "/dev/urandom") == 0);
	assert(vchroot_test_resolve("/dev/random", 1, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, "/dev/random") == 0);
	assert(vchroot_test_resolve("/dev/tty", 1, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, "/dev/tty") == 0);
	join2(want, root, "/dev/disk0");
	assert(vchroot_test_resolve("/dev/disk0", 1, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);
	join2(p, root, "/dev"); assert(mkdir(p, 0755) == 0);
	assert(vchroot_test_resolve("/dev/../dev/null", 1, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, "/dev/null") == 0);
	assert(rmdir(p) == 0);
	/* Root /dev as regular file must NOT pass through. */
	join2(p, root, "/dev"); touch(p);
	join2(want, root, "/dev/null");
	assert(vchroot_test_resolve("/dev/null", 1, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);
	assert(unlink(p) == 0);
	/* Root /dev/null override and symlink with follow_last=0 win over host. */
	join2(p, root, "/dev"); assert(mkdir(p, 0755) == 0);
	join2(p, root, "/dev/null"); touch(p);
	assert(vchroot_test_resolve("/dev/null", 1, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, p) == 0);
	assert(unlink(p) == 0);
	assert(symlink("/file.txt", p) == 0);
	assert(vchroot_test_resolve("/dev/null", 0, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, p) == 0);
	assert(unlink(p) == 0);

	/* Relative paths via cwd and openat dirfd (incl. EBADF, ENOTDIR, /abs with -1, errno kept). */
	join2(p, root, "/sub"); assert(chdir(p) == 0);
	join2(want, root, "/file.txt");
	errno = 42;
	assert(vchroot_test_resolve("../../file.txt", 1, 1, -2, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);
	assert(errno == 42);
	int dfd = open(p, O_RDONLY); assert(dfd >= 0);
	join2(p, root, "/file.txt");
	int ffd = open(p, O_RDONLY); assert(ffd >= 0);
	assert(chdir("/") == 0);
	assert(vchroot_test_resolve("../file.txt", 1, 1, dfd, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);
	assert(vchroot_test_resolve("in.txt", 1, 1, -2, out, sizeof(out), &err) == -1 && err == 13);
	errno = 55;
	assert(vchroot_test_resolve("x", 1, 1, -1, out, sizeof(out), &err) == -1 && err == 9 && errno == 55);
	assert(vchroot_test_resolve("x", 1, 1, ffd, out, sizeof(out), &err) == -1 && err == 20 && errno == 55);
	assert(vchroot_test_resolve("/file.txt", 1, 1, -1, out, sizeof(out), &err) == 0 && strcmp(out, want) == 0);
	close(dfd); close(ffd);
	assert(vchroot_test_resolve("x", 1, 1, dfd, out, sizeof(out), &err) == -1 && err == 9);

	/* NULL, empty, ENAMETOOLONG, cap boundaries. */
	assert(vchroot_test_resolve(NULL, 1, 1, -2, out, sizeof(out), &err) == -1 && err == 22);
	assert(vchroot_test_resolve("", 1, 1, -2, out, sizeof(out), &err) == -1 && err == 2);
	char huge[VCHROOT_MAX + 8];
	memset(huge, 'a', sizeof(huge) - 1); huge[0] = '/'; huge[sizeof(huge) - 1] = '\0';
	assert(vchroot_test_resolve(huge, 1, 1, -2, out, sizeof(out), &err) == -1 && err == 63);
	assert(vchroot_test_resolve("/file.txt", 1, 1, -2, out, strlen(want), &err) == -1 && err == 63);
	assert(vchroot_test_resolve("/file.txt", 1, 1, -2, out, strlen(want) + 1, &err) == 0);

	/* unexpand and strip boundary checks. */
	assert(vchroot_unexpand(root, out, sizeof(out)) == 0 && strcmp(out, "/") == 0);
	join2(p, root, "/sub/in.txt");
	assert(vchroot_unexpand(p, out, 11) == -1);
	assert(vchroot_unexpand(p, out, 12) == 0 && strcmp(out, "/sub/in.txt") == 0);
	join2(p, root, "2/sub");
	assert(vchroot_unexpand(p, out, sizeof(out)) == -1);
	libsystem_vchroot_strip(p);
	assert(strcmp(p + strlen(root), "2/sub") == 0);
	assert(vchroot_unexpand("/etc/passwd", out, sizeof(out)) == -1);
	join2(p, root, "/sub");
	libsystem_vchroot_strip(p);
	assert(strcmp(p, "/sub") == 0);
	strcpy(p, root);
	libsystem_vchroot_strip(p);
	assert(strcmp(p, "/") == 0);

	/* set_root rejects non-canonical, relative, "/" and overlong roots. */
	assert(vchroot_test_set_root(NULL) == -1);
	assert(vchroot_test_set_root("/") == -1);
	assert(vchroot_test_set_root("///") == -1);
	assert(vchroot_test_set_root("/a//b") == -1);
	assert(vchroot_test_set_root("/a/./b") == -1);
	assert(vchroot_test_set_root("/a/.") == -1);
	assert(vchroot_test_set_root("/a/../b") == -1);
	assert(vchroot_test_set_root("relative") == -1);
	assert(vchroot_test_set_root("") == -1);
	assert(vchroot_test_set_root(huge) == -1);

	/* Empty temp vchroot root: root-collapsing paths match empty_root verbatim and leave it intact. */
	char empty_root[PATH_MAX];
	join2(empty_root, root, "/empty_root");
	assert(mkdir(empty_root, 0755) == 0);
	snprintf(initbuf, sizeof(initbuf), "darling_vchroot=%s", empty_root);
	char *eapple[] = { "executable_path=/x", initbuf, NULL };
	libsystem_vchroot_init(eapple);
	assert(vchroot_active());
	assert(vchroot_test_resolve("/", 0, 0, -2, out, sizeof(out), &err) == 0 && strcmp(out, empty_root) == 0);
	assert(vchroot_test_resolve("/.", 0, 0, -2, out, sizeof(out), &err) == 0 && strcmp(out, empty_root) == 0);
	assert(vchroot_test_resolve("/..", 0, 0, -2, out, sizeof(out), &err) == 0 && strcmp(out, empty_root) == 0);
	assert(vchroot_test_resolve("/../../../", 0, 0, -2, out, sizeof(out), &err) == 0 && strcmp(out, empty_root) == 0);
	struct stat est;
	assert(stat(empty_root, &est) == 0 && S_ISDIR(est.st_mode));
	assert(rmdir(empty_root) == 0);

	printf("vchroot_unit OK\n");
	return 0;
}
