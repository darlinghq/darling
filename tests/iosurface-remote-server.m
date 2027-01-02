// Copyright (C) 2026 Lubos Dolezel
//
// Tests of the IOSurface "Remote" service that IOSurfaceRemoteServer serves, with a client written from the
// protocol documentation of the x86sim project (https://github.com/x86sim/x86sim, docs/protocols/IOSURFACE.md,
// commit 85e639c73926bd03d97c9c0ad5744fd311d945e3): the client sends dictionaries with a "Method" and reads
// "ErrorCode" and the state blobs of the replies. Run inside Darling; the server runs in the test's own process.
#import <CoreFoundation/CoreFoundation.h>
#import <Foundation/Foundation.h>
#import <IOSurface/IOSurface.h>
#import <IOSurface/IOSurfaceObjC.h>
#import <IOSurface/IOSurfaceRemoteServer.h>
#import <IOKit/IOCFSerialize.h>
#include <mach/mach.h>
#include <stdio.h>
#include <crt_externs.h>
#include <mach-o/dyld.h>
#include <spawn.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include <xpc/xpc.h>
#include <xpc/private.h>

extern CFTypeRef IOCFUnserializeBinary(const char *buffer, size_t bufferSize, CFAllocatorRef allocator, CFOptionFlags options, CFStringRef *errorString);

#define CHECK(expr) do { \
	if (!(expr)) { \
		fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #expr); \
		return 1; \
	} \
} while (0)

#define IORETURN_NOT_FOUND 0xe00002f0ULL
#define IORETURN_UNSUPPORTED 0xe00002c7ULL
#define IORETURN_BAD_ARGUMENT 0xe00002c2ULL

#define CHECK_ERROR(reply, expected) do { \
	uint64_t got = xpc_dictionary_get_uint64((reply), "ErrorCode"); \
	if (got != (uint64_t) (expected)) { \
		fprintf(stderr, "FAIL line %d: ErrorCode 0x%llx, expected 0x%llx\n", __LINE__, (unsigned long long) got, (unsigned long long) (expected)); \
		return 1; \
	} \
} while (0)

static xpc_connection_t g_connection;

static xpc_object_t call(xpc_object_t request)
{
	xpc_object_t reply = xpc_connection_send_message_with_reply_sync(g_connection, request);
	xpc_release(request);
	return reply;
}

static xpc_object_t method(uint64_t number, uint64_t surfaceID)
{
	xpc_object_t request = xpc_dictionary_create(NULL, NULL, 0);
	xpc_dictionary_set_uint64(request, "Method", number);
	if (surfaceID)
		xpc_dictionary_set_uint64(request, "SurfaceID", surfaceID);
	return request;
}

static uint32_t u32At(const void *bytes, size_t offset)
{
	uint32_t value;
	memcpy(&value, (const char *) bytes + offset, sizeof(value));
	return value;
}

static void setSerialized(xpc_object_t request, const char *key, id object)
{
	CFDataRef data = IOCFSerialize((CFTypeRef) object, kIOCFSerializeToBinary);
	xpc_dictionary_set_data(request, key, CFDataGetBytePtr(data), CFDataGetLength(data));
	CFRelease(data);
}


// The client of a second process: it finds the surface by ID, maps the memory object and changes a pixel.
static int runChild(uint64_t surfaceID)
{
	g_connection = xpc_connection_create_mach_service(kIOSurfaceRemoteServiceName, NULL, 0);
	xpc_connection_set_event_handler(g_connection, ^(xpc_object_t event) {});
	xpc_connection_resume(g_connection);
	CHECK(xpc_dictionary_get_uint64(call(method(0, 0)), "ProtocolVersion") == 1);

	xpc_object_t request = method(2, 0);
	xpc_dictionary_set_uint64(request, "LookupID", surfaceID);
	xpc_object_t reply = call(request);
	CHECK_ERROR(reply, 0);
	size_t length = 0;
	const void *state = xpc_dictionary_get_data(reply, "SurfaceState", &length);
	CHECK(state && length == 0x48 && u32At(state, 0x04) == surfaceID);
	void *mapped = NULL;
	CHECK(xpc_shmem_map(xpc_dictionary_get_value(reply, "MemoryObject"), &mapped) != 0);
	uint8_t *pixels = (uint8_t *) mapped + u32At(state, 0x18);
	CHECK(pixels[0] == 0x5a);
	pixels[1] = 0xc3;
	xpc_release(reply);
	reply = call(method(3, surfaceID));
	CHECK_ERROR(reply, 0);
	return 0;
}

