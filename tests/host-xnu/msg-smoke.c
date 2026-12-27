/* SPDX-License-Identifier: GPL-3.0-only */

/* Runs the mach_msg send path of the host build (mach_msg2_trap) against the running kernel.
 * usage: msg-smoke FIRSTPASS_DYLIB [LETTERS]
 * The library must be inserted (DYLD_INSERT_LIBRARIES), see tsd-smoke.c, and only the calls under test are its own,
 * found through dlsym(): ports, threads and signals are the host's libSystem's. Each case runs in a forked child that
 * initialises the library itself, because a wrong send is answered by killing the process.
 *
 * No case decides by time: a signal or a reply follows from what another thread is seen to do (its run state, a queue's
 * message count, the header of a send buffer). The pauses of those polls, and the one in case h, can only widen what a
 * case tests; the timeouts of the calls bound a hang, or are the thing under test on a queue that cannot change.
 *
 * Not covered, for lack of an effect that this program can see: the priority half of the seventh word (the send override
 * priority); that a receive repeated after a send drops MACH_RCV_SYNC_WAIT, and that a receive-only one keeps it; and
 * that a repeated send takes the voucher word from the buffer again. */

#include <dlfcn.h>
#include <limits.h>
#include <mach/mach.h>
#include <mach/mach_voucher_types.h>
#include <mach/thread_info.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

/* not in the public SDK */
#define SEND_MQ_CALL 0x0000000400000000ull
#define RCV_SYNC_WAIT 0x00004000
#ifndef MACH_SEND_INTERRUPT
#define MACH_SEND_INTERRUPT 0x00000040
#endif
#ifndef MACH_RCV_INTERRUPT
#define MACH_RCV_INTERRUPT 0x00000400
#endif
extern mach_port_t thread_get_special_reply_port(void);

/* copy send to the destination, make send once for the reply, and what the two become in a pseudo-receive */
#define BITS_SENT MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE)
#define BITS_PSEUDO MACH_MSGH_BITS(MACH_MSG_TYPE_MOVE_SEND, MACH_MSG_TYPE_MOVE_SEND_ONCE)

static mach_msg_return_t (*g_msg)(mach_msg_header_t*, mach_msg_option_t, mach_msg_size_t, mach_msg_size_t, mach_port_t,
		mach_msg_timeout_t, mach_port_t);
static mach_msg_return_t (*g_overwrite)(mach_msg_header_t*, mach_msg_option_t, mach_msg_size_t, mach_msg_size_t,
		mach_port_t, mach_msg_timeout_t, mach_port_t, mach_msg_header_t*, mach_msg_size_t);
static mach_msg_return_t (*g_msg2)(void*, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
static kern_return_t (*g_task_info)(mach_port_t, task_flavor_t, task_info_t, mach_msg_type_number_t*);
static kern_return_t (*g_kobject)(mach_port_t, mach_port_name_t, natural_t*, mach_vm_address_t*);
static mach_port_t* g_task_self;

typedef struct {
	mach_msg_header_t header;
	uint32_t body[8];
	mach_msg_max_trailer_t trailer;
} message_t;

#define SIZE ((mach_msg_size_t)(sizeof(mach_msg_header_t) + sizeof(uint32_t) * 8))

static char name; /* of the running case */

#define CHECK(c) do { if (!(c)) { printf("case %c failed: line %d: %s\n", name, __LINE__, #c); exit(1); } } while (0)
#define CHECK_RC(got, want) do { \
		kern_return_t got_ = (got), want_ = (want); \
		if (got_ != want_) { \
			printf("case %c failed: line %d: %s gave %#x, not %#x\n", name, __LINE__, #got, got_, want_); \
			exit(1); \
		} \
	} while (0)

/* dlsym() also finds what the host's libraries export: take only what the guest image defines */
static void* load(void* guest, const char* path, const char* symbol)
{
	void* found = dlsym(guest, symbol);
	Dl_info info;
	char image[PATH_MAX], wanted[PATH_MAX];
	if (!found || !dladdr(found, &info) || !realpath(info.dli_fname, image) || !realpath(path, wanted)
			|| strcmp(image, wanted) != 0) {
		printf("%s is not the guest library's\n", symbol);
		exit(2);
	}
	return found;
}

static void not_canceled(int error) { (void)error; }

/* The library starts from what libSystem hands it, and finds its thread data through a key slot of the host's */
static void initialize(void* guest, const char* path)
{
	/* the version 1 members of _libkernel_functions */
	static struct {
		unsigned long version;
		void* (*dlsym)(void*, const char*);
		void* (*malloc)(size_t);
		void (*free)(void*);
		void* (*realloc)(void*, size_t);
		void (*pthread_exit_if_canceled)(int);
	} functions = { 1, dlsym, malloc, free, realloc, not_canceled };
	static const char* none[] = { NULL };
	static void* tsd[256];
	static int guest_errno;
	pthread_key_t key;

	void (*init)(const void*, const char**, const char**, const void*);
	*(void**)&init = load(guest, path, "__libkernel_init");
	init(&functions, none, none, NULL);

	unsigned long* offset = load(guest, path, "__darling_tsd_slot_offset");
	int (*settsd)(void*);
	*(void**)&settsd = load(guest, path, "_thread_set_tsd_base");
	CHECK(pthread_key_create(&key, NULL) == 0);
	*offset = key * sizeof(void*);
	tsd[1] = &guest_errno; /* __TSD_ERRNO */
	CHECK(settsd(tsd) == 0);

#define LOAD(var, symbol) *(void**)&var = load(guest, path, symbol)
	LOAD(g_msg, "mach_msg");
	load(RTLD_DEFAULT, path, "mach_msg"); /* inserted: the MIG stubs find it too */
	LOAD(g_overwrite, "mach_msg_overwrite");
	LOAD(g_msg2, "mach_msg2_internal");
	LOAD(g_task_info, "task_info");
	LOAD(g_kobject, "mach_port_kobject");
	LOAD(g_task_self, "mach_task_self_");
}

/* a port with a receive right and a send right */
static mach_port_t port_new(void)
{
	mach_port_t port = MACH_PORT_NULL;
	CHECK_RC(mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &port), KERN_SUCCESS);
	CHECK_RC(mach_port_insert_right(mach_task_self(), port, port, MACH_MSG_TYPE_MAKE_SEND), KERN_SUCCESS);
	return port;
}

