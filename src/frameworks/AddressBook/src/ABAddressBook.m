/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import <AddressBook/ABAddressBook.h>
#import <AddressBook/ABPerson.h>
#import <AddressBook/ABGlobals.h>
#import <darling-stub-forwarding.h>
#include <pthread.h>

static ABAddressBook *shared;

static void createShared(void)
{
    shared = [[ABAddressBook alloc] init];
}

@implementation ABAddressBook

+ (ABAddressBook *) sharedAddressBook
{
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, createShared);
    return shared;
}

- (void) dealloc
{
    [_me release];
    [super dealloc];
}

- (ABPerson *) me
{
    @synchronized(self) {
        if (_me == nil) {
            _me = [[ABPerson alloc] init];
            // The "me" card starts out with the login user's name.
            NSString *fullName = NSFullUserName();
            NSArray *parts = [fullName componentsSeparatedByString: @" "];
            NSString *first = [parts count] > 0 ? [parts objectAtIndex: 0] : nil;
            if ([first length] == 0) {
                first = NSUserName();
            }
            if ([first length] > 0) {
                [_me setValue: first forProperty: kABFirstNameProperty];
            }
            if ([parts count] > 1 && [[parts objectAtIndex: 1] length] > 0) {
                [_me setValue: [parts objectAtIndex: 1] forProperty: kABLastNameProperty];
            }
        }
        return [[_me retain] autorelease];
    }
}

- (void) setMe: (ABPerson *) person
{
    @synchronized(self) {
        if (_me != person) {
            [_me release];
            _me = [person retain];
        }
    }
}

- (NSArray *) people
{
    return [NSArray array];
}

- (NSArray *) groups
{
    return [NSArray array];
}

- (ABRecord *) recordForUniqueId: (NSString *) uniqueId
{
    return nil;
}

- (BOOL) save
{
    return YES;
}

- (BOOL) hasUnsavedChanges
{
    return NO;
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