int main(int argc, char **argv)
{
	if (argc == 3 && strcmp(argv[1], "client") == 0)
		return runChild(strtoull(argv[2], NULL, 10));

	@autoreleasepool {
		CHECK(strcmp(kIOSurfaceRemoteServiceName, "com.apple.IOSurface.Remote") == 0);

		IOSurfaceRemoteServer *server = [[IOSurfaceRemoteServer alloc] init];
		CHECK(server != nil);
		[server start];

		g_connection = xpc_connection_create_mach_service(kIOSurfaceRemoteServiceName, NULL, 0);
		xpc_connection_set_event_handler(g_connection, ^(xpc_object_t event) {});
		xpc_connection_resume(g_connection);

		// Initialize: the limits and the protocol version.
		xpc_object_t reply = call(method(0, 0));
		CHECK(xpc_get_type(reply) == XPC_TYPE_DICTIONARY);
		CHECK_ERROR(reply, 0);
		CHECK(xpc_dictionary_get_uint64(reply, "ProtocolVersion") == 1);
		size_t length = 0;
		const void *limits = xpc_dictionary_get_data(reply, "Limits", &length);
		CHECK(limits && length == 0x28);
		CHECK(u32At(limits, 0) != 0);
		CHECK(u32At(limits, 0x0c) > 0 && u32At(limits, 0x10) > 0 && u32At(limits, 0x14) > 0);
		xpc_release(reply);

		// Create a surface from serialized properties.
		xpc_object_t request = method(2, 0);
		setSerialized(request, "PropertiesDictionary", @{
			(NSString *) kIOSurfaceWidth: @64,
			(NSString *) kIOSurfaceHeight: @32,
			(NSString *) kIOSurfaceBytesPerElement: @4,
			(NSString *) kIOSurfacePixelFormat: @((uint32_t) 'BGRA'),
		});
		reply = call(request);
		CHECK_ERROR(reply, 0);
		xpc_object_t memory = xpc_dictionary_get_value(reply, "MemoryObject");
		CHECK(memory && xpc_get_type(memory) == XPC_TYPE_SHMEM);
		const void *state = xpc_dictionary_get_data(reply, "SurfaceState", &length);
		CHECK(state && length == 0x48);
		uint32_t surfaceID = u32At(state, 0x04);
		CHECK(surfaceID != 0);
		CHECK(u32At(state, 0x0c) == 64 && u32At(state, 0x10) == 32);
		CHECK(u32At(state, 0x14) >= 64 * 4);
		CHECK(u32At(state, 0x1c) == 'BGRA');
		CHECK(u32At(state, 0x08) >= u32At(state, 0x14) * 32);
		uint32_t bytesPerRow = u32At(state, 0x14);
		uint32_t offset = u32At(state, 0x18);

		void *mapped = NULL;
		size_t mappedLength = xpc_shmem_map(memory, &mapped);
		CHECK(mappedLength != 0 && mapped);
		CHECK(offset + bytesPerRow * 32 <= mappedLength);
		uint8_t *pixels = (uint8_t *) mapped + offset;

		// The client's mapping is the surface's memory: another process of the host finds the same pages
		// with the Mach port of Method 14 (shared between the layers: the framework and the service).
		reply = call(method(14, surfaceID));
		CHECK_ERROR(reply, 0);
		mach_port_t port = xpc_dictionary_copy_mach_send(reply, "MachPort");
		CHECK(MACH_PORT_VALID(port));
		xpc_release(reply);
		IOSurfaceRef host = IOSurfaceLookupFromMachPort(port);
		CHECK(host != NULL);
		CHECK(IOSurfaceGetWidth(host) == 64 && IOSurfaceGetHeight(host) == 32);
		CHECK(IOSurfaceGetID(host) == surfaceID);

		pixels[0] = 0x5a;
		pixels[bytesPerRow * 31 + 63 * 4 + 3] = 0xa5;
		CHECK(IOSurfaceLock(host, kIOSurfaceLockReadOnly, NULL) == 0);
		const uint8_t *hostPixels = IOSurfaceGetBaseAddress(host);
		CHECK(hostPixels[0] == 0x5a);
		CHECK(hostPixels[IOSurfaceGetBytesPerRow(host) * 31 + 63 * 4 + 3] == 0xa5);
		IOSurfaceUnlock(host, kIOSurfaceLockReadOnly, NULL);

		// A client in another process maps the same memory.
		char path[4096];
		uint32_t pathSize = sizeof(path);
		CHECK(_NSGetExecutablePath(path, &pathSize) == 0);
		char idText[32];
		snprintf(idText, sizeof(idText), "%u", surfaceID);
		char *childArgs[] = { path, (char *) "client", idText, NULL };
		pid_t child = 0;
		CHECK(posix_spawn(&child, path, NULL, NULL, childArgs, *_NSGetEnviron()) == 0);
		int status = 0;
		CHECK(waitpid(child, &status, 0) == child);
		CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
		CHECK(IOSurfaceLock(host, kIOSurfaceLockReadOnly, NULL) == 0);
		CHECK(((const uint8_t *) IOSurfaceGetBaseAddress(host))[1] == 0xc3);
		CHECK(pixels[1] == 0xc3);
		IOSurfaceUnlock(host, kIOSurfaceLockReadOnly, NULL);

		// Lock and unlock answer with the surface state, and a write lock changes the seed.
		request = method(4, surfaceID);
		xpc_dictionary_set_uint64(request, "Options", 0);
		reply = call(request);
		CHECK_ERROR(reply, 0);
		state = xpc_dictionary_get_data(reply, "SurfaceState", &length);
		CHECK(state && length == 0x48);
		uint32_t lockedSeed = u32At(state, 0x34);
		xpc_release(reply);
		request = method(5, surfaceID);
		xpc_dictionary_set_uint64(request, "Options", 0);
		reply = call(request);
		CHECK_ERROR(reply, 0);
		state = xpc_dictionary_get_data(reply, "SurfaceState", &length);
		CHECK(u32At(state, 0x34) == lockedSeed);
		xpc_release(reply);

		// Look the surface up by ID, and by the port: the same surface, one more reference each.
		request = method(2, 0);
		xpc_dictionary_set_uint64(request, "LookupID", surfaceID);
		reply = call(request);
		CHECK_ERROR(reply, 0);
		CHECK(xpc_dictionary_get_value(reply, "MemoryObject") != NULL);
		CHECK(u32At(xpc_dictionary_get_data(reply, "SurfaceState", &length), 0x04) == surfaceID);
		xpc_release(reply);
		request = method(2, 0);
		xpc_dictionary_set_mach_send(request, "MachPort", port);
		reply = call(request);
		CHECK_ERROR(reply, 0);
		CHECK(u32At(xpc_dictionary_get_data(reply, "SurfaceState", &length), 0x04) == surfaceID);
		xpc_release(reply);

		// Values: set, copy, remove.
		request = method(9, surfaceID);
		setSerialized(request, "PropertiesDictionary", @{ @"key": @"RemoteTestKey", @"value": @"RemoteTestValue" });
		reply = call(request);
		CHECK_ERROR(reply, 0);
		xpc_release(reply);
		reply = call(method(10, surfaceID));
		CHECK_ERROR(reply, 0);
		const char *serialized = xpc_dictionary_get_data(reply, "PropertiesDictionary", &length);
		CHECK(serialized != NULL);
		CFStringRef errorString = NULL;
		NSDictionary *values = (NSDictionary *) IOCFUnserializeBinary(serialized, length, kCFAllocatorDefault, 0, &errorString);
		CHECK([values[@"RemoteTestKey"] isEqual: @"RemoteTestValue"]);
		xpc_release(reply);
		CFTypeRef viaHost = IOSurfaceCopyValue(host, CFSTR("RemoteTestKey"));
		CHECK(viaHost && [(id) viaHost isEqual: @"RemoteTestValue"]);
		CFRelease(viaHost);
		request = method(11, surfaceID);
		xpc_dictionary_set_string(request, "PropertyKey", "RemoteTestKey");
		reply = call(request);
		CHECK_ERROR(reply, 0);
		xpc_release(reply);
		CHECK(IOSurfaceCopyValue(host, CFSTR("RemoteTestKey")) == NULL);

		// Use counts by category.
		request = method(22, surfaceID);
		xpc_dictionary_set_uint64(request, "Category", 7);
		reply = call(request);
		CHECK_ERROR(reply, 0);
		xpc_release(reply);
		request = method(24, surfaceID);
		xpc_dictionary_set_uint64(request, "Category", 7);
		reply = call(request);
		CHECK(xpc_dictionary_get_bool(reply, "IsInUse"));
		xpc_release(reply);
		request = method(25, surfaceID);
		xpc_dictionary_set_uint64(request, "Category", 7);
		reply = call(request);
		CHECK(!xpc_dictionary_get_bool(reply, "IsInUse"));
		xpc_release(reply);
		request = method(25, surfaceID);
		xpc_dictionary_set_uint64(request, "Category", 8);
		reply = call(request);
		CHECK(xpc_dictionary_get_bool(reply, "IsInUse"));
		xpc_release(reply);
		CHECK(IOSurfaceIsInUse(host));
		request = method(23, surfaceID);
		xpc_dictionary_set_uint64(request, "Category", 7);
		reply = call(request);
		xpc_release(reply);
		// The Mach port of Method 14 is still live, and a live export port counts as a use of the surface.
		CHECK(IOSurfaceIsInUse(host));

		// A plane that does not exist, and a surface that does not exist.
		request = method(6, surfaceID);
		xpc_dictionary_set_uint64(request, "PlaneIndex", 5);
		reply = call(request);
		CHECK_ERROR(reply, IORETURN_BAD_ARGUMENT);
		xpc_release(reply);
		reply = call(method(4, 0x7ffffff0));
		CHECK_ERROR(reply, IORETURN_NOT_FOUND);
		xpc_release(reply);
		reply = call(method(27, 0));
		CHECK_ERROR(reply, IORETURN_UNSUPPORTED);
		xpc_release(reply);
		request = method(2, 0);
		xpc_dictionary_set_uint64(request, "LookupID", 0x7ffffff0);
		reply = call(request);
		CHECK_ERROR(reply, IORETURN_NOT_FOUND);
		CHECK(xpc_dictionary_get_value(reply, "MemoryObject") == NULL);
		xpc_release(reply);

		// Release: the surface is held three times (create, lookup, port lookup); after the third release the
		// client no longer holds it.
		for (int i = 0; i < 3; i++)
		{
			reply = call(method(3, surfaceID));
			CHECK_ERROR(reply, 0);
			xpc_release(reply);
		}
		reply = call(method(3, surfaceID));
		CHECK_ERROR(reply, IORETURN_NOT_FOUND);
		xpc_release(reply);

		// The host's reference outlives the client's.
		CHECK(IOSurfaceGetWidth(host) == 64);
		mach_port_deallocate(mach_task_self(), port);
		CHECK(!IOSurfaceIsInUse(host));
		CFRelease(host);
		xpc_release(memory);
		[server stop];
		[server release];

		// A server built on a listener its caller made, which is how the render server of the iOS Simulator
		// creates it: the caller hands over an anonymous listener connection and an options dictionary, and
		// the clients reach the server through the listener's endpoint (observed with the Simulator's
		// render server and its client; the options it passes are empty).
		dispatch_queue_t queue = dispatch_queue_create("iosurface-remote-server-test.listener", DISPATCH_QUEUE_SERIAL);
		xpc_connection_t listener = xpc_connection_create(NULL, queue);
		CHECK(listener != NULL);
		IOSurfaceRemoteServer *adopting = [[IOSurfaceRemoteServer alloc] initWithListener: listener options: @{}];
		CHECK(adopting != nil);
		xpc_endpoint_t endpoint = xpc_endpoint_create(listener);
		CHECK(endpoint != NULL);
		g_connection = xpc_connection_create_from_endpoint(endpoint);
		xpc_connection_set_event_handler(g_connection, ^(xpc_object_t event) {});
		xpc_connection_resume(g_connection);

		reply = call(method(0, 0));
		CHECK(xpc_get_type(reply) == XPC_TYPE_DICTIONARY);
		CHECK_ERROR(reply, 0);
		CHECK(xpc_dictionary_get_uint64(reply, "ProtocolVersion") == 1);
		xpc_release(reply);

		request = method(2, 0);
		setSerialized(request, "PropertiesDictionary", @{
			(NSString *) kIOSurfaceWidth: @16,
			(NSString *) kIOSurfaceHeight: @16,
			(NSString *) kIOSurfaceBytesPerElement: @4,
			(NSString *) kIOSurfacePixelFormat: @((uint32_t) 'BGRA'),
		});
		reply = call(request);
		CHECK_ERROR(reply, 0);
		state = xpc_dictionary_get_data(reply, "SurfaceState", &length);
		CHECK(state && length == 0x48);
		CHECK(u32At(state, 0x0c) == 16 && u32At(state, 0x10) == 16);
		uint32_t adoptedID = u32At(state, 0x04);
		xpc_release(reply);
		reply = call(method(3, adoptedID));
		CHECK_ERROR(reply, 0);
		xpc_release(reply);

		xpc_connection_cancel(g_connection);
		[adopting stop];
		[adopting release];
	}
	printf("ok\n");
	return 0;
}
