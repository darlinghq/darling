/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// The transport of the WebKit runner protocol (RunnerProtocol/WKRChannel.c), run on the host
// against an in-process stand-in for Mach (fakemach/): the handshake takes the hello of the
// process started only (audit trailer), a large body travels out of line, a failed send releases
// what it should and nothing else, and a handler may invalidate the channel that called it.

#include "fake_mach.h"
#include <pthread.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define RUNNER_PID 4242

static int fakeSpawn(pid_t* pid, const char* path, const void* actions, const void* attr, char* const argv[], char* const envp[]);
static pid_t fakeWaitpid(pid_t pid, int* status, int options);
#define posix_spawn fakeSpawn
#define waitpid fakeWaitpid
static int fakeKill(pid_t pid, int sig);
#define kill fakeKill
#define access(path, mode) 0
#include "WKRChannel.c"

static int failures;
#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

// --- ports ----------------------------------------------------------------------------------

#define PORTS 64

typedef struct Packet {
	struct Packet* next;
	pid_t sender;
	void* message;
} Packet;

static struct {
	Packet* head;
	int destroyed;
	int deallocated;        // send rights released
} ports[PORTS];
static uint32_t nextPort = 1;
static pthread_mutex_t portLock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t portCond = PTHREAD_COND_INITIALIZER;
static void* oolRegions[16];
static int oolFreed;
static int failSends;
static int exitedRunner;
static int impostorOnly;
static mach_port_t checkinPort, runnerPort, impostorPort;
mach_port_t bootstrap_port = 0;

static mach_port_t newPort(void)
{
	return nextPort++;
}

mach_port_t mach_task_self(void) { return 0; }

static void push(mach_port_t port, pid_t sender, void* message)
{
	Packet* p = (Packet*) calloc(1, sizeof(*p));
	Packet** link;
	p->sender = sender;
	p->message = message;
	pthread_mutex_lock(&portLock);
	for (link = &ports[port].head; *link != NULL; link = &(*link)->next)
		;
	*link = p;
	pthread_cond_broadcast(&portCond);
	pthread_mutex_unlock(&portLock);
}

kern_return_t mach_msg(mach_msg_header_t* msg, mach_msg_option_t option, mach_msg_size_t send_size,
	mach_msg_size_t rcv_size, mach_port_t rcv_name, mach_msg_timeout_t timeout, mach_port_t notify)
{
	(void) notify;
	if (option & MACH_SEND_MSG) {
		void* copy;
		if (failSends)
			return MACH_SEND_INVALID_DEST;
		copy = malloc(send_size);
		memcpy(copy, msg, send_size);
		// the virtual copy of an out-of-line region
		if (msg->msgh_bits & MACH_MSGH_BITS_COMPLEX) {
			mach_msg_body_t* body = (mach_msg_body_t*) ((mach_msg_header_t*) copy + 1);
			uint8_t* cursor = (uint8_t*) (body + 1);
			mach_msg_size_t i;
			for (i = 0; i < body->msgh_descriptor_count; i++) {
				if (((mach_msg_type_descriptor_t*) cursor)->type == MACH_MSG_OOL_DESCRIPTOR) {
					mach_msg_ool_descriptor_t* od = (mach_msg_ool_descriptor_t*) cursor;
					void* region = malloc(od->size);
					int slot = 0;
					memcpy(region, od->address, od->size);
					od->address = region;
					while (oolRegions[slot] != NULL)
						slot++;
					oolRegions[slot] = region;
					cursor += sizeof(*od);
				} else {
					cursor += sizeof(mach_msg_port_descriptor_t);
				}
			}
		}
		push(msg->msgh_remote_port, getpid(), copy);
		return MACH_MSG_SUCCESS;
	} else {
		Packet* p;
		mach_msg_header_t* header;
		mach_msg_audit_trailer_t trailer;
		pthread_mutex_lock(&portLock);
		while (ports[rcv_name].head == NULL && !ports[rcv_name].destroyed && !(option & MACH_RCV_TIMEOUT))
			pthread_cond_wait(&portCond, &portLock);
		p = ports[rcv_name].head;
		if (ports[rcv_name].destroyed || p == NULL) {
			int destroyed = ports[rcv_name].destroyed;
			pthread_mutex_unlock(&portLock);
			if (destroyed)
				return MACH_RCV_PORT_DIED;
			usleep(timeout * 1000u);
			return MACH_RCV_TIMED_OUT;
		}
		header = (mach_msg_header_t*) p->message;
		if (round_msg(header->msgh_size) + sizeof(trailer) > rcv_size) {
			msg->msgh_size = header->msgh_size;
			pthread_mutex_unlock(&portLock);
			return MACH_RCV_TOO_LARGE;
		}
		ports[rcv_name].head = p->next;
		pthread_mutex_unlock(&portLock);
		memcpy(msg, header, header->msgh_size);
		memset(&trailer, 0, sizeof(trailer));
		trailer.msgh_trailer_type = MACH_MSG_TRAILER_FORMAT_0;
		trailer.msgh_trailer_size = sizeof(trailer);
		trailer.msgh_audit.val[5] = (uint32_t) p->sender;
		memcpy((uint8_t*) msg + round_msg(msg->msgh_size), &trailer, sizeof(trailer));
		free(p->message);
		free(p);
		return MACH_MSG_SUCCESS;
	}
}

