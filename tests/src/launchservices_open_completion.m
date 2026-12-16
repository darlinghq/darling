// Copyright (C) 2026 Lubos Dolezel
#include <LaunchServices/LaunchServicesPriv.h>
#include <assert.h>
#include <dispatch/dispatch.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static void checkError(CFTypeRef asn, Boolean success, CFErrorRef error,
    CFStringRef domain, CFIndex code)
{
    assert(!asn && !success && error);
    assert(CFEqual(CFErrorGetDomain(error), domain));
    assert(CFErrorGetCode(error) == code);
}

static double monotonicSeconds(void)
{
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
        perror("clock_gettime");
        exit(1);
    }
    return now.tv_sec + now.tv_nsec / 1e9;
}

static void reportCallback(const char *name, double started, Boolean success, CFErrorRef error)
{
    fprintf(stderr, "%s callback after %.3fs (success %d, error %ld)\n",
        name, monotonicSeconds() - started, success, error ? (long)CFErrorGetCode(error) : 0L);
    assert(!pthread_main_np());
}

static Boolean waitForCallback(const char *name, dispatch_semaphore_t completed, int seconds)
{
    if (dispatch_semaphore_wait(completed, dispatch_time(DISPATCH_TIME_NOW, seconds * NSEC_PER_SEC)) != 0) {
        fprintf(stderr, "%s callback timed out after %ds\n", name, seconds);
        return false;
    }
    dispatch_release(completed);
    return true;
}

static void checkAsyncError(const char *name, CFArrayRef urls, CFURLRef app,
    CFStringRef domain, CFIndex code)
{
    double started = monotonicSeconds();
    dispatch_semaphore_t completed = dispatch_semaphore_create(0);
    _LSOpenURLsWithCompletionHandler(urls, app, NULL, ^(LSASNRef asn, Boolean success, CFErrorRef error) {
        reportCallback(name, started, success, error);
        checkError(asn, success, error, domain, code);
        dispatch_semaphore_signal(completed);
    });
    if (!waitForCallback(name, completed, 10))
        exit(1);
}

static Boolean waitForChild(const char *marker, const char *expectedArchitecture)
{
    double deadline = monotonicSeconds() + 10;
    do {
        FILE *file = fopen(marker, "r");
        if (file) {
            long pid = 0;
            char architecture[32];
            int fields = fscanf(file, "%ld %31s", &pid, architecture);
            fclose(file);
            if (fields == 2) {
                fprintf(stderr, "child marker reports PID %ld and architecture %s\n", pid, architecture);
                return pid > 0 && pid != getpid() && strcmp(architecture, expectedArchitecture) == 0;
            }
        }
        usleep(100000);
    } while (monotonicSeconds() < deadline);
    fprintf(stderr, "child marker timed out after 10s (%s)\n", marker);
    return false;
}

static Boolean checkLaunch(CFArrayRef urls, CFURLRef app, const char *architecture)
{
    char directory[] = "/tmp/darling-ls-open.XXXXXX";
    if (!mkdtemp(directory)) {
        perror("mkdtemp");
        return false;
    }
    char marker[sizeof(directory) + sizeof("/child") - 1];
    snprintf(marker, sizeof(marker), "%s/child", directory);
    CFStringRef markerArgument = CFStringCreateWithCString(NULL, marker, kCFStringEncodingUTF8);
    const void *argumentValues[] = { markerArgument };
    CFArrayRef arguments = CFArrayCreate(NULL, argumentValues, 1, &kCFTypeArrayCallBacks);
    const void *keys[] = { _kLSOpenOptionPreferRunningInstanceKey, _kLSOpenOptionArgumentsKey };
    const void *values[] = { kCFBooleanFalse, arguments };
    CFDictionaryRef options = CFDictionaryCreate(NULL, keys, values, 2,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);

    const char *name = "new instance";
    double started = monotonicSeconds();
    dispatch_semaphore_t completed = dispatch_semaphore_create(0);
    _LSOpenURLsWithCompletionHandler(urls, app, options, ^(LSASNRef asn, Boolean success, CFErrorRef error) {
        reportCallback(name, started, success, error);
        assert(asn && success && !error);
        dispatch_semaphore_signal(completed);
    });
    CFRelease(options);
    CFRelease(arguments);
    CFRelease(markerArgument);
    // Registration can take up to 30 seconds before launchd is asked to spawn.
    Boolean childRan = waitForCallback(name, completed, 45) && waitForChild(marker, architecture);
    unlink(marker);
    rmdir(directory);
    return childRan;
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: %s <child.app> <architecture>\n", argv[0]);
        return 2;
    }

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
    checkAsyncError("missing path", empty, missing, CFSTR("NSCocoaErrorDomain"), 260);
    checkAsyncError("directory without executable", empty, directory,
        CFSTR("NSOSStatusErrorDomain"), kLSNoExecutableErr);
    Boolean childRan = checkLaunch(empty, application, argv[2]);

    CFRelease(directory);
    CFRelease(missing);
    CFRelease(application);
    CFRelease(empty);
    if (!childRan)
        return 1;
    puts("PASS LaunchServices synchronous validation and asynchronous launch completion");
    return 0;
}