static void compose(message_t* m, mach_msg_bits_t bits, mach_port_t remote, mach_port_t local, mach_msg_id_t id)
{
	memset(m, 0, sizeof *m);
	m->header.msgh_bits = bits;
	m->header.msgh_size = SIZE;
	m->header.msgh_remote_port = remote;
	m->header.msgh_local_port = local;
	m->header.msgh_id = id;
	for (int i = 0; i < 8; i++)
		m->body[i] = id * 31 + i;
}

static int body_is(const message_t* m, mach_msg_id_t id)
{
	for (int i = 0; i < 8; i++) {
		if (m->body[i] != (uint32_t)(id * 31 + i))
			return 0;
	}
	return 1;
}

/* the host's receive */
static void take(mach_port_t port, message_t* m)
{
	memset(m, 0, sizeof *m);
	CHECK_RC(mach_msg(&m->header, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof *m, port, 10000, MACH_PORT_NULL),
			MACH_MSG_SUCCESS);
}

static unsigned queued(mach_port_t port)
{
	mach_port_status_t status;
	mach_msg_type_number_t count = MACH_PORT_RECEIVE_STATUS_COUNT;
	CHECK_RC(mach_port_get_attributes(mach_task_self(), port, MACH_PORT_RECEIVE_STATUS, (mach_port_info_t)&status,
			&count), KERN_SUCCESS);
	return status.mps_msgcount;
}

/* a port whose queue holds one message, and that one is in it: the next send waits */
static mach_port_t full_port(void)
{
	mach_port_t port = port_new();
	mach_port_limits_t limits = { .mpl_qlimit = 1 };
	CHECK_RC(mach_port_set_attributes(mach_task_self(), port, MACH_PORT_LIMITS_INFO, (mach_port_info_t)&limits,
			MACH_PORT_LIMITS_INFO_COUNT), KERN_SUCCESS);
	message_t m;
	compose(&m, MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0), port, MACH_PORT_NULL, 1);
	CHECK_RC(mach_msg(&m.header, MACH_SEND_MSG, SIZE, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL), MACH_MSG_SUCCESS);
	return port;
}

static unsigned send_refs(mach_port_t port)
{
	mach_port_urefs_t refs = 0;
	CHECK_RC(mach_port_get_refs(mach_task_self(), port, MACH_PORT_RIGHT_SEND, &refs), KERN_SUCCESS);
	return refs;
}

static unsigned send_once_names(void)
{
	mach_port_name_array_t names;
	mach_port_type_array_t types;
	mach_msg_type_number_t count, type_count, found = 0;
	CHECK_RC(mach_port_names(mach_task_self(), &names, &count, &types, &type_count), KERN_SUCCESS);
	for (mach_msg_type_number_t i = 0; i < type_count; i++)
		found += (types[i] & MACH_PORT_TYPE_SEND_ONCE) != 0;
	vm_deallocate(mach_task_self(), (vm_address_t)names, count * sizeof *names);
	vm_deallocate(mach_task_self(), (vm_address_t)types, type_count * sizeof *types);
	return found;
}

/* signals, sent by a second thread to the thread under test */

static atomic_int handled, returned;
static pthread_t tested;
static thread_t tested_port;

static void count_signal(int sig)
{
	(void)sig;
	atomic_fetch_add(&handled, 1);
}

