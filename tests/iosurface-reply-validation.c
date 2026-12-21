// Guest test (Darling): the IOSurface framework validates what IOSurfaceRoot answers to a create request.
//
// When IOSurfaceRoot answers a create request with a surface description, the framework may use it; any other
// answer means the surface is allocated in the process. The framework has to judge the answer by the size that
// the service actually reported against the size of the structure that the reply claims (header plus one record
// per plane), and only then by its contents. An empty or short reply, a reply of the buffer's whole capacity
// holding leftover bytes, a reply with surplus or missing bytes, and a description with an impossible plane
// are all "not described": the surface still has to work, from memory allocated locally. A well-formed
// description is used, and then the result of IOSurfaceLock (a kern_return_t) is the service's, unchanged.
//
// The answers are injected: the companion library interposes IOConnectCallMethod (the call the framework makes to
// the service) and replaces the reply of the create selector. What the test pins is the framework's reaction
// to those replies, not how the service produces them.
//
// Usage: iosurface-reply-validation <companion dylib>
// The companion is this file built with -DREPLY_COMPANION -dynamiclib. The program starts itself once per fake
// reply with DYLD_INSERT_LIBRARIES naming the companion; the child runs the checks. Prints PASS or the FAIL
// lines; exit status 0 on PASS.
#include <IOSurface/IOSurface.h>
#include <CoreFoundation/CoreFoundation.h>
#include <mach/mach.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define kFakeID 0x7777
#define kMethodCreate 0
#define kMethodLock 2
#define kMethodUnlock 3
#define kInjectedLockError 0xe00002c1u

enum {
	kEmpty,
	kShort,
	kFullCapacityGarbage,
	kSurplusBytes,
	kMissingPlane,
	kZeroAddress,
	kZeroWidthPlane,
	kWellFormed,
	kWellFormedButFailed,
	kPlaneBeyondAddressSpace,
	kModes
};

static const char* const modeNames[kModes] = {
	"empty reply", "short reply", "reply of the whole buffer capacity with leftover bytes",
	"reply with surplus bytes", "reply with a missing plane record", "description with a zero address",
	"description with a zero-width plane", "well-formed description", "well-formed description with a failed call",
	"description of a plane with an overflowing end"
};

struct plane { uint64_t memoryOffset; uint32_t bytesPerElement, width, height, bytesPerRow; };
struct retval { uint32_t surfaceID, pixelFormat; uint64_t address; uint32_t planeCount; struct plane planes[1]; };

#ifdef REPLY_COMPANION

extern kern_return_t IOConnectCallMethod(mach_port_t, uint32_t, const uint64_t*, uint32_t, const void*, size_t,
	uint64_t*, uint32_t*, void*, size_t*);

// A description of one 8x8 plane of 4-byte elements, except where the mode says otherwise.
static size_t describe(unsigned mode, uint8_t* reply, size_t capacity, unsigned planes)
{
	const size_t header = offsetof(struct retval, planes);
	size_t length = header + planes * sizeof(struct plane);
	if (length > capacity)
		length = capacity;
	memset(reply, 0, capacity);
	struct retval* r = (struct retval*) reply;
	r->surfaceID = kFakeID;
	r->pixelFormat = 0x42475241;
	r->address = mode == kZeroAddress ? 0 : 0x10000000;
	r->planeCount = planes;
	for (unsigned i = 0; i < planes; i++) {
		struct plane* p = (struct plane*) (reply + header) + i;
		p->memoryOffset = i * 4096;
		p->bytesPerElement = 4;
		p->width = mode == kZeroWidthPlane ? 0 : 8;
		p->height = 8;
		p->bytesPerRow = 32;
		if (mode == kPlaneBeyondAddressSpace)
			p->memoryOffset = UINT64_MAX - 16;
	}
	return length;
}

static kern_return_t fakeCall(mach_port_t connection, uint32_t selector, const uint64_t* in, uint32_t inCount,
	const void* inStruct, size_t inStructCount, uint64_t* out, uint32_t* outCount, void* outStruct, size_t* outStructCount)
{
	const char* modeText = getenv("IOSURFACE_FAKE_REPLY");
	unsigned mode = modeText ? (unsigned) atoi(modeText) : kModes;
	if (mode >= kModes)
		return IOConnectCallMethod(connection, selector, in, inCount, inStruct, inStructCount, out, outCount, outStruct, outStructCount);

	if (selector == kMethodCreate && outStruct && outStructCount) {
		size_t capacity = *outStructCount;
		switch (mode) {
		case kEmpty:
			*outStructCount = 0;
			break;
		case kShort:
			describe(mode, outStruct, capacity, 1);
			*outStructCount = 20;
			break;
		case kFullCapacityGarbage:
			// Looks like a description at its start, then leftover bytes up to the buffer's end.
			describe(mode, outStruct, capacity, 1);
			memset((uint8_t*) outStruct + sizeof(struct retval), 0xa5, capacity - sizeof(struct retval));
			*outStructCount = capacity;
			break;
		case kSurplusBytes:
			*outStructCount = describe(mode, outStruct, capacity, 1) + 8;
			break;
		case kMissingPlane:
			describe(mode, outStruct, capacity, 2);
			*outStructCount = offsetof(struct retval, planes) + sizeof(struct plane);
			break;
		case kWellFormedButFailed:
			*outStructCount = describe(mode, outStruct, capacity, 1);
			return KERN_FAILURE;
		default:
			*outStructCount = describe(mode, outStruct, capacity, 1);
			break;
		}
		return KERN_SUCCESS;
	}
	// Only a surface of the well-formed description is known to the "service".
	if (mode == kWellFormed && selector == kMethodLock)
		return kInjectedLockError;
	if (mode == kWellFormed)
		return KERN_SUCCESS;
	return IOConnectCallMethod(connection, selector, in, inCount, inStruct, inStructCount, out, outCount, outStruct, outStructCount);
}

