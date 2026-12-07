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

#ifndef _USERNOTIFICATIONS_UNLOCALIZEDSTRING_H_
#define _USERNOTIFICATIONS_UNLOCALIZEDSTRING_H_

#import <Foundation/Foundation.h>

// The string returned by +[NSString localizedUserNotificationStringForKey:arguments:]. It is an NSString whose characters are
// the key; the localization (and the substitution of the arguments) is deferred until the notification is delivered, which
// resolvedString performs.
@interface UNLocalizedString : NSString <NSCopying, NSSecureCoding>
{
@private
	NSString *_key;
	NSArray *_arguments;
}

// nil for a nil or empty key.
+ (instancetype)localizedStringWithKey:(NSString *)key arguments:(NSArray *)arguments;

@property (readonly, copy) NSString *key;
@property (readonly, copy) NSArray *arguments;

// The text to show: the key looked up in the main bundle's Localizable.strings (the key itself when the bundle has no entry),
// with the arguments substituted for %@, %n$@ and %%.
- (NSString *)resolvedString;
- (NSString *)resolvedStringUsingBundle:(NSBundle *)bundle;

@end

#endif