static void catch_signals(void)
{
	struct sigaction action = { .sa_handler = count_signal };
	CHECK(sigaction(SIGUSR1, &action, NULL) == 0);
	tested = pthread_self();
	tested_port = mach_thread_self();
}

/* for as long as a thread runs: it is blocked, in the call under test if one is under way */
static void wait_until_waiting(thread_t thread)
{
	for (;;) {
		struct thread_basic_info info;
		mach_msg_type_number_t count = THREAD_BASIC_INFO_COUNT;
		CHECK_RC(thread_info(thread, THREAD_BASIC_INFO, (thread_info_t)&info, &count), KERN_SUCCESS);
		if (info.run_state == TH_STATE_WAITING)
			return;
		usleep(100);
	}
}

/* one signal to the tested thread once it is blocked, and back after its handler has run */
static void interrupt(void)
{
	wait_until_waiting(tested_port);
	int before = atomic_load(&handled);
	CHECK(pthread_kill(tested, SIGUSR1) == 0);
	while (atomic_load(&handled) == before)
		usleep(100);
}

/* case a: a send and a receive on a queue */
static void case_a(void)
{
	mach_port_t port = port_new();
	message_t m, r;
	compose(&m, MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0), port, MACH_PORT_NULL, 100);
	CHECK_RC(g_msg(&m.header, MACH_SEND_MSG, SIZE, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL), MACH_MSG_SUCCESS);
	memset(&r, 0, sizeof r);
	CHECK_RC(g_msg(&r.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof r, port, 10000, MACH_PORT_NULL),
			MACH_MSG_SUCCESS);
	CHECK(r.header.msgh_id == 100 && body_is(&r, 100));
}

/* case b: calls of the kernel's objects through the MIG stubs */
static void case_b(void)
{
	struct mach_task_basic_info info = { 0 };
	mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
	CHECK_RC(g_task_info(*g_task_self, MACH_TASK_BASIC_INFO, (task_info_t)&info, &count), KERN_SUCCESS);
	CHECK(info.resident_size != 0);
	/* not among the calls XNU still accepts through the legacy trap */
	natural_t type = 0;
	mach_vm_address_t address = 0;
	CHECK_RC(g_kobject(*g_task_self, *g_task_self, &type, &address), KERN_SUCCESS);
	CHECK(type == 2); /* IKOT_TASK_CONTROL */
}

/* case c: mach_msg_overwrite with a buffer of its own for the reply */
static void case_c(void)
{
	mach_port_t port = port_new();
	message_t m, copy, r;
	compose(&m, MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0), port, MACH_PORT_NULL, 300);
	copy = m;
	memset(&r, 0xaa, sizeof r);
	CHECK_RC(g_overwrite(&m.header, MACH_SEND_MSG | MACH_RCV_MSG | MACH_RCV_TIMEOUT, SIZE, sizeof r, port, 10000,
			MACH_PORT_NULL, &r.header, 0), MACH_MSG_SUCCESS);
	CHECK(r.header.msgh_id == 300 && body_is(&r, 300));
	CHECK(memcmp(&m, &copy, sizeof m) == 0);
}

/* case d: mach_msg2_internal with a class of its caller's own */
static void case_d(void)
{
	mach_port_t port = port_new();
	message_t m;
	compose(&m, MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0), port, MACH_PORT_NULL, 400);
	CHECK_RC(g_msg2(&m, MACH_SEND_MSG | MACH_RCV_MSG | SEND_MQ_CALL, (uint64_t)SIZE << 32 | m.header.msgh_bits, port,
			(uint64_t)400 << 32, (uint64_t)port << 32, sizeof m, 0), MACH_MSG_SUCCESS);
	CHECK(m.header.msgh_id == 400 && body_is(&m, 400));
}

/* case e: an interrupted send is repeated with the rights the pseudo-receive gave back */

struct restart {
	message_t* message;
	mach_port_t full, reply;
	int receives; /* the tested call also waits for a reply */
	int pseudo_seen;
};

static void* restart_peer(void* arg)
{
	struct restart* r = arg;
	volatile mach_msg_bits_t* bits = &r->message->header.msgh_bits;

	for (int i = 0; i < 5000 && *bits != BITS_PSEUDO && !atomic_load(&returned); i++)
		interrupt();
	r->pseudo_seen = *bits == BITS_PSEUDO;
	for (int i = 0; i < 4 && !atomic_load(&returned); i++)
		interrupt();

	message_t m;
	take(r->full, &m);
	CHECK(m.header.msgh_id == 1);
	/* the send goes through now; with no retry there is nothing to wait for */
	memset(&m, 0, sizeof m);
	kern_return_t kr = mach_msg(&m.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof m, r->full, 10000, MACH_PORT_NULL);
	if (kr != MACH_MSG_SUCCESS)
		return NULL;
	CHECK(m.header.msgh_id == 500 && body_is(&m, 500));
	if (r->receives) {
		message_t reply;
		compose(&reply, MACH_MSGH_BITS(MACH_MSG_TYPE_MOVE_SEND_ONCE, 0), m.header.msgh_remote_port, MACH_PORT_NULL, 501);
		CHECK_RC(mach_msg(&reply.header, MACH_SEND_MSG, SIZE, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL), MACH_MSG_SUCCESS);
	} else {
		CHECK_RC(mach_port_deallocate(mach_task_self(), m.header.msgh_remote_port), KERN_SUCCESS);
	}
	return NULL;
}

