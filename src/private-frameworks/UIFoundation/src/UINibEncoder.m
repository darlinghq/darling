/*
 This file is part of Darling.

 Copyright (C) 2025 Darling Developers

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

#import <UIFoundation/UINibEncoder.h>
#import <UIFoundation/UIFoundation.h>
#import <darling-stub-forwarding.h>
#import "UINibArchiveFormat.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

// Writes the NIBArchive layout described in UINibDecoder.m. Objects are numbered in the order they
// are first encoded (a parent before the objects it refers to), object 0 being the root that holds
// the top-level keys. Strings, data and numbers are objects of their own class with one value
// ("NS.bytes", "NS.intval"), collections hold their elements as repeated "UINibEncoderEmptyKey"
// values after an "NSInlinedValue" marker. Each of those was read off the nibs ibtool writes
// (macOS 26.7.3), except the keys of non-integer numbers ("NS.dblval", "NS.boolval") and of data
// ("NS.bytes"), which were not seen there; the decoder reads the single value whatever its key.
//
// Sources: the layout of UINibDecoder.m; the documentation of the format in the nibsqueeze
// project (MIT license, derived there from the output of ibtool); the structure of compiled nibs
// as data. No code was taken from any of them.

typedef struct {
    NSString *key;          // owned
    uint8_t type;
    union {
        int64_t integer;
        double real;
        uint32_t object;
    } u;
    NSData *data;           // owned; the payload of UINibValueData
    id conditional;         // owned; a conditional reference, resolved by -finishEncoding
} UINibEncoderValue;

typedef struct {
    uint32_t classIndex;
    UINibEncoderValue *values;
    uint32_t count, capacity;
    uint32_t sequence;      // the next "$N" key of a value encoded without a key
} UINibEncoderObject;

struct UINibEncoderState {
    NSMutableData *output;
    UINibEncoderObject *objects;
    uint32_t objectCount, objectCapacity;
    uint32_t current;       // the object being encoded
    unsigned depth;
    // Every object that has been given an index stays alive, so that its address identifies it.
    NSMutableArray *retained;
    CFMutableDictionaryRef indexOfObject;   // object address -> index + 1
    NSMutableArray *classNames;
    NSMutableDictionary *classIndexes;
    BOOL finished, failed;
};

static NSString *const UINibRootClassName = @"NSObject";

#pragma mark - Byte output

// Non-negative integers take the narrowest width, negative ones are 64 bits, as in compiled nibs.
static uint8_t integerType(int64_t value)
{
    if (value < 0)
        return UINibValueInt64;
    if (value >= INT8_MIN && value <= INT8_MAX)
        return UINibValueInt8;
    if (value >= INT16_MIN && value <= INT16_MAX)
        return UINibValueInt16;
    if (value >= INT32_MIN && value <= INT32_MAX)
        return UINibValueInt32;
    return UINibValueInt64;
}

@implementation UINibEncoder

- (instancetype) initForWritingWithMutableData: (NSMutableData *) data
{
    if (data == nil) {
        [self release];
        [NSException raise: NSInvalidArgumentException format: @"UINibEncoder needs a data object to write to"];
    }
    self = [super init];
    if (self == nil)
        return nil;
    _s = calloc(1, sizeof(struct UINibEncoderState));
    if (_s == NULL) {
        [self release];
        return nil;
    }
    _s->output = [data retain];
    _s->retained = [NSMutableArray new];
    _s->indexOfObject = CFDictionaryCreateMutable(NULL, 0, NULL, NULL);
    _s->classNames = [NSMutableArray new];
    _s->classIndexes = [NSMutableDictionary new];
    [self _addObjectOfClassNamed: UINibRootClassName];
    return self;
}

- (void) dealloc
{
    if (_s == NULL) {
        [super dealloc];
        return;
    }
    for (uint32_t i = 0; i < _s->objectCount; i++) {
        UINibEncoderObject *object = &_s->objects[i];
        for (uint32_t j = 0; j < object->count; j++) {
            [object->values[j].key release];
            [object->values[j].data release];
            [object->values[j].conditional release];
        }
        free(object->values);
    }
    free(_s->objects);
    if (_s->indexOfObject != NULL)
        CFRelease(_s->indexOfObject);
    [_s->retained release];
    [_s->classNames release];
    [_s->classIndexes release];
    [_s->output release];
    free(_s);
    [super dealloc];
}

- (BOOL) allowsKeyedCoding
{
    return YES;
}

#pragma mark - Tables

// Adds an object of the class and returns its index; objects are numbered in the order added.
- (uint32_t) _addObjectOfClassNamed: (NSString *) className
{
    NSNumber *classIndex = [_s->classIndexes objectForKey: className];
    if (classIndex == nil) {
        classIndex = [NSNumber numberWithUnsignedInteger: [_s->classNames count]];
        [_s->classNames addObject: className];
        [_s->classIndexes setObject: classIndex forKey: className];
    }
    if (_s->objectCount == UINT32_MAX)
        [NSException raise: NSInvalidArchiveOperationException format: @"too many objects"];
    if (_s->objectCount == _s->objectCapacity) {
        if (_s->objectCapacity > UINT32_MAX / 2 / sizeof(UINibEncoderObject))
            [NSException raise: NSInvalidArchiveOperationException format: @"too many objects"];
        uint32_t capacity = _s->objectCapacity ? _s->objectCapacity * 2 : 64;
        UINibEncoderObject *grown = realloc(_s->objects, capacity * sizeof(UINibEncoderObject));
        if (grown == NULL)
            [NSException raise: NSMallocException format: @"cannot grow the object table"];
        _s->objects = grown;
        _s->objectCapacity = capacity;
    }
    UINibEncoderObject *object = &_s->objects[_s->objectCount];
    memset(object, 0, sizeof(*object));
    object->classIndex = (uint32_t) [classIndex unsignedIntegerValue];
    return _s->objectCount++;
}

- (void) _requireWritable
{
    if (_s->finished)
        [NSException raise: NSInvalidArchiveOperationException format: @"encoding has finished"];
    if (_s->failed)
        [NSException raise: NSInvalidArchiveOperationException format: @"an object failed to encode"];
}

- (void) _requireUserKey: (NSString *) key
{
    if (key == nil || [key isEqualToString: UINibEncoderEmptyKeyName])
        [NSException raise: NSInvalidArchiveOperationException format: @"invalid key %@", key];
}

// Appends a value to the object being encoded; the caller fills in the payload. The pointer is
// good until the next object is added, so nothing that encodes may run before the fill-in.
- (UINibEncoderValue *) _appendValueForKey: (NSString *) key type: (uint8_t) type
{
    [self _requireWritable];
    UINibEncoderObject *object = &_s->objects[_s->current];
    // A key encoded twice keeps its last value, which is what the decoder reads (a class and its
    // superclass can both encode the same key).
    if (![key isEqualToString: UINibEncoderEmptyKeyName]) {
        for (uint32_t i = 0; i < object->count; i++) {
            UINibEncoderValue *existing = &object->values[i];
            if (![existing->key isEqualToString: key])
                continue;
            [existing->data release];
            [existing->conditional release];
            memset(&existing->u, 0, sizeof(existing->u));
            existing->data = nil;
            existing->conditional = nil;
            existing->type = type;
            return existing;
        }
    }
    if (object->count == object->capacity) {
        if (object->capacity > UINT32_MAX / 2 / sizeof(UINibEncoderValue))
            [NSException raise: NSInvalidArchiveOperationException format: @"too many values"];
        uint32_t capacity = object->capacity ? object->capacity * 2 : 8;
        UINibEncoderValue *grown = realloc(object->values, capacity * sizeof(UINibEncoderValue));
        if (grown == NULL)
            [NSException raise: NSMallocException format: @"cannot grow the value table"];
        object->values = grown;
        object->capacity = capacity;
    }
    UINibEncoderValue *value = &object->values[object->count++];
    memset(value, 0, sizeof(*value));
    value->key = [key copy];
    value->type = type;
    return value;
}

- (void) _appendInteger: (int64_t) integer forKey: (NSString *) key
{
    UINibEncoderValue *value = [self _appendValueForKey: key type: integerType(integer)];
    value->u.integer = integer;
}

- (void) _appendDouble: (double) real forKey: (NSString *) key
{
    UINibEncoderValue *value = [self _appendValueForKey: key type: UINibValueDouble];
    value->u.real = real;
}

- (void) _appendFloat: (float) real forKey: (NSString *) key
{
    UINibEncoderValue *value = [self _appendValueForKey: key type: UINibValueFloat];
    value->u.real = real;
}

- (void) _appendBool: (BOOL) flag forKey: (NSString *) key
{
    [self _appendValueForKey: key type: flag ? UINibValueTrue : UINibValueFalse];
}

- (void) _appendData: (NSData *) data forKey: (NSString *) key
{
    UINibEncoderValue *value = [self _appendValueForKey: key type: UINibValueData];
    value->data = [data copy];
}

#pragma mark - NSCoder

- (void) encodeBool: (BOOL) value forKey: (NSString *) key
{
    [self _requireUserKey: key];
    [self _appendBool: value forKey: key];
}

- (void) encodeInt: (int) value forKey: (NSString *) key
{
    [self _requireUserKey: key];
    [self _appendInteger: value forKey: key];
}

- (void) encodeInt32: (int32_t) value forKey: (NSString *) key
{
    [self _requireUserKey: key];
    [self _appendInteger: value forKey: key];
}

- (void) encodeInt64: (int64_t) value forKey: (NSString *) key
{
    [self _requireUserKey: key];
    [self _appendInteger: value forKey: key];
}

- (void) encodeInteger: (NSInteger) value forKey: (NSString *) key
{
    [self _requireUserKey: key];
    [self _appendInteger: value forKey: key];
}

- (void) encodeFloat: (float) value forKey: (NSString *) key
{
    [self _requireUserKey: key];
    [self _appendFloat: value forKey: key];
}

- (void) encodeDouble: (double) value forKey: (NSString *) key
{
    [self _requireUserKey: key];
    [self _appendDouble: value forKey: key];
}

- (void) encodeBytes: (const uint8_t *) bytes length: (NSUInteger) length forKey: (NSString *) key
{
    [self _requireUserKey: key];
    if (bytes == NULL && length != 0)
        [NSException raise: NSInvalidArgumentException format: @"no bytes to encode"];
    [self _appendData: [NSData dataWithBytes: bytes length: length] forKey: key];
}

- (BOOL) containsValueForKey: (NSString *) key
{
    UINibEncoderObject *object = &_s->objects[_s->current];
    for (uint32_t i = 0; i < object->count; i++)
        if ([object->values[i].key isEqualToString: key])
            return YES;
    return NO;
}

#pragma mark - Unobserved selectors

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    // Dropping an encode message would lose data from the archive.
    if (strncmp(sel_getName([anInvocation selector]), "encode", 6) == 0)
        [NSException raise: NSInvalidArchiveOperationException format: @"UINibEncoder does not implement %s",
                                                                  sel_getName([anInvocation selector])];
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
