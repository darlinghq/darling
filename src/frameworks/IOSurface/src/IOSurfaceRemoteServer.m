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

// The protocol spoken here is the one documented by the x86sim project: docs/protocols/IOSURFACE.md of
// https://github.com/x86sim/x86sim, at commit 85e639c73926bd03d97c9c0ad5744fd311d945e3 ("the x86sim
// document" below). Facts that were also seen in Darling are listed in vd-upstream's PROTOCOL.md of the
// change that added this file.

#import <IOSurface/IOSurfaceRemoteServer.h>
#import <IOSurface/IOSurface.h>
#import <IOSurface/IOSurfaceObjC.h>
#import <IOKit/IOCFSerialize.h>
#import <IOKit/IOReturn.h>
#import <xpc/xpc.h>
#import <xpc/private.h>
#import <darling-stub-forwarding.h>
#include <dispatch/dispatch.h>
#include <mach/mach.h>
#include <stdint.h>
#include <string.h>

const char *kIOSurfaceRemoteServiceName = "com.apple.IOSurface.Remote";

@interface IOSurface (RemoteServer)
// The mapping of the surface's shared memory object (its header and the planes), or NO if the
// surface has none.
- (BOOL)_getSharedMemory:(void **)address length:(size_t *)length;
// All the values set on the surface, and one value; the caller owns the result of the first.
- (NSDictionary *)_copyAllAttachments;
@end

// IOKitUser's IOCFUnserializeBinary: the format of "PropertiesDictionary" (x86sim document, section 2).
extern CFTypeRef IOCFUnserializeBinary(const char *buffer, size_t bufferSize, CFAllocatorRef allocator, CFOptionFlags options, CFStringRef *errorString);

enum
{
	kRemoteMethodInitialize = 0,
	kRemoteMethodGetDebugInfo = 1,
	kRemoteMethodCreateOrLookup = 2,
	kRemoteMethodRelease = 3,
	kRemoteMethodLock = 4,
	kRemoteMethodUnlock = 5,
	kRemoteMethodGetPlaneState = 6,
	kRemoteMethodBindAccelerator = 7,
	kRemoteMethodNeedsBindAccelerator = 8,
	kRemoteMethodSetValue = 9,
	kRemoteMethodCopyAllValues = 10,
	kRemoteMethodRemoveValue = 11,
	kRemoteMethodRemoveAllValues = 12,
	kRemoteMethodSetPurgeable = 13,
	kRemoteMethodCreateMachPort = 14,
	kRemoteMethodIncrementUseCount = 15,
	kRemoteMethodDecrementUseCount = 16,
	kRemoteMethodIsInUse = 17,
	kRemoteMethodCopyDataValueBytes = 18,
	kRemoteMethodSignalEvent = 19,
	kRemoteMethodSetBulkAttachments = 20,
	kRemoteMethodGetBulkAttachments = 21,
	kRemoteMethodIncrementUseCountForCategory = 22,
	kRemoteMethodDecrementUseCountForCategory = 23,
	kRemoteMethodIsInUseForCategory = 24,
	kRemoteMethodIsInUseForAnyOtherCategory = 25,
	kRemoteMethodGetYCbCrMatrix = 26,
	// The first method number the server does not know.
	kRemoteMethodLimit = 27,
};

// Layouts of the binary structures of the protocol (x86sim document, section 3).
#define REMOTE_STATE_SIZE 0x48
#define REMOTE_LIMITS_SIZE 0x28

struct RemoteLimits
{
	uint32_t supported;
	uint32_t offsetAlignmentMask;
	uint32_t bytesPerRowAlignmentMask;
	uint32_t maxBytesPerRow;
	uint32_t maxWidth;
	uint32_t maxHeight;
	uint64_t unknown;
	uint64_t flags;
} __attribute__((packed));

_Static_assert(sizeof(struct RemoteLimits) == REMOTE_LIMITS_SIZE, "limits layout");

// The keys of the colour and spatial attachments Methods 20 and 21 carry (x86sim document, section 4).
static const char *const g_bulkKeys[] = {
	"CleanAperture", "PixelAspectRatio", "MasteringDisplayColorVolume", "GammaLevel", "EDRFactor",
	"ContentLightLevelInfo", "FieldCount", "FieldDetail", "YCbCrMatrixIndex", "ColorPrimariesIndex",
	"TransferFunctionIndex", "ChromaLocationTopField", "ChromaLocationBottomField", "ChromaSubsampling",
	"PremultipliedAlpha",
};

