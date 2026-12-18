/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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

#include <Foundation/Foundation.h>
#import <LoggingSupport/OSLogEventStreamBase.h>

@class OSLogEventSource;

// The instance variables are declared here because the i386 slice (legacy Objective-C ABI) cannot take
// them in the @implementation block.
@interface OSLogEventStream : OSLogEventStreamBase {
@private
    OSLogEventSource *_source;
    void (^_eventHandler)(id);
    void (^_invalidationHandler)(unsigned long long, id);
    BOOL _activated;
}

- (instancetype)initWithSource:(OSLogEventSource *)source;
- (instancetype)initWithSource:(OSLogEventSource *)source skipNonSignpostFiles:(BOOL)skip;
- (void)setEventHandler:(void (^)(id event))handler;
- (void)setInvalidationHandler:(void (^)(unsigned long long reason, id arg))handler;
- (void)setFilterPredicate:(NSPredicate *)predicate;
- (void)activateStreamFromDate:(NSDate *)date;
- (void)activateStreamFromDate:(NSDate *)date toDate:(NSDate *)toDate;
- (void)activateStreamFromLastBoot;
- (void)invalidate;
- (OSLogEventSource *)source;

@end
