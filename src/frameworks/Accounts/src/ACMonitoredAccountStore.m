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

#import <Accounts/ACMonitoredAccountStore.h>
#import <objc/runtime.h>
#include <string.h>

// Matches Objective-C init method family: optional leading underscores, "init",
// not followed by a lowercase ASCII letter.
static BOOL acIsInitSelectorName(const char *name)
{
    if (name == NULL)
        return NO;
    while (*name == '_')
        name++;
    if (strncmp(name, "init", 4) != 0)
        return NO;
    unsigned char next = (unsigned char)name[4];
    return !(next >= 'a' && next <= 'z');
}

@implementation ACMonitoredAccountStore

- (instancetype)init
{
    return [super init];
}

- (instancetype)initWithAccountTypes:(id)accountTypes delegate:(id)delegate
{
    self = [self init];
    if (self != nil) {
        _accountTypes = [accountTypes copy];
        _delegate = delegate;
    }
    return self;
}

- (void)dealloc
{
    [_accountTypes release];
    [super dealloc];
}

// Darling has no accounts, so the delegate is never told of any. macOS answers off
// the main thread with nil first; its second word is non-nil, of a type not known.
// Both nil here is a guess. Test: tests/src/accounts-monitored-store.m
- (void)registerWithCompletion:(void (^)(id, id))completion
{
    if (completion == nil)
        return;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
        completion(nil, nil);
    });
}

- (NSArray *)monitoredAccounts
{
    return [NSArray array];
}

- (void)addDelegate:(id)delegate
{
    (void)delegate;
}

- (void)removeDelegate:(id)delegate
{
    (void)delegate;
}

// Inherits ACAccountStore's methodSignatureForSelector: (preserves NSObject
// signatures and supports up to DARLING_STUB_MAX_ARGUMENTS via
// darling-stub-forwarding.h). Override only to return self for init* selectors.
- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    SEL sel = [anInvocation selector];
    const char *name = (sel != NULL) ? sel_getName(sel) : NULL;
    NSMethodSignature *sig = [anInvocation methodSignature];
    const char *retType = [sig methodReturnType];
    if (acIsInitSelectorName(name) && [sig methodReturnLength] == sizeof(id) &&
        retType != NULL && retType[0] == '@') {
        NSLog(@"Stub called: %@ in %@", NSStringFromSelector(sel), [self class]);
        id ret = self;
        [anInvocation setReturnValue:&ret];
        return;
    }
    [super forwardInvocation:anInvocation];
}

@end