struct interpose_tuple { const void* replacement; const void* replacee; };
__attribute__((used)) static const struct interpose_tuple interposers[] __attribute__((section("__DATA,__interpose"))) = {
	{ (const void*) fakeCall, (const void*) IOConnectCallMethod },
};

#else

#include <spawn.h>
#include <sys/wait.h>

extern char** environ;

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL: " __VA_ARGS__); printf("\n"); failures++; } } while (0)

static void setInt(CFMutableDictionaryRef d, CFStringRef key, int value)
{
	CFNumberRef n = CFNumberCreate(NULL, kCFNumberIntType, &value);
	CFDictionarySetValue(d, key, n);
	CFRelease(n);
}

// The child: the surface has to work whatever the fake reply was.
static int child(unsigned mode)
{
	CFMutableDictionaryRef props = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	setInt(props, kIOSurfaceWidth, 8);
	setInt(props, kIOSurfaceHeight, 8);
	setInt(props, kIOSurfaceBytesPerElement, 4);
	setInt(props, kIOSurfacePixelFormat, 0x42475241);
	IOSurfaceRef surface = IOSurfaceCreate(props);
	CFRelease(props);
	CHECK(surface != NULL, "IOSurfaceCreate returned NULL");
	if (!surface)
		return 1;

	uint32_t seed = 0;
	kern_return_t ret = IOSurfaceLock(surface, 0, &seed);
	if (mode == kWellFormed) {
		// A description that was used: the lock's result is the service's own, not hidden.
		CHECK(IOSurfaceGetID(surface) == kFakeID, "the well-formed description was not used (ID %u)", IOSurfaceGetID(surface));
		CHECK(ret == (kern_return_t) kInjectedLockError, "IOSurfaceLock returned 0x%x, not the failure of the service", ret);
		return failures != 0;
	}

	CHECK(IOSurfaceGetID(surface) != kFakeID, "a rejected reply was used (surface ID %u)", IOSurfaceGetID(surface));
	CHECK(ret == KERN_SUCCESS, "IOSurfaceLock returned 0x%x", ret);
	unsigned char* base = IOSurfaceGetBaseAddress(surface);
	CHECK(base != NULL, "NULL base address");
	CHECK(IOSurfaceGetWidth(surface) == 8 && IOSurfaceGetHeight(surface) == 8, "size %zux%zu", IOSurfaceGetWidth(surface), IOSurfaceGetHeight(surface));
	if (ret == KERN_SUCCESS && base) {
		size_t bytes = IOSurfaceGetBytesPerRow(surface) * IOSurfaceGetHeight(surface);
		memset(base, 0x5c, bytes);
		CHECK(base[0] == 0x5c && base[bytes - 1] == 0x5c, "the surface memory does not hold what was written");
		CHECK(IOSurfaceUnlock(surface, 0, NULL) == KERN_SUCCESS, "IOSurfaceUnlock failed");
	}
	CFRelease(surface);
	return failures != 0;
}

int main(int argc, char** argv)
{
	const char* modeText = getenv("IOSURFACE_FAKE_REPLY");
	if (modeText)
		return child((unsigned) atoi(modeText));
	if (argc != 2) {
		fprintf(stderr, "usage: %s <companion dylib>\n", argv[0]);
		return 2;
	}

	for (unsigned mode = 0; mode < kModes; mode++) {
		char modeVar[64], insertVar[1024];
		snprintf(modeVar, sizeof(modeVar), "IOSURFACE_FAKE_REPLY=%u", mode);
		snprintf(insertVar, sizeof(insertVar), "DYLD_INSERT_LIBRARIES=%s", argv[1]);
		char* env[] = { modeVar, insertVar, NULL };
		// The test's own environment is not needed by the child.
		char* args[] = { argv[0], argv[1], NULL };
		pid_t pid;
		if (posix_spawn(&pid, argv[0], NULL, NULL, args, env) != 0) {
			printf("FAIL: cannot start the check for: %s\n", modeNames[mode]);
			failures++;
			continue;
		}
		int status = 0;
		waitpid(pid, &status, 0);
		if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
			printf("FAIL: %s (status 0x%x)\n", modeNames[mode], status);
			failures++;
		} else {
			printf("ok: %s\n", modeNames[mode]);
		}
	}
	printf(failures ? "FAILED: %d\n" : "PASS\n", failures);
	return failures != 0;
}

#endif
