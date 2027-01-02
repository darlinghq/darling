// Copyright (C) 2026 Lubos Dolezel
//
// Mach IPC between a 32-bit task (ppc or i386) and a 64-bit one, the transport of the WebKit runner: what the 32-bit
// slices of WebKit.framework need from the system to talk to a 64-bit helper process.
//
//   crossipc <helper>         the client: spawns <helper> (a 64-bit build of this file) and runs the checks
//   crossipc helper <name>    the helper's part (looked up through the bootstrap server under <name>)
//
// Checked, in both directions where it applies:
//  - posix_spawn of a 64-bit executable, and a bootstrap name checked in by the client and looked up by the helper;
//  - complex messages: the header (size, ID, local/remote ports and their dispositions), port descriptors, out-of-line
//    memory descriptors (contents and size), the inline data after the descriptors (kept in the sender's byte order:
//    the test encodes it little-endian field by field, as the runner protocol does);
//  - a memory entry (mach_make_memory_entry_64) sent as a port right and vm_map'ed by the receiver: read-only by the
//    client (the helper's pixels, then pixels the helper changes later through the same memory), read-write by the
//    helper (pixels the client writes);
//  - send-once reply ports;
//  - audit trailers (MACH_RCV_TRAILER_AUDIT): the sender's pid and user, received by either side;
//  - dead-name notifications in both directions (a receive right destroyed in the client, the helper's exit), and a
//    no-senders notification when the helper's send right goes with it: kernel notifications are read as structures,
//    so their fields must be in the receiver's byte order.
//
// Prints a line for each check and "PASS, 0 failures" at the end; exits with the number of failures.
#include <mach/mach.h>
#include <servers/bootstrap.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL: %s (line %d)\n", #c, __LINE__); failures++; } \
	else printf("ok: %s\n", #c); } while (0)

enum
{
	MSG_HELLO = 0x57430001,      // helper -> client: its port, OOL data, memory entry of its frame
	MSG_HELLO_ACK,               // client -> helper: its port, OOL data, memory entry of its buffer, a doomed port
	MSG_RESULT,                  // helper -> client (send-once reply): what the helper saw
	MSG_REDRAW,                  // client -> helper: change the frame, reply when done
	MSG_REDRAWN,
	MSG_KILL_DOOMED,             // client -> helper: the client destroys the doomed port next; reply on its death
	MSG_DOOMED_DIED,
	MSG_QUIT,
};

#define MAGIC 0x31524B57u        // "WKR1" read as little-endian bytes
#define OOL_SIZE (64 * 1024 + 123)
#define FRAME_W 64
#define FRAME_H 48
#define FRAME_SIZE (FRAME_W * FRAME_H * 4)

// Little-endian encoding, independent of the host's byte order
static void put32(unsigned char* p, uint32_t v)
{
	p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24;
}
static uint32_t get32(const unsigned char* p)
{
	return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t) p[3] << 24);
}

static unsigned char oolByte(uint32_t i, uint32_t seed)
{
	return (unsigned char) ((i * 31u + seed) ^ (i >> 8));
}

// The BGRA pixel at (x, y) of a frame generation: bytes, so its meaning doesn't depend on the byte order
static void pixel(unsigned char* px, int x, int y, int gen)
{
	px[0] = (unsigned char) (x * 3 + gen);
	px[1] = (unsigned char) (y * 5 + gen);
	px[2] = (unsigned char) (x ^ y ^ gen);
	px[3] = 0xFF;
}

static void drawFrame(unsigned char* frame, int gen)
{
	int x, y;
	for (y = 0; y < FRAME_H; y++)
		for (x = 0; x < FRAME_W; x++)
			pixel(frame + (y * FRAME_W + x) * 4, x, y, gen);
}

static int frameIs(const unsigned char* frame, int gen)
{
	int x, y;
	for (y = 0; y < FRAME_H; y++)
		for (x = 0; x < FRAME_W; x++)
		{
			unsigned char px[4];
			pixel(px, x, y, gen);
			if (memcmp(frame + (y * FRAME_W + x) * 4, px, 4) != 0)
				return 0;
		}
	return 1;
}

typedef struct
{
	mach_msg_header_t header;
	mach_msg_body_t body;
	mach_msg_port_descriptor_t port;     // the sender's own port (send right)
	mach_msg_ool_descriptor_t ool;       // OOL_SIZE bytes of oolByte(i, seed)
	mach_msg_port_descriptor_t entry;    // memory entry of a FRAME_SIZE buffer
	mach_msg_port_descriptor_t extra;    // HELLO_ACK: the doomed port (send right); otherwise null
	unsigned char data[16];              // magic, seed, FRAME_SIZE, sender's pointer size (little-endian)
} hello_msg;

