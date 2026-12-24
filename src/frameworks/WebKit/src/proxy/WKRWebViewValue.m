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

#import "WKRWebViewValue.h"

#if __has_feature(objc_arc)
#define WKR_AUTORELEASE(x) (x)
#else
#define WKR_AUTORELEASE(x) [(x) autorelease]
#endif

void WKRWriteString(WKRWriter *w, NSString *string)
{
    NSData *data = [string dataUsingEncoding:NSUTF8StringEncoding];
    if (data == nil) {
        WKRWriteNullBytes(w);
    } else {
        WKRWriteBytes(w, [data length] ? [data bytes] : "", (uint32_t)[data length]);
    }
}

NSString *WKRReadString(WKRReader *r)
{
    uint32_t length = 0;
    int isNull = 0;
    const uint8_t *bytes = WKRReadBytes(r, &length, &isNull);
    if (r->failed || isNull) {
        return nil;
    }
    return WKR_AUTORELEASE([[NSString alloc] initWithBytes:bytes length:length encoding:NSUTF8StringEncoding]);
}

void WKRWriteHeaderFields(WKRWriter *w, NSDictionary *fields)
{
    NSArray *names = [fields allKeys];
    NSUInteger i, count = [names count];
    WKRWriteU32(w, (uint32_t)count);
    for (i = 0; i < count; i++) {
        NSString *name = [names objectAtIndex:i];
        WKRWriteString(w, name);
        WKRWriteString(w, [fields objectForKey:name]);
    }
}

NSDictionary *WKRReadHeaderFields(WKRReader *r)
{
    NSMutableDictionary *fields = [NSMutableDictionary dictionary];
    uint32_t i, count = WKRReadCount(r);
    for (i = 0; i < count && !r->failed; i++) {
        NSString *name = WKRReadString(r);
        NSString *value = WKRReadString(r);
        if (name != nil && value != nil) {
            [fields setObject:value forKey:name];
        }
    }
    return fields;
}

static void writeValue(WKRWriter *w, id value, int depth)
{
    if (value == nil || depth > WKR_VALUE_MAX_DEPTH) {
        WKRWriteU32(w, WKR_VALUE_NONE);
    } else if (value == [NSNull null]) {
        WKRWriteU32(w, WKR_VALUE_NULL);
    } else if ([value isKindOfClass:[NSString class]]) {
        WKRWriteU32(w, WKR_VALUE_STRING);
        WKRWriteString(w, value);
    } else if ([value isKindOfClass:[NSNumber class]]) {
        // booleans are the two CFBoolean objects, not merely numbers equal to them
        if (CFGetTypeID((CFTypeRef)value) == CFBooleanGetTypeID()) {
            WKRWriteU32(w, WKR_VALUE_BOOL);
            WKRWriteU32(w, [value boolValue] ? 1 : 0);
        } else {
            WKRWriteU32(w, WKR_VALUE_NUMBER);
            WKRWriteF64(w, [value doubleValue]);
        }
    } else if ([value isKindOfClass:[NSDate class]]) {
        WKRWriteU32(w, WKR_VALUE_DATE);
        WKRWriteF64(w, [value timeIntervalSince1970]);
    } else if ([value isKindOfClass:[NSArray class]] && depth < WKR_VALUE_MAX_DEPTH) {
        NSUInteger i, count = [value count];
        WKRWriteU32(w, WKR_VALUE_ARRAY);
        WKRWriteU32(w, (uint32_t)count);
        for (i = 0; i < count; i++) {
            writeValue(w, [value objectAtIndex:i], depth + 1);
        }
    } else if ([value isKindOfClass:[NSDictionary class]] && depth < WKR_VALUE_MAX_DEPTH) {
        NSArray *keys = [value allKeys];
        NSUInteger i, count = [keys count];
        WKRWriteU32(w, WKR_VALUE_DICT);
        WKRWriteU32(w, (uint32_t)count);
        for (i = 0; i < count; i++) {
            id key = [keys objectAtIndex:i];
            WKRWriteString(w, [key description]);
            writeValue(w, [value objectForKey:key], depth + 1);
        }
    } else {
        WKRWriteU32(w, WKR_VALUE_NONE);
    }
}

void WKRWriteValue(WKRWriter *w, id value)
{
    writeValue(w, value, 0);
}

// The value has been checked by WKRSkipValue.
static id readValue(WKRReader *r)
{
    uint32_t i, count, tag = WKRReadU32(r);
    switch (tag) {
    case WKR_VALUE_NULL:
        return [NSNull null];
    case WKR_VALUE_BOOL:
        return [NSNumber numberWithBool:(WKRReadU32(r) != 0)];
    case WKR_VALUE_NUMBER:
        return [NSNumber numberWithDouble:WKRReadF64(r)];
    case WKR_VALUE_STRING: {
        NSString *string = WKRReadString(r);
        return string ? string : @"";
    }
    case WKR_VALUE_DATE:
        return [NSDate dateWithTimeIntervalSince1970:WKRReadF64(r)];
    case WKR_VALUE_ARRAY: {
        NSMutableArray *array = [NSMutableArray array];
        count = WKRReadCount(r);
        for (i = 0; i < count; i++) {
            id element = readValue(r);
            [array addObject:(element ? element : [NSNull null])];
        }
        return array;
    }
    case WKR_VALUE_DICT: {
        NSMutableDictionary *dictionary = [NSMutableDictionary dictionary];
        count = WKRReadCount(r);
        for (i = 0; i < count; i++) {
            NSString *key = WKRReadString(r);
            id element = readValue(r);
            if (key != nil && element != nil) {
                [dictionary setObject:element forKey:key];
            }
        }
        return dictionary;
    }
    default:
        return nil;
    }
}

id WKRReadValue(WKRReader *r)
{
    WKRReader check = *r;
    if (!WKRSkipValue(&check)) {
        r->failed = 1;
        return nil;
    }
    return readValue(r);
}