static void putU32(uint8_t *state, size_t offset, uint32_t value)
{
	memcpy(state + offset, &value, sizeof(value));
}

static uint32_t numberProperty(NSDictionary *properties, CFStringRef key)
{
	id value = properties[(NSString *) key];
	return [value isKindOfClass: [NSNumber class]] ? [value unsignedIntValue] : 0;
}

// A surface the server holds for its clients.
@interface RemoteSurface : NSObject
{
@public
	IOSurface *surface;
	uint32_t surfaceID;
	uint32_t cacheMode;
	uint32_t subsampling;
	// The memory object, as the clients map it.
	xpc_object_t memoryObject;
	size_t memoryOffset;
	// Use counts the clients hold, in total and by category (-1: no category).
	NSMutableDictionary<NSNumber *, NSNumber *> *useCounts;
	// Attachments Methods 20 and 21 carry, kept as received.
	NSMutableDictionary<NSString *, id> *bulkAttachments;
	// The number of references the clients hold, over all connections.
	NSUInteger holders;
}
@end

@implementation RemoteSurface

- (void)dealloc
{
	if (memoryObject)
		xpc_release(memoryObject);
	[surface release];
	[useCounts release];
	[bulkAttachments release];
	[super dealloc];
}

@end

// The references one client connection holds.
@interface RemoteClient : NSObject
{
@public
	NSMutableDictionary<NSNumber *, NSNumber *> *references;
	// surface ID -> (category -> count) of the use counts this client raised
	NSMutableDictionary<NSNumber *, NSMutableDictionary<NSNumber *, NSNumber *> *> *uses;
}
@end

@implementation RemoteClient

- (instancetype)init
{
	if ((self = [super init]))
	{
		references = [[NSMutableDictionary alloc] init];
		uses = [[NSMutableDictionary alloc] init];
	}
	return self;
}

- (void)dealloc
{
	[references release];
	[uses release];
	[super dealloc];
}

@end

@implementation IOSurfaceRemoteServer

- (instancetype)init
{
	return [self initWithListener: NULL options: nil];
}

// The initialiser the render server of the iOS Simulator calls (observed in Darling): it hands over the
// listener connection it created for the service, and an (empty) options dictionary. Without a listener the
// server registers the service itself.
- (instancetype)initWithListener:(xpc_connection_t)listener options:(NSDictionary *)options
{
	if ((self = [super init]))
	{
		_queue = dispatch_queue_create("com.apple.IOSurface.Remote.server", DISPATCH_QUEUE_SERIAL);
		_surfaces = [[NSMutableDictionary alloc] init];
		_clients = [[NSMutableSet alloc] init];
		// A server answers requests from its creation until it is stopped or released.
		if (listener)
			[self serveOn: xpc_retain(listener)];
		else
			[self start];
	}
	return self;
}

- (void)dealloc
{
	[self stop];
	dispatch_release(_queue);
	[_surfaces release];
	[_clients release];
	[super dealloc];
}

- (void)start
{
	if (_listener)
		return;

	xpc_connection_t listener = xpc_connection_create_mach_service(kIOSurfaceRemoteServiceName, _queue, XPC_CONNECTION_MACH_SERVICE_LISTENER);
	if (listener)
		[self serveOn: listener];
}

// Answers the clients of a listener; takes over the caller's reference to it.
- (void)serveOn:(xpc_connection_t)listener
{
	_listener = listener;
	// every request, and the accepting of clients, is handled on the server's queue
	xpc_connection_set_target_queue(listener, _queue);
	xpc_connection_set_event_handler(listener, ^(xpc_object_t event) {
		if (xpc_get_type(event) != XPC_TYPE_CONNECTION)
			return;
		[self acceptClient: (xpc_connection_t) event];
	});
	xpc_connection_resume(listener);
}

- (void)stop
{
	if (!_listener)
		return;
	xpc_connection_cancel(_listener);
	xpc_release(_listener);
	_listener = NULL;
}