typedef struct
{
	mach_msg_header_t header;
	unsigned char data[32];
} simple_msg;

typedef struct
{
	union
	{
		hello_msg hello;
		simple_msg simple;
		mach_dead_name_notification_t dead;
		mach_no_senders_notification_t noSenders;
	} u;
	mach_msg_trailer_t trailer;
	char slack[256];
} any_msg;

static kern_return_t receive(mach_port_t port, any_msg* msg, mach_msg_timeout_t timeout)
{
	memset(msg, 0, sizeof(*msg));
	return mach_msg(&msg->u.hello.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof(*msg), port, timeout,
		MACH_PORT_NULL);
}

// The same with an audit trailer: *pid and *uid (effective) are the sender's, as the kernel saw it (-1 if the trailer is missing)
static kern_return_t receiveAudited(mach_port_t port, any_msg* msg, mach_msg_timeout_t timeout, int* pid, int* uid)
{
	kern_return_t kr;
	const mach_msg_audit_trailer_t* trailer;
	memset(msg, 0, sizeof(*msg));
	*pid = *uid = -1;
	kr = mach_msg(&msg->u.hello.header, MACH_RCV_MSG | MACH_RCV_TIMEOUT
		| MACH_RCV_TRAILER_TYPE(MACH_MSG_TRAILER_FORMAT_0) | MACH_RCV_TRAILER_ELEMENTS(MACH_RCV_TRAILER_AUDIT),
		0, sizeof(*msg), port, timeout, MACH_PORT_NULL);
	if (kr != KERN_SUCCESS)
		return kr;
	trailer = (const mach_msg_audit_trailer_t*) ((const char*) msg + ((msg->u.hello.header.msgh_size + 3) & ~3u));
	if (trailer->msgh_trailer_type == MACH_MSG_TRAILER_FORMAT_0
			&& trailer->msgh_trailer_size >= sizeof(mach_msg_audit_trailer_t))
	{
		*pid = (int) trailer->msgh_audit.val[5];
		*uid = (int) trailer->msgh_audit.val[1];  // effective user ID
	}
	return kr;
}

static kern_return_t sendSimple(mach_port_t dest, mach_msg_type_name_t destType, mach_port_t reply, int id,
	const uint32_t* words, int count)
{
	simple_msg msg;
	int i;
	memset(&msg, 0, sizeof(msg));
	msg.header.msgh_bits = MACH_MSGH_BITS(destType, reply != MACH_PORT_NULL ? MACH_MSG_TYPE_MAKE_SEND_ONCE : 0);
	msg.header.msgh_size = sizeof(msg);
	msg.header.msgh_remote_port = dest;
	msg.header.msgh_local_port = reply;
	msg.header.msgh_id = id;
	for (i = 0; i < count && i < 8; i++)
		put32(msg.data + i * 4, words[i]);
	return mach_msg(&msg.header, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof(msg), 0, MACH_PORT_NULL, 5000,
		MACH_PORT_NULL);
}

// A FRAME_SIZE buffer and a read-write memory entry for it
static int makeShared(vm_address_t* addr, mach_port_t* entry)
{
	memory_object_size_t size = FRAME_SIZE;
	if (vm_allocate(mach_task_self(), addr, FRAME_SIZE, VM_FLAGS_ANYWHERE) != KERN_SUCCESS)
		return 0;
	return mach_make_memory_entry_64(mach_task_self(), &size, *addr, VM_PROT_READ | VM_PROT_WRITE, entry,
		MACH_PORT_NULL) == KERN_SUCCESS && size >= FRAME_SIZE;
}

