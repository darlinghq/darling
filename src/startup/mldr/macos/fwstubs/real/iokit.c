// SPDX-License-Identifier: GPL-3.0-only
// IOKit for a guest that has no IOKit service: matching dictionaries are real, nothing is ever found, and every call that needs a found service fails honestly
// (never a success, never an object that does not work). The answers were exercised in a guest where CoreGraphics posts a mouse event (it looks for input devices then); tests/answers/true_answers.c prints them.
// Callers (read in cocotron 6d8800784b; CoreGraphics is the only library in lib that imports IOKit): connectDevices in CGSVirtualHID.m (IOHIDDevice; runs on the
// first posted input event, _CGSVirtualHIDPost from CGEventStream.m:315, and again every lookup interval) and CGDisplayIOServicePort in CGDirectDisplay.m:1035
// (IODisplayConnect; called by nobody in AppKit). With no match, macOS (measured with a small program on macOS 26: a dictionary for a class that does not exist) returns 0 and an iterator 0, not an error; so does this. Both callers then find no device: IOIteratorNext(0) is 0 and IOObjectRelease(0) succeeds.
// Darling's signatures (IOKit/IOKitLib.h), no SDK header is included.
#define EXPORT __attribute__((visibility("default")))
typedef unsigned long size_t; typedef const void *CFTypeRef; typedef int kern_return_t; typedef unsigned mach_port_t, io_object_t;
extern long write(int, const void *, size_t); extern size_t strlen(const char *);
extern const struct { long v; void *a, *b, *c, *d; } kCFTypeDictionaryValueCallBacks; extern const struct { long v; void *a, *b, *c, *d, *e; } kCFTypeDictionaryKeyCallBacks;
extern CFTypeRef CFDictionaryCreateMutable(CFTypeRef, long, const void *, const void *), CFStringCreateWithCString(CFTypeRef, const char *, unsigned);
extern void CFDictionarySetValue(CFTypeRef, CFTypeRef, CFTypeRef), CFRelease(CFTypeRef);
enum { kIOReturnNoDevice = (int)0xe00002c0, kIOReturnNotOpen = (int)0xe00002cd, kIOReturnBadArgument = (int)0xe00002c2 };
static void once(void)
{
	static int told;
	static const char m[] = "IOKit: this guest has no IOKit service, no device is found\n";
	if (!told) { told = 1; write(2, m, sizeof m - 1); }
}
static CFTypeRef matching_with(const char *key, const char *name)
{
	if (!name) return 0;
	CFTypeRef d = CFDictionaryCreateMutable(0, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks), k = CFStringCreateWithCString(0, key, 0x08000100),
	          v = CFStringCreateWithCString(0, name, 0x08000100);
	if (d && k && v) CFDictionarySetValue(d, k, v);
	if (k) CFRelease(k);
	if (v) CFRelease(v);
	return d;
}
EXPORT CFTypeRef IOServiceMatching(const char *name) { return matching_with("IOProviderClass", name); }
EXPORT CFTypeRef IOServiceNameMatching(const char *name) { return matching_with("IONameMatch", name); }
EXPORT io_object_t IOServiceGetMatchingService(mach_port_t port, CFTypeRef matching)
{
	(void)port; once();
	if (matching) CFRelease(matching); // the call takes it over, also when it finds nothing
	return 0; // IO_OBJECT_NULL
}
EXPORT kern_return_t IOServiceGetMatchingServices(mach_port_t port, CFTypeRef matching, io_object_t *it)
{
	(void)port; once();
	if (!matching) return kIOReturnBadArgument; // as on macOS, where the iterator stays as it was
	CFRelease(matching);
	if (it) *it = 0;
	return 0; // KERN_SUCCESS with no match, as on macOS
}
EXPORT kern_return_t IOServiceAddMatchingNotification(void *notifyPort, const char *type, CFTypeRef matching, void *cb, void *ref, io_object_t *it)
{
	(void)notifyPort; (void)type; (void)cb; (void)ref; once();
	if (matching) CFRelease(matching); // consumed as well
	if (it) *it = 0;
	return kIOReturnNoDevice;
}
EXPORT void *IONotificationPortCreate(mach_port_t port) { (void)port; once(); return 0; }
EXPORT void IONotificationPortDestroy(void *p) { (void)p; }
EXPORT CFTypeRef IONotificationPortGetRunLoopSource(void *p) { (void)p; return 0; }
EXPORT io_object_t IOIteratorNext(io_object_t it) { (void)it; return 0; }
EXPORT kern_return_t IOObjectRelease(io_object_t o) { (void)o; return 0; }
EXPORT kern_return_t IOObjectRetain(io_object_t o) { (void)o; return 0; }
// IOServiceOpen and IOServiceClose with the service or connection 0 (the only one this library ever sees, since nothing is found): observed from outside on macOS 26 with
// a small program (tests/answers/true_answers.c): both give 0x10000003 (MACH_SEND_INVALID_DEST), and IOServiceOpen leaves *connect as it was. The one caller, connectDevices
// in CGSVirtualHID.m, starts with connection 0 and uses it only on success, so it does not depend on *connect.
EXPORT kern_return_t IOServiceOpen(io_object_t service, mach_port_t task, unsigned type, mach_port_t *connect)
{
	(void)service; (void)task; (void)type; (void)connect;
	return 0x10000003;
}
EXPORT kern_return_t IOServiceClose(mach_port_t connect) { (void)connect; return 0x10000003; }
EXPORT kern_return_t IOConnectCallStructMethod(mach_port_t connect, unsigned sel, const void *in, size_t inSize, void *out, size_t *outSize)
{
	(void)connect; (void)sel; (void)in; (void)inSize; (void)out; (void)outSize;
	return kIOReturnNotOpen;
}
EXPORT CFTypeRef IORegistryEntryCreateCFProperty(io_object_t entry, CFTypeRef key, CFTypeRef alloc, unsigned options) { (void)entry; (void)key; (void)alloc; (void)options; return 0; }
EXPORT CFTypeRef IODisplayCreateInfoDictionary(io_object_t framebuffer, unsigned options) { (void)framebuffer; (void)options; return 0; }
