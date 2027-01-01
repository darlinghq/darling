// SPDX-License-Identifier: GPL-3.0-only
// h0_boot_client, a guest of dh-run for h0_bootstrap.sh: raw CONNECT, PING and DISCONNECT on the service that machsrv gives it, no client library.
//   hold READY GO OUT   connects, creates READY, waits for the file GO (20 s at most), then asks the service PING and CONNECT again and writes
//                       "ping=ST connect=ST pv=DH_PROVIDER_PIDVERSION sigpipe=default|ignored|handler" to OUT, disconnects and ends. ST: 0 ok, -11 the provider is gone, -99 nothing came within 1 s.
//   kobj K OUT READY    K 0 (a plain port) or 1..4: a memory entry, a semaphore, the host port, a clock as the CONNECT's client port, then PING and a plain CONNECT again; writes
//                       "kobj=ST ping=ST again=ST" (ST of the first CONNECT: DH_E_INVAL, of the others 0).
//   snd KIND HOW MARK send|nosend   a send-once right that the kernel gave us (KIND exc dead poss nosend) sent to the provider (HOW ping connect client); see snd_main.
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
#include <mach/mach.h>
#include <mach/semaphore.h>
#include <pthread.h>

static union { mach_msg_header_t h; char b[1024]; } B;

static mach_port_t use; // the client port of the next CONNECT, if not a plain one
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
	mach_port_t cp = use ? use : newport(1);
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

static void *fault_thread(void *a) { *(volatile int *)8 = 1; return a; }
// Our own exception message: the kernel's send-once reply right to us, as the message carries it. The faulting thread stays stopped.
static mach_port_t exception_reply(mach_port_t h)
{
	pthread_t t; pthread_create(&t, 0, fault_thread, 0);
	union { mach_msg_header_t h; char b[1024]; } m; memset(&m, 0, sizeof m);
	if (mach_msg(&m.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof m, h, 5000, 0)) return MACH_PORT_NULL;
	return MACH_MSGH_BITS_REMOTE(m.h.msgh_bits) == MACH_MSG_TYPE_PORT_SEND_ONCE ? m.h.msgh_remote_port : MACH_PORT_NULL; // the reply right arrives as the remote port
}
// A send-once right the kernel gave us, by KIND: exc the reply right of our own exception message; dead, poss, nosend the PREVIOUS right that a second
// mach_port_request_notification (dead name, send possible, no senders) gives back.
static mach_port_t kernel_once(const char *kind)
{
	if (!strcmp(kind, "exc")) {
		mach_port_t h = newport(1);
		if (task_set_exception_ports(mach_task_self(), EXC_MASK_BAD_ACCESS, h, EXCEPTION_DEFAULT | MACH_EXCEPTION_CODES, THREAD_STATE_NONE)) return MACH_PORT_NULL;
		return exception_reply(h);
	}
	mach_msg_id_t id = !strcmp(kind, "dead") ? MACH_NOTIFY_DEAD_NAME : !strcmp(kind, "poss") ? MACH_NOTIFY_SEND_POSSIBLE : MACH_NOTIFY_NO_SENDERS;
	mach_port_t p = newport(1), np = newport(0), prev = MACH_PORT_NULL;
	if (mach_port_request_notification(mach_task_self(), p, id, 0, np, MACH_MSG_TYPE_MAKE_SEND_ONCE, &prev)) return MACH_PORT_NULL;
	np = newport(0); prev = MACH_PORT_NULL;
	if (mach_port_request_notification(mach_task_self(), p, id, 0, np, MACH_MSG_TYPE_MAKE_SEND_ONCE, &prev)) return MACH_PORT_NULL;
	return prev;
}
static void mark(const char *file, const char *what) { int fd = open(file, O_WRONLY | O_CREAT | O_APPEND, 0644); if (fd >= 0) { write(fd, what, strlen(what)); close(fd); } } // write(2), nothing buffered
// snd KIND HOW MARK [nosend]: HOW ping: the right as reply port of a PING; connect: as reply port of a CONNECT that is refused (other major version);
// client: as the descriptor of a CONNECT's client port. "before" is written before the send and "after" after it, then we stay alive for 1 s either way.
static int snd_main(mach_port_t svc, const char *kind, const char *how, const char *mk, int nosend)
{
	mach_port_t rr = kernel_once(kind);
	if (rr == MACH_PORT_NULL) { mark(mk, "noright\n"); return 4; }
	mach_port_t answer_port = MACH_PORT_NULL;
	memset(&B, 0, sizeof B);
	if (!strcmp(how, "ping")) { B.h.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MOVE_SEND_ONCE); B.h.msgh_local_port = rr; B.h.msgh_size = sizeof(dh_msg_ping); B.h.msgh_id = DH_MSG_PING; }
	else if (!strcmp(how, "connect")) {
		dh_msg_connect *q = (dh_msg_connect *)&B; q->b.msgh_descriptor_count = 1; B.h.msgh_bits = MACH_MSGH_BITS_COMPLEX | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MOVE_SEND_ONCE);
		B.h.msgh_local_port = rr; B.h.msgh_size = sizeof *q; B.h.msgh_id = DH_MSG_CONNECT; q->body = (dh_connect_body){ 0x7f000000u, 0 };
		q->client = (mach_msg_port_descriptor_t){ .name = newport(1), .disposition = MACH_MSG_TYPE_MOVE_SEND, .type = MACH_MSG_PORT_DESCRIPTOR };
	} else { // the right as the CONNECT's client port: not a send right, so DH_E_INVAL (we wait for the answer)
		dh_msg_connect *q = (dh_msg_connect *)&B; q->b.msgh_descriptor_count = 1; B.h.msgh_bits = MACH_MSGH_BITS_COMPLEX | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE);
		B.h.msgh_local_port = answer_port = newport(0); B.h.msgh_size = sizeof *q; B.h.msgh_id = DH_MSG_CONNECT; q->body = (dh_connect_body){ DH_API_VERSION, 0 };
		q->client = (mach_msg_port_descriptor_t){ .name = rr, .disposition = MACH_MSG_TYPE_MOVE_SEND_ONCE, .type = MACH_MSG_PORT_DESCRIPTOR };
	}
	B.h.msgh_remote_port = svc;
	mark(mk, "before\n");
	kern_return_t kr = nosend ? 0 : mach_msg(&B.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, B.h.msgh_size, 0, 0, 1000, 0);
	char a[40]; snprintf(a, sizeof a, "after_kr=%#x\n", kr); mark(mk, a);
	if (answer_port != MACH_PORT_NULL) { // CONNECT's status, or none (the kernel refused the send, or nobody answers)
		dh_msg_connect_reply *p = (dh_msg_connect_reply *)&B; memset(&B, 0, sizeof B);
		if (!mach_msg(&B.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof B, answer_port, 1000, 0) && B.h.msgh_id == DH_MSG_CONNECT_REPLY) snprintf(a, sizeof a, "status=%d\n", p->body.status);
		else snprintf(a, sizeof a, "status=none\n");
		mark(mk, a);
	}
	sleep(1); // equally long with and without the send: an exception that nobody answers must not be what ends us
	_exit(0);
}