static kern_return_t sendHello(mach_port_t dest, int id, mach_port_t own, mach_port_t entry, mach_port_t extra,
	uint32_t seed, void* oolData)
{
	hello_msg msg;
	memset(&msg, 0, sizeof(msg));
	msg.header.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0) | MACH_MSGH_BITS_COMPLEX;
	msg.header.msgh_size = sizeof(msg);
	msg.header.msgh_remote_port = dest;
	msg.header.msgh_id = id;
	msg.body.msgh_descriptor_count = 4;
	msg.port.name = own;
	msg.port.disposition = MACH_MSG_TYPE_MAKE_SEND;
	msg.port.type = MACH_MSG_PORT_DESCRIPTOR;
	msg.ool.address = oolData;
	msg.ool.size = OOL_SIZE;
	msg.ool.copy = MACH_MSG_VIRTUAL_COPY;
	msg.ool.deallocate = FALSE;
	msg.ool.type = MACH_MSG_OOL_DESCRIPTOR;
	msg.entry.name = entry;
	msg.entry.disposition = MACH_MSG_TYPE_COPY_SEND;
	msg.entry.type = MACH_MSG_PORT_DESCRIPTOR;
	msg.extra.name = extra;
	msg.extra.disposition = extra != MACH_PORT_NULL ? MACH_MSG_TYPE_MAKE_SEND : 0;
	msg.extra.type = MACH_MSG_PORT_DESCRIPTOR;
	put32(msg.data, MAGIC);
	put32(msg.data + 4, seed);
	put32(msg.data + 8, FRAME_SIZE);
	put32(msg.data + 12, sizeof(void*));
	return mach_msg(&msg.header, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof(msg), 0, MACH_PORT_NULL, 5000,
		MACH_PORT_NULL);
}

// Checks a received hello_msg; returns a bit mask of the failed checks (0 = fine), so that the helper can report
static uint32_t verifyHello(const hello_msg* msg, int id, uint32_t seed, int wantExtra)
{
	uint32_t bad = 0, i;
	const unsigned char* ool;
	if (msg->header.msgh_id != id) bad |= 1 << 0;
	if (!(msg->header.msgh_bits & MACH_MSGH_BITS_COMPLEX)) bad |= 1 << 1;
	if (msg->header.msgh_size != sizeof(hello_msg)) bad |= 1 << 2;
	if (msg->body.msgh_descriptor_count != 4) bad |= 1 << 3;
	if (msg->port.type != MACH_MSG_PORT_DESCRIPTOR || msg->port.disposition != MACH_MSG_TYPE_PORT_SEND
			|| !MACH_PORT_VALID(msg->port.name)) bad |= 1 << 4;
	if (msg->ool.type != MACH_MSG_OOL_DESCRIPTOR || msg->ool.size != OOL_SIZE || msg->ool.address == NULL)
		bad |= 1 << 5;
	else
	{
		ool = (const unsigned char*) msg->ool.address;
		for (i = 0; i < OOL_SIZE; i++)
			if (ool[i] != oolByte(i, seed))
			{
				bad |= 1 << 6;
				break;
			}
	}
	if (msg->entry.type != MACH_MSG_PORT_DESCRIPTOR || msg->entry.disposition != MACH_MSG_TYPE_PORT_SEND
			|| !MACH_PORT_VALID(msg->entry.name)) bad |= 1 << 7;
	if (wantExtra ? (msg->extra.disposition != MACH_MSG_TYPE_PORT_SEND || !MACH_PORT_VALID(msg->extra.name))
			: msg->extra.name != MACH_PORT_NULL) bad |= 1 << 8;
	if (get32(msg->data) != MAGIC || get32(msg->data + 4) != seed || get32(msg->data + 8) != FRAME_SIZE)
		bad |= 1 << 9;
	return bad;
}

static void fillOol(unsigned char* p, uint32_t seed)
{
	uint32_t i;
	for (i = 0; i < OOL_SIZE; i++)
		p[i] = oolByte(i, seed);
}

