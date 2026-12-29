/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Team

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

#import "SFCertificateText.h"

NSString *SFIndentation(NSUInteger level)
{
    return [@"" stringByPaddingToLength:4 * level withString:@" " startingAtIndex:0];
}

NSString *SFFormattedDate(NSDate *date)
{
    return [NSDateFormatter localizedStringFromDate:date dateStyle:NSDateFormatterLongStyle timeStyle:NSDateFormatterMediumStyle];
}

NSDate *SFDateInValues(NSDictionary *values, CFStringRef key)
{
    id value = [[values objectForKey:(id)key] objectForKey:(id)kSecPropertyKeyValue];
    if ([value isKindOfClass:[NSDate class]])
        return value;
    return [value isKindOfClass:[NSNumber class]] ? [NSDate dateWithTimeIntervalSinceReferenceDate:[value doubleValue]] : nil;
}

static NSString *HexString(NSData *data)
{
    NSMutableString *text = [NSMutableString string];
    const uint8_t *bytes = [data bytes];
    for (NSUInteger i = 0; i < [data length]; i++)
        [text appendFormat:i == 0 ? @"%02X" : @" %02X", bytes[i]];
    return text;
}

// Text for a value of SecCertificateCopyValues.
static void AppendProperty(NSMutableString *text, NSDictionary *property, NSUInteger level)
{
    NSString *label = [property objectForKey:(id)kSecPropertyKeyLocalizedLabel] ?: [property objectForKey:(id)kSecPropertyKeyLabel];
    id value = [property objectForKey:(id)kSecPropertyKeyValue];

    [text appendFormat:@"%@%@", SFIndentation(level), label ?: @""];
    if ([value isKindOfClass:[NSArray class]]) {
        [text appendString:@"\n"];
        for (id item in value) {
            if ([item isKindOfClass:[NSDictionary class]])
                AppendProperty(text, item, level + 1);
            else
                [text appendFormat:@"%@%@\n", SFIndentation(level + 1), item];
        }
        return;
    }
    if ([value isKindOfClass:[NSData class]])
        value = HexString(value);
    [text appendFormat:@": %@\n", value ?: @""];
}

NSString *SFDetailsOfCertificate(SecCertificateRef certificate)
{
    NSMutableString *text = [NSMutableString string];
    CFErrorRef error = NULL;
    NSMutableDictionary *values = [[(NSDictionary *)SecCertificateCopyValues(certificate, NULL, &error) autorelease] mutableCopy];

    if (values == nil) {
        NSString *reason = [[(NSError *)error autorelease] localizedDescription];
        return [NSString stringWithFormat:@"The contents of this certificate cannot be read. %@", reason ?: @""];
    }
    [values autorelease];

    NSDate *before = SFDateInValues(values, kSecOIDX509V1ValidityNotBefore), *after = SFDateInValues(values, kSecOIDX509V1ValidityNotAfter);
    NSString *validity = [NSString stringWithFormat:@"Valid from: %@\nValid until: %@\n", before ? SFFormattedDate(before) : @"", after ? SFFormattedDate(after) : @""];
    [values removeObjectsForKeys:@[(id)kSecOIDX509V1ValidityNotBefore, (id)kSecOIDX509V1ValidityNotAfter]];

    for (id key in @[(id)kSecOIDX509V1SubjectName, (id)kSecOIDX509V1IssuerName]) {
        if ([values objectForKey:key])
            AppendProperty(text, [values objectForKey:key], 0);
        [values removeObjectForKey:key];
    }
    [text appendString:validity];
    for (id key in [[values allKeys] sortedArrayUsingSelector:@selector(compare:)])
        AppendProperty(text, [values objectForKey:key], 0);
    return text;
}