static void case_e(void)
{
	catch_signals();
	/* mach_msg's send, its send and receive, and mach_msg2_internal's send */
	for (int kind = 0; kind < 3; kind++) {
		int receives = kind == 1;
		static message_t m;
		struct restart r = { &m, full_port(), port_new(), receives, 0 };
		unsigned refs = send_refs(r.full), once = send_once_names();
		compose(&m, BITS_SENT, r.full, r.reply, 500);
		atomic_store(&returned, 0);
		pthread_t peer;
		CHECK(pthread_create(&peer, NULL, restart_peer, &r) == 0);
		/* kind 0 has a timeout, which a repeated send has to keep */
		mach_msg_return_t mr = kind == 2
				? g_msg2(&m, MACH_SEND_MSG | SEND_MQ_CALL, (uint64_t)SIZE << 32 | BITS_SENT,
						(uint64_t)r.reply << 32 | r.full, (uint64_t)500 << 32, 0, 0, 0)
				: g_msg(&m.header, MACH_SEND_MSG | (receives ? MACH_RCV_MSG : MACH_SEND_TIMEOUT), SIZE,
						receives ? sizeof m : 0, receives ? r.reply : MACH_PORT_NULL,
						receives ? MACH_MSG_TIMEOUT_NONE : 60000, MACH_PORT_NULL);
		atomic_store(&returned, 1);
		CHECK_RC(mr, MACH_MSG_SUCCESS);
		CHECK(pthread_join(peer, NULL) == 0);
		CHECK(r.pseudo_seen);
		if (receives)
			CHECK(m.header.msgh_id == 501 && body_is(&m, 501));
		CHECK(queued(r.full) == 0);
		CHECK(send_refs(r.full) == refs);
		CHECK(send_once_names() == once);
	}
}

/* case f: an interrupted receive does not send again, and the raw codes reach a caller that asks for them */

struct exchange {
	mach_port_t request;
};

static void* reply_after_a_signal(void* arg)
{
	struct exchange* x = arg;
	/* the send is out; interrupt() waits for the receive to block, and so does the reply for the repeated call */
	while (queued(x->request) != 1)
		usleep(100);
	interrupt();
	interrupt();
	wait_until_waiting(tested_port);
	message_t m, reply;
	take(x->request, &m);
	compose(&reply, MACH_MSGH_BITS(MACH_MSG_TYPE_MOVE_SEND_ONCE, 0), m.header.msgh_remote_port, MACH_PORT_NULL, 601);
	CHECK_RC(mach_msg(&reply.header, MACH_SEND_MSG, SIZE, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL), MACH_MSG_SUCCESS);
	return NULL;
}

static void* interrupt_until_return(void* arg)
{
	while (!atomic_load(&returned))
		interrupt();
	return arg;
}

static void case_f(void)
{
	catch_signals();
	struct exchange x = { port_new() };
	mach_port_t reply = port_new();
	message_t m;
	pthread_t peer;
	/* asking for the raw code of one half leaves the other half's restart alone */
	static const mach_msg_option_t asked[] = { 0, MACH_SEND_INTERRUPT };
	for (int i = 0; i < 2; i++) {
		compose(&m, BITS_SENT, x.request, reply, 600);
		CHECK(pthread_create(&peer, NULL, reply_after_a_signal, &x) == 0);
		CHECK_RC(g_msg(&m.header, MACH_SEND_MSG | MACH_RCV_MSG | MACH_RCV_TIMEOUT | asked[i], SIZE, sizeof m, reply,
				10000, MACH_PORT_NULL), MACH_MSG_SUCCESS);
		CHECK(pthread_join(peer, NULL) == 0);
		CHECK(m.header.msgh_id == 601);
		CHECK(queued(x.request) == 0);
	}

	static message_t sent;
	struct restart r = { &sent, full_port(), port_new(), 0, 0 };
	compose(&sent, BITS_SENT, r.full, r.reply, 500);
	atomic_store(&returned, 0);
	CHECK(pthread_create(&peer, NULL, restart_peer, &r) == 0);
	mach_msg_return_t kr = g_msg(&sent.header, MACH_SEND_MSG | MACH_RCV_INTERRUPT, SIZE, 0, MACH_PORT_NULL,
			MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL);
	atomic_store(&returned, 1);
	CHECK_RC(kr, MACH_MSG_SUCCESS);
	CHECK(pthread_join(peer, NULL) == 0);
	CHECK(r.pseudo_seen && queued(r.full) == 0);

	mach_port_t full = full_port(), empty = port_new();
	for (int receive = 0; receive < 2; receive++) {
		compose(&m, MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0), full, MACH_PORT_NULL, 602);
		atomic_store(&returned, 0);
		CHECK(pthread_create(&peer, NULL, interrupt_until_return, NULL) == 0);
		mach_msg_return_t mr = receive
				? g_msg(&m.header, MACH_RCV_MSG | MACH_RCV_INTERRUPT, 0, sizeof m, empty, MACH_MSG_TIMEOUT_NONE,
						MACH_PORT_NULL)
				: g_msg(&m.header, MACH_SEND_MSG | MACH_SEND_INTERRUPT, SIZE, 0, MACH_PORT_NULL, MACH_MSG_TIMEOUT_NONE,
						MACH_PORT_NULL);
		atomic_store(&returned, 1);
		CHECK(pthread_join(peer, NULL) == 0);
		CHECK_RC(mr, receive ? MACH_RCV_INTERRUPTED : MACH_SEND_INTERRUPTED);
	}
}

