// Host test of launchctl's empty_dir() (src/launchd/support/empty_dir.h), which empties
// /var/run and /tmp at boot: it must not delete what is on another filesystem mounted below
// them when the unmount fails (darlinghq/darling#848, #854).
// Usage: empty_dir fake|mounts
//   fake    the other filesystem is simulated by changing st_dev; runs anywhere
//   mounts  a real tmpfs, file bind mount and overlay in a private user and mount
//           namespace; exits 77 without one, or without the overlay
// Everything happens in a new directory under TMPDIR (default /tmp).
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <unistd.h>

static int fake, unmount_works, unmount_calls, fake_mounted;

static int test_lstat(const char *path, struct stat *sb)
{
	int ret = lstat(path, sb);
	// the mount point and what is on the simulated filesystem, and a plain file
	// that reports its own device, as on overlayfs
	if (ret == 0 && ((fake_mounted && (strcmp(path, "mnt") == 0 || strcmp(path, "sentinel") == 0
			|| strcmp(path, "under") == 0)) || (fake && strcmp(path, "otherdev") == 0)))
		sb->st_dev++;
	return ret;
}

static int test_unmount(const char *path, int flags)
{
	(void)flags;
	unmount_calls++;
	if (!unmount_works) {
		errno = EPERM;
		return -1;
	}
	if (fake) {
		fake_mounted = 0;
		return 0;
	}
	return umount2(path, MNT_DETACH);
}

// A function, so that the result counts as used: with _FORTIFY_SOURCE glibc warns about an
// ignored fchdir(), even behind a cast to void.
static int assumed(int e)
{
	return e;
}

#define lstat(path, sb) test_lstat(path, sb)
#define unmount test_unmount
#define lchflags(path, flags) 0
#define posix_assumes_zero(e) assumed(e)
#define os_assumes_zero(e) assumed(e)
#include "empty_dir.h"
#undef lstat

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static char root[PATH_MAX];

// An absolute path below the test's own directory.
static const char *at(const char *name)
{
	static char path[4][PATH_MAX];
	static int next;
	char *p = path[next++ % 4];

	if (root[0] != '/' || snprintf(p, PATH_MAX, "%s/%s", root, name) >= PATH_MAX) {
		fprintf(stderr, "bad test path\n");
		exit(1);
	}
	return p;
}

static void make_dir(const char *name)
{
	CHECK(mkdir(at(name), 0755) == 0);
}

static void make_file(const char *name)
{
	int fd = open(at(name), O_CREAT | O_EXCL | O_WRONLY, 0644);
	CHECK(fd != -1);
	if (fd != -1)
		close(fd);
}

static int exists(const char *name)
{
	struct stat sb;
	return lstat(at(name), &sb) == 0;
}

static int write_proc(const char *path, const char *text)
{
	int fd = open(path, O_WRONLY);
	int ok = fd != -1 && write(fd, text, strlen(text)) == (ssize_t)strlen(text);
	if (fd != -1)
		close(fd);
	return ok;
}

static int private_mount_namespace(void)
{
	char uid_map[64], gid_map[64];

	snprintf(uid_map, sizeof(uid_map), "0 %u 1", (unsigned)getuid());
	snprintf(gid_map, sizeof(gid_map), "0 %u 1", (unsigned)getgid());
	return unshare(CLONE_NEWUSER | CLONE_NEWNS) == 0
		&& write_proc("/proc/self/setgroups", "deny")
		&& write_proc("/proc/self/uid_map", uid_map)
		&& write_proc("/proc/self/gid_map", gid_map)
		&& mount(NULL, "/", NULL, MS_REC | MS_PRIVATE, NULL) == 0;
}

