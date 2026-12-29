// Copyright (C) 2026 Lubos Dolezel
//
// "<file>/..namedfork/rsrc", the resource fork of a file as a path: open, read, write, mmap, dup, fork, stat, fstat,
// access, F_GETPATH, truncation, the calls that are refused, a fork larger than 64 KiB, cp in and out, and, given the
// volume of fixtures/make-classic-images.py's mfs.dsk, the forks of files on a mounted image.
//
// The expected results were read on macOS 26.7.3 and 10.14.4 (black-box observation, APFS; where the two differ this
// expects 26.7.3). This program itself has been compared with macOS only up to the calls on a symbolic link in
// reading(): the one run on macOS 26.7.3 did not return after them, and why is not known. Do not run it on a Mac.
// Writes to a fork are checked after fsync() or close(): Darling publishes them then, macOS at once.
//
// Usage: namedfork_rsrc [<mounted "MFS Test" volume or mfs.dsk>]
#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/attr.h>
#include <sys/mman.h>
#include <sys/param.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <sys/xattr.h>
#include <unistd.h>

#define RF "com.apple.ResourceFork"
#define BIG (100u * 1024)

extern char** environ;

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s (errno %d)\n", __LINE__, #cond, errno); failures++; } } while (0)
#define FAILS(call, e) do { errno = 0; long r_ = (long) (call); \
	if (r_ != -1 || errno != (e)) { printf("FAIL line %d: %s gives %ld, errno %d, not %d\n", __LINE__, #call, r_, errno, (e)); failures++; } } while (0)

static char dir[PATH_MAX];

static const char* P(const char* name)
{
	static char paths[8][PATH_MAX];
	static int next;
	char* p = paths[next++ % 8];
	snprintf(p, PATH_MAX, "%s/%s", dir, name);
	return p;
}

static const char* F(const char* name)
{
	static char paths[8][PATH_MAX];
	static int next;
	char* p = paths[next++ % 8];
	snprintf(p, PATH_MAX, "%s/%s/..namedfork/rsrc", dir, name);
	return p;
}

static void make(const char* name, const char* data)
{
	int fd = open(P(name), O_CREAT | O_TRUNC | O_WRONLY, 0644);
	CHECK(fd >= 0);
	CHECK(write(fd, data, strlen(data)) == (ssize_t) strlen(data));
	close(fd);
}

// The fork as the attribute calls give it: its length, or -1
static long attr(const char* name, void* buf, size_t size)
{
	return getxattr(P(name), RF, buf, size, 0, 0);
}

static int holds(const char* name, const void* data, size_t size)
{
	char* buf = malloc(size + 1);
	int same = attr(name, NULL, 0) == (long) size && attr(name, buf, size) == (long) size && memcmp(buf, data, size) == 0;
	free(buf);
	return same;
}

static int run(const char* from, const char* to)
{
	const char* argv[] = { "cp", from, to, NULL };
	pid_t pid;
	int status = -1;

	if (posix_spawn(&pid, "/bin/cp", NULL, NULL, (char**) argv, environ) != 0 || waitpid(pid, &status, 0) != pid)
		return -1;
	return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static void no_fork(void)
{
	struct stat st;
	int fd;

	make("a", "data");
	FAILS(stat(F("a"), &st), ENOENT);
	FAILS(lstat(F("a"), &st), ENOENT);
	FAILS(open(F("a"), O_RDONLY), ENOENT);
	FAILS(open(F("a"), O_RDWR), ENOENT);
	FAILS(access(F("a"), F_OK), ENOENT);
	FAILS(access(F("a"), R_OK | W_OK), EPERM);
	FAILS(unlink(F("a")), ENOENT);
	// O_EXCL does not refuse a fork that is not there
	make("x", "data");
	fd = open(F("x"), O_WRONLY | O_CREAT | O_EXCL, 0644);
	CHECK(fd >= 0);
	CHECK(close(fd) == 0);

	// created empty, and nothing written: no attribute appears
	fd = open(F("a"), O_RDWR | O_CREAT, 0644);
	CHECK(fd >= 0);
	CHECK(fstat(fd, &st) == 0 && st.st_size == 0);
	CHECK(close(fd) == 0);
	FAILS(attr("a", NULL, 0), ENOATTR);

	CHECK(mkdir(P("d"), 0755) == 0);
	FAILS(stat(F("d"), &st), ENOENT);
	FAILS(open(F("d"), O_RDONLY), ENOENT);
	FAILS(open(F("missing"), O_RDONLY), ENOENT);
	FAILS(open(F("missing"), O_WRONLY | O_CREAT, 0644), ENOENT);
	FAILS(stat(P("missing"), &st), ENOENT);
}

static void names(void)
{
	struct stat st;
	static const char* const bad[] = { "a/..namedfork/other", "a/..namedfork", "a/..namedfork/rsrc/",
		"a/..namedfork/rsrc/x", "a/rsrc", "a/..NAMEDFORK/RSRC", "a/..namedfork//rsrc" };

	CHECK(setxattr(P("a"), RF, "hello", 5, 0, 0) == 0);
	for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++)
	{
		errno = 0;
		if (stat(P(bad[i]), &st) != -1 || errno != ENOTDIR)
		{
			printf("FAIL stat(%s): errno %d, not ENOTDIR\n", bad[i], errno);
			failures++;
		}
	}
	CHECK(stat(P("a/./..namedfork/rsrc"), &st) == 0 && st.st_size == 5);
	CHECK(stat(P("a//..namedfork/rsrc"), &st) == 0 && st.st_size == 5);

	// a relative path
	CHECK(chdir(dir) == 0);
	CHECK(stat("a/..namedfork/rsrc", &st) == 0 && st.st_size == 5);
	int dirfd = open(dir, O_RDONLY | O_DIRECTORY);
	CHECK(chdir("/") == 0);
	int fd = openat(dirfd, "a/..namedfork/rsrc", O_RDONLY);
	CHECK(fd >= 0);
	CHECK(fstatat(dirfd, "a/..namedfork/rsrc", &st, 0) == 0 && st.st_size == 5);
	close(fd);
	close(dirfd);
}

static void reading(void)
{
	struct stat file, fork_st, fd_st;
	char buf[64], path[PATH_MAX], real[PATH_MAX];
	int fd, fd2, status;

	CHECK(stat(P("a"), &file) == 0);
	CHECK(stat(F("a"), &fork_st) == 0);
	CHECK(fork_st.st_mode == file.st_mode && fork_st.st_ino == file.st_ino && fork_st.st_nlink == file.st_nlink);
	CHECK(fork_st.st_size == 5);
	CHECK(access(F("a"), F_OK) == 0);
	FAILS(access(F("a"), R_OK), EPERM);
	FAILS(open(F("a"), O_WRONLY | O_CREAT | O_EXCL, 0644), EEXIST);
	FAILS(open(F("a"), O_RDONLY | O_DIRECTORY), ENOTDIR);

	CHECK(symlink("a", P("link")) == 0);
	CHECK(stat(F("link"), &fd_st) == 0 && fd_st.st_ino == file.st_ino);
	FAILS(lstat(F("link"), &fd_st), ENOENT);
	FAILS(fstatat(AT_FDCWD, F("link"), &fd_st, AT_SYMLINK_NOFOLLOW), ENOENT);

	fd = open(F("a"), O_RDONLY);
	CHECK(fd >= 0);
	CHECK(fstat(fd, &fd_st) == 0);
	CHECK(fd_st.st_mode == file.st_mode && fd_st.st_ino == file.st_ino && fd_st.st_size == 5);
	CHECK(read(fd, buf, sizeof(buf)) == 5 && memcmp(buf, "hello", 5) == 0);
	CHECK(lseek(fd, 1, SEEK_SET) == 1);
	FAILS(write(fd, "x", 1), EBADF);
	fd2 = dup(fd);
	CHECK(read(fd2, buf, 2) == 2 && memcmp(buf, "el", 2) == 0);
	CHECK(lseek(fd, 0, SEEK_CUR) == 3); // one offset
	close(fd2);
	void* map = mmap(NULL, 5, PROT_READ, MAP_SHARED, fd, 0);
	CHECK(map != MAP_FAILED && memcmp(map, "hello", 5) == 0);
	munmap(map, 5);
	pid_t pid = fork();
	if (pid == 0)
		_exit(pread(fd, buf, 5, 0) == 5 && memcmp(buf, "hello", 5) == 0 ? 0 : 1);
	CHECK(waitpid(pid, &status, 0) == pid && status == 0);

	CHECK(fcntl(fd, F_GETPATH, path) == 0);
	CHECK(realpath(P("a"), real) != NULL);
	strlcat(real, "/..namedfork/rsrc", sizeof(real));
	CHECK(strcmp(path, real) == 0);
	CHECK(rename(P("a"), P("renamed")) == 0);
	CHECK(fcntl(fd, F_GETPATH, path) == 0 && strstr(path, "/renamed/..namedfork/rsrc") != NULL);
	CHECK(rename(P("renamed"), P("a")) == 0);
	close(fd);
}

// Darling's own limit on open forks (macOS has none): the open beyond it fails and, asked to truncate, leaves the fork
static void open_limit(void)
{
#define MANY 200
	int fds[MANY], n = 0;

	make("many", "data");
	CHECK(setxattr(P("many"), RF, "hello", 5, 0, 0) == 0);
	while (n < MANY && (fds[n] = open(F("many"), O_RDONLY)) >= 0)
		n++;
	if (n < MANY)
	{
		CHECK(errno == ENFILE);
		FAILS(open(F("many"), O_WRONLY | O_TRUNC), ENFILE);
		CHECK(holds("many", "hello", 5));
	}
	while (n > 0)
		close(fds[--n]);
}

static void writing(void)
{
	struct stat st;
	char buf[64];
	int fd, fd2;

	make("w", "data");
	struct timeval old[2] = { { 1000000000, 0 }, { 1000000000, 0 } };
	CHECK(utimes(P("w"), old) == 0);
	fd = open(F("w"), O_WRONLY | O_CREAT, 0644);
	CHECK(fd >= 0);
	CHECK(write(fd, "hello", 5) == 5);
	CHECK(fsync(fd) == 0);
	CHECK(holds("w", "hello", 5));
	CHECK(stat(P("w"), &st) == 0 && st.st_mtime > 1000000000 && st.st_size == 4);
	CHECK(pwrite(fd, "J", 1, 0) == 1);
	CHECK(close(fd) == 0);
	CHECK(holds("w", "Jello", 5));

	fd = open(F("w"), O_WRONLY | O_APPEND);
	CHECK(write(fd, "!", 1) == 1);
	close(fd);
	CHECK(holds("w", "Jello!", 6));

	// closing a copy publishes too, and dup2() over the last one
	fd = open(F("w"), O_RDWR);
	fd2 = dup(fd);
	CHECK(write(fd, "Y", 1) == 1);
	close(fd);
	CHECK(holds("w", "Yello!", 6));
	CHECK(write(fd2, "E", 1) == 1);
	int null = open("/dev/null", O_RDONLY);
	CHECK(dup2(null, fd2) == fd2);
	CHECK(holds("w", "YEllo!", 6));
	close(fd2);
	close(null);

	// written through a mapping
	fd = open(F("w"), O_RDWR);
	char* map = mmap(NULL, 6, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	CHECK(map != MAP_FAILED);
	if (map != MAP_FAILED)
	{
		map[1] = 'e';
		munmap(map, 6);
	}
	close(fd);
	CHECK(holds("w", "Yello!", 6));

	// a descriptor that changed nothing does not put back what it read
	fd = open(F("w"), O_RDWR);
	fd2 = open(F("w"), O_RDWR);
	CHECK(write(fd2, "H", 1) == 1);
	close(fd2);
	close(fd);
	CHECK(holds("w", "Hello!", 6));

	// a child that exits
	pid_t pid = fork();
	if (pid == 0)
	{
		int c = open(F("w"), O_WRONLY);
		exit(write(c, "M", 1) == 1 ? 0 : 1);
	}
	int status;
	CHECK(waitpid(pid, &status, 0) == pid && status == 0);
	CHECK(holds("w", "Mello!", 6));

	fd = open(F("w"), O_RDWR);
	CHECK(ftruncate(fd, 3) == 0);
	CHECK(fstat(fd, &st) == 0 && st.st_size == 3);
	CHECK(fsync(fd) == 0);
	CHECK(holds("w", "Mel", 3));
	CHECK(ftruncate(fd, 6) == 0);
	CHECK(fsync(fd) == 0);
	CHECK(holds("w", "Mel\0\0\0", 6));
	CHECK(ftruncate(fd, 0) == 0);
	CHECK(close(fd) == 0);
	FAILS(attr("w", NULL, 0), ENOATTR);

	CHECK(setxattr(P("w"), RF, "hello", 5, 0, 0) == 0);
	fd = open(F("w"), O_WRONLY | O_TRUNC);
	CHECK(fd >= 0);
	CHECK(fstat(fd, &st) == 0 && st.st_size == 0);
	close(fd);
	FAILS(attr("w", NULL, 0), ENOATTR);

	// the file unlinked while its fork is open
	fd = open(F("w"), O_RDWR | O_CREAT, 0644);
	CHECK(write(fd, "gone", 4) == 4);
	CHECK(unlink(P("w")) == 0);
	CHECK(pread(fd, buf, 4, 0) == 4 && memcmp(buf, "gone", 4) == 0);
	CHECK(fstat(fd, &st) == 0 && st.st_nlink == 0);
	CHECK(close(fd) == 0);

	if (geteuid() != 0)
	{
		make("ro", "x");
		CHECK(setxattr(P("ro"), RF, "r", 1, 0, 0) == 0);
		CHECK(chmod(P("ro"), 0400) == 0);
		fd = open(F("ro"), O_RDONLY);
		CHECK(fd >= 0 && read(fd, buf, 8) == 1);
		close(fd);
		FAILS(open(F("ro"), O_WRONLY), EACCES);
		FAILS(open(F("ro"), O_RDWR), EACCES);
	}
}

static void refused(void)
{
	struct attrlist list;
	char buf[64];
	struct timeval tv[2] = { { 1000000000, 0 }, { 1000000000, 0 } };

	memset(&list, 0, sizeof(list));
	list.bitmapcount = ATTR_BIT_MAP_COUNT;
	list.commonattr = ATTR_CMN_NAME;
	make("other", "x");

	FAILS(truncate(F("a"), 0), EPERM);
	FAILS(chmod(F("a"), 0600), EPERM);
	FAILS(utimes(F("a"), tv), EPERM);
	FAILS(rename(F("a"), P("moved")), EPERM);
	FAILS(rename(P("other"), F("a")), EPERM);
	FAILS(link(F("a"), P("hard")), EPERM);
	FAILS(link(P("other"), F("a")), EPERM);
	FAILS(getattrlist(F("a"), &list, buf, sizeof(buf), 0), EPERM);
	FAILS(unlink(F("a")), ENOTSUP);

	int fd = open(F("a"), O_RDWR);
	CHECK(fd >= 0);
	FAILS(fchmod(fd, 0600), EPERM);
	FAILS(fsetxattr(fd, "user.note", "x", 1, 0, 0), EPERM);
	close(fd);
	CHECK(holds("a", "hello", 5));
}

static void large(void)
{
	unsigned char* data = malloc(BIG);
	unsigned char* back = malloc(BIG);
	struct stat st;

	for (size_t i = 0; i < BIG; i++)
		data[i] = i * 7 + i / 251;
	make("big", "x");
	int fd = open(F("big"), O_WRONLY | O_CREAT, 0644);
	CHECK(write(fd, data, BIG) == (ssize_t) BIG);
	CHECK(close(fd) == 0);
	CHECK(holds("big", data, BIG));
	CHECK(stat(F("big"), &st) == 0 && st.st_size == BIG);
	fd = open(F("big"), O_RDONLY);
	CHECK(read(fd, back, BIG) == (ssize_t) BIG && memcmp(back, data, BIG) == 0);
	close(fd);

	// cp out of a fork, and into one. macOS 26.7.3 reports "Operation not permitted" for the second, 10.14.4 not.
	CHECK(run(F("big"), P("copy")) == 0);
	CHECK(stat(P("copy"), &st) == 0 && st.st_size == BIG);
	fd = open(P("copy"), O_RDONLY);
	CHECK(read(fd, back, BIG) == (ssize_t) BIG && memcmp(back, data, BIG) == 0);
	close(fd);
	make("into", "x");
	CHECK(setxattr(P("into"), RF, "y", 1, 0, 0) == 0);
	printf("cp into a fork exits %d\n", run(P("copy"), F("into")));
	printf("fork after cp into it: %ld bytes\n", attr("into", NULL, 0));

	// shortened, the large fork leaves nothing of the old one
	fd = open(F("big"), O_RDWR);
	CHECK(ftruncate(fd, 4) == 0);
	close(fd);
	CHECK(holds("big", data, 4));
	free(data);
	free(back);
}

// A file of the image: its fork by path is what the attribute calls give
static void on_image(const char* volume, const char* name, long at_least)
{
	char file[PATH_MAX], path[PATH_MAX];
	struct stat st;

	snprintf(file, sizeof(file), "%s/%s", volume, name);
	snprintf(path, sizeof(path), "%s/..namedfork/rsrc", file);
	long size = getxattr(file, RF, NULL, 0, 0, 0);
	CHECK(size >= at_least);
	if (size < 0)
		return;
	CHECK(stat(path, &st) == 0 && st.st_size == size);
	char* want = malloc(size);
	char* got = malloc(size);
	CHECK(getxattr(file, RF, want, size, 0, 0) == size);
	int fd = open(path, O_RDONLY);
	CHECK(fd >= 0 && read(fd, got, size) == size && memcmp(want, got, size) == 0);
	close(fd);
	errno = 0;
	CHECK(open(path, O_WRONLY) == -1 && (errno == EROFS || errno == EACCES));
	free(want);
	free(got);
}

static void image(const char* arg)
{
	size_t n = strlen(arg);
	int attach = n > 4 && strcmp(arg + n - 4, ".dsk") == 0;
	const char* volume = attach ? "/Volumes/MFS Test" : arg;
	const char* argv[] = { "hdiutil", "attach", "-nobrowse", "-readonly", "-quiet", arg, NULL };
	const char* detach[] = { "hdiutil", "detach", "-quiet", volume, NULL };
	pid_t pid;
	int status = -1;

	if (attach)
		CHECK(posix_spawn(&pid, "/usr/bin/hdiutil", NULL, NULL, (char**) argv, environ) == 0
			&& waitpid(pid, &status, 0) == pid && status == 0);
	on_image(volume, "Read Me", 500);
	on_image(volume, "Big Fork", 65536);
	if (attach && posix_spawn(&pid, "/usr/bin/hdiutil", NULL, NULL, (char**) detach, environ) == 0)
		waitpid(pid, &status, 0);
}

int main(int argc, char** argv)
{
	char pattern[] = "/tmp/namedfork.XXXXXX";

	setvbuf(stdout, NULL, _IONBF, 0);
	umask(022);
	if (mkdtemp(pattern) == NULL || realpath(pattern, dir) == NULL)
	{
		printf("FAIL no directory in /tmp\n");
		return 1;
	}

	no_fork();
	names();
	reading();
	refused();
	writing();
	open_limit();
	large();
	if (argc > 1)
		image(argv[1]);

	const char* rm[] = { "rm", "-rf", pattern, NULL };
	pid_t pid;
	if (posix_spawn(&pid, "/bin/rm", NULL, NULL, (char**) rm, environ) == 0)
		waitpid(pid, NULL, 0);
	printf(failures ? "%d failures\n" : "PASS\n", failures);
	return failures != 0;
}
