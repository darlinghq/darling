/*
 This file is part of Darling.

 Copyright (C) 2020 Lubos Dolezel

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

#import <Accounts/ACAccountStore.h>
#import <Accounts/Accounts_Private.h>
#import <darling-stub-forwarding.h>

// Imported by Mac apps. Value read via dlsym on macOS; nothing posts it yet.
// Test: tests/src/accounts_constants.m
NSString * const ACAccountStoreDidChangeNotification = @"ACAccountStoreDidChangeNotification";
// Value read via dlsym on macOS 26 (arm64e); test: tests/src/accounts_constants.m
NSString * const ACAccountDataclassNotes = @"com.apple.Dataclass.Notes";

@implementation ACAccountStore

+ (ACAccountStore *)defaultStore
{
    static ACAccountStore *store;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        store = [ACAccountStore new];
    });
    return store;
}

// Mail asks this while it starts and waits for the answer. Darling has no accounts of any type.
- (void)accountsWithAccountTypeIdentifiers:(NSArray<NSString *> *)typeIdentifiers
                                completion:(void (^)(NSArray *accounts, NSError *error))completion
{
    if (completion == nil)
        return;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
        completion([NSArray array], nil);
    });
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
