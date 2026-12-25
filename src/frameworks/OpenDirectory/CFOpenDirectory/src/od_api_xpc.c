/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#include "od_api_client.h"

#include <Block.h>
#include <opendirectory/odconstants.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <xpc/xpc.h>

// One connection per call: the peer's credentials are read when its first message arrives, so a caller
// that changes its euid between calls is seen as what it is at each one. The connection is held by the reply
// handler and by the cancel block the caller gets back; whoever lets go last releases it, so it is never used
// after its release, whether the reply comes in time, late (after the caller gave up and cancelled, which XPC
// answers with an error to the handler) or never.
typedef struct
{
	atomic_int refs;
	xpc_connection_t connection;
} link_t;

static void linkRelease(link_t* link)
{
	if (atomic_fetch_sub(&link->refs, 1) == 1)
	{
		xpc_release(link->connection);
		free(link);
	}
}

odapi_cancel_t odapi_xpc_send(CFDataRef request, odapi_reply_t reply)
{
	link_t* link = calloc(1, sizeof(*link));
	if (link == NULL)
	{
		reply(NULL, 0, true);
		return NULL;
	}
	atomic_init(&link->refs, 2);
	link->connection = xpc_connection_create_mach_service(kODAPIPortName, NULL, 0);
	if (link->connection == NULL)
	{
		free(link);
		reply(NULL, 0, true);
		return NULL;
	}
	xpc_connection_set_event_handler(link->connection, ^(xpc_object_t event) { (void) event; });
	xpc_connection_resume(link->connection);

	xpc_object_t message = xpc_dictionary_create(NULL, NULL, 0);
	if (message == NULL)
	{
		xpc_connection_cancel(link->connection);
		xpc_release(link->connection);
		free(link);
		reply(NULL, 0, true);
		return NULL;
	}
	xpc_dictionary_set_data(message, kODXPCMessageRequest, CFDataGetBytePtr(request), CFDataGetLength(request));
	xpc_connection_send_message_with_reply(link->connection, message, dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^(xpc_object_t answer) {
		if (xpc_get_type(answer) == XPC_TYPE_DICTIONARY)
		{
			size_t length = 0;
			const void* bytes = xpc_dictionary_get_data(answer, kODXPCReplyData, &length);
			CFDataRef data = bytes != NULL ? CFDataCreateWithBytesNoCopy(kCFAllocatorDefault, bytes, length, kCFAllocatorNull) : NULL;
			reply(data, xpc_dictionary_get_uint64(answer, kODXPCReplyError), false);
			if (data != NULL)
				CFRelease(data);
		}
		else
		{
			reply(NULL, 0, true);
		}
		xpc_connection_cancel(link->connection);
		linkRelease(link);
	});
	xpc_release(message);

	return Block_copy(^(bool abandon) {
		if (abandon)
			xpc_connection_cancel(link->connection);
		linkRelease(link);
	});
}
