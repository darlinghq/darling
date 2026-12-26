// CFLAGS: -fno-objc-arc -framework Foundation -framework CoreFoundation
// Behavior observed via clean-room black-box probes (in6-probe5-20261226, in6-probe6-20261226) on macOS 26.
#import <Foundation/Foundation.h>
#include <CoreFoundation/CoreFoundation.h>
#include <dispatch/dispatch.h>
#include <dlfcn.h>
#include <stdio.h>

typedef CFStringRef (*PurgeSpaceFn)(CFDictionaryRef, void (^)(CFDictionaryRef));

@interface PurgeCallbackBox : NSObject {
    dispatch_semaphore_t _sem;
    int _count;
    NSDictionary *_result;
}
- (void)record:(CFDictionaryRef)result;
- (int)waitForError:(NSString *)expectedErr label:(const char *)label;
@end

@implementation PurgeCallbackBox

- (instancetype)init
{
    self = [super init];
    if (self) {
        _sem = dispatch_semaphore_create(0);
        if (!_sem) {
            [self release];
            return nil;
        }
    }
    return self;
}

- (void)dealloc
{
    if (_sem)
        dispatch_release(_sem);
    [_result release];
    [super dealloc];
}

- (void)record:(CFDictionaryRef)result
{
    @autoreleasepool {
        NSDictionary *copied = (result && CFGetTypeID(result) == CFDictionaryGetTypeID())
            ? [(NSDictionary *)result copy] : nil;
        BOOL shouldSignal = NO;
        @synchronized (self) {
            _count++;
            if (_count == 1) {
                _result = copied;
                copied = nil;
                [self retain];
                shouldSignal = YES;
            }
        }
        [copied release];
        if (shouldSignal) {
            dispatch_semaphore_signal(_sem);
            [self release];
        }
    }
}

- (int)waitForError:(NSString *)expectedErr label:(const char *)label
{
    if (dispatch_semaphore_wait(_sem, dispatch_time(DISPATCH_TIME_NOW, 5LL * NSEC_PER_SEC)) != 0) {
        fprintf(stderr, "FAIL: %s callback timed out\n", label);
        return 1;
    }
    NSDictionary *res = nil;
    int count = 0;
    @synchronized (self) {
        count = _count;
        res = [[_result retain] autorelease];
    }
    if (count != 1) {
        fprintf(stderr, "FAIL: %s callback fired %d times (expected 1)\n", label, count);
        return 1;
    }
    if (![res isKindOfClass:[NSDictionary class]]) {
        fprintf(stderr, "FAIL: %s callback did not receive a CFDictionary\n", label);
        return 1;
    }
    id err = [res objectForKey:@"CACHE_DELETE_ERROR"];
    if (![err isKindOfClass:[NSString class]] || ![err isEqualToString:expectedErr]) {
        const char *got = [err isKindOfClass:[NSString class]] ? [(NSString *)err UTF8String] : NULL;
        fprintf(stderr, "FAIL: %s expected \"%s\", got \"%s\"\n",
                label, [expectedErr UTF8String] ?: "<null>", got ? got : "<non-string>");
        return 1;
    }
    return 0;
}

@end

static int validate_token(CFStringRef tok, const char *label)
{
    if (!tok) {
        fprintf(stderr, "FAIL: %s returned NULL token\n", label);
        return 1;
    }
    if (CFGetTypeID(tok) != CFStringGetTypeID()) {
        fprintf(stderr, "FAIL: %s token is not a CFString\n", label);
        return 1;
    }
    if (CFStringGetLength(tok) != 36) {
        fprintf(stderr, "FAIL: %s token length=%ld (expected 36)\n",
                label, (long)CFStringGetLength(tok));
        return 1;
    }
    NSUUID *uuid = [[[NSUUID alloc] initWithUUIDString:(NSString *)tok] autorelease];
    if (!uuid) {
        fprintf(stderr, "FAIL: %s token is not a valid UUID\n", label);
        return 1;
    }
    return 0;
}

static int check_null_completion(PurgeSpaceFn fn)
{
    CFStringRef tok = NULL;
    @autoreleasepool {
        tok = fn(NULL, NULL);
    }
    int fail = validate_token(tok, "NULL-no-block");
    if (tok)
        CFRelease(tok);
    return fail;
}

static int check_invalid_call(PurgeSpaceFn fn, const char *label, CFDictionaryRef options, NSString *expectedErr, CFStringRef *outTok)
{
    PurgeCallbackBox *box = [[PurgeCallbackBox alloc] init];
    if (!box) {
        fprintf(stderr, "FAIL: %s box allocation failed\n", label);
        return 1;
    }
    CFStringRef tok = NULL;
    @autoreleasepool {
        tok = fn(options, ^(CFDictionaryRef result) {
            [box record:result];
        });
    }
    int fail = validate_token(tok, label);
    fail += [box waitForError:expectedErr label:label];
    [box release];
    if (outTok) {
        *outTok = tok;
    } else if (tok) {
        CFRelease(tok);
    }
    return fail;
}

int main(void)
{
    @autoreleasepool {
        void *lib = dlopen("/System/Library/PrivateFrameworks/CacheDelete.framework/CacheDelete", RTLD_NOW);
        if (!lib) {
            const char *err = dlerror();
            fprintf(stderr, "FAIL: dlopen CacheDelete failed: %s\n", err ? err : "<unknown>");
            return 1;
        }
        dlerror();
        PurgeSpaceFn fn = (PurgeSpaceFn)dlsym(lib, "CacheDeletePurgeSpaceWithInfo");
        if (!fn) {
            const char *err = dlerror();
            fprintf(stderr, "FAIL: dlsym failed for CacheDeletePurgeSpaceWithInfo: %s\n", err ? err : "<unknown>");
            return 1;
        }

        int fails = 0;
        CFStringRef tok1 = NULL;
        CFStringRef tok2 = NULL;

        fails += check_null_completion(fn);
        fails += check_invalid_call(fn, "NULL-with-block", NULL, @"Bad volume: (null)", &tok1);
        /* Only pass nonexistent or invalid volume values, never a writable path. */
        fails += check_invalid_call(fn, "nonexistent",
                                    (CFDictionaryRef)@{@"CACHE_DELETE_VOLUME": @"/nonexistent-probe-vol",
                                                       @"CACHE_DELETE_AMOUNT": @0},
                                    @"Bad volume: /nonexistent-probe-vol",
                                    &tok2);
        fails += check_invalid_call(fn, "non-dict",
                                    (CFDictionaryRef)CFSTR("not-a-dict"),
                                    @"Bad volume: (null)",
                                    NULL);

        if (tok1 && tok2 && CFEqual(tok1, tok2)) {
            fprintf(stderr, "FAIL: consecutive calls returned identical UUID tokens\n");
            fails++;
        }
        if (tok1)
            CFRelease(tok1);
        if (tok2)
            CFRelease(tok2);

        if (fails != 0)
            return 1;
        printf("PASS\n");
        return 0;
    }
}
