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
#include <opendirectory/odutils.h>
#include <stdatomic.h>
#include <stdlib.h>

// The caller and the reply block each hold one reference; nothing on the caller's stack is reachable
// from the block, so a reply that comes after the timeout (or never) cannot touch freed memory.
typedef struct
{
	atomic_int refs;
	dispatch_semaphore_t done;
	CFDataRef data;
	uint64_t code;
	bool connectionError;
} context_t;

static void contextRelease(context_t* ctx)
{
	if (atomic_fetch_sub(&ctx->refs, 1) == 1)
	{
		if (ctx->data != NULL)
			CFRelease(ctx->data);
		dispatch_release(ctx->done);
		free(ctx);
	}
}

static CFStringRef text(const char* s)
{
	return CFStringCreateWithCString(kCFAllocatorDefault, s, kCFStringEncodingUTF8);
}

static void fail(odapi_outcome_t* outcome, uint64_t code, const char* message)
{
	outcome->code = code;
	outcome->text = text(message);
}

void odapi_call(odapi_send_t send, uint64_t timeout_ns, CFDictionaryRef request, CFIndex error_index, odapi_outcome_t* outcome)
{
	outcome->code = 0;
	outcome->result = NULL;
	outcome->text = NULL;

	CFDataRef data = CFPropertyListCreateData(kCFAllocatorDefault, request, kCFPropertyListBinaryFormat_v1_0, 0, NULL);
	if (data == NULL)
	{
		fail(outcome, ODAPI_ERROR_DAEMON, "cannot encode the request");
		return;
	}
	if (CFDataGetLength(data) > SCHEMA_MAX_REQUEST_BYTES)
	{
		CFRelease(data);
		fail(outcome, ODAPI_ERROR_PARAMETER, "request exceeds protocol size limit");
		return;
	}

	context_t* ctx = calloc(1, sizeof(*ctx));
	if (ctx == NULL)
	{
		CFRelease(data);
		fail(outcome, ODAPI_ERROR_DAEMON, "out of memory");
		return;
	}
	atomic_init(&ctx->refs, 2);
	ctx->done = dispatch_semaphore_create(0);
	if (ctx->done == NULL)
	{
		free(ctx);
		CFRelease(data);
		fail(outcome, ODAPI_ERROR_DAEMON, "out of memory");
		return;
	}

	odapi_cancel_t cancel = send(data, ^(CFDataRef replyData, uint64_t code, bool connectionError) {
		ctx->data = replyData != NULL ? CFDataCreateCopy(kCFAllocatorDefault, replyData) : NULL;
		ctx->code = code;
		ctx->connectionError = connectionError;
		dispatch_semaphore_signal(ctx->done);
		contextRelease(ctx);
	});
	CFRelease(data);

	bool replied = dispatch_semaphore_wait(ctx->done, dispatch_time(DISPATCH_TIME_NOW, timeout_ns)) == 0;
	if (cancel != NULL)
	{
		cancel(!replied);
		Block_release(cancel);
	}
	if (!replied)
	{
		contextRelease(ctx);
		fail(outcome, ODAPI_ERROR_TIMEOUT, "no reply from opendirectoryd within 5 s; the change may have been applied");
		return;
	}

	if (ctx->connectionError)
	{
		fail(outcome, ODAPI_ERROR_DAEMON, "cannot reach opendirectoryd");
	}
	else
	{
		CFPropertyListRef plist = ctx->data != NULL
				? CFPropertyListCreateWithData(kCFAllocatorDefault, ctx->data, kCFPropertyListImmutable, NULL, NULL) : NULL;
		CFStringRef function = NULL;
		schema_deconstruct_result(plist, &function, &outcome->result);
		if (function != NULL)
			CFRelease(function);
		if (plist != NULL)
			CFRelease(plist);

		outcome->code = ctx->code;
		if (outcome->result == NULL)
		{
			// No data is only legitimate when the daemon says it could not even encode an answer.
			if (outcome->code == 0)
				outcome->code = ODAPI_ERROR_DAEMON;
			outcome->text = text("opendirectoryd sent no readable reply");
		}
		else if (outcome->code != 0)
		{
			CFTypeRef message = schema_get_value_at_index(outcome->result, (int) error_index);
			outcome->text = message != NULL && CFGetTypeID(message) == CFStringGetTypeID()
					? CFRetain(message) : text("opendirectoryd reported an error");
		}
	}
	contextRelease(ctx);
}

void odapi_change(odapi_send_t send, uint64_t timeout_ns, odapi_op_t op, CFStringRef recordType, CFStringRef recordName,
		CFStringRef attribute, CFTypeRef valueOrValues, odapi_outcome_t* outcome)
{
	CFStringRef const functions[] = { CFSTR("ODRecordSetValue"), CFSTR("ODRecordAddValue"), CFSTR("ODRecordRemoveValue") };
	bool valid = valueOrValues != NULL && CFGetTypeID(valueOrValues) == (op == ODAPI_SET ? CFArrayGetTypeID() : CFStringGetTypeID());

	if (valid && op == ODAPI_SET)
	{
		for (CFIndex i = 0; i < CFArrayGetCount(valueOrValues); i++)
			valid = valid && CFGetTypeID(CFArrayGetValueAtIndex(valueOrValues, i)) == CFStringGetTypeID();
	}
	CFDictionaryRef request = valid
			? schema_construct_request(functions[op], 4, recordType, recordName, attribute, valueOrValues) : NULL;
	if (request == NULL)
	{
		outcome->result = NULL;
		outcome->text = NULL;
		fail(outcome, ODAPI_ERROR_PARAMETER, "the attribute or its values cannot be sent");
		return;
	}
	odapi_call(send, timeout_ns, request, 1, outcome);
	CFRelease(request);
}

static void copyAttribute(const void* key, const void* value, void* context)
{
	struct { CFMutableDictionaryRef out; bool ok; }* copy = context;

	if (CFGetTypeID(key) != CFStringGetTypeID() || CFGetTypeID(value) != CFArrayGetTypeID())
	{
		copy->ok = false;
		return;
	}
	for (CFIndex i = 0; i < CFArrayGetCount(value); i++)
	{
		if (CFGetTypeID(CFArrayGetValueAtIndex(value, i)) != CFStringGetTypeID())
			copy->ok = false;
	}
	CFDictionarySetValue(copy->out, key, value);
}

CFMutableDictionaryRef odapi_copy_attributes(CFTypeRef attributes)
{
	struct { CFMutableDictionaryRef out; bool ok; } copy = { NULL, true };

	if (attributes == NULL || CFGetTypeID(attributes) != CFDictionaryGetTypeID())
		return NULL;
	copy.out = CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFDictionaryApplyFunction(attributes, copyAttribute, &copy);
	if (!copy.ok)
	{
		CFRelease(copy.out);
		return NULL;
	}
	return copy.out;
}
