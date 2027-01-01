/* Copyright (C) 2026 Lubos Dolezel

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

#include "OTInternal.h"

#if !__LP64__

#include <stdlib.h>

typedef struct OTAllocation {
	struct OTAllocation* next;
	OTStructType type;
	union {
		TBind bind;
		TOptMgmt options;
		TCall call;
		TDiscon disconnect;
		TUnitData unitData;
		TUDErr unitError;
		TEndpointInfo info;
		TReply reply;
		TRequest request;
		TUnitRequest unitRequest;
		TUnitReply unitReply;
	} value;
} OTAllocation;

static OTAllocation* allocations;

typedef struct OTLayout {
	size_t addr;
	size_t opt;
	size_t data;
} OTLayout;

#define NO_FIELD SIZE_MAX
#define FIELD(type, field) offsetof(type, field)

static const OTLayout layouts[] = {
	[T_BIND] = { FIELD(TBind, addr), NO_FIELD, NO_FIELD },
	[T_OPTMGMT] = { NO_FIELD, FIELD(TOptMgmt, opt), NO_FIELD },
	[T_CALL] = { FIELD(TCall, addr), FIELD(TCall, opt), FIELD(TCall, udata) },
	[T_DIS] = { NO_FIELD, NO_FIELD, FIELD(TDiscon, udata) },
	[T_UNITDATA] = { FIELD(TUnitData, addr), FIELD(TUnitData, opt), FIELD(TUnitData, udata) },
	[T_UDERROR] = { FIELD(TUDErr, addr), FIELD(TUDErr, opt), NO_FIELD },
	[T_INFO] = { NO_FIELD, NO_FIELD, NO_FIELD },
	[T_REPLYDATA] = { NO_FIELD, FIELD(TReply, opt), FIELD(TReply, data) },
	[T_REQUESTDATA] = { NO_FIELD, FIELD(TRequest, opt), FIELD(TRequest, data) },
	[T_UNITREQUEST] = { FIELD(TUnitRequest, addr), FIELD(TUnitRequest, opt), FIELD(TUnitRequest, udata) },
	[T_UNITREPLY] = { NO_FIELD, FIELD(TUnitReply, opt), FIELD(TUnitReply, udata) },
};
#undef FIELD

static size_t fieldCapacity(OTDataSize size, UInt32 fields, UInt32 flag, size_t offset)
{
	if (!(fields & flag) || offset == NO_FIELD)
		return 0;
	// GUESS: Use a working buffer for fields whose provider has no fixed limit.
	return size > 0 ? (size_t) size : size == T_INFINITE ? 1024 : 0;
}

static void assignBuffer(UInt8* base, size_t offset, UInt8** next, size_t capacity)
{
	if (offset == NO_FIELD || capacity == 0)
		return;
	TNetbuf* buffer = (TNetbuf*) (base + offset);
	buffer->maxlen = capacity;
	buffer->buf = *next;
	*next += capacity;
}

void* OTAllocInContext(EndpointRef ref, OTStructType structType, UInt32 fields, OSStatus* err,
	OTClientContextPtr clientContext)
{
	if (structType < T_BIND || structType > T_UNITREPLY || fields > T_ALL) {
		if (err)
			*err = kOTBadFlagErr;
		return NULL;
	}

	pthread_mutex_lock(&gOTLock);
	OTProv* provider = OTFindProvider(ref);
	Boolean valid = provider && provider->kind == OT_KIND_ENDPOINT &&
		(!clientContext || OTFindClientContext(clientContext));
	TEndpointInfo info;
	if (valid)
		OTFillEndpointInfo(provider, &info);
	pthread_mutex_unlock(&gOTLock);
	if (!valid) {
		if (err)
			*err = kOTBadReferenceErr;
		return NULL;
	}

	OTLayout layout = layouts[structType];
	OTDataSize dataSize = info.tsdu;
	if (structType == T_CALL)
		dataSize = info.connect;
	else if (structType == T_DIS)
		dataSize = info.discon;
	size_t addr = fieldCapacity(info.addr, fields, T_ADDR, layout.addr);
	size_t opt = fieldCapacity(info.options, fields, T_OPT, layout.opt);
	size_t data = fieldCapacity(dataSize, fields, T_UDATA, layout.data);
	OTAllocation* allocation = calloc(1, sizeof(*allocation) + addr + opt + data);
	if (allocation == NULL) {
		if (err)
			*err = kOTOutOfMemoryErr;
		return NULL;
	}

	allocation->type = structType;
	UInt8* next = (UInt8*) (allocation + 1);
	UInt8* value = (UInt8*) &allocation->value;
	assignBuffer(value, layout.addr, &next, addr);
	assignBuffer(value, layout.opt, &next, opt);
	assignBuffer(value, layout.data, &next, data);
	pthread_mutex_lock(&gOTLock);
	allocation->next = allocations;
	allocations = allocation;
	pthread_mutex_unlock(&gOTLock);
	if (err)
		*err = kOTNoError;
	return value;
}

OTResult OTFree(void* ptr, OTStructType structType)
{
	OTAllocation* allocation = NULL;
	pthread_mutex_lock(&gOTLock);
	for (OTAllocation** link = &allocations; *link; link = &(*link)->next) {
		if (&(*link)->value == ptr && (*link)->type == structType) {
			allocation = *link;
			*link = allocation->next;
			break;
		}
	}
	pthread_mutex_unlock(&gOTLock);
	if (!allocation)
		return kOTBadReferenceErr;
	free(allocation);
	return kOTNoError;
}

#endif
