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

#include <Foundation/Foundation.h>

// A plain C enum on purpose: Swift imports it as a struct, which is how binaries name it (not NS_ENUM).
typedef enum EKSpan : NSInteger {
	EKSpanThisEvent = 0,
	EKSpanFutureEvents = 1,
} EKSpan;

// The same two as members of the struct that Swift imports.
static const EKSpan _EKSpanThisEvent __attribute__((swift_name("EKSpan.thisEvent"))) = EKSpanThisEvent;
static const EKSpan _EKSpanFutureEvents __attribute__((swift_name("EKSpan.futureEvents"))) = EKSpanFutureEvents;

extern NSString *const EKErrorDomain;
extern NSString *const EKEventStoreChangedNotification;

@interface EKEventStore : NSObject

@end
