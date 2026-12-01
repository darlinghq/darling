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

#import <UserNotifications/NSString+UserNotifications.h>

// Substitutes the objects of `arguments` for the object specifiers of `format`:
// %@ takes the next object, %n$@ the nth (counting from 1), %% is a percent
// sign. An object specifier that has no argument, and any other conversion,
// stays as written.
static NSString *UNSubstituteArguments(NSString *format, NSArray *arguments)
{
    NSMutableString *result = [NSMutableString stringWithCapacity:format.length];
    NSUInteger length = format.length;
    NSUInteger next = 0;
    NSUInteger i = 0;
    while (i < length)
    {
        unichar c = [format characterAtIndex:i++];
        if (c != '%' || i == length)
        {
            [result appendFormat:@"%C", c];
            continue;
        }

        unichar spec = [format characterAtIndex:i];
        if (spec == '%')
        {
            [result appendString:@"%"];
            i++;
            continue;
        }

        NSUInteger digitsEnd = i;
        NSUInteger position = 0;
        while (digitsEnd < length && [format characterAtIndex:digitsEnd] >= '0' && [format characterAtIndex:digitsEnd] <= '9')
            position = position * 10 + ([format characterAtIndex:digitsEnd++] - '0');

        NSUInteger specEnd = 0;
        NSUInteger index = 0;
        if (spec == '@')
        {
            specEnd = i + 1;
            index = next;
        }
        else if (position > 0 && digitsEnd + 1 < length && [format characterAtIndex:digitsEnd] == '$' && [format characterAtIndex:digitsEnd + 1] == '@')
        {
            specEnd = digitsEnd + 2;
            index = position - 1;
        }

        if (specEnd == 0 || index >= arguments.count)
        {
            [result appendString:@"%"];
            continue;
        }
        if (spec == '@')
            next++;
        [result appendString:[arguments[index] description]];
        i = specEnd;
    }
    return result;
}

@implementation NSString (UserNotifications)

+ (instancetype)localizedUserNotificationStringForKey:(NSString *)key arguments:(NSArray *)arguments
{
    NSString *format = [[NSBundle mainBundle] localizedStringForKey:key value:key table:nil];
    return UNSubstituteArguments(format, arguments ?: @[]);
}

@end
