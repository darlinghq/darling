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
// Accessibility requests between processes. A client gets the port of a process from launchservicesd, sends it one
// message for a request and gets one message back.
#ifndef _AXTRANSPORT_H_
#define _AXTRANSPORT_H_

#include "AXCodec.h"
#include <HIServices/AXUIElement.h>
#include <mach/mach.h>

typedef enum {
	kAXOperationAttributeNames = 1,
	kAXOperationAttributeValue,
	kAXOperationAttributeValueCount,
	kAXOperationAttributeValues, // argument: the AXValue of a CFRange, the index and the most values
	kAXOperationMultipleValues, // argument: the array of names
	kAXOperationMultipleValuesStopOnError,
	kAXOperationIsSettable,
	kAXOperationSetValue, // argument: the value
	kAXOperationParameterizedNames,
	kAXOperationParameterizedValue, // argument: the parameter
	kAXOperationActionNames,
	kAXOperationActionDescription,
	kAXOperationPerformAction,
	kAXOperationElementAtPosition, // argument: the AXValue of a CGPoint
	kAXOperationObserverAdd,
	kAXOperationObserverRemove,
	kAXOperationObserverRead,
	kAXOperationObserverClose,
} AXOperation;

enum {
	kAXMessageRequest = 0x41585251,
	kAXMessageReply = 0x41585250,
	kAXMessageVersion = 1,
};

// The numbers are little-endian. A request is followed by the name of the attribute or action and the argument, both
// null if the operation has none; the reply to a successful one by its result, or null. The encoding is that of
// AXCodec.h. The message has no port rights besides that for the reply, and no memory outside of it.
typedef struct {
	mach_msg_header_t header;
	UInt32 version;
	UInt32 code; // an AXOperation, or the AXError of a reply
	UInt32 length; // of what follows; the message is longer to end at a multiple of 4
	UInt32 token[2]; // of the element, low half first; 0 in a reply
} AXMessage;

// Makes a request to the process of the element. *result is set on success, and NULL for an operation without a result.
AX_HIDDEN AXError axRequest(AXUIElementRef element, AXOperation operation, CFStringRef name, CFTypeRef argument,
	CFTypeRef *result);

// Whether an answer can hold the value in an array, where it takes at most that many bytes
AX_HIDDEN Boolean axCanBeListed(CFTypeRef value, size_t length);
AX_HIDDEN AXError axObserverRequest(AXOperation operation, pid_t pid, UInt32 pidVersion, uint64_t token,
	CFStringRef name, CFTypeRef argument, CFTypeRef *result);

#endif
