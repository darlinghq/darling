/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * select(2) on TCP sockets that never connected, and on a descriptor another thread closes. Expected results as
 * observed on macOS 26.7.3:
 *  - a TCP socket that is not connected (fresh, or bound but not listening) is neither readable nor writable;
 *  - a select() that waits on a descriptor which another thread closes fails with EBADF;
 *  - connected and listening sockets keep working: a listener is readable when a connection waits, a connected
 *    socket is writable and becomes readable when data arrives.
 * select() also must not touch memory after sets that are only as large as nfds needs (no Darwin requirement
 * makes them fd_set-sized), not even while it waits for a never-connected socket to be closed.
 * Before the change Linux's answer (readable and writable at once) was passed on.
 */
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/select.h>
#include <fcntl.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s (errno %d)\n", __LINE__, #cond, errno); failures++; } } while (0)

static void* closer(void* arg)
{
	usleep(200000);
	close((int) (long) arg);
	return NULL;
}

static long elapsed_ms(struct timespec a, struct timespec b)
{
	return (b.tv_sec - a.tv_sec) * 1000 + (b.tv_nsec - a.tv_nsec) / 1000000;
}

int main(void)
{
	struct timeval tv;
	fd_set rf, wf;

	// fresh TCP socket: neither readable nor writable
	int s = socket(AF_INET, SOCK_STREAM, 0);
	CHECK(s >= 0);
	FD_ZERO(&rf);
	FD_ZERO(&wf);
	FD_SET(s, &rf);
	FD_SET(s, &wf);
	tv.tv_sec = 0;
	tv.tv_usec = 100000;
	CHECK(select(s + 1, &rf, &wf, NULL, &tv) == 0);
	CHECK(!FD_ISSET(s, &rf) && !FD_ISSET(s, &wf));

	// a closed-by-another-thread descriptor ends the wait with EBADF, well before the timeout
	FD_ZERO(&rf);
	FD_SET(s, &rf);
	tv.tv_sec = 5;
	tv.tv_usec = 0;
	pthread_t t;
	CHECK(pthread_create(&t, NULL, closer, (void*) (long) s) == 0);
	struct timespec a, b;
	clock_gettime(CLOCK_MONOTONIC, &a);
	int r = select(s + 1, &rf, NULL, NULL, &tv);
	int e = errno;
	clock_gettime(CLOCK_MONOTONIC, &b);
	CHECK(r == -1 && e == EBADF);
	CHECK(elapsed_ms(a, b) < 3000);
	pthread_join(t, NULL);

	// bound but not listening: not readable
	s = socket(AF_INET, SOCK_STREAM, 0);
	struct sockaddr_in sa;
	memset(&sa, 0, sizeof sa);
	sa.sin_len = sizeof sa;
	sa.sin_family = AF_INET;
	sa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	CHECK(bind(s, (struct sockaddr*) &sa, sizeof sa) == 0);
	FD_ZERO(&rf);
	FD_SET(s, &rf);
	tv.tv_sec = 0;
	tv.tv_usec = 100000;
	CHECK(select(s + 1, &rf, NULL, NULL, &tv) == 0);
	CHECK(!FD_ISSET(s, &rf));

	// listening and connected sockets
	CHECK(listen(s, 4) == 0);
	socklen_t len = sizeof sa;
	CHECK(getsockname(s, (struct sockaddr*) &sa, &len) == 0);
	FD_ZERO(&rf);
	FD_SET(s, &rf);
	tv.tv_sec = 0;
	tv.tv_usec = 50000;
	CHECK(select(s + 1, &rf, NULL, NULL, &tv) == 0); // nothing waiting yet
	int c = socket(AF_INET, SOCK_STREAM, 0);
	CHECK(connect(c, (struct sockaddr*) &sa, sizeof sa) == 0);
	FD_ZERO(&rf);
	FD_SET(s, &rf);
	tv.tv_sec = 2;
	tv.tv_usec = 0;
	CHECK(select(s + 1, &rf, NULL, NULL, &tv) == 1 && FD_ISSET(s, &rf));
	int d = accept(s, NULL, NULL);
	CHECK(d >= 0);
	FD_ZERO(&rf);
	FD_ZERO(&wf);
	FD_SET(c, &rf);
	FD_SET(c, &wf);
	tv.tv_sec = 1;
	tv.tv_usec = 0;
	CHECK(select(c + 1, &rf, &wf, NULL, &tv) == 1 && FD_ISSET(c, &wf) && !FD_ISSET(c, &rf));
	CHECK(write(d, "x", 1) == 1);
	FD_ZERO(&rf);
	FD_SET(c, &rf);
	tv.tv_sec = 2;
	tv.tv_usec = 0;
	CHECK(select(c + 1, &rf, NULL, NULL, &tv) == 1 && FD_ISSET(c, &rf));

	// a never-connected socket in the same set as a ready descriptor: only the ready one is reported
	int u = socket(AF_INET, SOCK_STREAM, 0);
	int hi = c > u ? c : u;
	FD_ZERO(&rf);
	FD_SET(c, &rf);
	FD_SET(u, &rf);
	tv.tv_sec = 1;
	tv.tv_usec = 0;
	CHECK(select(hi + 1, &rf, NULL, NULL, &tv) == 1 && FD_ISSET(c, &rf) && !FD_ISSET(u, &rf));

	// sets exactly as large as nfds needs, with every lower descriptor taken: nothing after them is written while
	// select() waits on a never-connected socket that another thread closes
	{
		enum { NFDS = 64 };
		int fds[NFDS], nopen = 0;
		int z;
		while ((z = open("/dev/null", O_RDONLY)) >= 0 && z < NFDS - 1)
			fds[nopen++] = z;
		if (z >= 0)
			close(z);
		int x = socket(AF_INET, SOCK_STREAM, 0);
		CHECK(x >= 0);
		CHECK(dup2(x, NFDS - 1) == NFDS - 1);
		close(x);
		x = NFDS - 1;
		size_t bytes = NFDS / 8;
		unsigned char* set = malloc(bytes + 32);
		memset(set, 0, bytes);
		memset(set + bytes, 0xa5, 32);
		((fd_set*) set)->fds_bits[x / 32] |= 1u << (x % 32);
		tv.tv_sec = 5;
		tv.tv_usec = 0;
		CHECK(pthread_create(&t, NULL, closer, (void*) (long) x) == 0);
		r = select(NFDS, (fd_set*) set, NULL, NULL, &tv);
		e = errno;
		CHECK(r == -1 && e == EBADF);
		pthread_join(t, NULL);
		int intact = 1;
		for (int i = 0; i < 32; i++)
			intact &= set[bytes + i] == 0xa5;
		CHECK(intact);
		free(set);
		for (int i = 0; i < nopen; i++)
			close(fds[i]);
	}

	close(u);
	close(c);
	close(d);
	close(s);
	printf(failures ? "FAILED %d\n" : "ALL PASSED\n", failures);
	return failures != 0;
}
