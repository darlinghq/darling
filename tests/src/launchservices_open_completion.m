// Copyright (C) 2026 Lubos Dolezel
#include <LaunchServices/LaunchServicesPriv.h>
#include <assert.h>
#include <dispatch/dispatch.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void checkError(CFTypeRef asn, Boolean success, CFErrorRef error,
    CFStringRef domain, CFIndex code)
{
    assert(!asn && !success && error);
    assert(CFEqual(CFErrorGetDomain(error), domain));
    assert(CFErrorGetCode(error) == code);
}

int main(int argc, char **argv)
{
    if (argc != 2)
        return 2;

    assert(CFGetTypeID(_kLSOpenOptionArchitectureSubtypeKey) == CFStringGetTypeID());
    assert(CFEqual(_kLSOpenOptionArchitectureSubtypeKey, CFSTR("_kLSOpenOptionArchitectureSubtypeKey")));

    CFArrayRef empty = CFArrayCreate(NULL, NULL, 0, &kCFTypeArrayCallBacks);
    CFURLRef application = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)argv[1],
        strlen(argv[1]), true);
    assert(empty && application);
    __block unsigned completed = 0;
    LSOpenCompletionHandler invalid = ^(LSASNRef asn, Boolean success, CFErrorRef error) {
        assert(pthread_main_np());
        checkError(asn, success, error, CFSTR("NSOSStatusErrorDomain"), -50);
        ++completed;
    };
    _LSOpenURLsWithCompletionHandler(empty, NULL, NULL, invalid);
    assert(completed == 1);
    _LSOpenURLsWithCompletionHandler(NULL, application, NULL, invalid);
    assert(completed == 2);

    CFURLRef missing = CFURLCreateCopyAppendingPathComponent(NULL, application,
        CFSTR("nonexistent-darling-test-bundle.app"), true);
    CFURLRef directory = CFURLCreateCopyDeletingLastPathComponent(NULL, application);
    assert(missing && directory);
    dispatch_group_t group = dispatch_group_create();

    dispatch_group_enter(group);
    _LSOpenURLsWithCompletionHandler(empty, missing, NULL, ^(LSASNRef asn, Boolean success, CFErrorRef error) {
        assert(!pthread_main_np());
        checkError(asn, success, error, CFSTR("NSCocoaErrorDomain"), 260);
        dispatch_group_leave(group);
    });
    dispatch_group_enter(group);
    _LSOpenURLsWithCompletionHandler(empty, directory, NULL, ^(LSASNRef asn, Boolean success, CFErrorRef error) {
        assert(!pthread_main_np());
        checkError(asn, success, error, CFSTR("NSOSStatusErrorDomain"), kLSNoExecutableErr);
        dispatch_group_leave(group);
    });
    dispatch_group_enter(group);
    _LSOpenURLsWithCompletionHandler(empty, application, NULL, ^(LSASNRef asn, Boolean success, CFErrorRef error) {
        assert(!pthread_main_np());
        assert(asn && success && !error);
        dispatch_group_leave(group);
    });

    CFRelease(directory);
    CFRelease(missing);
    CFRelease(application);
    CFRelease(empty);
    assert(dispatch_group_wait(group, dispatch_time(DISPATCH_TIME_NOW, 15 * NSEC_PER_SEC)) == 0);
    dispatch_release(group);
    puts("PASS LaunchServices synchronous validation and asynchronous launch completion");
    return 0;
}
