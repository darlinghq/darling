/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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
#import <Foundation/Foundation.h>
#import <darling-stub-forwarding.h>

// Private classes that Calendar links. Darling has no calendar service behind them, so unknown messages are logged and
// answered with nil. Superclasses and copying as on macOS 26.7.3. Test: tests/src/eventkit_calendar_app_classes.m

#define PLACEHOLDER_METHODS \
- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \
{ \
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector); \
} \
- (void)forwardInvocation:(NSInvocation *)anInvocation \
{ \
    DarlingStubForwardInvocation(self, anInvocation); \
} \
+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \
{ \
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector); \
} \
+ (void)forwardInvocation:(NSInvocation *)anInvocation \
{ \
    DarlingStubForwardInvocation(self, anInvocation); \
}

#define PLACEHOLDER(name) \
@interface name : NSObject \
@end \
@implementation name \
PLACEHOLDER_METHODS \
@end

PLACEHOLDER(EKAccountRefresher)
PLACEHOLDER(EKAutocompleter)
PLACEHOLDER(EKCalendarNotificationReference)
PLACEHOLDER(EKCalendarVisibilityManager)
PLACEHOLDER(EKEventSuggestionGenerator)
PLACEHOLDER(EKFamilyCircleManager)
PLACEHOLDER(EKICSImporter)
PLACEHOLDER(EKSpotlightSearch)
PLACEHOLDER(EKSyncStatusChangeListener)
PLACEHOLDER(_EKNotificationMonitor)

@interface EKOfficeHour : NSObject <NSCopying>
@end

@implementation EKOfficeHour

PLACEHOLDER_METHODS

- (id)copyWithZone:(NSZone *)zone
{
    return [[[self class] allocWithZone:zone] init];
}

@end

// There is no calendar database here, so nothing is left to migrate. macOS 26.7.3 answers the same on a new account.
BOOL EKDatabasePerformMigrationIfNeeded(void)
{
    return YES;
}

BOOL EKDatabaseTruthFileMigrationMigrationIsComplete(void)
{
    return YES;
}
