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

// The plain Mach transport of the launchservicesd protocol (LSDProtocol.h), for clients without XPC.
//
// Code of Mac OS X 10.4 and 10.5 (the ppc slice) has no XPC, no libdispatch and no Blocks, so its
// LaunchServices and AE reach launchservicesd over plain Mach messages instead. The operations, their
// dictionary keys and their replies are the ones of LSDProtocol.h; only the way they travel differs:
//
// - A request to launchservicesd goes to the Mach service LSD_MACH_SERVICE_NAME, with message ID
//   LSD_MACH_MSGID_REQUEST. The reply comes back to the request's reply port (a send-once right) with
//   message ID LSD_MACH_MSGID_REQUEST + LSD_MACH_MSGID_REPLY_OFFSET.
// - An Apple event is delivered to the receive port a process checked in with (see below), with message
//   ID LSD_MACH_MSGID_EVENT; the dictionary has "event", the reply has "err" and "reply", as over XPC.
//   An event sent without a reply port is not answered.
//
// Every message has the same layout: a complex message with exactly one port descriptor, then the
// dictionary as a binary property list, preceded by its length:
//
//   mach_msg_header_t             header        MACH_MSGH_BITS_COMPLEX
//   mach_msg_body_t               body          msgh_descriptor_count = 1
//   mach_msg_port_descriptor_t    port          the value of LSD_KEY_ENDPOINT, or MACH_PORT_NULL
//   uint8_t[4]                    length        payload length, little-endian
//   uint8_t[]                     payload       binary property list, padded to 4 bytes
//
// The header and the descriptor are converted between byte orders by the kernel's message path; the
// length is spelled out in one byte order and the property list has its own, so a message reads the same
// in a big-endian and a little-endian process.
//
// Dictionary values: strings are CFStrings, integers (int64 over XPC) are CFNumbers, data is CFData.
// An endpoint (LSD_KEY_ENDPOINT) is not in the dictionary; it is the message's port descriptor:
//
// - LSD_OP_AE_CHECKIN: the request carries a send right to the receive port on which the process
//   takes its Apple events. The registration lasts until that port dies.
// - LSD_OP_AE_LOOKUP: the reply carries a send right on which the found process takes Apple events
//   (LSD_MACH_MSGID_EVENT messages), whatever transport that process uses.
// - LSD_OP_AX_CHECKIN: the request carries a send right to the process's accessibility port.
// - LSD_OP_AX_LOOKUP: the reply carries a send right to that port itself, there is no bridge.
#ifndef _LSD_MACH_PROTOCOL_H
#define _LSD_MACH_PROTOCOL_H

#include <CoreFoundation/CoreFoundation.h>
#include <mach/mach.h>
#include "LSDProtocol.h"

// Clients without XPC: the ppc slice (Mac OS X 10.4/10.5 API only)
#if defined(__ppc__) || defined(__ppc64__)
#	define LSD_USE_MACH_TRANSPORT 1
#else
#	define LSD_USE_MACH_TRANSPORT 0
#endif

#define LSD_MACH_SERVICE_NAME "com.apple.coreservices.launchservicesd.mach"
#define LSD_MACH_SERVICE_NAME_OVERRIDE_ENV "__LSMACHSERVICENAME"

#define LSD_MACH_MSGID_REQUEST 0x4c534400 // 'LSD\0': an operation of LSDProtocol.h, to launchservicesd
#define LSD_MACH_MSGID_EVENT 0x4c534401   // an Apple event, to a receiver
#define LSD_MACH_MSGID_REPLY_OFFSET 100

// The largest property list a message carries
#define LSD_MACH_MAX_PAYLOAD (4 * 1024 * 1024)

#define LSD_MACH_HIDDEN __attribute__((visibility("hidden")))

// Sends a message with the dictionary (and a port right of the given disposition, or MACH_PORT_NULL) to
// dest. With timeoutMs > 0, waits as long for the reply and returns its dictionary (and port, if outPort);
// with timeoutMs == 0, sends without a reply port and returns NULL. NULL also on failure or timeout.
LSD_MACH_HIDDEN CFDictionaryRef lsdMachCall(mach_port_t dest, mach_msg_id_t msgid, CFDictionaryRef dictionary,
	mach_port_t port, mach_msg_type_name_t disposition, int64_t timeoutMs, mach_port_t* outPort);

// Sends the reply of a request to its reply port (a send-once right, consumed).
LSD_MACH_HIDDEN kern_return_t lsdMachReply(mach_port_t replyPort, mach_msg_id_t requestID, CFDictionaryRef dictionary,
	mach_port_t port, mach_msg_type_name_t disposition);

// Reads a received message: its dictionary (+1) and the port of its descriptor. Returns false for a message
// that does not have the layout above; its rights are then left to the caller.
LSD_MACH_HIDDEN Boolean lsdMachParse(const mach_msg_header_t* message, CFDictionaryRef* outDictionary,
	mach_port_t* outPort);

// The send right to launchservicesd's Mach service (looked up once), or MACH_PORT_NULL. Only the service of the system's
// launchd is found, not one that a process registered under the same name in its own session.
LSD_MACH_HIDDEN mach_port_t lsdMachServicePort(void);

// Dictionary helpers for the value types of the protocol
LSD_MACH_HIDDEN void lsdMachSetString(CFMutableDictionaryRef dictionary, const char* key, const char* value);
LSD_MACH_HIDDEN void lsdMachSetInt64(CFMutableDictionaryRef dictionary, const char* key, int64_t value);
LSD_MACH_HIDDEN void lsdMachSetData(CFMutableDictionaryRef dictionary, const char* key, const void* bytes, size_t length);
LSD_MACH_HIDDEN int64_t lsdMachGetInt64(CFDictionaryRef dictionary, const char* key);
LSD_MACH_HIDDEN CFDataRef lsdMachGetData(CFDictionaryRef dictionary, const char* key);
// Copies the string into buffer; false when it is missing or too long
LSD_MACH_HIDDEN Boolean lsdMachGetString(CFDictionaryRef dictionary, const char* key, char* buffer, size_t size);

#endif
