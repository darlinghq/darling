// Copyright (C) 2026 Lubos Dolezel
//
// NSURLSessionConfiguration has a property for an Apple ID context: nil at first, and the configuration keeps a copy of the
// value. The property belongs to CFNetwork, so it works without AuthKit; AuthKit is loaded here to check that it does not
// replace it. Observed on macOS 27.3.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

static int failures;

static void check(BOOL condition, const char *what)
{
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", what);
        failures++;
    }
}

@interface Context : NSObject <NSCopying>
{
@public
    int _generation;
}
@end

@implementation Context

- (id)copyWithZone:(NSZone *)zone
{
    Context *copy = [[[self class] allocWithZone:zone] init];
    copy->_generation = _generation + 1;
    return copy;
}

@end

static id getContext(NSURLSessionConfiguration *config)
{
    return [config performSelector:NSSelectorFromString(@"_appleIDContext")];
}

int main(void)
{
    @autoreleasepool {
        if (!dlopen("/System/Library/PrivateFrameworks/AuthKit.framework/AuthKit", RTLD_NOW)) {
            fprintf(stderr, "FAIL: cannot load AuthKit: %s\n", dlerror());
            return 1;
        }
        NSURLSessionConfiguration *config = [NSURLSessionConfiguration ephemeralSessionConfiguration];
        SEL setter = NSSelectorFromString(@"set_appleIDContext:");
        if (![config respondsToSelector:setter] || ![config respondsToSelector:NSSelectorFromString(@"_appleIDContext")]) {
            fprintf(stderr, "FAIL: NSURLSessionConfiguration does not respond to the Apple ID context accessors\n");
            return 1;
        }
        check(getContext(config) == nil, "the context is nil at first");

        Context *context = [[[Context alloc] init] autorelease];
        [config performSelector:setter withObject:context];
        Context *stored = getContext(config);
        check([stored isKindOfClass:[Context class]] && stored != context && stored->_generation == 1,
              "the configuration keeps a copy of the context");

        Context *second = getContext([[config copy] autorelease]);
        check([second isKindOfClass:[Context class]] && second->_generation > stored->_generation,
              "a copy of the configuration has a copy of the context");

        [config performSelector:setter withObject:nil];
        check(getContext(config) == nil, "nil clears the context");
    }
    if (failures == 0) {
        printf("PASS: authkit-urlsessionconfiguration-context\n");
    }
    return failures ? 1 : 0;
}
