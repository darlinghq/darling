// Copyright (C) 2026 Lubos Dolezel
//
// kqueue(2): EVFILT_READ|EV_CLEAR on a UDP socket. Datagrams that arrive after
// the event was retrieved raise the event again, whether the reader drained the
// receive queue (until EWOULDBLOCK) or read only part of it.
// The program passes unchanged on macOS 27.0.1.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/event.h>
#include <sys/time.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static int g_rx, g_tx, g_kq;
static struct sockaddr_in g_addr;

static void setup(void)
{
	if (g_rx > 0) { close(g_rx); close(g_tx); close(g_kq); }
	g_rx = socket(AF_INET, SOCK_DGRAM, 0);
	g_tx = socket(AF_INET, SOCK_DGRAM, 0);
	memset(&g_addr, 0, sizeof(g_addr));
	g_addr.sin_family = AF_INET;
	g_addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	CHECK(bind(g_rx, (struct sockaddr *) &g_addr, sizeof(g_addr)) == 0);
	socklen_t len = sizeof(g_addr);
	getsockname(g_rx, (struct sockaddr *) &g_addr, &len);
	fcntl(g_rx, F_SETFL, fcntl(g_rx, F_GETFL) | O_NONBLOCK);
	g_kq = kqueue();
	struct kevent ev;
	EV_SET(&ev, g_rx, EVFILT_READ, EV_ADD | EV_CLEAR, 0, 0, NULL);
	CHECK(kevent(g_kq, &ev, 1, NULL, 0, NULL) == 0);
}

static void send_n(int n)
{
	for (int i = 0; i < n; i++)
		CHECK(sendto(g_tx, "x", 1, 0, (struct sockaddr *) &g_addr, sizeof(g_addr)) == 1);
}

// Waits up to ms milliseconds for the event; returns 1 if it fired.
static int wait_event(int ms, long *data)
{
	struct kevent out;
	struct timespec ts = { ms / 1000, (ms % 1000) * 1000000L };
	int n = kevent(g_kq, NULL, 0, &out, 1, &ts);
	if (n == 1 && data)
		*data = (long) out.data;
	return n == 1 && out.filter == EVFILT_READ && (int) out.ident == g_rx;
}

static int read_n(int max)
{
	char b[16];
	int n = 0;
	while (n < max && recv(g_rx, b, sizeof(b), 0) > 0)
		n++;
	return n;
}

int main(void)
{
	long data = 0;

	// A: burst, event, drain to EWOULDBLOCK, one more datagram retriggers.
	setup();
	send_n(3);
	usleep(50000);
	CHECK(wait_event(1000, &data));
	printf("A first event data=%ld\n", data);
	CHECK(read_n(100) == 3);
	CHECK(!wait_event(200, NULL));
	send_n(1);
	CHECK(wait_event(1000, &data));
	printf("A retrigger after drain: data=%ld\n", data);
	CHECK(read_n(100) == 1);

	// B: burst, event, read only one datagram, a new datagram retriggers.
	setup();
	send_n(3);
	usleep(50000);
	CHECK(wait_event(1000, NULL));
	CHECK(read_n(1) == 1);
	send_n(1);
	int fired = wait_event(1000, &data);
	printf("B retrigger after partial read: %d data=%ld\n", fired, data);
	CHECK(fired);
	CHECK(read_n(100) == 3);

	// C: repeated cycles of "event, read everything" while a sender keeps
	// sending: every datagram is eventually reported and nothing stays queued.
	setup();
	int received = 0, sent = 0;
	for (int round = 0; round < 50; round++) {
		int burst = 1 + round % 7;
		send_n(burst);
		sent += burst;
		if (wait_event(1000, NULL))
			received += read_n(100);
		else
			printf("C round %d: no event with %d datagrams sent\n", round, burst);
	}
	printf("C sent=%d received=%d\n", sent, received);
	CHECK(received == sent);

	// D: after a partial read, an intervening wait does not lose the edge for
	// the next datagram.
	setup();
	send_n(2);
	usleep(50000);
	CHECK(wait_event(1000, NULL));
	CHECK(read_n(1) == 1);
	// A subsequent send, even after a wait that saw nothing, must wake the waiter.
	wait_event(100, NULL);
	send_n(1);
	CHECK(wait_event(1000, NULL));

	printf(g_failures ? "FAILED (%d)\n" : "PASSED\n", g_failures);
	return g_failures != 0;
}