/* case g: a port and out-of-line memory travel with the message */
static void case_g(void)
{
	mach_port_t port = port_new(), carried = port_new();
	vm_size_t length = 3 * vm_page_size;
	vm_address_t memory = 0;
	CHECK_RC(vm_allocate(mach_task_self(), &memory, length, VM_FLAGS_ANYWHERE), KERN_SUCCESS);
	for (vm_size_t i = 0; i < length; i++)
		((unsigned char*)memory)[i] = i * 7 + 3;

	struct {
		mach_msg_header_t header;
		mach_msg_body_t body;
		mach_msg_port_descriptor_t right;
		mach_msg_ool_descriptor_t data;
		mach_msg_max_trailer_t trailer;
	} m = { 0 }, r = { 0 };
	mach_msg_size_t size = (mach_msg_size_t)((char*)&m.trailer - (char*)&m);
	m.header.msgh_bits = MACH_MSGH_BITS_COMPLEX | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0);
	m.header.msgh_size = size;
	m.header.msgh_remote_port = port;
	m.header.msgh_id = 700;
	m.body.msgh_descriptor_count = 2;
	m.right.name = carried;
	m.right.disposition = MACH_MSG_TYPE_COPY_SEND;
	m.right.type = MACH_MSG_PORT_DESCRIPTOR;
	m.data.address = (void*)memory;
	m.data.size = (mach_msg_size_t)length;
	m.data.copy = MACH_MSG_VIRTUAL_COPY;
	m.data.type = MACH_MSG_OOL_DESCRIPTOR;

	unsigned refs = send_refs(carried);
	CHECK_RC(g_msg(&m.header, MACH_SEND_MSG, size, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL), MACH_MSG_SUCCESS);
	CHECK_RC(g_msg(&r.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof r, port, 10000, MACH_PORT_NULL),
			MACH_MSG_SUCCESS);
	CHECK((r.header.msgh_bits & MACH_MSGH_BITS_COMPLEX) && r.body.msgh_descriptor_count == 2);
	CHECK(r.right.name == carried && send_refs(carried) == refs + 1);
	CHECK(r.data.size == length && r.data.address != (void*)memory);
	CHECK(memcmp(r.data.address, (void*)memory, length) == 0);
}

/* case h: timeouts, and a receive with one that gets its message */

struct feed {
	mach_port_t port;
	thread_t receiver;
};

static void* feed_a_waiting_thread(void* arg)
{
	struct feed* f = arg;
	wait_until_waiting(f->receiver);
	/* A receive that ignores its timeout word returns at once: give it the time to have failed before the message is
	 * there. The right code gets the message however long this is. */
	usleep(200000);
	message_t m;
	compose(&m, MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0), f->port, MACH_PORT_NULL, 800);
	CHECK_RC(mach_msg(&m.header, MACH_SEND_MSG, SIZE, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL), MACH_MSG_SUCCESS);
	return NULL;
}

