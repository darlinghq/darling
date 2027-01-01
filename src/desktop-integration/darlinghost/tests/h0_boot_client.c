// SPDX-License-Identifier: GPL-3.0-only
// h0_boot_client, a guest of dh-run for h0_bootstrap.sh: raw CONNECT, PING and DISCONNECT on the service that machsrv gives it, no client library.
//   hold READY GO OUT   connects, creates READY, waits for the file GO (20 s at most), then asks the service PING and CONNECT again and writes
//                       "ping=ST connect=ST pv=DH_PROVIDER_PIDVERSION sigpipe=default|ignored|handler" to OUT, disconnects and ends. ST: 0 ok, -11 the provider is gone, -99 nothing came within 1 s.
//   loop N OUT READY    creates READY, then N times (5 ms apart): connect, disconnect; writes one status per line to OUT.
#include "dh_bootstrap_raw.h"
#include "dh_proto.h"
#include "darlinghost.h"
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <servers/bootstrap.h>

static union { mach_msg_header_t h; char b[1024]; } B;

static mach_port_t newport(int send)
{
	mach_port_t p = MACH_PORT_NULL;
	mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &p);
	if (send) mach_port_insert_right(mach_task_self(), p, p, MACH_MSG_TYPE_MAKE_SEND);
	return p;
}
// Sends what is in B to `to` with a reply port and waits at most 1 s. 0 when an answer came (in B), -11 when the port is dead or the kernel's
// send-once notice came instead, -99 when nothing came.
static int call(mach_port_t to, int32_t id, uint32_t size, uint32_t bits)
{
	mach_port_t rp = newport(0); int st;
	B.h.msgh_bits = bits | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE);
	B.h.msgh_remote_port = to; B.h.msgh_local_port = rp; B.h.msgh_size = size; B.h.msgh_id = id;
	kern_return_t kr = mach_msg(&B.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, size, 0, 0, 1000, 0);
	if (kr == MACH_SEND_INVALID_DEST) st = -11;
	else if (kr) st = -99;
	else {
		kr = mach_msg(&B.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof B, rp, 1000, 0);
		st = kr ? -99 : B.h.msgh_id == MACH_NOTIFY_SEND_ONCE ? -11 : 0;
	}
	mach_port_mod_refs(mach_task_self(), rp, MACH_PORT_RIGHT_RECEIVE, -1);
	return st;
}
// CONNECT: the provider's status (0, or DH_E_...), -11 as call(), -99. *conn is the connection port on success.
static int connect_to(mach_port_t svc, mach_port_t *conn)
{
	mach_port_t cp = newport(1);
	dh_msg_connect *q = (dh_msg_connect *)&B; memset(&B, 0, sizeof B); q->b.msgh_descriptor_count = 1;
	q->client = (mach_msg_port_descriptor_t){ .name = cp, .disposition = MACH_MSG_TYPE_COPY_SEND, .type = MACH_MSG_PORT_DESCRIPTOR };
	q->body = (dh_connect_body){ DH_API_VERSION, 0 };
	int st = call(svc, DH_MSG_CONNECT, sizeof *q, MACH_MSGH_BITS_COMPLEX);
	if (st) return st;
	dh_msg_connect_reply *p = (dh_msg_connect_reply *)&B;
	if (B.h.msgh_id != DH_MSG_CONNECT_REPLY || B.h.msgh_size < sizeof *p) return -99;
	*conn = p->conn.name;
	return p->body.status;
}
static void disconnect(mach_port_t conn)
{
	if (!MACH_PORT_VALID(conn)) return;
	memset(&B, 0, sizeof B); B.h.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0); B.h.msgh_remote_port = conn; B.h.msgh_size = 24; B.h.msgh_id = DH_MSG_DISCONNECT;
	mach_msg(&B.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, 24, 0, 0, 1000, 0);
}
static void touch(const char *f) { close(open(f, O_CREAT | O_WRONLY, 0644)); }

int main(int argc, char **argv)
{
	mach_port_t svc = MACH_PORT_NULL, conn = MACH_PORT_NULL;
	if (argc < 5 || dh_bs_look_up(bootstrap_port, "org.darlinghq.host", &svc)) return 2;
	if (!strcmp(argv[1], "hold")) {
		int c = connect_to(svc, &conn);
		if (c) return 3;
		touch(argv[2]);
		for (int i = 0; i < 400 && access(argv[3], F_OK); i++) usleep(50000);
		int ping = call(svc, DH_MSG_PING, sizeof(dh_msg_ping), 0);
		mach_port_t c2 = MACH_PORT_NULL; int again = connect_to(svc, &c2);
		FILE *f = fopen(argv[4], "w"); if (f) { struct sigaction pa; sigaction(SIGPIPE, 0, &pa); const char *pv = getenv("DH_PROVIDER_PIDVERSION"); fprintf(f, "ping=%d connect=%d pv=%s sigpipe=%s\n", ping, again, pv ? pv : "-", pa.sa_handler == SIG_DFL ? "default" : pa.sa_handler == SIG_IGN ? "ignored" : "handler"); fclose(f); }
		disconnect(conn);
		return 0;
	}
	if (!strcmp(argv[1], "loop")) {
		int n = atoi(argv[2]); FILE *f = fopen(argv[3], "w"); if (!f) return 2;
		touch(argv[4]);
		for (int i = 0; i < n; i++) { conn = MACH_PORT_NULL; int st = connect_to(svc, &conn); fprintf(f, "%d\n", st); fflush(f); if (!st) disconnect(conn); usleep(5000); }
		fclose(f);
		return 0;
	}
	return 2;
}
