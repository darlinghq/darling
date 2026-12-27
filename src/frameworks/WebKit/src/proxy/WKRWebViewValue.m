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
    uint32_t i, count = WKRValueReadCount(r);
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
    if (value == nil || depth > (int)WKR_VALUE_MAX_DEPTH) {
        WKRValueWriteUndefined(w);
    } else if (value == [NSNull null]) {
        WKRValueWriteNull(w);
    } else if ([value isKindOfClass:[NSString class]]) {
        NSData *data = [value dataUsingEncoding:NSUTF8StringEncoding];
        WKRValueWriteString(w, [data bytes], (uint32_t)[data length]);
    } else if ([value isKindOfClass:[NSNumber class]]) {
        // booleans are the two CFBoolean objects, not merely numbers equal to them
        if (CFGetTypeID((CFTypeRef)value) == CFBooleanGetTypeID()) {
            WKRValueWriteBool(w, [value boolValue]);
        } else {
            WKRValueWriteNumber(w, [value doubleValue]);
        }
    } else if ([value isKindOfClass:[NSDate class]]) {
        WKRValueWriteDate(w, [value timeIntervalSinceReferenceDate]);
    } else if ([value isKindOfClass:[NSArray class]] && depth + 1 < (int)WKR_VALUE_MAX_DEPTH) {
        NSUInteger i, count = [value count];
        WKRValueWriteArray(w, (uint32_t)count);
        for (i = 0; i < count; i++) {
            writeValue(w, [value objectAtIndex:i], depth + 1);
        }
    } else if ([value isKindOfClass:[NSDictionary class]] && depth + 1 < (int)WKR_VALUE_MAX_DEPTH) {
        NSArray *keys = [value allKeys];
        NSUInteger i, count = [keys count];
        WKRValueWriteDictionary(w, (uint32_t)count);
        for (i = 0; i < count; i++) {
            id key = [keys objectAtIndex:i];
            WKRWriteString(w, [key description]);
            writeValue(w, [value objectForKey:key], depth + 1);
        }
    } else {
        WKRValueWriteUndefined(w);
    }
}

void WKRWriteValue(WKRWriter *w, id value)
{
    writeValue(w, value, 0);
}

static NSString *stringOfValue(const WKRValue *v)
{
    NSString *string = [[NSString alloc] initWithBytes:v->string length:v->length encoding:NSUTF8StringEncoding];
    return string ? WKR_AUTORELEASE(string) : @"";
}

// The value has been checked by WKRValueSkip.
static id readValue(WKRReader *r, unsigned depth)
{
    WKRValue v;
    uint32_t i, length;
    if (!WKRValueRead(r, &v, depth)) {
        return nil;
    }
    switch (v.tag) {
    case WKR_VALUE_NULL:
        return [NSNull null];
    case WKR_VALUE_BOOL:
        return [NSNumber numberWithBool:(v.number != 0)];
    case WKR_VALUE_NUMBER:
        return [NSNumber numberWithDouble:v.number];
    case WKR_VALUE_STRING:
        return stringOfValue(&v);
    case WKR_VALUE_DATE:
        return [NSDate dateWithTimeIntervalSinceReferenceDate:v.number];
    case WKR_VALUE_ARRAY: {
        NSMutableArray *array = [NSMutableArray array];
        for (i = 0; i < v.count && !r->failed; i++) {
            id element = readValue(r, depth + 1);
            [array addObject:(element ? element : [NSNull null])];
        }
        return array;
    }
    case WKR_VALUE_DICTIONARY: {
        NSMutableDictionary *dictionary = [NSMutableDictionary dictionary];
        for (i = 0; i < v.count && !r->failed; i++) {
            NSString *key = WKRReadString(r);
            id element = readValue(r, depth + 1);
            if (key != nil && element != nil) {
                [dictionary setObject:element forKey:key];
            }
        }
        return dictionary;
    }
    case WKR_VALUE_OBJECT: {
        // an object of the sender: not passed by the WKWebView messages; its entries are skipped
        uint32_t count;
        for (i = 0; i < v.count && !r->failed; i++) {
            WKRReadBytes(r, &length, NULL);
            WKRReadU32(r);
        }
        count = WKRValueReadCount(r);
        for (i = 0; i < count && !r->failed; i++) {
            WKRReadBytes(r, &length, NULL);
        }
        return nil;
    }
    default:
        return nil;
    }
}

id WKRReadValue(WKRReader *r)
{
    WKRReader check = *r;
    if (!WKRValueSkip(&check)) {
        r->failed = 1;
        return nil;
    }
    return readValue(r, 0);
}
