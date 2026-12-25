// Copyright (C) 2026 Darling Developers
//
// Guest regression test for UAUserActivityProxy in UserActivity.framework.
// Note: forwarding assertions verify Darling stub behavior (returning nil
// without throwing), not macOS contract. Not run natively on macOS.
#import <Foundation/Foundation.h>
#import <UserActivity/UserActivity.h>
#include <stdio.h>
#include <string.h>

static int failures;

static void expect_true(int cond, const char *label)
{
    if (cond) {
        printf("PASS %s\n", label);
    } else {
        printf("FAIL %s\n", label);
        failures++;
    }
}

int main(void)
{
    @autoreleasepool {
        Class cls = [UAUserActivityProxy class];
        expect_true(cls != Nil, "UAUserActivityProxy class exists");
        expect_true(NSClassFromString(@"UAUserActivityProxy") == cls, "NSClassFromString matches class symbol");

        UAUserActivityProxy *proxy = [[UAUserActivityProxy alloc] init];
        expect_true(proxy != nil && [proxy isKindOfClass:cls], "init returns non-nil UAUserActivityProxy instance");

        NSMethodSignature *hashSig = [proxy methodSignatureForSelector:@selector(hash)];
        expect_true(hashSig != nil && [hashSig methodReturnType] != NULL &&
                    strcmp([hashSig methodReturnType], @encode(NSUInteger)) == 0,
                    "hash preserves real NSObject signature");

        NSMethodSignature *eqSig = [proxy methodSignatureForSelector:@selector(isEqual:)];
        expect_true(eqSig != nil && [eqSig methodReturnType] != NULL &&
                    strcmp([eqSig methodReturnType], @encode(BOOL)) == 0,
                    "isEqual: preserves real NSObject signature");

        NSMethodSignature *subSig = [cls methodSignatureForSelector:@selector(isSubclassOfClass:)];
        expect_true(subSig != nil && [subSig methodReturnType] != NULL &&
                    strcmp([subSig methodReturnType], @encode(BOOL)) == 0,
                    "isSubclassOfClass: preserves real NSObject class signature");

        SEL unkInst0 = NSSelectorFromString(@"unknownZeroArg");
        SEL unkInst1 = NSSelectorFromString(@"unknownInstanceQuery:");
        SEL unkCls1 = NSSelectorFromString(@"unknownClassQuery:");
        expect_true(![proxy respondsToSelector:unkInst0] && ![proxy respondsToSelector:unkInst1],
                    "instance does not claim to respond to unknown selectors");
        expect_true(![cls respondsToSelector:unkCls1],
                    "class does not claim to respond to unknown selector");

        int inst0Threw = 0;
        id inst0Res = nil;
        @try {
            inst0Res = [proxy performSelector:unkInst0];
        } @catch (NSException *e) {
            (void)e;
            inst0Threw = 1;
        }
        expect_true(!inst0Threw && inst0Res == nil, "unknown 0-arg instance selector forwards cleanly returning nil");

        int instThrew = 0;
        id instRes = nil;
        @try {
            instRes = [proxy performSelector:unkInst1 withObject:@"arg"];
        } @catch (NSException *e) {
            (void)e;
            instThrew = 1;
        }
        expect_true(!instThrew && instRes == nil, "unknown 1-arg instance selector forwards cleanly returning nil");

        int clsThrew = 0;
        id clsRes = nil;
        @try {
            clsRes = [(id)cls performSelector:unkCls1 withObject:@"arg"];
        } @catch (NSException *e) {
            (void)e;
            clsThrew = 1;
        }
        expect_true(!clsThrew && clsRes == nil, "unknown 1-arg class selector forwards cleanly returning nil");

        [proxy release];
    }
    if (failures == 0) {
        printf("all passed\n");
    }
    return failures ? 1 : 0;
}