- (void)acceptClient:(xpc_connection_t)peer
{
	RemoteClient *client = [[RemoteClient alloc] init];
	[_clients addObject: client];
	xpc_retain(peer);
	xpc_connection_set_target_queue(peer, _queue);
	xpc_connection_set_event_handler(peer, ^(xpc_object_t event) {
		if (xpc_get_type(event) == XPC_TYPE_DICTIONARY)
		{
			[self handleMessage: event from: peer client: client];
		}
		else if (event == XPC_ERROR_CONNECTION_INVALID || event == XPC_ERROR_TERMINATION_IMMINENT)
		{
			// The client is gone: it holds no surfaces and no use counts any more.
			[self dropClient: client];
			if ([_clients containsObject: client])
				[_clients removeObject: client];
			xpc_release(peer);
		}
	});
	xpc_connection_resume(peer);
	[client release];
}

- (void)dropClient:(RemoteClient *)client
{
	for (NSNumber *surfaceID in [client->uses allKeys])
	{
		RemoteSurface *record = _surfaces[surfaceID];
		NSDictionary *counts = client->uses[surfaceID];
		for (NSNumber *category in counts)
		{
			for (NSInteger i = 0; i < [counts[category] integerValue]; i++)
				[self adjustUse: record category: category by: -1];
		}
	}
	[client->uses removeAllObjects];
	for (NSNumber *surfaceID in [client->references allKeys])
	{
		NSUInteger count = [client->references[surfaceID] unsignedIntegerValue];
		RemoteSurface *record = _surfaces[surfaceID];
		if (record)
		{
			record->holders -= MIN(count, record->holders);
			if (record->holders == 0)
				[_surfaces removeObjectForKey: surfaceID];
		}
	}
	[client->references removeAllObjects];
}

- (void)adjustUse:(RemoteSurface *)record category:(NSNumber *)category by:(NSInteger)delta
{
	NSInteger count = [record->useCounts[category] integerValue] + delta;
	if (count < 0)
		return;
	record->useCounts[category] = @(count);
	if (delta > 0)
		[record->surface incrementUseCount];
	else
		[record->surface decrementUseCount];
}

// The state blob of a surface (the x86sim document, section 3: SurfaceState).
- (NSData *)stateOf:(RemoteSurface *)record
{
	IOSurface *surface = record->surface;
	uint8_t state[REMOTE_STATE_SIZE] = {0};

	putU32(state, 0x04, record->surfaceID);
	putU32(state, 0x08, (uint32_t) surface.allocationSize);
	putU32(state, 0x0c, (uint32_t) surface.width);
	putU32(state, 0x10, (uint32_t) surface.height);
	putU32(state, 0x14, (uint32_t) surface.bytesPerRow);
	putU32(state, 0x18, (uint32_t) record->memoryOffset);
	putU32(state, 0x1c, (uint32_t) surface.pixelFormat);
	putU32(state, 0x20, record->cacheMode);
	putU32(state, 0x24, (uint32_t) surface.planeCount);
	putU32(state, 0x28, (uint32_t) surface.bytesPerElement);
	putU32(state, 0x2c, (uint32_t) surface.elementWidth);
	putU32(state, 0x30, (uint32_t) surface.elementHeight);
	putU32(state, 0x34, surface.seed);
	putU32(state, 0x38, record->subsampling);
	state[0x3c] = surface.allowsPixelSizeCasting ? 1 : 0;
	return [NSData dataWithBytes: state length: sizeof(state)];
}