static int helperMain(const char* name)
{
	mach_port_t client = MACH_PORT_NULL, own = MACH_PORT_NULL, entry = MACH_PORT_NULL, prev, peer = MACH_PORT_NULL;
	vm_address_t frame = 0, theirs = 0;
	unsigned char* ool;
	any_msg msg;
	uint32_t words[6];
	int gen = 1, senderPid = -1, senderUid = -1;

	if (bootstrap_look_up(bootstrap_port, (char*) name, &client) != KERN_SUCCESS)
		return 10;
	if (mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &own) != KERN_SUCCESS)
		return 11;
	if (!makeShared(&frame, &entry))
		return 12;
	drawFrame((unsigned char*) frame, gen);
	ool = (unsigned char*) malloc(OOL_SIZE);
	fillOol(ool, 0x64);
	if (sendHello(client, MSG_HELLO, own, entry, MACH_PORT_NULL, 0x64, ool) != KERN_SUCCESS)
		return 13;

	for (;;)
	{
		if (receiveAudited(own, &msg, 30000, &senderPid, &senderUid) != KERN_SUCCESS)
			return 14;
		switch (msg.u.hello.header.msgh_id)
		{
		case MSG_HELLO_ACK:
		{
			hello_msg* h = &msg.u.hello;
			uint32_t bad = verifyHello(h, MSG_HELLO_ACK, 0x32, 1);
			uint32_t ok = 0;
			// The client's buffer, mapped read-write: check its pixels, then write generation 7 into it
			if (!bad && vm_map(mach_task_self(), &theirs, FRAME_SIZE, 0, VM_FLAGS_ANYWHERE, h->entry.name, 0, FALSE,
					VM_PROT_READ | VM_PROT_WRITE, VM_PROT_READ | VM_PROT_WRITE, VM_INHERIT_NONE) == KERN_SUCCESS)
			{
				ok = frameIs((const unsigned char*) theirs, 3);
				drawFrame((unsigned char*) theirs, 7);
			}
			// Watch the doomed port, and the client's own port
			if (!bad && mach_port_request_notification(mach_task_self(), h->extra.name, MACH_NOTIFY_DEAD_NAME, 0, own,
					MACH_MSG_TYPE_MAKE_SEND_ONCE, &prev) != KERN_SUCCESS)
				bad |= 1 << 10;
			if (h->ool.address)
				vm_deallocate(mach_task_self(), (vm_address_t) h->ool.address, h->ool.size);
			words[0] = bad;
			words[1] = ok;
			words[2] = (uint32_t) h->port.name;
			words[3] = (uint32_t) h->extra.name;
			words[4] = senderPid == (int) getppid();
			words[5] = senderUid == (int) geteuid();
			peer = h->port.name;
			if (MACH_PORT_VALID(h->entry.name))
				mach_port_deallocate(mach_task_self(), h->entry.name);
			if (sendSimple(h->header.msgh_remote_port, MACH_MSG_TYPE_MOVE_SEND_ONCE, MACH_PORT_NULL, MSG_RESULT, words,
					6) != KERN_SUCCESS)
				return 15;
			break;
		}
		case MSG_REDRAW:
			drawFrame((unsigned char*) frame, ++gen);
			words[0] = gen;
			sendSimple(msg.u.simple.header.msgh_remote_port, MACH_MSG_TYPE_MOVE_SEND_ONCE, MACH_PORT_NULL,
				MSG_REDRAWN, words, 1);
			break;
		case MACH_NOTIFY_DEAD_NAME:
			words[0] = (uint32_t) msg.u.dead.not_port;
			sendSimple(peer, MACH_MSG_TYPE_COPY_SEND, MACH_PORT_NULL, MSG_DOOMED_DIED, words, 1);
			break;
		case MSG_QUIT:
			return 0;
		default:
			return 16;
		}
	}
}

