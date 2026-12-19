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

#ifndef _OD_API_CLIENT_H
#define _OD_API_CLIENT_H

#include <CoreFoundation/CoreFoundation.h>
#include <dispatch/dispatch.h>
#include <stdbool.h>
#include <stdint.h>

// One call to the opendirectoryd api service (opendirectoryd/WIRE.md) with a
// bounded wait. No XPC in here: the transport is a function, so a host test
// can stand in for the daemon. odapi_xpc_send (od_api_xpc.c) is the real one.

// Called once by the transport with the reply: the data of kODXPCReplyData (NULL when absent) and
// kODXPCReplyError, or connection_error when there was no reply message (service not registered,
// interrupted, invalidated). The data is only used during the call.
typedef void (^odapi_reply_t)(CFDataRef data, uint64_t code, bool connection_error);
// The transport also returns a block (or NULL) that odapi_call calls exactly once and then releases: with
// abandon true when no reply came within the time, so the transport can drop the connection (the reply block
// is then called, if at all, with a connection error and stays safe); with false when the reply arrived.
typedef void (^odapi_cancel_t)(bool abandon);
typedef odapi_cancel_t (*odapi_send_t)(CFDataRef request, odapi_reply_t reply);

// kODErrorDaemonError and kODErrorPluginOperationTimeout (CFOpenDirectoryConstants.h), numbers here because
// this file builds without that header.
#define ODAPI_ERROR_PARAMETER 4100 // kODErrorRecordParameterError
#define ODAPI_ERROR_DAEMON 10002
#define ODAPI_ERROR_TIMEOUT 10003

#define ODAPI_TIMEOUT_NS (5ull * NSEC_PER_SEC)

typedef struct
{
	uint64_t code;       // 0, a kODError code from the daemon, or one of the two above
	CFArrayRef result;   // retained, decoded; NULL when there was no usable reply
	CFStringRef text;    // retained error text, NULL on success; the daemon's, or ours for a transport failure
} odapi_outcome_t;

// Sends the request (a dictionary from schema_construct_request), waits at most timeout_ns for the reply
// and fills *outcome; release result and text. error_index is where the daemon puts its error text in
// result (0 for ODNodeCreateRecord, 1 for the others). A timeout means the outcome is unknown: the daemon
// may have committed the change, and the text says so. A reply that arrives after the timeout is dropped
// safely: the request context is reference counted and freed by whoever lets go last.
void odapi_call(odapi_send_t send, uint64_t timeout_ns, CFDictionaryRef request, CFIndex error_index, odapi_outcome_t* outcome);

typedef enum { ODAPI_SET, ODAPI_ADD, ODAPI_REMOVE } odapi_op_t;

// ODRecordSetValue / AddValue / RemoveValue for a directory record (WIRE.md). A set takes an array of
// strings, an add or remove one string; anything else is ODAPI_ERROR_PARAMETER without a call. On success
// result[0] holds the stored record, to be read with odapi_copy_attributes.
void odapi_change(odapi_send_t send, uint64_t timeout_ns, odapi_op_t op, CFStringRef recordType, CFStringRef recordName,
		CFStringRef attribute, CFTypeRef valueOrValues, odapi_outcome_t* outcome);

// A record's attributes from a reply as a new dictionary of arrays of strings; NULL when the value is
// anything else (nothing in it is trusted before it has been checked).
CFMutableDictionaryRef odapi_copy_attributes(CFTypeRef attributes);

// The real transport.
odapi_cancel_t odapi_xpc_send(CFDataRef request, odapi_reply_t reply);

#endif