static void case_h(void)
{
	mach_port_t full = full_port(), empty = port_new();
	message_t m;
	compose(&m, MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0), full, MACH_PORT_NULL, 801);
	CHECK_RC(g_msg(&m.header, MACH_SEND_MSG | MACH_SEND_TIMEOUT, SIZE, 0, MACH_PORT_NULL, 100, MACH_PORT_NULL),
			MACH_SEND_TIMED_OUT);
	CHECK_RC(g_msg(&m.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof m, empty, 100, MACH_PORT_NULL),
			MACH_RCV_TIMED_OUT);

	struct feed f = { empty, mach_thread_self() };
	pthread_t feeder;
	CHECK(pthread_create(&feeder, NULL, feed_a_waiting_thread, &f) == 0);
	CHECK_RC(g_msg(&m.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof m, empty, 60000, MACH_PORT_NULL),
			MACH_MSG_SUCCESS);
	CHECK(m.header.msgh_id == 800 && body_is(&m, 800));
	CHECK(pthread_join(feeder, NULL) == 0);

	memset(&m, 0, sizeof m);
	CHECK(pthread_create(&feeder, NULL, feed_a_waiting_thread, &f) == 0);
	CHECK_RC(g_msg2(&m, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, 0, 0, (uint64_t)empty << 32, sizeof m, 60000),
			MACH_MSG_SUCCESS);
	CHECK(m.header.msgh_id == 800 && body_is(&m, 800));
	CHECK(pthread_join(feeder, NULL) == 0);
}

/* case i: a send that times out rewrites the send buffer and leaves a separate receive buffer alone */
static void case_i(void)
{
	mach_port_t full = full_port(), reply = port_new();
	message_t m, r, untouched;
	compose(&m, BITS_SENT, full, reply, 900);
	memset(&r, 0xaa, sizeof r);
	untouched = r;
	CHECK_RC(g_overwrite(&m.header, MACH_SEND_MSG | MACH_RCV_MSG | MACH_SEND_TIMEOUT, SIZE, sizeof r, reply, 100,
			MACH_PORT_NULL, &r.header, 0), MACH_SEND_TIMED_OUT);
	CHECK(m.header.msgh_bits == BITS_PSEUDO && body_is(&m, 900));
	CHECK(memcmp(&r, &untouched, sizeof r) == 0);
}

/* case j: the sync-send port of a receive-only call reaches the kernel */
static void case_j(void)
{
	mach_port_t server = port_new(), ordinary = port_new(), special = thread_get_special_reply_port();
	CHECK(MACH_PORT_VALID(special));
	message_t m;
	mach_msg_option_t option = MACH_RCV_MSG | MACH_RCV_TIMEOUT | RCV_SYNC_WAIT;
	CHECK_RC(g_msg(&m.header, option, 0, sizeof m, special, 100, server), MACH_RCV_TIMED_OUT);
	CHECK_RC(g_msg(&m.header, option, 0, sizeof m, ordinary, 100, server), MACH_RCV_INVALID_NOTIFY);
	CHECK_RC(g_msg(&m.header, option | 0x00100000 /* MACH_SEND_SYNC_OVERRIDE */, 0, sizeof m, ordinary, 100, server),
			MACH_RCV_INVALID_NOTIFY);
	CHECK_RC(g_msg(&m.header, option | 0x00000020 /* MACH_SEND_OVERRIDE */, 0, sizeof m, ordinary, 100, server),
			MACH_RCV_INVALID_NOTIFY);
	/* with a send, the message is out before the receive is refused */
	compose(&m, MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0), server, MACH_PORT_NULL, 950);
	CHECK_RC(g_msg(&m.header, MACH_SEND_MSG | option, SIZE, sizeof m, ordinary, 100, MACH_PORT_NULL),
			MACH_RCV_INVALID_NOTIFY);
	CHECK(queued(server) == 1);
}

static mach_voucher_t voucher_new(void)
{
	uint64_t value = 0x766f756368657221ull;
	/* a recipe and its content; the header has no room of its own for that */
	uint8_t data[sizeof(mach_voucher_attr_recipe_data_t) + sizeof value] __attribute__((aligned(8))) = { 0 };
	mach_voucher_attr_recipe_data_t* recipe = (mach_voucher_attr_recipe_data_t*)data;
	recipe->key = MACH_VOUCHER_ATTR_KEY_USER_DATA;
	recipe->command = MACH_VOUCHER_ATTR_USER_DATA_STORE;
	recipe->content_size = sizeof value;
	memcpy(recipe->content, &value, sizeof value);
	mach_voucher_t voucher = MACH_VOUCHER_NULL;
	CHECK_RC(host_create_mach_voucher(mach_host_self(), (mach_voucher_attr_raw_recipe_array_t)data, sizeof data,
			&voucher), KERN_SUCCESS);
	return voucher;
}

/* case k: the voucher of a message arrives */
static void case_k(void)
{
	mach_voucher_t voucher = voucher_new();
	mach_port_t port = port_new();
	message_t m, r;
	compose(&m, MACH_MSGH_BITS_SET(MACH_MSG_TYPE_COPY_SEND, 0, MACH_MSG_TYPE_COPY_SEND, 0), port, MACH_PORT_NULL, 1000);
	m.header.msgh_voucher_port = voucher;
	CHECK_RC(g_msg(&m.header, MACH_SEND_MSG, SIZE, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL), MACH_MSG_SUCCESS);
	memset(&r, 0, sizeof r);
	CHECK_RC(g_msg(&r.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT | MACH_RCV_VOUCHER, 0, sizeof r, port, 10000,
			MACH_PORT_NULL), MACH_MSG_SUCCESS);
	CHECK(MACH_MSGH_BITS_VOUCHER(r.header.msgh_bits) != 0 && r.header.msgh_voucher_port == voucher);
}

