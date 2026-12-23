/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

// Darwin file, descriptor, process identity, sleep, poll and socket calls whose
// Linux AArch64 system calls the ARM64 backend forwards. Run it from a writable
// current directory.

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/un.h>
#include <sys/utsname.h>
#include <time.h>
#include <unistd.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s (errno %d)\n", __LINE__, #c, errno); failures++; } } while (0)

static void check_paths(const char* dir)
{
	char path[1024], other[1024], target[1024];
	struct stat st;

	CHECK(mkdir(dir, 0755) == 0);
	CHECK(mkdir(dir, 0755) == -1 && errno == EEXIST);
	snprintf(path, sizeof(path), "%s/file", dir);
	int fd = open(path, O_CREAT | O_RDWR, 0644);
	CHECK(fd >= 0);
	CHECK(write(fd, "0123456789", 10) == 10);
	CHECK(fsync(fd) == 0);
	CHECK(ftruncate(fd, 4) == 0 && truncate(path, 6) == 0);
	CHECK(stat(path, &st) == 0 && st.st_size == 6);

	CHECK(fchmod(fd, 0600) == 0 && stat(path, &st) == 0 && (st.st_mode & 0777) == 0600);
	CHECK(chmod(path, 0640) == 0 && stat(path, &st) == 0 && (st.st_mode & 0777) == 0640);
	CHECK(fchown(fd, getuid(), getgid()) == 0 && chown(path, getuid(), getgid()) == 0);

	struct timeval times[2] = { { 1000000000, 0 }, { 1100000000, 0 } };
	CHECK(utimes(path, times) == 0 && stat(path, &st) == 0 && st.st_mtimespec.tv_sec == 1100000000);
	struct timespec stamps[2] = { { 1200000000, 0 }, { 1300000000, 0 } };
	CHECK(futimens(fd, stamps) == 0 && fstat(fd, &st) == 0 && st.st_mtimespec.tv_sec == 1300000000);
	CHECK(close(fd) == 0);

	snprintf(other, sizeof(other), "%s/renamed", dir);
	CHECK(rename(path, other) == 0 && access(path, F_OK) == -1 && errno == ENOENT);
	CHECK(link(other, path) == 0 && stat(path, &st) == 0 && st.st_nlink == 2);
	CHECK(unlink(path) == 0);
	CHECK(symlink("renamed", path) == 0);
	CHECK(readlink(path, target, sizeof(target)) == 7 && memcmp(target, "renamed", 7) == 0);
	CHECK(lstat(path, &st) == 0 && S_ISLNK(st.st_mode));
	CHECK(unlink(path) == 0 && unlink(other) == 0);

	snprintf(path, sizeof(path), "%s/fifo", dir);
	CHECK(mkfifo(path, 0600) == 0 && stat(path, &st) == 0 && S_ISFIFO(st.st_mode));
	CHECK(unlink(path) == 0);

	struct statfs fs;
	CHECK(statfs(dir, &fs) == 0 && fs.f_bsize > 0);

	char cwd[1024], inside[1024];
	CHECK(getcwd(cwd, sizeof(cwd)) != NULL);
	int here = open(".", O_RDONLY | O_DIRECTORY);
	CHECK(here >= 0);
	CHECK(chdir(dir) == 0 && getcwd(inside, sizeof(inside)) != NULL && strcmp(inside, cwd) != 0);
	CHECK(fchdir(here) == 0 && getcwd(inside, sizeof(inside)) != NULL && strcmp(inside, cwd) == 0);
	CHECK(close(here) == 0);

	CHECK(rmdir(dir) == 0 && rmdir(dir) == -1 && errno == ENOENT);
	CHECK(mkdir("/nonexistent-darling-dir/child", 0755) == -1 && errno == ENOENT);
}