// Only used on messages that could not be queued for lack of memory.
void mach_msg_destroy(mach_msg_header_t* msg) { (void) msg; }

kern_return_t mach_port_allocate(mach_port_t task, int right, mach_port_t* name)
{
	(void) task;
	(void) right;
	*name = newPort();
	return KERN_SUCCESS;
}

kern_return_t mach_port_deallocate(mach_port_t task, mach_port_t name)
{
	(void) task;
	ports[name].deallocated++;
	return KERN_SUCCESS;
}

kern_return_t mach_port_mod_refs(mach_port_t task, mach_port_t name, int right, int delta)
{
	(void) task;
	(void) right;
	(void) delta;
	pthread_mutex_lock(&portLock);
	ports[name].destroyed = 1;
	pthread_cond_broadcast(&portCond);
	pthread_mutex_unlock(&portLock);
	return KERN_SUCCESS;
}

kern_return_t mach_port_request_notification(mach_port_t task, mach_port_t name, int msgid, uint32_t sync,
	mach_port_t notify, mach_msg_type_name_t notifyPoly, mach_port_t* previous)
{
	(void) task; (void) name; (void) msgid; (void) sync; (void) notify; (void) notifyPoly;
	*previous = MACH_PORT_NULL;
	return KERN_SUCCESS;
}

// Only out-of-line regions that arrived may be freed: not, say, the memory of a writer.
kern_return_t vm_deallocate(mach_port_t task, vm_address_t address, vm_size_t size)
{
	int i;
	(void) task;
	(void) size;
	for (i = 0; i < 16; i++) {
		if (oolRegions[i] == (void*) address) {
			free(oolRegions[i]);
			oolRegions[i] = NULL;
			oolFreed++;
			return KERN_SUCCESS;
		}
	}
	fprintf(stderr, "vm_deallocate of memory that did not arrive\n");
	failures++;
	return 1;
}

kern_return_t bootstrap_check_in(mach_port_t bp, const char* name, mach_port_t* port)
{
	(void) bp;
	(void) name;
	*port = checkinPort = newPort();
	return KERN_SUCCESS;
}

kern_return_t bootstrap_look_up(mach_port_t bp, const char* name, mach_port_t* port)
{
	(void) bp;
	(void) name;
	*port = checkinPort;
	return KERN_SUCCESS;
}

// --- run loop, bundle, process --------------------------------------------------------------

struct FakeSource {
	CFRunLoopSourceContext context;
	int refs;
};

static CFRunLoopSourceRef lastSource;

CFRunLoopRef CFRunLoopGetMain(void) { return NULL; }
CFRunLoopSourceRef CFRunLoopSourceCreate(void* allocator, long order, CFRunLoopSourceContext* context)
{
	CFRunLoopSourceRef s = (CFRunLoopSourceRef) calloc(1, sizeof(*s));
	(void) allocator;
	(void) order;
	s->context = *context;
	lastSource = s;
	return s;
}
void CFRunLoopAddSource(CFRunLoopRef loop, CFRunLoopSourceRef source, const void* mode) { (void) loop; (void) source; (void) mode; }
void CFRunLoopSourceSignal(CFRunLoopSourceRef source) { (void) source; }
void CFRunLoopWakeUp(CFRunLoopRef loop) { (void) loop; }
void CFRunLoopSourceInvalidate(CFRunLoopSourceRef source) { (void) source; }
void CFRelease(void* object) { free(object); }
CFBundleRef CFBundleGetMainBundle(void) { return NULL; }
CFURLRef CFBundleCopyBundleURL(CFBundleRef bundle) { (void) bundle; return NULL; }
Boolean CFURLGetFileSystemRepresentation(CFURLRef url, Boolean resolve, UInt8* buffer, long length)
{
	(void) url; (void) resolve; (void) buffer; (void) length;
	return 0;
}

// A hello as a runner sends it, from process sender, carrying a right to port.
static void sendHello(pid_t sender, mach_port_t port)
{
	WKRWriter w;
	mach_msg_header_t* header;
	mach_msg_body_t* body;
	mach_msg_port_descriptor_t* pd;
	mach_msg_size_t size;

	WKRWriterInit(&w);
	WKRWriteHeader(&w, 1, 0, 0, 0);
	size = sizeof(*header) + sizeof(*body) + sizeof(*pd) + w.length;
	header = (mach_msg_header_t*) calloc(1, size);
	header->msgh_bits = MACH_MSGH_BITS_COMPLEX;
	header->msgh_size = size;
	header->msgh_id = WKR_MSG_HELLO;
	body = (mach_msg_body_t*) (header + 1);
	body->msgh_descriptor_count = 1;
	pd = (mach_msg_port_descriptor_t*) (body + 1);
	pd->name = port;
	pd->type = MACH_MSG_PORT_DESCRIPTOR;
	memcpy(pd + 1, w.bytes, w.length);
	WKRWriterFree(&w);
	push(checkinPort, sender, header);
}