/* case l: bit 31 of the options (MACH_PEEK_MSG, a receive option) stays in the low half: spread into the 64-bit flags
 * it would turn on the vector form and every destination class */
static void case_l(void)
{
	mach_port_t port = port_new();
	message_t m, r;
	compose(&m, MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0), port, MACH_PORT_NULL, 1100);
	CHECK_RC(g_msg(&m.header, MACH_SEND_MSG | (mach_msg_option_t)0x80000000u, SIZE, 0, MACH_PORT_NULL, 0,
			MACH_PORT_NULL), MACH_MSG_SUCCESS);
	take(port, &r);
	CHECK(r.header.msgh_id == 1100 && body_is(&r, 1100));
}

/* case m: both halves of a send and receive are interrupted, with a complex message, a voucher and a receive buffer of
 * its own: the repeated send finds the header behind the vector, and keeps the descriptors */

struct complex_message {
	mach_msg_header_t header;
	mach_msg_body_t body;
	mach_msg_port_descriptor_t moved, copied;
	mach_msg_ool_descriptor_t data;
	mach_msg_ool_ports_descriptor_t ports;
	mach_msg_max_trailer_t trailer;
};

struct complex_exchange {
	struct complex_message sent, got;
	mach_port_t full;
	mach_msg_bits_t bits; /* as composed: a pseudo-receive changes them */
	int pseudo_seen;
};

static void* complex_peer(void* arg)
{
	struct complex_exchange* x = arg;
	volatile mach_msg_bits_t* bits = &x->sent.header.msgh_bits;

	for (int i = 0; i < 5000 && *bits == x->bits && !atomic_load(&returned); i++)
		interrupt();
	x->pseudo_seen = *bits != x->bits;
	for (int i = 0; i < 4 && !atomic_load(&returned); i++)
		interrupt();

	message_t m;
	take(x->full, &m);
	CHECK_RC(mach_msg(&x->got.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT | MACH_RCV_VOUCHER, 0, sizeof x->got, x->full,
			10000, MACH_PORT_NULL), MACH_MSG_SUCCESS);
	/* the send is out: now the receive */
	interrupt();
	interrupt();
	compose(&m, MACH_MSGH_BITS(MACH_MSG_TYPE_MOVE_SEND_ONCE, 0), x->got.header.msgh_remote_port, MACH_PORT_NULL, 1301);
	CHECK_RC(mach_msg(&m.header, MACH_SEND_MSG, SIZE, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL), MACH_MSG_SUCCESS);
	return NULL;
}

static void case_m(void)
{
	catch_signals();
	static struct complex_exchange x;
	static message_t r;
	x.full = full_port();
	mach_port_t reply = port_new(), carried = port_new(), moved = MACH_PORT_NULL;
	CHECK_RC(mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &moved), KERN_SUCCESS);
	mach_voucher_t voucher = voucher_new();
	vm_size_t length = 3 * vm_page_size;
	vm_address_t memory = 0;
	CHECK_RC(vm_allocate(mach_task_self(), &memory, length, VM_FLAGS_ANYWHERE), KERN_SUCCESS);
	memset((void*)memory, 7, length);
	static mach_port_t carried_twice[2];
	carried_twice[0] = carried_twice[1] = carried;

	struct complex_message* m = &x.sent;
	mach_msg_size_t size = (mach_msg_size_t)((char*)&m->trailer - (char*)m);
	m->header.msgh_bits = MACH_MSGH_BITS_SET(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE,
			MACH_MSG_TYPE_COPY_SEND, MACH_MSGH_BITS_COMPLEX);
	m->header.msgh_remote_port = x.full;
	m->header.msgh_local_port = reply;
	m->header.msgh_voucher_port = voucher;
	m->header.msgh_id = 1300;
	m->body.msgh_descriptor_count = 4;
	m->moved.name = moved;
	m->moved.disposition = MACH_MSG_TYPE_MOVE_RECEIVE;
	m->moved.type = MACH_MSG_PORT_DESCRIPTOR;
	m->copied.name = carried;
	m->copied.disposition = MACH_MSG_TYPE_COPY_SEND;
	m->copied.type = MACH_MSG_PORT_DESCRIPTOR;
	m->data.address = (void*)memory;
	m->data.size = (mach_msg_size_t)length;
	m->data.copy = MACH_MSG_VIRTUAL_COPY;
	m->data.type = MACH_MSG_OOL_DESCRIPTOR;
	m->ports.address = carried_twice;
	m->ports.count = 2;
	m->ports.copy = MACH_MSG_VIRTUAL_COPY;
	m->ports.disposition = MACH_MSG_TYPE_COPY_SEND;
	m->ports.type = MACH_MSG_OOL_PORTS_DESCRIPTOR;
	x.bits = m->header.msgh_bits;

	unsigned voucher_refs = send_refs(voucher), full_refs = send_refs(x.full), carried_refs = send_refs(carried);
	unsigned once = send_once_names();
	atomic_store(&returned, 0);
	pthread_t peer;
	CHECK(pthread_create(&peer, NULL, complex_peer, &x) == 0);
	mach_msg_return_t mr = g_overwrite(&m->header, MACH_SEND_MSG | MACH_RCV_MSG, size, sizeof r, reply,
			MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL, &r.header, 0);
	atomic_store(&returned, 1);
	CHECK_RC(mr, MACH_MSG_SUCCESS);
	CHECK(pthread_join(peer, NULL) == 0);
	CHECK(x.pseudo_seen);
	CHECK(r.header.msgh_id == 1301);

	CHECK(x.got.header.msgh_id == 1300 && x.got.body.msgh_descriptor_count == 4);
	mach_port_type_t type = 0;
	CHECK_RC(mach_port_type(mach_task_self(), x.got.moved.name, &type), KERN_SUCCESS);
	CHECK(type & MACH_PORT_TYPE_RECEIVE);
	CHECK(x.got.data.size == length && memcmp(x.got.data.address, (void*)memory, length) == 0);
	CHECK(x.got.header.msgh_voucher_port == voucher && send_refs(voucher) == voucher_refs + 1);
	/* one in the descriptor, two in the array; nothing else gained or left behind */
	CHECK(send_refs(carried) == carried_refs + 3);
	CHECK(send_refs(x.full) == full_refs);
	CHECK(send_once_names() == once);
	CHECK(queued(x.full) == 0);
}