// Empties var/, which has another filesystem at var/sub/mnt.
static void run(int works)
{
	unmount_works = works;
	unmount_calls = 0;

	make_dir("var");
	make_file("var/file");
	make_dir("var/sub");
	make_file("var/sub/file");
	make_dir("var/sub/empty");
	make_dir("outside");
	make_file("outside/kept");
	make_file("var/sub/otherdev");
	make_file("var/bound");
	// unlinking a mounted file fails with EBUSY
	if (!fake)
		CHECK(mount(at("outside/kept"), at("var/bound"), NULL, MS_BIND, NULL) == 0);
	CHECK(symlink(at("outside"), at("var/sub/link")) == 0);
	make_dir("var/sub/mnt");
	// what the mount hides
	make_file("var/sub/mnt/under");
	if (fake)
		fake_mounted = 1;
	else if (mount("tmpfs", at("var/sub/mnt"), "tmpfs", 0, NULL) != 0) {
		perror("mount tmpfs");
		exit(1);
	} else
		make_file("var/sub/mnt/sentinel");
	if (fake && !works)
		make_file("var/sub/mnt/sentinel");

	// the trailing slash is the one of _PATH_VARRUN and _PATH_TMP
	empty_dir(at("var/"), NULL);

	CHECK(unmount_calls == 1);
	CHECK(!exists("var/file"));
	CHECK(!exists("var/sub/file"));
	CHECK(!exists("var/sub/empty"));
	CHECK(!exists("var/sub/link"));
	CHECK(exists("outside/kept"));
	CHECK(!exists("var/sub/otherdev"));
	CHECK(fake ? !exists("var/bound") : exists("var/bound"));
	if (!works)
		CHECK(exists("var/sub/mnt/sentinel"));
	if (fake || works)
		CHECK(exists("var/sub/mnt/under"));

	// remove by name what may be left, for the next run
	if (!fake) {
		umount2(at("var/sub/mnt"), MNT_DETACH);
		umount2(at("var/bound"), MNT_DETACH);
		unlink(at("var/bound"));
	}
	unlink(at("var/sub/mnt/sentinel"));
	unlink(at("var/sub/mnt/under"));
	rmdir(at("var/sub/mnt"));
	rmdir(at("var/sub"));
	CHECK(rmdir(at("var")) == 0);
	unlink(at("outside/kept"));
	rmdir(at("outside"));
}

// An overlay whose layers are on two filesystems, without xino: its plain files
// report another device than their directory. Returns 0 if that cannot be set up.
static int run_overlay(void)
{
	struct stat dir, file;
	int exercised = 0;

	make_dir("low");
	make_dir("up");
	make_dir("merged");
	CHECK(mount("tmpfs", at("low"), "tmpfs", 0, NULL) == 0);
	CHECK(mount("tmpfs", at("up"), "tmpfs", 0, NULL) == 0);
	make_dir("low/tmp");
	make_file("low/tmp/lower");
	make_dir("up/upper");
	make_dir("up/work");
	make_dir("up/upper/tmp");
	make_file("up/upper/tmp/file");
	make_dir("up/upper/tmp/dir");
	make_file("up/upper/tmp/dir/file");

	// relative paths, so that no character of TMPDIR is read as an option
	if (mount("overlay", at("merged"), "overlay", 0,
			"lowerdir=low,upperdir=up/upper,workdir=up/work,userxattr,xino=off") != 0)
		perror("mount overlay");
	else {
		exercised = stat(at("merged/tmp"), &dir) == 0 && stat(at("merged/tmp/file"), &file) == 0
			&& dir.st_dev != file.st_dev;
		unmount_calls = 0;
		empty_dir(at("merged/tmp/"), NULL);
		CHECK(unmount_calls == 0);
		CHECK(!exists("merged/tmp/file"));
		CHECK(!exists("merged/tmp/lower"));
		CHECK(!exists("merged/tmp/dir"));
		CHECK(umount2(at("merged"), MNT_DETACH) == 0);
	}

	// the layers go with their tmpfs
	CHECK(umount2(at("up"), MNT_DETACH) == 0);
	CHECK(umount2(at("low"), MNT_DETACH) == 0);
	CHECK(rmdir(at("merged")) == 0);
	CHECK(rmdir(at("up")) == 0);
	CHECK(rmdir(at("low")) == 0);
	return exercised;
}

int main(int argc, char **argv)
{
	const char *tmp = getenv("TMPDIR");
	int overlay = 1;

	if (argc != 2 || (strcmp(argv[1], "fake") != 0 && strcmp(argv[1], "mounts") != 0)) {
		fprintf(stderr, "usage: %s fake|mounts\n", argv[0]);
		return 2;
	}
	fake = strcmp(argv[1], "fake") == 0;
	if (!fake && !private_mount_namespace()) {
		printf("SKIP: no private user and mount namespace: %s\n", strerror(errno));
		return 77;
	}

	if (tmp == NULL || *tmp == '\0')
		tmp = "/tmp";
	if (tmp[0] != '/' || snprintf(root, sizeof(root), "%s/darling-empty-dir.XXXXXX", tmp) >= (int)sizeof(root)
		|| mkdtemp(root) == NULL || chdir(root) != 0) {
		fprintf(stderr, "cannot create a test directory under an absolute TMPDIR\n");
		return 1;
	}

	run(0);
	run(1);
	if (!fake)
		overlay = run_overlay();

	CHECK(chdir("/") == 0);
	CHECK(rmdir(root) == 0);
	if (failures != 0)
		return 1;
	if (!overlay) {
		printf("SKIP: the other cases passed, but no overlay with differing devices\n");
		return 77;
	}
	printf("OK\n");
	return 0;
}
