// CFLAGS: -framework CoreFoundation -framework VideoToolbox
// Observed via clean-room black-box probe (in6-probe8-20261226, p-qt-cs) on macOS 26:
// call(NULL, &out) status=-12906 out_unchanged=1; call(NULL, NULL) status=-12906.
#include <CoreFoundation/CoreFoundation.h>
#include <VideoToolbox/VTErrors.h>
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>

int main(void)
{
    void *lib = dlopen("/System/Library/Frameworks/VideoToolbox.framework/VideoToolbox", RTLD_NOW);
    if (!lib) {
        const char *err = dlerror();
        fprintf(stderr, "FAIL: dlopen VideoToolbox failed: %s\n", err ? err : "<unknown>");
        return 1;
    }
    dlerror();
    OSStatus (*fn)(const void *, CFDictionaryRef *) =
        (OSStatus (*)(const void *, CFDictionaryRef *))dlsym(lib, "VTCopyVideoDecoderExtensionProperties");
    if (!fn) {
        const char *err = dlerror();
        fprintf(stderr, "FAIL: dlsym VTCopyVideoDecoderExtensionProperties failed: %s\n", err ? err : "<unknown>");
        return 1;
    }
    CFDictionaryRef sentinel = (CFDictionaryRef)(uintptr_t)0xdeadbeefU;
    CFDictionaryRef out = sentinel;
    OSStatus st1 = fn(NULL, &out);
    if (st1 != kVTCouldNotFindVideoDecoderErr) {
        fprintf(stderr, "FAIL: call(NULL, &out) status=%d expected %d\n", (int)st1, (int)kVTCouldNotFindVideoDecoderErr);
        return 1;
    }
    if (out != sentinel) {
        fprintf(stderr, "FAIL: call(NULL, &out) modified out (%p -> %p)\n", (const void *)sentinel, (const void *)out);
        return 1;
    }
    OSStatus st2 = fn(NULL, NULL);
    if (st2 != kVTCouldNotFindVideoDecoderErr) {
        fprintf(stderr, "FAIL: call(NULL, NULL) status=%d expected %d\n", (int)st2, (int)kVTCouldNotFindVideoDecoderErr);
        return 1;
    }
    printf("PASS: videotoolbox-decoder-extension-props\n");
    return 0;
}
