/* Copyright (C) 2026 Lubos Dolezel */

#include <ApplicationServices/ApplicationServices.h>
#include <AE/AEMach.h>
#undef NDEBUG
#include <assert.h>
#include <string.h>

static unsigned disposed;
static const char input[] = "external";

static void discard(const void* bytes, Size length, long refcon)
{
	assert(bytes == input && length == sizeof(input) && refcon == 123);
	++disposed;
}

static void testDescriptors(void)
{
	AEDesc external;
	AEDisposeExternalUPP dispose = NewAEDisposeExternalUPP(discard);
	InvokeAEDisposeExternalUPP(input, sizeof(input), 123, dispose);
	assert(disposed == 1);

	assert(AECreateDescFromExternalPtr(typeChar, input, sizeof(input), dispose, 123, &external) == noErr);
	assert(AEGetDescDataSize(&external) == sizeof(input));
	char buffer[] = "____";
	assert(AEGetDescDataRange(&external, buffer, 1, 3) == noErr);
	assert(memcmp(buffer, "xte_", sizeof(buffer)) == 0);
	assert(AEGetDescDataRange(&external, buffer, sizeof(input), 0) == noErr);
	// A range past the end copies what there is; an offset past the end and a negative length fail.
	assert(AEGetDescDataRange(&external, buffer, sizeof(input), 1) == noErr);
	assert(memcmp(buffer, "xte_", sizeof(buffer)) == 0);
	assert(AEGetDescDataRange(&external, buffer, sizeof(input) + 1, 0) == errAEBufferTooSmall);
	assert(AEGetDescDataRange(&external, buffer, 0, -1) == errAEBufferTooSmall);
	assert(AEGetDescDataRange(&external, buffer, -1, 1) != noErr);
	assert(disposed == 1);
	assert(AEDisposeDesc(&external) == noErr && disposed == 2);
	// The type does not have to be a flat one.
	assert(AECreateDescFromExternalPtr(typeAEList, input, sizeof(input), dispose, 123, &external) == noErr);
	assert(external.descriptorType == typeAEList && AEDisposeDesc(&external) == noErr && disposed == 3);
	assert(AECreateDescFromExternalPtr(typeChar, NULL, 0, dispose, 123, &external) == paramErr);
	assert(external.descriptorType == typeNull && disposed == 3);
	DisposeAEDisposeExternalUPP(dispose);
}

static void testMach(void)
{
	assert(AEGetRegisteredMachPort() != MACH_PORT_NULL);
	mach_msg_header_t malformed;
	memset(&malformed, 0, sizeof(malformed));
	malformed.msgh_size = sizeof(malformed);
	AppleEvent event, reply;
	AEInitializeDesc(&event);
	AEInitializeDesc(&reply);
	assert(AEDecodeMessage(&malformed, &event, &reply) != noErr);
	assert(AEProcessMessage(&malformed) != noErr);
	AEDisposeDesc(&event);
	AEDisposeDesc(&reply);
}

static void completed(AERemoteProcessResolverRef resolver, void* context)
{
	CFStreamError error;
	assert(AERemoteProcessResolverGetProcesses(resolver, &error) == NULL);
	assert(error.error != 0);
	*(Boolean*) context = true;
}

static void testResolver(void)
{
	CFURLRef url = CFURLCreateWithString(NULL, CFSTR("eppc://127.0.0.1:1"), NULL);
	AERemoteProcessResolverRef resolver = AECreateRemoteProcessResolver(NULL, url);
	assert(resolver);
	Boolean called = false;
	AERemoteProcessResolverContext context = { 0, &called, NULL, NULL, NULL };
	AERemoteProcessResolverScheduleWithRunLoop(resolver, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode, completed, &context);
	for (int attempt = 0; attempt < 20 && !called; ++attempt)
		CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.1, true);
	assert(called);
	AEDisposeRemoteProcessResolver(resolver);
	CFRelease(url);
}

int main(void)
{
	testDescriptors();
	testMach();
	testResolver();
	return 0;
}
