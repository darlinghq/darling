// Copyright (C) 2026 Lubos Dolezel
//
// Exercise the normal Mach calls with either the shared RPC lane or the
// existing socket. The same executable measures both transport variants.
#include <fcntl.h>
#include <mach/mach.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/fileport.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define CHECK(condition) do { \
	if (!(condition)) { \
		fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
		exit(EXIT_FAILURE); \
	} \
} while (0)

static unsigned ring_mappings(unsigned long long* last_inode)
{
	FILE* maps = fopen("/Volumes/SystemRoot/proc/self/maps", "r");
	CHECK(maps);
	unsigned count = 0;
	char line[1024];
	while (fgets(line, sizeof(line), maps)) {
		if (strstr(line, "/memfd:darling-rpc-ring ")) {
			++count;
			if (last_inode) {
				CHECK(sscanf(line, "%*s %*s %*s %*s %llu", last_inode) == 1);
			}
		}
	}
	CHECK(!ferror(maps));
	CHECK(fclose(maps) == 0);
	return count;
}

static unsigned ring_count(void)
{
	return ring_mappings(NULL);
}

static void drop_port(mach_port_t port)
{
	CHECK(MACH_PORT_VALID(port));
	CHECK(mach_port_deallocate(mach_task_self(), port) == KERN_SUCCESS);
}

static void use_lane(void)
{
	mach_port_t host = mach_host_self();
	mach_port_t thread = mach_thread_self();
	drop_port(host);
	drop_port(thread);
}

static void* worker(void* argument)
{
	unsigned expected = *(const unsigned*)argument;
	use_lane();
	CHECK(ring_count() == expected);
	return NULL;
}

static void fileport_roundtrip(void)
{
	int fd = open("/dev/null", O_RDONLY);
	CHECK(fd >= 0);
	fileport_t port;
	CHECK(fileport_makeport(fd, &port) == 0);
	CHECK(close(fd) == 0);
	fd = fileport_makefd(port);
	CHECK(fd >= 0);
	char ignored;
	CHECK(read(fd, &ignored, sizeof(ignored)) == 0);
	CHECK(close(fd) == 0);
	drop_port(port);
}

static void wait_clean(pid_t child)
{
	int status;
	CHECK(waitpid(child, &status, 0) == child);
	CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
}

static double collect_port_calls(void)
{
	enum { calls = 12000 };
	mach_port_t ports[calls];
	struct timespec start, finish;
	CHECK(clock_gettime(CLOCK_MONOTONIC, &start) == 0);
	for (size_t i = 0; i < calls; ++i) {
		ports[i] = mach_thread_self();
	}
	CHECK(clock_gettime(CLOCK_MONOTONIC, &finish) == 0);
	for (size_t i = 0; i < calls; ++i) {
		drop_port(ports[i]);
	}
	return (1e9 * (finish.tv_sec - start.tv_sec) + finish.tv_nsec - start.tv_nsec) / calls;
}

int main(int argc, char** argv)
{
	CHECK(argc >= 2 && argc <= 4);
	unsigned expected = strcmp(argv[1], "ring") == 0;
	CHECK(expected || strcmp(argv[1], "socket") == 0);
	CHECK(ring_count() <= expected);
	use_lane();
	CHECK(ring_count() == expected);
	fileport_roundtrip();
	if (argc == 3) {
		CHECK(strcmp(argv[2], "shutdown-child") == 0);
		puts("READY");
		CHECK(fflush(stdout) == 0);
		for (;;) {
			use_lane();
		}
	}
	if (argc == 4) {
		CHECK(strcmp(argv[2], "exec-child") == 0);
		if (expected) {
			unsigned long long inode = 0;
			CHECK(ring_mappings(&inode) == 1);
			CHECK(inode != strtoull(argv[3], NULL, 10));
		}
		return 0;
	}

	pthread_t thread;
	unsigned worker_expected = expected * 2;
	CHECK(pthread_create(&thread, NULL, worker, &worker_expected) == 0);
	CHECK(pthread_join(thread, NULL) == 0);
	CHECK(ring_count() == expected);

	unsigned long long parent_inode = 0;
	CHECK(ring_mappings(&parent_inode) == expected);
	pid_t child = fork();
	CHECK(child >= 0);
	if (child == 0) {
		CHECK(ring_count() <= expected);
		use_lane();
		CHECK(ring_count() == expected);
		unsigned long long inode = 0;
		CHECK(ring_mappings(&inode) == expected);
		CHECK(!expected || inode != parent_inode);
		char previous[32];
		snprintf(previous, sizeof(previous), "%llu", inode);
		execl(argv[0], argv[0], argv[1], "exec-child", previous, NULL);
		perror("exec");
		_exit(1);
	}
	wait_clean(child);
	CHECK(ring_count() == expected);

	for (unsigned i = 0; i < 5; ++i) {
		printf("%s mach_thread_self mean %.0f ns/call\n", argv[1], collect_port_calls());
	}
	CHECK(ring_count() == expected);
	puts("PASS");
	return 0;
}
