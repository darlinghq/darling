/* Copyright (C) 2026 Lubos Dolezel */
#import <Foundation/NSError.h>
#import <Foundation/NSObject.h>
#import <Foundation/NSString.h>
#include <dlfcn.h>
#include <stdio.h>
#include <unistd.h>
#include <xpc/xpc.h>

@protocol LaunchdDomainTest
+ (id)currentDomain;
+ (id)systemDomain;
@end

@protocol LaunchdJobTest
+ (id)copyJobWithLabel:(NSString *)label domain:(id)domain;
- (id)initWithPlist:(xpc_object_t)plist domain:(id)domain;
- (BOOL)submit:(NSError **)error;
- (BOOL)remove:(NSError **)error;
@end

int main(void)
{
    @autoreleasepool {
        if (dlopen("/System/Library/PrivateFrameworks/AppServerSupport.framework/Versions/A/AppServerSupport",
                   RTLD_NOW | RTLD_LOCAL) == NULL) {
            fprintf(stderr, "%s\n", dlerror());
            return 2;
        }
        Class<LaunchdDomainTest> domains = (Class<LaunchdDomainTest>)NSClassFromString(@"OSLaunchdDomain");
        Class<LaunchdJobTest> jobs = (Class<LaunchdJobTest>)NSClassFromString(@"OSLaunchdJob");
        id domain = [domains currentDomain];
        id system = [domains systemDomain];
        if (!domain || !system || ![system isEqual:[domains systemDomain]] || [system isEqual:domain])
            return 3;

        NSString *label = [NSString stringWithFormat:@"org.darlinghq.app-server-support.fixture.%d", getpid()];
        if ([jobs copyJobWithLabel:label domain:domain])
            return 4;
        xpc_object_t plist = xpc_dictionary_create(NULL, NULL, 0);
        xpc_dictionary_set_string(plist, "Label", [label UTF8String]);
        xpc_dictionary_set_string(plist, "Program", "/usr/bin/true");
        id<LaunchdJobTest> job = [[(id)jobs alloc] initWithPlist:plist domain:domain];
        xpc_release(plist);
        if (!job)
            return 5;

        NSError *error = nil;
        if (![job submit:&error]) {
            fprintf(stderr, "submit: %s\n", [[error description] UTF8String]);
            return 6;
        }
        id loaded = [jobs copyJobWithLabel:label domain:domain];
        BOOL removed = [job remove:&error];
        [(NSObject *)job release];
        [loaded release];
        if (!loaded || !removed || [jobs copyJobWithLabel:label domain:domain])
            return 7;
        puts("AppServerSupport submitted, looked up, and removed a launchd job");
    }
    return 0;
}