static int fakeSpawn(pid_t* pid, const char* path, const void* actions, const void* attr, char* const argv[], char* const envp[])
{
	(void) path; (void) actions; (void) attr; (void) argv; (void) envp;
	*pid = RUNNER_PID;
	impostorPort = newPort();
	runnerPort = newPort();
	sendHello(666, impostorPort);
	if (!impostorOnly)
		sendHello(RUNNER_PID, runnerPort);
	return 0;
}

static pid_t fakeWaitpid(pid_t pid, int* status, int options)
{
	(void) options;
	*status = 0;
	return exitedRunner ? pid : 0;
}

static int fakeKill(pid_t pid, int sig)
{
	(void) pid;
	(void) sig;
	return 0;
}

// --- tests ----------------------------------------------------------------------------------

static int disconnects;

static void onMessage(WKRChannel* channel, WKRMessage* message, void* context)
{
	(void) channel;
	(void) message;
	(void) context;
}

static void onDisconnect(WKRChannel* channel, void* context)
{
	(void) context;
	disconnects++;
	WKRChannelInvalidate(channel);
}

// Takes the next message the channel sent to the runner.
static int takeSent(WKRMessage* out)
{
	void* storage = NULL;
	if (receiveMachMessage(runnerPort, 1, &storage) != MACH_MSG_SUCCESS)
		return 0;
	return decodeMachMessage(storage, out);
}

static void testImpostor(void)
{
	impostorOnly = 1;
	exitedRunner = 1;
	CHECK(WKRChannelSpawnRunner("runner", onMessage, onDisconnect, NULL) == NULL);
	CHECK(ports[impostorPort].deallocated == 1);
	impostorOnly = 0;
	exitedRunner = 0;
}

static void testChannel(void)
{
	static uint8_t blob[3 * WKR_INLINE_BODY_MAX + 1];
	WKRChannel* channel;
	WKRMessage message;
	WKRWriter w;
	uint32_t length = 0, i;
	const uint8_t* bytes;
	mach_port_t moved;
	mach_dead_name_notification_t* notification;
	CFRunLoopSourceRef source;

	channel = WKRChannelSpawnRunner("runner", onMessage, onDisconnect, NULL);
	CHECK(channel != NULL);
	if (channel == NULL)
		return;
	source = lastSource;
	CHECK(channel->peerPort == runnerPort && ports[impostorPort].deallocated == 1);
	CHECK(takeSent(&message) && message.msgID == WKR_MSG_HELLO_ACK && message.oolAddress == NULL);
	WKRMessageDispose(&message);

	// a body too large to send inline
	for (i = 0; i < sizeof(blob); i++)
		blob[i] = (uint8_t) (i * 7);
	WKRChannelBeginMessage(channel, &w, 9, 0);
	WKRWriteBytes(&w, blob, sizeof(blob));
	CHECK(WKRChannelSend(channel, WKR_MSG_LOAD_DATA, &w, MACH_PORT_NULL, 0) == 0);
	CHECK(takeSent(&message) && message.oolAddress != NULL && message.header.viewID == 9);
	bytes = WKRReadBytes(&message.body, &length, NULL);
	CHECK(length == sizeof(blob) && bytes != NULL && memcmp(bytes, blob, length) == 0);
	CHECK(oolFreed == 0);
	WKRMessageDispose(&message);
	CHECK(oolFreed == 1);

	// a failed send releases the right that was to move; the writer's memory stays the writer's
	failSends = 1;
	moved = newPort();
	WKRChannelBeginMessage(channel, &w, 9, 0);
	WKRWriteBytes(&w, blob, sizeof(blob));
	CHECK(WKRChannelSend(channel, WKR_MSG_SURFACE, &w, moved, MACH_MSG_TYPE_MOVE_SEND) != 0);
	CHECK(ports[moved].deallocated == 1 && oolFreed == 1);
	failSends = 0;

	// the runner dies; the handler invalidates the channel from inside its own run loop source
	notification = (mach_dead_name_notification_t*) calloc(1, sizeof(*notification));
	notification->not_header.msgh_size = sizeof(*notification);
	notification->not_header.msgh_id = MACH_NOTIFY_DEAD_NAME;
	notification->not_port = runnerPort;
	push(channel->ownPort, 0, notification);
	while (WKRChannelIsConnected(channel))
		usleep(1000);
	{
		// the source is released with the channel
		CFRunLoopSourceContext context = source->context;
		context.perform(context.info);
	}
	CHECK(disconnects == 1);
}

int main(void)
{
	testImpostor();
	testChannel();
	if (failures != 0) {
		fprintf(stderr, "%d check(s) failed\n", failures);
		return 1;
	}
	printf("webkit runner channel: all checks passed\n");
	return 0;
}
