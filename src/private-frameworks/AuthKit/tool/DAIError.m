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

#import "DAIError.h"

NSString *const DAIErrorDomain = @"org.darlinghq.darling-appleid";
NSString *const DAIServiceCodeKey = @"DAIServiceCode";

NSError *DAIMakeError(NSInteger code, NSString *format, ...)
{
    va_list arguments;

    va_start(arguments, format);
    NSString *description = [[[NSString alloc] initWithFormat:format arguments:arguments] autorelease];
    va_end(arguments);
    return [NSError errorWithDomain:DAIErrorDomain code:code
                           userInfo:[NSDictionary dictionaryWithObject:description forKey:NSLocalizedDescriptionKey]];
}

id DAIFail(NSError **error, NSError *value)
{
    if (error) {
        *error = value;
    }
    return nil;
}

NSString *DAIPrintableText(id text)
{
    static const NSUInteger kMaximumLength = 300;

    if (![text isKindOfClass:[NSString class]]) {
        return @"";
    }
    if ([text length] > kMaximumLength) {
        text = [text substringWithRange:[text rangeOfComposedCharacterSequencesForRange:NSMakeRange(0, kMaximumLength)]];
    }

    // Control characters could move the cursor or change the terminal's state; format characters can reorder the text.
    NSMutableCharacterSet *unwanted = [[[NSCharacterSet controlCharacterSet] mutableCopy] autorelease];

    [unwanted formUnionWithCharacterSet:[NSCharacterSet newlineCharacterSet]];
    [unwanted formUnionWithCharacterSet:[NSCharacterSet illegalCharacterSet]];
    return [[text componentsSeparatedByCharactersInSet:unwanted] componentsJoinedByString:@" "];
}
