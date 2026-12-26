/* SPDX-License-Identifier: GPL-3.0-only */
/* Minimal POSIX netinet/in.h for the private libSystem, written clean-room from POSIX. */
#ifndef LS_NETINET_IN_H
#define LS_NETINET_IN_H

#include <sys/socket.h>

typedef uint32_t in_addr_t;
typedef uint16_t in_port_t;

struct in_addr {
	in_addr_t s_addr;
};

struct sockaddr_in {
	uint8_t sin_len;
	sa_family_t sin_family;
	in_port_t sin_port;
	struct in_addr sin_addr;
	char sin_zero[8];
};

struct in6_addr {
	uint8_t s6_addr[16];
};

struct sockaddr_in6 {
	uint8_t sin6_len;
	sa_family_t sin6_family;
	in_port_t sin6_port;
	uint32_t sin6_flowinfo;
	struct in6_addr sin6_addr;
	uint32_t sin6_scope_id;
};

#define IPPROTO_TCP 6
#define IPPROTO_UDP 17
#define INADDR_ANY  ((in_addr_t)0x00000000)

#endif