- (NSData *)planeStateOf:(RemoteSurface *)record index:(NSUInteger)index
{
	IOSurface *surface = record->surface;
	uint8_t state[REMOTE_STATE_SIZE] = {0};
	NSUInteger planeCount = surface.planeCount;
	void *mapping = NULL;
	size_t mappingLength = 0;

	[surface _getSharedMemory: &mapping length: &mappingLength];
	if (planeCount == 0)
	{
		// A surface without planes answers for index 0 from its own layout.
		putU32(state, 0x04, (uint32_t) surface.width);
		putU32(state, 0x08, (uint32_t) surface.height);
		putU32(state, 0x0c, (uint32_t) record->memoryOffset);
		putU32(state, 0x10, (uint32_t) surface.bytesPerRow);
		putU32(state, 0x14, (uint32_t) surface.allocationSize);
		uint16_t bytesPerElement = (uint16_t) surface.bytesPerElement;
		memcpy(state + 0x28, &bytesPerElement, sizeof(bytesPerElement));
		state[0x2a] = (uint8_t) surface.elementWidth;
		state[0x2b] = (uint8_t) surface.elementHeight;
	}
	else
	{
		uint16_t planeIndex = (uint16_t) index;
		size_t offset = (size_t) ((char *) [surface baseAddressOfPlaneAtIndex: index] - (char *) mapping);
		NSInteger bytesPerRow = [surface bytesPerRowOfPlaneAtIndex: index];
		NSInteger height = [surface heightOfPlaneAtIndex: index];
		uint16_t bytesPerElement = (uint16_t) [surface bytesPerElementOfPlaneAtIndex: index];

		memcpy(state + 0x02, &planeIndex, sizeof(planeIndex));
		putU32(state, 0x04, (uint32_t) [surface widthOfPlaneAtIndex: index]);
		putU32(state, 0x08, (uint32_t) height);
		putU32(state, 0x0c, (uint32_t) offset);
		putU32(state, 0x10, (uint32_t) bytesPerRow);
		putU32(state, 0x14, (uint32_t) (bytesPerRow * height));
		memcpy(state + 0x28, &bytesPerElement, sizeof(bytesPerElement));
		state[0x2a] = (uint8_t) [surface elementWidthOfPlaneAtIndex: index];
		state[0x2b] = (uint8_t) [surface elementHeightOfPlaneAtIndex: index];
	}
	return [NSData dataWithBytes: state length: sizeof(state)];
}

// Adds the surface to the server's table (or finds the record the server already holds for it) and
// counts one more reference of the client.
- (RemoteSurface *)holdSurface:(IOSurface *)surface properties:(NSDictionary *)properties client:(RemoteClient *)client
{
	uint32_t surfaceID = IOSurfaceGetID((IOSurfaceRef) surface);
	RemoteSurface *record = _surfaces[@(surfaceID)];

	if (!record)
	{
		void *mapping = NULL;
		size_t mappingLength = 0;

		if (![surface _getSharedMemory: &mapping length: &mappingLength])
			return nil;
		xpc_object_t memory = xpc_shmem_create(mapping, (mappingLength + vm_page_size - 1) & ~((size_t) vm_page_size - 1));
		if (!memory)
			return nil;

		record = [[[RemoteSurface alloc] init] autorelease];
		record->surface = [surface retain];
		record->surfaceID = surfaceID;
		record->memoryObject = memory;
		record->memoryOffset = (size_t) ((char *) surface.baseAddress - (char *) mapping);
		record->cacheMode = numberProperty(properties, kIOSurfaceCacheMode);
		record->subsampling = numberProperty(properties, kIOSurfaceSubsampling);
		record->useCounts = [[NSMutableDictionary alloc] init];
		record->bulkAttachments = [[NSMutableDictionary alloc] init];
		_surfaces[@(surfaceID)] = record;
	}
	record->holders++;
	client->references[@(surfaceID)] = @([client->references[@(surfaceID)] unsignedIntegerValue] + 1);
	return record;
}

- (void)handleMessage:(xpc_object_t)message from:(xpc_connection_t)peer client:(RemoteClient *)client
{
	xpc_object_t reply = xpc_dictionary_create_reply(message);
	uint64_t method = xpc_dictionary_get_uint64(message, "Method");
	uint64_t error = 0;
	RemoteSurface *record = nil;

	if (!reply)
		return;

	if (method >= kRemoteMethodLimit)
		error = kIOReturnUnsupported;
	else if (method == kRemoteMethodInitialize)
		error = [self initialize: reply];
	else if (method == kRemoteMethodGetDebugInfo)
		error = [self debugInfo: reply];
	else if (method == kRemoteMethodCreateOrLookup)
		error = [self createOrLookup: message reply: reply client: client];
	else
	{
		uint64_t surfaceID = xpc_dictionary_get_uint64(message, "SurfaceID");

		record = client->references[@(surfaceID)] ? _surfaces[@(surfaceID)] : nil;
		if (!record)
			error = kIOReturnNotFound;
		else if (method == kRemoteMethodRelease)
			error = [self release: record client: client];
		else
			error = [self handle: method message: message reply: reply record: record client: client];
	}

	if (record && method != kRemoteMethodRelease && _surfaces[@(record->surfaceID)] == record)
	{
		NSData *state = [self stateOf: record];
		xpc_dictionary_set_data(reply, "SurfaceState", state.bytes, state.length);
	}
	// an IOReturn code, as a 32-bit value (x86sim document, section 2: the client reads a uint64)
	xpc_dictionary_set_uint64(reply, "ErrorCode", (uint32_t) error);
	xpc_connection_send_message(peer, reply);
	xpc_release(reply);
}

