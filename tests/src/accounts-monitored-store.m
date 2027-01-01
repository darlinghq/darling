// CFLAGS: -framework Foundation -framework Accounts
/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#import <Accounts/Accounts.h>
#import <Accounts/Accounts_Private.h>
#import <Foundation/Foundation.h>
#import <objc/message.h>
#include <stdio.h>

static int failures;
static void expect(BOOL ok, const char *what)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok)
        failures++;
}

static void checkInitSelector(Class cls, const char *selName, const char *label)
{
    id allocated = [cls alloc];
    SEL sel = NSSelectorFromString([NSString stringWithUTF8String:selName]);
    id res = ((id (*)(id, SEL, id))objc_msgSend)(allocated, sel, [NSArray array]);
    expect(res == allocated, label);
    [allocated release];
}

// Darling has no accounts: one answer, off the calling thread, with nothing in it.
static void checkRegister(id types, const char *label)
{
    NSObject *delegate = [[NSObject alloc] init];
    NSUInteger retains = [delegate retainCount];
    ACMonitoredAccountStore *store =
        [[ACMonitoredAccountStore alloc] initWithAccountTypes:types delegate:delegate];
    dispatch_semaphore_t answered = dispatch_semaphore_create(0);
    __block BOOL empty = NO, onMain = YES;

    printf("     %s\n", label);
    expect(store != nil && [delegate retainCount] == retains, "made, delegate not retained");
    expect([[store monitoredAccounts] count] == 0, "no accounts before registering");
    [store registerWithCompletion:nil];
    [store registerWithCompletion:^(id first, id second) {
        empty = first == nil && second == nil;
        onMain = [NSThread isMainThread];
        dispatch_semaphore_signal(answered);
    }];
    BOOL called = dispatch_semaphore_wait(answered, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0;
    expect(called && empty && !onMain, "answered off the main thread with nil, nil");
    expect(dispatch_semaphore_wait(answered, dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC)) != 0,
           "answered once");
    expect([[store monitoredAccounts] count] == 0, "no accounts after registering");
    [store release];
    [delegate release];
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    @autoreleasepool {
        Class cls = NSClassFromString(@"ACMonitoredAccountStore");
        expect(cls != Nil, "ACMonitoredAccountStore class exists");
        expect(cls == [ACMonitoredAccountStore class], "NSClassFromString matches class symbol");
        expect([cls isSubclassOfClass:[ACAccountStore class]], "ACMonitoredAccountStore subclasses ACAccountStore");

        ACMonitoredAccountStore *store = [[cls alloc] init];
        expect(store != nil, "init returns non-nil instance");

        NSArray *accounts = [store monitoredAccounts];
        expect(accounts != nil && [accounts isKindOfClass:[NSArray class]] && [accounts count] == 0,
               "monitoredAccounts returns empty NSArray");

        NSObject *delegate = [[NSObject alloc] init];
        BOOL delegateOK = YES;
        @try {
            [store addDelegate:delegate];
            [store removeDelegate:delegate];
            [store addDelegate:nil];
            [store removeDelegate:nil];
        } @catch (NSException *e) {
            delegateOK = NO;
            printf("     exception: %s\n", [[e description] UTF8String]);
        }
        expect(delegateOK, "addDelegate:/removeDelegate: accept object and nil without throwing");
        [delegate release];

        NSMethodSignature *hashSig = [store methodSignatureForSelector:@selector(hash)];
        NSMethodSignature *eqSig = [store methodSignatureForSelector:@selector(isEqual:)];
        expect(hashSig != nil && [hashSig methodReturnType][0] != '@', "hash preserves real NSObject signature");
        expect(eqSig != nil && [eqSig methodReturnType][0] != '@', "isEqual: preserves real NSObject signature");

        SEL zeroArgSel = NSSelectorFromString(@"unknownZeroArg");
        id zeroRes = ((id (*)(id, SEL))objc_msgSend)(store, zeroArgSel);
        expect(zeroRes == nil, "unimplemented zero-arg non-init selector returns nil");

        SEL initialSel = NSSelectorFromString(@"initialFoo");
        id initialRes = ((id (*)(id, SEL))objc_msgSend)(store, initialSel);
        expect(initialRes == nil, "initialFoo is not treated as init selector");

        SEL otherSel = NSSelectorFromString(@"unknownQueryWithArg:");
        id res = ((id (*)(id, SEL, id))objc_msgSend)(store, otherSel, @"x");
        expect(res == nil, "unimplemented non-init selector returns nil");

        [store release];

        checkRegister([NSSet setWithObject:ACAccountTypeIdentifierIMAP], "set of types");
        checkRegister([NSArray arrayWithObject:ACAccountTypeIdentifierIMAP], "array of types");

        checkInitSelector(cls, "initWithUnknownArg:", "initWithUnknownArg: returns self");
        checkInitSelector(cls, "init:", "init: returns self");
        checkInitSelector(cls, "_initWithFoo:", "_initWithFoo: returns self");
        checkInitSelector(cls, "init2:", "init2: returns self");
    }
    printf(failures ? "%d failures\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