static int clientMain(const char* helper)
{
	char name[128];
	mach_port_t checkin = MACH_PORT_NULL, own = MACH_PORT_NULL, doomed = MACH_PORT_NULL, entry = MACH_PORT_NULL;
	mach_port_t helperPort = MACH_PORT_NULL, reply = MACH_PORT_NULL, prev = MACH_PORT_NULL, nsPort = MACH_PORT_NULL;
	vm_address_t mine = 0, theirs = 0;
	unsigned char* ool;
	pid_t pid = -1;
	int status = -1, i, senderPid = -1, senderUid = -1;
	any_msg msg;
	kern_return_t kr;
	char* args[4];

	printf("client: %d-bit, %s-endian\n", (int) sizeof(void*) * 8, *(const char*) &(int){ 1 } ? "little" : "big");

	// 1. A bootstrap name, a 64-bit helper started with posix_spawn, its hello
	snprintf(name, sizeof(name), "org.darlinghq.test.crossipc.%d", (int) getpid());
	CHECK(bootstrap_check_in(bootstrap_port, name, &checkin) == KERN_SUCCESS && MACH_PORT_VALID(checkin));
	args[0] = (char*) helper;
	args[1] = "helper";
	args[2] = name;
	args[3] = NULL;
	CHECK(posix_spawn(&pid, helper, NULL, NULL, args, environ) == 0 && pid > 0);
	if (pid <= 0)
		return failures;

	kr = receiveAudited(checkin, &msg, 20000, &senderPid, &senderUid);
	CHECK(kr == KERN_SUCCESS);
	if (kr != KERN_SUCCESS)
	{
		waitpid(pid, &status, 0);
		printf("helper exited with status 0x%x\n", status);
		return failures;
	}
	{
		hello_msg* h = &msg.u.hello;
		uint32_t bad = verifyHello(h, MSG_HELLO, 0x64, 0);
		printf("hello: id 0x%x bits 0x%x size %u descriptors %u, check mask 0x%x\n", h->header.msgh_id,
			h->header.msgh_bits, h->header.msgh_size, h->body.msgh_descriptor_count, bad);
		CHECK(h->header.msgh_id == MSG_HELLO);
		CHECK(h->header.msgh_size == sizeof(hello_msg));
		CHECK((h->header.msgh_bits & MACH_MSGH_BITS_COMPLEX) != 0);
		CHECK(h->body.msgh_descriptor_count == 4);
		CHECK(h->port.type == MACH_MSG_PORT_DESCRIPTOR && h->port.disposition == MACH_MSG_TYPE_PORT_SEND
			&& MACH_PORT_VALID(h->port.name));
		CHECK(h->ool.type == MACH_MSG_OOL_DESCRIPTOR && h->ool.size == OOL_SIZE);
		CHECK((bad & (1 << 6)) == 0 && (bad & (1 << 5)) == 0);   // OOL contents
		CHECK(h->entry.type == MACH_MSG_PORT_DESCRIPTOR && MACH_PORT_VALID(h->entry.name));
		CHECK(h->extra.name == MACH_PORT_NULL);
		CHECK(get32(h->data) == MAGIC && get32(h->data + 4) == 0x64 && get32(h->data + 8) == FRAME_SIZE
			&& get32(h->data + 12) == 8);
		// the audit trailer names the sender: the spawned helper, with this process's user
		printf("hello audit trailer: pid %d (helper %d) uid %d\n", senderPid, (int) pid, senderUid);
		CHECK(senderPid == (int) pid);
		CHECK(senderUid == (int) geteuid());
		helperPort = h->port.name;
		if (h->ool.address)
			vm_deallocate(mach_task_self(), (vm_address_t) h->ool.address, h->ool.size);

		// 2. The helper's frame, mapped read-only
		kr = vm_map(mach_task_self(), &theirs, FRAME_SIZE, 0, VM_FLAGS_ANYWHERE, h->entry.name, 0, FALSE,
			VM_PROT_READ, VM_PROT_READ, VM_INHERIT_NONE);
		CHECK(kr == KERN_SUCCESS && theirs != 0);
		if (kr == KERN_SUCCESS)
			CHECK(frameIs((const unsigned char*) theirs, 1));
		mach_port_deallocate(mach_task_self(), h->entry.name);
	}
	if (!MACH_PORT_VALID(helperPort))
		return failures;

	// Watch the helper's port; the client's own port tells when its last sender (the helper) is gone
	CHECK(mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &own) == KERN_SUCCESS);
	CHECK(mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &nsPort) == KERN_SUCCESS);
	CHECK(mach_port_request_notification(mach_task_self(), own, MACH_NOTIFY_NO_SENDERS, 1, nsPort,
		MACH_MSG_TYPE_MAKE_SEND_ONCE, &prev) == KERN_SUCCESS);
	CHECK(mach_port_request_notification(mach_task_self(), helperPort, MACH_NOTIFY_DEAD_NAME, 0, own,
		MACH_MSG_TYPE_MAKE_SEND_ONCE, &prev) == KERN_SUCCESS);

	// 3. The client's hello: its port, OOL data, a memory entry of its buffer (generation 3), a doomed port
	CHECK(makeShared(&mine, &entry));
	drawFrame((unsigned char*) mine, 3);
	CHECK(mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &doomed) == KERN_SUCCESS);
	CHECK(mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &reply) == KERN_SUCCESS);
	ool = (unsigned char*) malloc(OOL_SIZE);
	fillOol(ool, 0x32);
	{
		hello_msg h;
		memset(&h, 0, sizeof(h));
		h.header.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE)
			| MACH_MSGH_BITS_COMPLEX;
		h.header.msgh_size = sizeof(h);
		h.header.msgh_remote_port = helperPort;
		h.header.msgh_local_port = reply;
		h.header.msgh_id = MSG_HELLO_ACK;
		h.body.msgh_descriptor_count = 4;
		h.port.name = own;
		h.port.disposition = MACH_MSG_TYPE_MAKE_SEND;
		h.port.type = MACH_MSG_PORT_DESCRIPTOR;
		h.ool.address = ool;
		h.ool.size = OOL_SIZE;
		h.ool.copy = MACH_MSG_VIRTUAL_COPY;
		h.ool.type = MACH_MSG_OOL_DESCRIPTOR;
		h.entry.name = entry;
		h.entry.disposition = MACH_MSG_TYPE_COPY_SEND;
		h.entry.type = MACH_MSG_PORT_DESCRIPTOR;
		h.extra.name = doomed;
		h.extra.disposition = MACH_MSG_TYPE_MAKE_SEND;
		h.extra.type = MACH_MSG_PORT_DESCRIPTOR;
		put32(h.data, MAGIC);
		put32(h.data + 4, 0x32);
		put32(h.data + 8, FRAME_SIZE);
		put32(h.data + 12, sizeof(void*));
		CHECK(mach_msg(&h.header, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof(h), 0, MACH_PORT_NULL, 5000,
			MACH_PORT_NULL) == KERN_SUCCESS);
	}
	kr = receive(reply, &msg, 10000);
	CHECK(kr == KERN_SUCCESS && msg.u.simple.header.msgh_id == MSG_RESULT);
	if (kr == KERN_SUCCESS)
	{
		printf("helper's view of the client's hello: check mask 0x%x, buffer %s\n", get32(msg.u.simple.data),
			get32(msg.u.simple.data + 4) ? "right" : "wrong");
		CHECK(get32(msg.u.simple.data) == 0);
		CHECK(get32(msg.u.simple.data + 4) == 1);
		// the helper's audit trailer of the client's hello: the client's pid and user
		CHECK(get32(msg.u.simple.data + 16) == 1);
		CHECK(get32(msg.u.simple.data + 20) == 1);
		// the helper wrote generation 7 into the client's buffer through its mapping
		CHECK(frameIs((const unsigned char*) mine, 7));
	}

	// 4. The helper redraws its frame: the client's read-only mapping shows the change (shared, not copied)
	for (i = 2; i <= 3; i++)
	{
		CHECK(sendSimple(helperPort, MACH_MSG_TYPE_COPY_SEND, reply, MSG_REDRAW, NULL, 0) == KERN_SUCCESS);
		kr = receive(reply, &msg, 10000);
		CHECK(kr == KERN_SUCCESS && msg.u.simple.header.msgh_id == MSG_REDRAWN
			&& get32(msg.u.simple.data) == (uint32_t) i);
		if (theirs)
			CHECK(frameIs((const unsigned char*) theirs, i));
	}

	// 5. Dead names: the client destroys the doomed port, the helper is told and says so
	CHECK(mach_port_mod_refs(mach_task_self(), doomed, MACH_PORT_RIGHT_RECEIVE, -1) == KERN_SUCCESS);
	kr = receive(own, &msg, 10000);
	CHECK(kr == KERN_SUCCESS && msg.u.simple.header.msgh_id == MSG_DOOMED_DIED);

	// The helper quits: the client gets a dead-name notification for the helper's port
	CHECK(sendSimple(helperPort, MACH_MSG_TYPE_COPY_SEND, MACH_PORT_NULL, MSG_QUIT, NULL, 0) == KERN_SUCCESS);
	kr = receive(own, &msg, 10000);
	CHECK(kr == KERN_SUCCESS && msg.u.dead.not_header.msgh_id == MACH_NOTIFY_DEAD_NAME);
	if (kr == KERN_SUCCESS)
	{
		printf("dead name: id 0x%x port 0x%x (helper's 0x%x)\n", msg.u.dead.not_header.msgh_id,
			msg.u.dead.not_port, helperPort);
		CHECK(msg.u.dead.not_port == helperPort);
	}

	// ... and the client's port has no senders left: one send right was made (in the client's hello)
	kr = receive(nsPort, &msg, 10000);
	CHECK(kr == KERN_SUCCESS && msg.u.noSenders.not_header.msgh_id == MACH_NOTIFY_NO_SENDERS);
	if (kr == KERN_SUCCESS)
	{
		printf("no senders: id 0x%x count 0x%x\n", msg.u.noSenders.not_header.msgh_id, msg.u.noSenders.not_count);
		CHECK(msg.u.noSenders.not_count == 1);
	}

	CHECK(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0);
	printf("helper exit status 0x%x\n", status);

	printf("%s, %d failures\n", failures ? "FAIL" : "PASS", failures);
	return failures;
}

int main(int argc, char** argv)
{
	setvbuf(stdout, NULL, _IOLBF, 0);
	if (argc == 3 && strcmp(argv[1], "helper") == 0)
		return helperMain(argv[2]);
	if (argc == 2)
		return clientMain(argv[1]);
	fprintf(stderr, "usage: %s <64-bit helper> | helper <name>\n", argv[0]);
	return 2;
}
