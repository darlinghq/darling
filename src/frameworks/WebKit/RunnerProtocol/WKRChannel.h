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

// One end of the connection between a WebKit proxy (the client) and the WebKit runner, over Mach
// messages. Shared by both ends; plain C (see WKRProtocol.h).
//
// Each end owns one receive right and holds a send right to the other end's. A thread of the
// channel receives everything sent to it. Messages are handed to the handler on the main thread,
// from a source of the main run loop (common modes), in the order they arrived. A reply to a
// synchronous request goes to the thread waiting for it instead.
//
// While the main thread waits for a reply, it handles the requests that want a reply themselves
// (the peer's synchronous questions) as they come, so two ends asking each other at once do not
// wait for each other forever. Other messages stay queued for the run loop, in order.
//
// The channel notices the death of the peer (a dead-name notification of its port) and then calls
// the disconnect handler on the main thread, once; requests waiting for a reply fail.

#ifndef WKR_CHANNEL_H
#define WKR_CHANNEL_H

#include <mach/mach.h>
#include <sys/types.h>
#include "WKRWire.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct WKRChannel WKRChannel;

typedef struct WKRMessage {
	uint32_t msgID;           // msgh_id
	WKRHeader header;
	WKRReader body;           // positioned after the common header
	// The first port right the message carried (the receiver owns it), or MACH_PORT_NULL.
	mach_port_t port;
	// private
	void* storage;
	void* oolAddress;
	uint32_t oolSize;
} WKRMessage;

// Called on the main thread. The message is disposed of after the call; take its port (set it to
// MACH_PORT_NULL) to keep it.
typedef void (*WKRMessageHandler)(WKRChannel* channel, WKRMessage* message, void* context);
typedef void (*WKRDisconnectHandler)(WKRChannel* channel, void* context);

// Client: starts the runner at path and connects to it, accepting the hello only from the process
// started (audit trailer). NULL if the runner cannot be started or
// does not answer; the caller then carries on without one.
WKRChannel* WKRChannelSpawnRunner(const char* path, WKRMessageHandler handler, WKRDisconnectHandler disconnect, void* context);

// Runner: connects to the client that started it, which checked in the bootstrap name given.
WKRChannel* WKRChannelConnectToClient(const char* checkinName, WKRMessageHandler handler, WKRDisconnectHandler disconnect, void* context);

pid_t WKRChannelPeerPID(WKRChannel* channel);
int WKRChannelIsConnected(WKRChannel* channel);

// Starts a message in w: initializes it and writes the common header with a new serial, which is
// returned. The fields of the message follow.
uint32_t WKRChannelBeginMessage(WKRChannel* channel, WKRWriter* w, uint32_t viewID, uint32_t flags);
// Starts a WKR_MSG_REPLY to request in w, with its status. Fields of the result follow.
void WKRChannelBeginReply(WKRChannel* channel, WKRWriter* w, const WKRMessage* request, int32_t status);

// Sends the message and frees w. With a port, it is sent with the disposition given
// (MACH_MSG_TYPE_MOVE_SEND, MACH_MSG_TYPE_COPY_SEND or MACH_MSG_TYPE_MAKE_SEND). Returns 0 on success.
int WKRChannelSend(WKRChannel* channel, uint32_t msgID, WKRWriter* w, mach_port_t port, mach_msg_type_name_t disposition);

// Sends a message begun with WKR_FLAG_WANTS_REPLY and waits up to timeoutMS for its reply, which is
// stored in reply (dispose of it with WKRMessageDispose). Returns 0 when a reply came; the status of
// the reply is then the first field of its body. Must be called on the main thread.
int WKRChannelSendSync(WKRChannel* channel, uint32_t msgID, WKRWriter* w, mach_port_t port, mach_msg_type_name_t disposition,
	uint32_t serial, unsigned timeoutMS, WKRMessage* reply);

// Answers a request that wants a reply with just a status.
void WKRChannelReplyStatus(WKRChannel* channel, const WKRMessage* request, int32_t status);

void WKRMessageDispose(WKRMessage* message);

// Stops receiving, drops queued messages and closes the ports. No handler is called afterwards.
// The channel is freed; it may be called from one of its own handlers, and then the memory goes
// when that returns. Main thread only.
void WKRChannelInvalidate(WKRChannel* channel);

#ifdef __cplusplus
}
#endif

#endif