/* case n: a message over the receive limit stays queued, in both forms; then it is received into a buffer of its own
 * with the trailer asked for */
static void case_n(void)
{
	mach_port_t port = port_new();
	message_t m, r, untouched;
	compose(&m, MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0), port, MACH_PORT_NULL, 1400);
	CHECK_RC(mach_msg(&m.header, MACH_SEND_MSG, SIZE, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL), MACH_MSG_SUCCESS);
	mach_msg_option_t option = MACH_RCV_MSG | MACH_RCV_TIMEOUT | MACH_RCV_LARGE;
	CHECK_RC(g_msg(&r.header, option, 0, sizeof r.header, port, 10000, MACH_PORT_NULL), MACH_RCV_TOO_LARGE);
	CHECK_RC(g_overwrite(&m.header, option, 0, sizeof r.header, port, 10000, MACH_PORT_NULL, &r.header, 0),
			MACH_RCV_TOO_LARGE);

	memset(&m, 0xaa, sizeof m);
	untouched = m;
	memset(&r, 0, sizeof r);
	CHECK_RC(g_overwrite(&m.header, option | MACH_RCV_TRAILER_ELEMENTS(MACH_RCV_TRAILER_AUDIT), 0, sizeof r, port,
			10000, MACH_PORT_NULL, &r.header, 0), MACH_MSG_SUCCESS);
	CHECK(r.header.msgh_id == 1400 && body_is(&r, 1400));
	CHECK(memcmp(&m, &untouched, sizeof m) == 0);
	CHECK(r.trailer.msgh_trailer_size == sizeof(mach_msg_audit_trailer_t));
}

int main(int argc, char** argv)
{
	static void (*const cases[])(void) = { case_a, case_b, case_c, case_d, case_e, case_f, case_g, case_h, case_i,
			case_j, case_k, case_l, case_m, case_n };
	alarm(900); /* a defect must not hang the test */
	if (argc < 2)
		return 2;
	void* guest = dlopen(argv[1], RTLD_LAZY | RTLD_LOCAL);
	if (!guest) {
		printf("%s\n", dlerror());
		return 2;
	}
	int failed = 0;
	for (unsigned i = 0; i < sizeof cases / sizeof *cases; i++) {
		name = 'a' + i;
		if (argc > 2 && !strchr(argv[2], name))
			continue;
		fflush(stdout);
		pid_t pid = fork();
		if (pid == 0) {
			alarm(60); /* a defect must not hang the test */
			initialize(guest, argv[1]);
			cases[i]();
			exit(0);
		}
		int status = 0;
		if (pid < 0 || waitpid(pid, &status, 0) != pid) {
			printf("case %c failed: no child\n", name);
			failed = 1;
		} else if (WIFSIGNALED(status)) {
			printf("case %c killed: %d\n", name, WTERMSIG(status));
			failed = 1;
		} else if (WEXITSTATUS(status) != 0) {
			failed = 1;
		}
	}
	return failed;
}
