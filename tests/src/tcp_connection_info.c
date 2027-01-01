// Copyright (C) 2026 Lubos Dolezel
//
// getsockopt(IPPROTO_TCP, TCP_CONNECTION_INFO), <netinet/tcp.h>: the state of a TCP connection, on a loopback
// connection of this process. Numbers that depend on the system (windows, times) are only checked for plausibility.
// The same source passes on macOS 27.3 (arm64).
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <netinet/tcp_fsm.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s (errno %d)\n", __LINE__, #cond, errno); failures++; } } while (0)

static struct tcp_connection_info info(int fd)
{
	struct tcp_connection_info i;
	socklen_t size = sizeof(i);
	memset(&i, 0xaa, sizeof(i));
	CHECK(getsockopt(fd, IPPROTO_TCP, TCP_CONNECTION_INFO, &i, &size) == 0);
	CHECK(size == sizeof(i));
	return i;
}

// The other side's packets take a moment, also on the loopback interface.
static int reaches_state(int fd, int state)
{
	for (int i = 0; i < 100; i++) {
		if (info(fd).tcpi_state == state)
			return 1;
		usleep(20000);
	}
	return 0;
}

static void cannot_be_set(int fd, int error)
{
	const struct tcp_connection_info i = { 0 };
	errno = 0;
	CHECK(setsockopt(fd, IPPROTO_TCP, TCP_CONNECTION_INFO, &i, sizeof(i)) == -1);
	CHECK(errno == error);
	errno = 0;
	CHECK(setsockopt(fd, IPPROTO_TCP, TCP_CONNECTION_INFO, NULL, 0) == -1);
	CHECK(errno == error);
	errno = 0;
	CHECK(setsockopt(fd, IPPROTO_TCP, TCP_CONNECTION_INFO, NULL, sizeof(i)) == -1);
	CHECK(errno == EFAULT);
}

static void fails_with(int fd, int error)
{
	struct tcp_connection_info i;
	socklen_t size = sizeof(i);
	errno = 0;
	CHECK(getsockopt(fd, IPPROTO_TCP, TCP_CONNECTION_INFO, &i, &size) == -1);
	CHECK(errno == error);
	errno = 0;
	CHECK(getsockopt(fd, IPPROTO_TCP, TCP_CONNECTION_INFO, NULL, &size) == -1);
	CHECK(errno == error);
	// A missing length counts once the descriptor is a socket, before its kind does
	errno = 0;
	CHECK(getsockopt(fd, IPPROTO_TCP, TCP_CONNECTION_INFO, &i, NULL) == -1);
	CHECK(errno == (error == EBADF || error == ENOTSOCK ? error : EFAULT));
	cannot_be_set(fd, error);
}

static void connection(int family)
{
	struct sockaddr_in6 in6 = { .sin6_len = sizeof(in6), .sin6_family = AF_INET6, .sin6_addr = IN6ADDR_LOOPBACK_INIT };
	struct sockaddr_in in = { .sin_len = sizeof(in), .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
	struct sockaddr* address = family == AF_INET ? (struct sockaddr*)&in : (struct sockaddr*)&in6;
	socklen_t size = address->sa_len;
	const int listener = socket(family, SOCK_STREAM, 0), client = socket(family, SOCK_STREAM, 0);

	CHECK(info(client).tcpi_state == TCPS_CLOSED);
	if (bind(listener, address, size) != 0) {
		printf("no loopback address for family %d\n", family);
		CHECK(family != AF_INET);
		close(listener);
		close(client);
		return;
	}
	CHECK(listen(listener, 1) == 0);
	CHECK(info(listener).tcpi_state == TCPS_LISTEN);
	CHECK(getsockname(listener, address, &size) == 0);
	CHECK(connect(client, address, size) == 0);
	const int server = accept(listener, NULL, NULL);
	CHECK(server >= 0);

	struct tcp_connection_info c = info(client);
	CHECK(c.tcpi_state == TCPS_ESTABLISHED);
	CHECK(c.tcpi_maxseg >= 512 && c.tcpi_maxseg <= 65535);
	CHECK(c.tcpi_snd_cwnd >= c.tcpi_maxseg); // bytes, not segments
	CHECK(c.tcpi_snd_ssthresh > 65535); // nothing was lost yet
	CHECK(c.tcpi_txbytes == 0 && c.tcpi_rxbytes == 0 && c.tcpi_txpackets == 0);
	CHECK(c.tcpi_srtt < 1000 && c.tcpi_rto < 60000); // milliseconds

	char data[1000] = { 0 };
	for (int i = 0; i < 20; i++) {
		CHECK(write(client, data, sizeof(data)) == sizeof(data));
		for (size_t n = 0; n < sizeof(data);) {
			const ssize_t got = read(server, data, sizeof(data) - n);
			if (got <= 0) {
				CHECK(got > 0);
				break;
			}
			n += got;
		}
	}
	usleep(50000); // for the last acknowledgement
	c = info(client);
	const struct tcp_connection_info s = info(server);
	CHECK(c.tcpi_txbytes - c.tcpi_txretransmitbytes == 20 * sizeof(data) && c.tcpi_rxbytes == 0);
	CHECK(s.tcpi_rxbytes == 20 * sizeof(data) && s.tcpi_txbytes == 0);
	CHECK(c.tcpi_txpackets >= 1 && s.tcpi_rxpackets >= 1);
	CHECK(c.tcpi_snd_sbbytes == 0);

	// A buffer of another size: at most the structure is stored
	unsigned char buffer[sizeof(c) + 8];
	memset(buffer, 0xaa, sizeof(buffer));
	size = 1;
	CHECK(getsockopt(client, IPPROTO_TCP, TCP_CONNECTION_INFO, buffer, &size) == 0);
	CHECK(size == 1 && buffer[0] == TCPS_ESTABLISHED && buffer[1] == 0xaa);
	size = sizeof(buffer);
	CHECK(getsockopt(client, IPPROTO_TCP, TCP_CONNECTION_INFO, buffer, &size) == 0);
	CHECK(size == sizeof(c) && buffer[sizeof(c)] == 0xaa);
	CHECK(getsockopt(client, IPPROTO_TCP, TCP_CONNECTION_INFO, NULL, &size) == 0);
	CHECK(size == 0);
	errno = 0;
	CHECK(getsockopt(client, IPPROTO_TCP, TCP_CONNECTION_INFO, buffer, NULL) == -1);
	CHECK(errno == EFAULT);
	cannot_be_set(client, ENOPROTOOPT);

	CHECK(shutdown(client, SHUT_WR) == 0);
	CHECK(reaches_state(client, TCPS_FIN_WAIT_2));
	CHECK(reaches_state(server, TCPS_CLOSE_WAIT));
	close(server);
	close(client);
	close(listener);
}

int main(void)
{
	connection(AF_INET);
	connection(AF_INET6);

	const int udp = socket(AF_INET, SOCK_DGRAM, 0), local = socket(AF_UNIX, SOCK_STREAM, 0);
	int ends[2];
	CHECK(pipe(ends) == 0);
	fails_with(udp, EINVAL);
	fails_with(local, EOPNOTSUPP);
	fails_with(ends[0], ENOTSOCK);
	close(local);
	fails_with(local, EBADF);

	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures != 0;
}