// Method 0 (x86sim document, section 4: the limits and the protocol version).
- (uint64_t)initialize:(xpc_object_t)reply
{
	struct RemoteLimits limits = {
		.supported = 1,
		.offsetAlignmentMask = 63,
		.bytesPerRowAlignmentMask = 63,
		.maxBytesPerRow = 0x7fffffff,
		.maxWidth = 0x7fffffff,
		.maxHeight = 0x7fffffff,
		// Memory the client provides is not supported: IOSurface objects allocate their own memory.
		.flags = 0,
	};

	xpc_dictionary_set_data(reply, "Limits", &limits, sizeof(limits));
	xpc_dictionary_set_uint64(reply, "ProtocolVersion", 1);
	return 0;
}

- (uint64_t)debugInfo:(xpc_object_t)reply
{
	xpc_object_t ids = xpc_array_create(NULL, 0);
	xpc_object_t references = xpc_array_create(NULL, 0);

	for (NSNumber *surfaceID in _surfaces)
	{
		xpc_array_set_uint64(ids, XPC_ARRAY_APPEND, surfaceID.unsignedLongLongValue);
		xpc_array_set_uint64(references, XPC_ARRAY_APPEND, ((RemoteSurface *) _surfaces[surfaceID])->holders);
	}
	xpc_dictionary_set_value(reply, "DebugSurfaceIDList", ids);
	xpc_dictionary_set_value(reply, "DebugSurfaceRefCount", references);
	xpc_release(ids);
	xpc_release(references);
	return 0;
}

// Method 2: a surface made from properties, found by ID, or found by the Mach port that Method 14
// made for it.
- (uint64_t)createOrLookup:(xpc_object_t)message reply:(xpc_object_t)reply client:(RemoteClient *)client
{
	IOSurface *surface = nil;
	NSDictionary *properties = nil;
	size_t length = 0;
	const void *serialized = xpc_dictionary_get_data(message, "PropertiesDictionary", &length);
	uint64_t lookupID = xpc_dictionary_get_uint64(message, "LookupID");

	if (xpc_dictionary_get_value(message, "ClientProvidedShmem"))
		return kIOReturnUnsupported;

	if (serialized)
	{
		CFStringRef errorString = NULL;
		id object = (id) IOCFUnserializeBinary(serialized, length, kCFAllocatorDefault, 0, &errorString);

		if (errorString)
			CFRelease(errorString);
		if (![object isKindOfClass: [NSDictionary class]])
		{
			[object release];
			return kIOReturnBadArgument;
		}
		properties = [object autorelease];
		surface = [[[IOSurface alloc] initWithProperties: properties] autorelease];
	}
	else if (lookupID != 0)
	{
		RemoteSurface *known = _surfaces[@(lookupID)];

		surface = known ? known->surface : [[[IOSurface alloc] initWithSurfaceID: (IOSurfaceID) lookupID] autorelease];
		if (!surface)
			return kIOReturnNotFound;
	}
	else
	{
		mach_port_t port = xpc_dictionary_copy_mach_send(message, "MachPort");

		if (!MACH_PORT_VALID(port))
			return kIOReturnBadArgument;
		surface = [[[IOSurface alloc] initWithMachPort: port] autorelease];
		mach_port_deallocate(mach_task_self(), port);
		if (!surface)
			return kIOReturnNotFound;
	}
	if (!surface)
		return kIOReturnBadArgument;

	RemoteSurface *record = [self holdSurface: surface properties: properties client: client];
	if (!record)
		return kIOReturnNoMemory;
	xpc_dictionary_set_value(reply, "MemoryObject", record->memoryObject);
	NSData *state = [self stateOf: record];
	xpc_dictionary_set_data(reply, "SurfaceState", state.bytes, state.length);
	return 0;
}

