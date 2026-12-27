/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef I_CALENDAR_H
#define I_CALENDAR_H

#import <Foundation/Foundation.h>

@interface ICSDuration : NSObject
@end

@interface ICSRecurrenceRule : NSObject
@end

@interface ICSComponent : NSObject
@end

@interface ICSCalendarItem : ICSComponent
@end

@interface ICSAlarm : ICSComponent
@end

@interface ICSEvent : ICSCalendarItem
@end

@interface ICSTodo : ICSCalendarItem
@end

@interface ICSProperty : NSObject <NSSecureCoding>
@end

@interface ICSDate : ICSProperty
@end

@interface ICSDateValue : NSObject <NSSecureCoding>
@end

@interface ICSDocument : NSObject
@end

#endif
