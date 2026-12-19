// Copyright (C) 2026 Lubos Dolezel
//
// A program that imports these FrontBoardServices names must be able to load: the framework exports the constants
// (with the values observed on macOS 26.7.3) and defines the classes. The classes are stubs: opening an application
// completes with an error.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/message.h>
#include <objc/runtime.h>
#include <stdio.h>

static int failures;
static void expect(BOOL condition, NSString *what)
{
    printf("%s: %s\n", condition ? "PASS" : "FAIL", [what UTF8String]);
    if (!condition)
        failures++;
}

int main(void)
{
    @autoreleasepool {
        void *library = dlopen("/System/Library/PrivateFrameworks/FrontBoardServices.framework/FrontBoardServices", RTLD_NOW);
        if (!library) {
            fprintf(stderr, "FAIL: %s\n", dlerror());
            return 1;
        }
        static const char *const strings[][2] = {
            {"FBSActivateForEventOptionTypeBackgroundContentFetching", "__BGContentFetching"},
            {"FBSDebugOptionKeyArguments", "__Arguments"},
            {"FBSDebugOptionKeyEnvironment", "__Environment"},
            {"FBSDebugOptionKeyStandardErrorPath", "__StandardErrorPath"},
            {"FBSDebugOptionKeyStandardOutPath", "__StandardOutPath"},
            {"FBSDebugOptionKeyWaitForDebugger", "__WaitForDebugger"},
            {"FBSOpenApplicationErrorDomain", "FBSOpenApplicationErrorDomain"},
            {"FBSOpenApplicationOptionKeyActivateForEvent", "__ActivateForEvent"},
            {"FBSOpenApplicationOptionKeyActivateSuspended", "__ActivateSuspended"},
            {"FBSOpenApplicationOptionKeyDebuggingOptions", "__DebugOptions"},
            {"FBSOpenApplicationOptionKeyLSCacheGUID", "__LSCacheGUID"},
            {"FBSOpenApplicationOptionKeyLSSequenceNumber", "__LSSequenceNumber"},
            {"FBSOpenApplicationOptionKeyLaunchIntent", "__LaunchIntent"},
            {"FBSOpenApplicationOptionKeyPayloadURL", "__PayloadURL"},
            {"FBSOpenApplicationOptionKeyPromptUnlockDevice", "__PromptUnlockDevice"},
            {"FBSOpenApplicationOptionKeyServiceAvailabilityTimeout", "__ServiceAvailabilityTimeout"},
            {"FBSOpenApplicationServiceErrorDomain", "FBSOpenApplicationServiceErrorDomain"},
            {NULL, NULL}};
        for (int i = 0; strings[i][0]; i++) {
            NSString **symbol = dlsym(library, strings[i][0]);
            expect(symbol && [*symbol isEqualToString:[NSString stringWithUTF8String:strings[i][1]]],
                  [NSString stringWithFormat:@"%s", strings[i][0]]);
        }
        id options = NSClassFromString(@"FBSOpenApplicationOptions");
        id service = NSClassFromString(@"FBSOpenApplicationService");
        id system = NSClassFromString(@"FBSSystemService");
        expect(options != nil && service != nil && system != nil, @"the classes exist");
        expect(class_getSuperclass((Class)options) == [NSObject class], @"FBSOpenApplicationOptions is an NSObject");
        expect(((BOOL (*)(id, SEL))objc_msgSend)(options, sel_registerName("supportsBSXPCSecureCoding")), @"the options class supports secure coding");
        id built = [options optionsWithDictionary:@{@"__PayloadURL": @"x"}];
        expect([[built dictionary] isEqualToDictionary:@{@"__PayloadURL": @"x"}] && [[built copy] dictionary] != nil, @"options keep their dictionary and copy");
        expect([service serviceName] != nil && [service serviceWithDefaultShellEndpoint] != nil
              && [service currentProcessServicesDefaultShellEndpoint] != nil && [service serviceWithEndpoint:nil] != nil, @"the service class methods");
        expect([system sharedService] == [system sharedService] && [system clientCallbackQueue] != NULL, @"the system service class methods");
        __block NSError *got = nil;
        [[service serviceWithDefaultShellEndpoint] openApplication:@"x.y" withOptions:built completion:^(id process, NSError *error) { got = error; }];
        expect([[got domain] isEqualToString:@"FBSOpenApplicationServiceErrorDomain"], @"opening an application reports an error");
    }
    printf("%d failure(s)\n", failures);
    return failures ? 1 : 0;
}