// Method 3.
- (uint64_t)release:(RemoteSurface *)record client:(RemoteClient *)client
{
	NSNumber *key = @(record->surfaceID);
	NSUInteger count = [client->references[key] unsignedIntegerValue];

	if (count <= 1)
		[client->references removeObjectForKey: key];
	else
		client->references[key] = @(count - 1);
	if (--record->holders == 0)
		[_surfaces removeObjectForKey: key];
	return 0;
}

- (uint64_t)handle:(uint64_t)method message:(xpc_object_t)message reply:(xpc_object_t)reply record:(RemoteSurface *)record client:(RemoteClient *)client
{
	IOSurface *surface = record->surface;
	uint64_t category = xpc_dictionary_get_uint64(message, "Category");

	switch (method)
	{
		case kRemoteMethodLock:
		case kRemoteMethodUnlock:
		{
			uint32_t seed = 0;
			IOSurfaceLockOptions options = (IOSurfaceLockOptions) xpc_dictionary_get_uint64(message, "Options");

			return method == kRemoteMethodLock
				? [surface lockWithOptions: options seed: &seed]
				: [surface unlockWithOptions: options seed: &seed];
		}
		case kRemoteMethodGetPlaneState:
		{
			uint64_t index = xpc_dictionary_get_uint64(message, "PlaneIndex");

			if (index > surface.planeCount)
				return kIOReturnBadArgument;
			NSData *state = [self planeStateOf: record index: (NSUInteger) index];
			xpc_dictionary_set_data(reply, "PlaneState", state.bytes, state.length);
			return 0;
		}
		case kRemoteMethodBindAccelerator:
			return 0;
		case kRemoteMethodNeedsBindAccelerator:
			xpc_dictionary_set_bool(reply, "NeedsBindAccelerator", false);
			return 0;
		case kRemoteMethodSetValue:
			return [self setValue: message record: record];
		case kRemoteMethodCopyAllValues:
		{
			NSDictionary *values = [surface _copyAllAttachments];
			CFDataRef data = IOCFSerialize((CFTypeRef) (values ?: @{}), kIOCFSerializeToBinary);

			[values release];
			if (!data)
				return kIOReturnNoMemory;
			xpc_dictionary_set_data(reply, "PropertiesDictionary", CFDataGetBytePtr(data), CFDataGetLength(data));
			CFRelease(data);
			return 0;
		}
		case kRemoteMethodRemoveValue:
		{
			const char *key = xpc_dictionary_get_string(message, "PropertyKey");

			if (!key)
				return kIOReturnBadArgument;
			[surface removeAttachmentForKey: [NSString stringWithUTF8String: key]];
			return 0;
		}
		case kRemoteMethodRemoveAllValues:
			[surface removeAllAttachments];
			return 0;
		case kRemoteMethodSetPurgeable:
		{
			IOSurfacePurgeabilityState old = 0;
			kern_return_t result = [surface setPurgeable: (IOSurfacePurgeabilityState) xpc_dictionary_get_uint64(message, "NewState") oldState: &old];

			xpc_dictionary_set_uint64(reply, "OldState", old);
			return result;
		}
		case kRemoteMethodCreateMachPort:
		{
			mach_port_t port = [surface createMachPort];

			if (!MACH_PORT_VALID(port))
				return kIOReturnNoMemory;
			xpc_dictionary_set_mach_send(reply, "MachPort", port);
			mach_port_deallocate(mach_task_self(), port);
			return 0;
		}
		case kRemoteMethodIncrementUseCount:
		case kRemoteMethodIncrementUseCountForCategory:
		case kRemoteMethodDecrementUseCount:
		case kRemoteMethodDecrementUseCountForCategory:
		{
			// category -1 stands for a use count without a category
			NSNumber *key = @((method == kRemoteMethodIncrementUseCount || method == kRemoteMethodDecrementUseCount) ? -1 : (int64_t) category);
			NSMutableDictionary<NSNumber *, NSNumber *> *mine = client->uses[@(record->surfaceID)];
			NSInteger held = [mine[key] integerValue];
			bool increment = method == kRemoteMethodIncrementUseCount || method == kRemoteMethodIncrementUseCountForCategory;

			if (!mine)
			{
				mine = [NSMutableDictionary dictionary];
				client->uses[@(record->surfaceID)] = mine;
			}
			if (!increment && held == 0)
				return 0;
			mine[key] = @(held + (increment ? 1 : -1));
			[self adjustUse: record category: key by: increment ? 1 : -1];
			return 0;
		}
		case kRemoteMethodIsInUse:
			xpc_dictionary_set_bool(reply, "IsInUse", surface.inUse);
			return 0;
		case kRemoteMethodIsInUseForCategory:
			xpc_dictionary_set_bool(reply, "IsInUse", [record->useCounts[@((int64_t) category)] integerValue] > 0);
			return 0;
		case kRemoteMethodIsInUseForAnyOtherCategory:
		{
			bool other = false;

			for (NSNumber *key in record->useCounts)
			{
				if (key.longLongValue != (int64_t) category && [record->useCounts[key] integerValue] > 0)
					other = true;
			}
			xpc_dictionary_set_bool(reply, "IsInUse", other);
			return 0;
		}
		case kRemoteMethodCopyDataValueBytes:
			return [self copyDataValue: message reply: reply record: record];
		case kRemoteMethodSetBulkAttachments:
		{
			for (size_t i = 0; i < sizeof(g_bulkKeys) / sizeof(*g_bulkKeys); i++)
			{
				xpc_object_t value = xpc_dictionary_get_value(message, g_bulkKeys[i]);

				if (value)
					record->bulkAttachments[@(g_bulkKeys[i])] = [(id) value retain];
			}
			return 0;
		}
		case kRemoteMethodGetBulkAttachments:
		{
			for (NSString *key in record->bulkAttachments)
				xpc_dictionary_set_value(reply, key.UTF8String, (xpc_object_t) record->bulkAttachments[key]);
			return 0;
		}
		case kRemoteMethodGetYCbCrMatrix:
			xpc_dictionary_set_uint64(reply, "YCbCrMatrixIndex", 0);
			return 0;
		default:
			// SignalEvent needs shared events, which IOSurface does not have here.
			return kIOReturnUnsupported;
	}
}

