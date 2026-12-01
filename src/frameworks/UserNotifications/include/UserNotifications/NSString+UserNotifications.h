/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

#ifndef _USERNOTIFICATIONS_NSSTRING_USERNOTIFICATIONS_H_
#define _USERNOTIFICATIONS_NSSTRING_USERNOTIFICATIONS_H_

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

@interface NSString (UserNotifications)

// The string for a notification's title or body: `key` is looked up in the
// main bundle's Localizable.strings, and the result, or the key itself when
// the bundle has no entry for it, is the format into which `arguments` are
// substituted (%@, %n$@ and %%).
+ (instancetype)localizedUserNotificationStringForKey:(NSString *)key arguments:(nullable NSArray *)arguments;

@end

NS_ASSUME_NONNULL_END

#endif
