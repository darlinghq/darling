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
    BOOL unsortedCollections;   // NO (the default): sets and dictionaries are written sorted
};

static NSString *const UINibRootClassName = @"NSObject";

#pragma mark - Byte output

static void appendVarint(NSMutableData *data, NSUInteger value)
{
    if ((uint64_t) value > UINT32_MAX)
        [NSException raise: NSInvalidArchiveOperationException format: @"a length or count does not fit the archive"];
    // seven bits at a time, least significant first, the high bit marking the last byte
    while (value >= 0x80) {
        uint8_t byte = value & 0x7f;
        [data appendBytes: &byte length: 1];
        value >>= 7;
    }
    uint8_t last = (uint8_t) value | 0x80;
    [data appendBytes: &last length: 1];
}

static void appendLittleEndian(NSMutableData *data, uint64_t value, unsigned size)
{
    uint8_t bytes[8];
    for (unsigned i = 0; i < size; i++)
        bytes[i] = (uint8_t) (value >> (8 * i));
    [data appendBytes: bytes length: size];
}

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

- (instancetype) initForWritingWithMutableData: (NSMutableData *) output
{
    if (output == nil) {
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
    _s->output = [output retain];
    data = [output retain];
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
    [data release];
    free(_s);
    [super dealloc];
}

- (BOOL) allowsKeyedCoding
{
    return YES;
}

- (BOOL) isUnorderedCollectionSortingEnabled
{
    return !_s->unsortedCollections;
}

- (void) setUnorderedCollectionSortingEnabled: (BOOL) enabled
{
    _s->unsortedCollections = !enabled;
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

#pragma mark - Objects

// The class name an object is archived under: the class it names for keyed archivers (Foundation's
// immutable and mutable collections and strings answer with their public class, whatever their
// private class is).
static NSString *archiveClassName(id object)
{
    return NSStringFromClass([object classForKeyedArchiver]);
}

// The index of the object an address was given, or UINT32_MAX.
- (uint32_t) _indexOfEncodedObject: (id) object
{
    uintptr_t found = (uintptr_t) CFDictionaryGetValue(_s->indexOfObject, object);
    return found ? (uint32_t) (found - 1) : UINT32_MAX;
}

// Adds the next array element or dictionary entry.
- (void) _appendElement: (id) element
{
    [self _appendObject: element forKey: UINibEncoderEmptyKeyName conditional: NO];
}

// Opens an inlined collection in the object being encoded, unless one is open already.
- (void) _beginInlinedCollection
{
    [self _requireWritable];
    UINibEncoderObject *object = &_s->objects[_s->current];
    for (uint32_t i = 0; i < object->count; i++)
        if ([object->values[i].key isEqualToString: UINibInlinedValueKeyName])
            return;
    [self _appendBool: YES forKey: UINibInlinedValueKeyName];
}

// The classes UINibDecoder builds itself from the layout written here; any other class is decoded
// by its own -initWithCoder:, so it has to be written by its own -encodeWithCoder:.
static BOOL isBuiltinClassName(NSString *name)
{
    static const char *const names[] = { "NSString", "NSMutableString", "NSData", "NSMutableData", "NSNumber", "NSArray",
                                         "NSMutableArray", "NSSet", "NSMutableSet", "NSOrderedSet", "NSMutableOrderedSet",
                                         "NSDictionary", "NSMutableDictionary", NULL };
    const char *utf8 = [name UTF8String];
    for (int i = 0; names[i]; i++)
        if (strcmp(utf8, names[i]) == 0)
            return YES;
    return NO;
}

// QUIRK: with collection sorting enabled (the default), the members of a set and the keys of a
// dictionary are written in -compare: order when they are all strings or all numbers, and in
// enumeration order otherwise (a mix of strings and numbers, or other objects). Not documented
// (private class). Evidence: black-box observation of UINibEncoder on macOS 26.7.3 (tier 2):
// -isUnorderedCollectionSortingEnabled answers YES on a new encoder, strings come out as
// "10" "9" "Zebra" "apple" and numbers as -4 1 2.5 3 10, a set of strings and numbers and a
// dictionary with string and number keys keep their enumeration order, and after
// -setUnorderedCollectionSortingEnabled:NO every collection keeps its enumeration order.
// Test: "sorted" checks in tests/src/uinibencoder_round_trip.m.
- (NSArray *) _membersInArchiveOrder: (id) collection
{
    NSArray *members = [collection isKindOfClass: [NSDictionary class]] ? [collection allKeys] : [collection allObjects];
    if (_s->unsortedCollections || [members count] < 2)
        return members;
    Class kind = [[members objectAtIndex: 0] isKindOfClass: [NSString class]] ? [NSString class] : [NSNumber class];
    for (id member in members)
        if (![member isKindOfClass: kind])
            return members;
    return [members sortedArrayUsingSelector: @selector(compare:)];
}

- (void) _encodeNumber: (NSNumber *) number
{
    if (CFGetTypeID((CFTypeRef) number) == CFBooleanGetTypeID()) {
        [self _appendBool: [number boolValue] forKey: @"NS.boolval"];
        return;
    }
    char type = [number objCType][0];
    if (type == 'f') {
        [self _appendFloat: [number floatValue] forKey: @"NS.dblval"];
    } else if (type == 'd') {
        [self _appendDouble: [number doubleValue] forKey: @"NS.dblval"];
    } else {
        if ((type == 'Q' || type == 'L') && [number unsignedLongLongValue] > INT64_MAX)
            [NSException raise: NSInvalidArchiveOperationException
                        format: @"the number %@ does not fit a signed 64-bit integer", number];
        [self _appendInteger: [number longLongValue] forKey: @"NS.intval"];
    }
}

// Writes what an object is made of: for the classes UINibDecoder builds itself, the layout it reads;
// for anything else (and a class naming itself as one of those without being one, as a stand-in
// does), what the object encodes of itself.
- (void) _encodeContentsOf: (id) object className: (NSString *) className
{
    BOOL builtin = isBuiltinClassName(className);
    if (builtin && [object isKindOfClass: [NSString class]]) {
        NSData *bytes = [object dataUsingEncoding: NSUTF8StringEncoding];
        if (bytes == nil)
            [NSException raise: NSInvalidArchiveOperationException format: @"a string cannot be written as UTF-8"];
        [self _appendData: bytes forKey: @"NS.bytes"];
    } else if (builtin && [object isKindOfClass: [NSData class]]) {
        [self _appendData: object forKey: @"NS.bytes"];
    } else if (builtin && [object isKindOfClass: [NSNumber class]]) {
        [self _encodeNumber: object];
    } else if (builtin && ([object isKindOfClass: [NSArray class]] || [object isKindOfClass: [NSOrderedSet class]])) {
        [self _beginInlinedCollection];
        for (id element in object)
            [self _appendElement: element];
    } else if (builtin && [object isKindOfClass: [NSSet class]]) {
        [self _beginInlinedCollection];
        for (id element in [self _membersInArchiveOrder: object])
            [self _appendElement: element];
    } else if (builtin && [object isKindOfClass: [NSDictionary class]]) {
        [self serializeDictionary: object];
    } else {
        if (![object respondsToSelector: @selector(encodeWithCoder:)])
            [NSException raise: NSInvalidArchiveOperationException
                        format: @"%@ does not implement encodeWithCoder:", className];
        [object encodeWithCoder: self];
    }
}

// Gives the object an index (when it has none yet) and encodes its contents under it.
- (uint32_t) _indexForObject: (id) object replacement: (id) replacement
{
    uint32_t index = [self _indexOfEncodedObject: object];
    if (index == UINT32_MAX && replacement != object)
        index = [self _indexOfEncodedObject: replacement];
    if (index != UINT32_MAX)
        return index;
    if (_s->depth >= UINibArchiveMaximumDepth)
        [NSException raise: NSInvalidArchiveOperationException format: @"objects nested too deeply"];

    NSString *className = archiveClassName(replacement);
    index = [self _addObjectOfClassNamed: className];
    [_s->retained addObject: object];
    CFDictionarySetValue(_s->indexOfObject, object, (const void *) (uintptr_t) (index + 1));
    if (replacement != object) {
        [_s->retained addObject: replacement];
        CFDictionarySetValue(_s->indexOfObject, replacement, (const void *) (uintptr_t) (index + 1));
    }

    uint32_t saved = _s->current;
    _s->current = index;
    _s->depth++;
    BOOL finished = NO;
    @try {
        [self _encodeContentsOf: replacement className: className];
        finished = YES;
    } @finally {
        _s->depth--;
        _s->current = saved;
        if (!finished)
            _s->failed = YES;
    }
    return index;
}

- (void) _appendObject: (id) object forKey: (NSString *) key conditional: (BOOL) conditional
{
    [self _requireWritable];
    if (object == nil) {
        [self _appendValueForKey: key type: UINibValueNil];
        return;
    }
    if (conditional) {
        UINibEncoderValue *value = [self _appendValueForKey: key type: UINibValueNil];
        value->conditional = [object retain];
        return;
    }
    // An object met before is not asked for its replacement again.
    id replacement = [self _indexOfEncodedObject: object] != UINT32_MAX ? object : [object replacementObjectForCoder: self];
    if (replacement == nil) {
        [self _appendValueForKey: key type: UINibValueNil];
        return;
    }
    // Encoding the object adds values to other objects, never to this one: the value goes in after.
    uint32_t index = [self _indexForObject: object replacement: replacement];
    UINibEncoderValue *value = [self _appendValueForKey: key type: UINibValueObject];
    value->u.object = index;
}

#pragma mark - NSCoder

- (void) encodeObject: (id) object forKey: (NSString *) key
{
    [self _requireUserKey: key];
    [self _appendObject: object forKey: key conditional: NO];
}

// Archived as a reference when the object is also encoded unconditionally, anywhere in the
// archive; as nil when it is not (decided by -finishEncoding).
- (void) encodeConditionalObject: (id) object forKey: (NSString *) key
{
    [self _requireUserKey: key];
    [self _appendObject: object forKey: key conditional: YES];
}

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

// An object that encodes values without a key (NSMapTable and NSHashTable do) has them archived
// under the keys "$0", "$1" and so on, in the order they were encoded, which is what
// UINibDecoder reads them back by.
- (void) encodeValueOfObjCType: (const char *) type at: (const void *) address
{
    // Counted before anything is checked, as UINibDecoder counts.
    NSString *key = [NSString stringWithFormat: @"$%u", (unsigned) _s->objects[_s->current].sequence++];
    if (type == NULL || address == NULL)
        return;
    switch (*type) {
    case '@':
        [self _appendObject: *(const id *) address forKey: key conditional: NO];
        break;
    case 'B':
        [self _appendBool: *(const BOOL *) address forKey: key];
        break;
    case 'c':
        [self _appendInteger: *(const signed char *) address forKey: key];
        break;
    case 'C':
        [self _appendInteger: *(const unsigned char *) address forKey: key];
        break;
    case 's':
        [self _appendInteger: *(const short *) address forKey: key];
        break;
    case 'S':
        [self _appendInteger: *(const unsigned short *) address forKey: key];
        break;
    case 'i':
        [self _appendInteger: *(const int *) address forKey: key];
        break;
    case 'I':
        [self _appendInteger: *(const unsigned int *) address forKey: key];
        break;
    case 'l':
        [self _appendInteger: *(const long *) address forKey: key];
        break;
    case 'q':
        [self _appendInteger: *(const long long *) address forKey: key];
        break;
    case 'L':
    case 'Q': {
        unsigned long long value = *type == 'L' ? *(const unsigned long *) address : *(const unsigned long long *) address;
        if (value > INT64_MAX)
            [NSException raise: NSInvalidArchiveOperationException format: @"the value %llu does not fit a signed 64-bit integer", value];
        [self _appendInteger: (int64_t) value forKey: key];
        break;
    }
    case 'f':
        [self _appendFloat: *(const float *) address forKey: key];
        break;
    case 'd':
        [self _appendDouble: *(const double *) address forKey: key];
        break;
    default:
        [NSException raise: NSInvalidArchiveOperationException
                    format: @"UINibEncoder cannot encode a value of type %s without a key", type];
    }
}

- (void) encodeDataObject: (NSData *) data
{
    [NSException raise: NSInvalidArchiveOperationException
                format: @"UINibEncoder supports keyed coding only (encodeDataObject:)"];
}

#pragma mark - Collections

- (void) serializeDictionary: (NSDictionary *) dictionary
{
    if (![dictionary isKindOfClass: [NSDictionary class]])
        [NSException raise: NSInvalidArgumentException format: @"serializeDictionary: needs a dictionary"];
    [self _beginInlinedCollection];
    for (id key in [self _membersInArchiveOrder: dictionary]) {
        [self _appendElement: key];
        [self _appendElement: [dictionary objectForKey: key]];
    }
}

#pragma mark - Output

- (void) finishEncoding
{
    if (_s->finished)
        return;
    [self _requireWritable];
    if (_s->current != 0)
        [NSException raise: NSInvalidArchiveOperationException format: @"finishEncoding during encoding"];

    NSMutableData *objectTable = [NSMutableData data], *keyTable = [NSMutableData data];
    NSMutableData *valueTable = [NSMutableData data], *classTable = [NSMutableData data];
    NSMutableDictionary *keyIndexes = [NSMutableDictionary dictionary];
    NSMutableArray *keys = [NSMutableArray array];
    NSUInteger valueTotal = 0;

    for (uint32_t i = 0; i < _s->objectCount; i++) {
        UINibEncoderObject *object = &_s->objects[i];
        appendVarint(objectTable, object->classIndex);
        appendVarint(objectTable, valueTotal);
        appendVarint(objectTable, object->count);
        valueTotal += object->count;
        for (uint32_t j = 0; j < object->count; j++) {
            UINibEncoderValue *value = &object->values[j];
            if (value->conditional != nil) {
                uint32_t index = [self _indexOfEncodedObject: value->conditional];
                if (index != UINT32_MAX) {
                    value->type = UINibValueObject;
                    value->u.object = index;
                }
            }
            NSNumber *keyIndex = [keyIndexes objectForKey: value->key];
            if (keyIndex == nil) {
                keyIndex = [NSNumber numberWithUnsignedInteger: [keys count]];
                [keys addObject: value->key];
                [keyIndexes setObject: keyIndex forKey: value->key];
            }
            appendVarint(valueTable, [keyIndex unsignedIntegerValue]);
            [valueTable appendBytes: &value->type length: 1];
            switch (value->type) {
            case UINibValueInt8:
                appendLittleEndian(valueTable, (uint64_t) value->u.integer, 1);
                break;
            case UINibValueInt16:
                appendLittleEndian(valueTable, (uint64_t) value->u.integer, 2);
                break;
            case UINibValueInt32:
                appendLittleEndian(valueTable, (uint64_t) value->u.integer, 4);
                break;
            case UINibValueInt64:
                appendLittleEndian(valueTable, (uint64_t) value->u.integer, 8);
                break;
            case UINibValueFloat: {
                float f = (float) value->u.real;
                uint32_t bits;
                memcpy(&bits, &f, sizeof(bits));
                appendLittleEndian(valueTable, bits, 4);
                break;
            }
            case UINibValueDouble: {
                uint64_t bits;
                memcpy(&bits, &value->u.real, sizeof(bits));
                appendLittleEndian(valueTable, bits, 8);
                break;
            }
            case UINibValueData:
                appendVarint(valueTable, [value->data length]);
                [valueTable appendData: value->data];
                break;
            case UINibValueObject:
                appendLittleEndian(valueTable, value->u.object, 4);
                break;
            default:
                break;
            }
        }
    }
    for (NSString *key in keys) {
        NSData *bytes = [key dataUsingEncoding: NSUTF8StringEncoding];
        if (bytes == nil)
            [NSException raise: NSInvalidArchiveOperationException format: @"a key cannot be written as UTF-8"];
        appendVarint(keyTable, [bytes length]);
        [keyTable appendData: bytes];
    }
    for (NSString *name in _s->classNames) {
        NSData *bytes = [name dataUsingEncoding: NSUTF8StringEncoding];
        if (bytes == nil)
            [NSException raise: NSInvalidArchiveOperationException format: @"a class name cannot be written as UTF-8"];
        appendVarint(classTable, [bytes length] + 1);       // the length counts the terminating NUL
        appendVarint(classTable, 0);                        // no extra values
        [classTable appendData: bytes];
        uint8_t terminator = 0;
        [classTable appendBytes: &terminator length: 1];
    }

    NSUInteger objectsOffset = UINibArchiveHeaderSize, keysOffset = objectsOffset + [objectTable length];
    NSUInteger valuesOffset = keysOffset + [keyTable length], classesOffset = valuesOffset + [valueTable length];
    if (classesOffset + [classTable length] > UINT32_MAX)
        [NSException raise: NSInvalidArchiveOperationException format: @"the archive is too large"];

    NSMutableData *archive = [NSMutableData dataWithBytes: UIArchiveHeaderIdentifier length: strlen(UIArchiveHeaderIdentifier)];
    const uint32_t header[10] = { UINibArchiveFormatVersion, UINibArchiveCoderVersion, _s->objectCount, (uint32_t) objectsOffset,
                                  (uint32_t) [keys count], (uint32_t) keysOffset, (uint32_t) valueTotal, (uint32_t) valuesOffset,
                                  (uint32_t) [_s->classNames count], (uint32_t) classesOffset };
    for (int i = 0; i < 10; i++)
        appendLittleEndian(archive, header[i], 4);
    [archive appendData: objectTable];
    [archive appendData: keyTable];
    [archive appendData: valueTable];
    [archive appendData: classTable];
    [_s->output appendData: archive];
    _s->finished = YES;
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