static void check_process(void)
{
	mode_t old = umask(022);
	CHECK(umask(old) == 022);
	CHECK(getppid() > 0);
	CHECK(getuid() == geteuid() && getgid() == getegid());

	struct utsname name;
	CHECK(uname(&name) == 0 && name.sysname[0] && name.nodename[0]);
	struct rusage usage;
	CHECK(getrusage(RUSAGE_SELF, &usage) == 0);

	errno = 0;
	getpriority(PRIO_PROCESS, 0);
	CHECK(errno == 0);
	CHECK(setpriority(PRIO_PROCESS, 0, 1) == 0);

	struct timespec start, end, pause = { 0, 20000000 };
	clock_gettime(CLOCK_MONOTONIC, &start);
	CHECK(nanosleep(&pause, NULL) == 0);
	clock_gettime(CLOCK_MONOTONIC, &end);
	CHECK((end.tv_sec - start.tv_sec) * 1000000000L + (end.tv_nsec - start.tv_nsec) >= 20000000);
	struct timespec bad = { 0, 1000000000 };
	CHECK(nanosleep(&bad, NULL) == -1 && errno == EINVAL);
}

static void check_sockets(const char* socket_path)
{
	int server = socket(AF_UNIX, SOCK_STREAM, 0);
	CHECK(server >= 0);
	struct sockaddr_un address = { .sun_family = AF_UNIX };
	strncpy(address.sun_path, socket_path, sizeof(address.sun_path) - 1);
	address.sun_len = SUN_LEN(&address);
	unlink(socket_path);
	CHECK(bind(server, (struct sockaddr*)&address, sizeof(address)) == 0);
	CHECK(listen(server, 1) == 0);

	struct sockaddr_un bound;
	socklen_t size = sizeof(bound);
	CHECK(getsockname(server, (struct sockaddr*)&bound, &size) == 0 && bound.sun_family == AF_UNIX &&
		strstr(bound.sun_path, strrchr(socket_path, '/')));

	int value = 65536;
	CHECK(setsockopt(server, SOL_SOCKET, SO_RCVBUF, &value, sizeof(value)) == 0);
	value = 0;
	size = sizeof(value);
	CHECK(getsockopt(server, SOL_SOCKET, SO_RCVBUF, &value, &size) == 0 && size == sizeof(value) && value > 0);
	size = sizeof(value);
	CHECK(getsockopt(server, SOL_SOCKET, SO_TYPE, &value, &size) == 0 && value == SOCK_STREAM);

	struct pollfd idle = { .fd = server, .events = POLLIN };
	CHECK(poll(&idle, 1, 0) == 0 && idle.revents == 0);

	int client = socket(AF_UNIX, SOCK_STREAM, 0);
	CHECK(client >= 0 && connect(client, (struct sockaddr*)&address, sizeof(address)) == 0);
	CHECK(poll(&idle, 1, 1000) == 1 && (idle.revents & POLLIN));
	int accepted = accept(server, NULL, NULL);
	CHECK(accepted >= 0);
	size = sizeof(bound);
	CHECK(getpeername(client, (struct sockaddr*)&bound, &size) == 0 && bound.sun_family == AF_UNIX &&
		strstr(bound.sun_path, strrchr(socket_path, '/')));

	CHECK(write(client, "ping", 4) == 4);
	struct pollfd readable = { .fd = accepted, .events = POLLIN };
	CHECK(poll(&readable, 1, 1000) == 1 && (readable.revents & POLLIN));
	CHECK(shutdown(client, SHUT_WR) == 0);
	char buffer[8];
	CHECK(read(accepted, buffer, sizeof(buffer)) == 4 && read(accepted, buffer, sizeof(buffer)) == 0);

	CHECK(close(accepted) == 0 && close(client) == 0 && close(server) == 0);
	CHECK(unlink(socket_path) == 0);
	CHECK(getsockname(-1, (struct sockaddr*)&bound, &size) == -1 && errno == EBADF);
}

int main(void)
{
	char dir[64], socket_path[64];
	snprintf(dir, sizeof(dir), "dynarmic-files-%d", getpid());
	snprintf(socket_path, sizeof(socket_path), "/tmp/dynarmic-socket-%d", getpid());
	check_paths(dir);
	check_process();
	check_sockets(socket_path);
	if (!failures)
		puts("PASS");
	return failures != 0;
}