// Method 9: "PropertiesDictionary" holds {"key": key, "value": value}, or {"isSetValues": true,
// "value": dictionary} to merge a dictionary (x86sim document, section 4).
- (uint64_t)setValue:(xpc_object_t)message record:(RemoteSurface *)record
{
	size_t length = 0;
	const void *serialized = xpc_dictionary_get_data(message, "PropertiesDictionary", &length);
	CFStringRef errorString = NULL;
	id request = serialized ? (id) IOCFUnserializeBinary(serialized, length, kCFAllocatorDefault, 0, &errorString) : nil;

	if (errorString)
		CFRelease(errorString);
	if (![request isKindOfClass: [NSDictionary class]])
	{
		[request release];
		return kIOReturnBadArgument;
	}

	id value = request[@"value"];
	id key = request[@"key"];
	uint64_t result = 0;

	if ([request[@"isSetValues"] boolValue] && [value isKindOfClass: [NSDictionary class]])
		[record->surface setAllAttachments: value];
	else if ([key isKindOfClass: [NSString class]] && value)
		[record->surface setAttachment: value forKey: key];
	else
		result = kIOReturnBadArgument;
	[request release];
	return result;
}

// Method 18: the bytes of a data value, if they fit in "BufferSize".
- (uint64_t)copyDataValue:(xpc_object_t)message reply:(xpc_object_t)reply record:(RemoteSurface *)record
{
	const char *key = xpc_dictionary_get_string(message, "PropertyKey");
	uint64_t capacity = xpc_dictionary_get_uint64(message, "BufferSize");
	id value = key ? [record->surface attachmentForKey: [NSString stringWithUTF8String: key]] : nil;

	if (![value isKindOfClass: [NSData class]])
		return key ? kIOReturnNotFound : kIOReturnBadArgument;
	if ([value length] > capacity)
		return kIOReturnNoMemory;
	xpc_dictionary_set_data(reply, "Buffer", [value bytes], [value length]);
	xpc_dictionary_set_uint64(reply, "BufferSize", [value length]);
	return 0;
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
	return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
	DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
	return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
	DarlingStubForwardInvocation(self, anInvocation);
}

@end