int main(int argc, char **argv)
{
	mach_port_t svc = MACH_PORT_NULL, conn = MACH_PORT_NULL;
	if (argc < 4 || dh_bs_look_up(bootstrap_port, "org.darlinghq.host", &svc)) return 2;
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
	if (!strcmp(argv[1], "snd") && argc >= 6) return snd_main(svc, argv[2], argv[3], argv[4], !strcmp(argv[5], "nosend"));
	if (!strcmp(argv[1], "kobj")) {
		int k = atoi(argv[2]); kern_return_t kr = 0; memory_object_size_t z = 16ul << 10;
		if (k == 1) kr = mach_make_memory_entry_64(mach_task_self(), &z, 0, MAP_MEM_NAMED_CREATE | VM_PROT_READ | VM_PROT_WRITE, &use, 0);
		else if (k == 2) kr = semaphore_create(mach_task_self(), &use, 0, 0);
		else if (k == 3) use = mach_host_self();
		else if (k == 4) kr = host_get_clock_service(mach_host_self(), 0, &use);
		else if (k) return 2; // 0: a plain port, as the reference
		if (kr) return 4;
		touch(argv[4]);
		int first = connect_to(svc, &conn); use = MACH_PORT_NULL;
		int ping = call(svc, DH_MSG_PING, sizeof(dh_msg_ping), 0); mach_port_t c2 = MACH_PORT_NULL; int again = connect_to(svc, &c2);
		FILE *f = fopen(argv[3], "w"); if (f) { fprintf(f, "kobj=%d ping=%d again=%d\n", first, ping, again); fclose(f); }
		disconnect(c2); return 0;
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
