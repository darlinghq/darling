// Copyright (C) 2026 Lubos Dolezel
//
// UINibEncoder writes the NIBArchive layout UINibDecoder reads: what is encoded here is decoded
// again and compared, and the archive itself is read back with a small reader that follows the
// documented layout (see UINibDecoder.m) to check what the decoder cannot show: the object
// count, the order of the members of a collection, the width of an integer. The expected layout
// follows the compiled nibs ibtool writes (macOS 26.7.3). The encoder and decoder are
// UIFoundation's, which macOS does not have, so this test is for Darling only.
//
// Also pins the two selectors a nib tool sends to the encoder, as far as their
// meaning is evident: -isUnorderedCollectionSortingEnabled (a flag, YES on a new encoder as on macOS 26.7.3) and -serializeDictionary:
// (the writer of an inlined dictionary, which NSDictionary encoding goes through).
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <limits.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); failures++; } } while (0)

@interface NSObject (EncoderAPI)
- (instancetype)initForWritingWithMutableData:(NSMutableData *)data;
- (void)finishEncoding;
- (BOOL)isUnorderedCollectionSortingEnabled;
- (void)setUnorderedCollectionSortingEnabled:(BOOL)enabled;
- (void)serializeDictionary:(NSDictionary *)dictionary;
- (instancetype)initForReadingWithData:(NSData *)data;
- (void)setClass:(Class)cls forClassName:(NSString *)name;
@end

// ---- A small reader of the archive layout ----
enum { tInt8, tInt16, tInt32, tInt64, tFalse, tTrue, tFloat, tDouble, tData, tNil, tObject };

@interface RawValue : NSObject { @public NSString *key; int type; int64_t integer; double real; NSData *data; uint32_t object; } @end
@implementation RawValue @end
@interface RawObject : NSObject { @public NSString *className; NSMutableArray *values; } @end
@implementation RawObject @end

static BOOL readVarint(NSData *d, size_t *o, uint32_t *v)
{
    const uint8_t *b = [d bytes];
    uint64_t r = 0;
    for (unsigned shift = 0; shift < 35; shift += 7) {
        if (*o >= [d length]) return NO;
        uint8_t byte = b[(*o)++];
        r |= (uint64_t)(byte & 0x7f) << shift;
        if (byte & 0x80) { *v = (uint32_t)r; return YES; }
    }
    return NO;
}
static uint64_t readLE(NSData *d, size_t *o, unsigned n)
{
    const uint8_t *b = [d bytes];
    uint64_t r = 0;
    for (unsigned i = 0; i < n; i++) r |= (uint64_t)b[*o + i] << (8 * i);
    *o += n;
    return r;
}
// Returns the objects in index order, or nil if the layout does not hold.
static NSArray *rawObjects(NSData *d, uint32_t header[10])
{
    if ([d length] < 50 || memcmp([d bytes], "NIBArchive", 10) != 0) return nil;
    size_t o = 10;
    for (int i = 0; i < 10; i++) header[i] = (uint32_t)readLE(d, &o, 4);
    NSMutableArray *keys = [NSMutableArray array], *classes = [NSMutableArray array], *values = [NSMutableArray array];
    o = header[5];
    for (uint32_t i = 0; i < header[4]; i++) {
        uint32_t n; if (!readVarint(d, &o, &n)) return nil;
        [keys addObject:[[NSString alloc] initWithBytes:(const char *)[d bytes] + o length:n encoding:NSUTF8StringEncoding]]; o += n;
    }
    o = header[9];
    for (uint32_t i = 0; i < header[8]; i++) {
        uint32_t n, extra; if (!readVarint(d, &o, &n) || !readVarint(d, &o, &extra)) return nil;
        o += 4 * extra;
        [classes addObject:[[NSString alloc] initWithBytes:(const char *)[d bytes] + o length:n - 1 encoding:NSUTF8StringEncoding]]; o += n;
    }
    o = header[7];
    for (uint32_t i = 0; i < header[6]; i++) {
        RawValue *v = [RawValue new]; uint32_t k;
        if (!readVarint(d, &o, &k)) return nil;
        v->key = keys[k]; v->type = ((const uint8_t *)[d bytes])[o++];
        switch (v->type) {
        case tInt8: v->integer = (int8_t)readLE(d, &o, 1); break;
        case tInt16: v->integer = (int16_t)readLE(d, &o, 2); break;
        case tInt32: v->integer = (int32_t)readLE(d, &o, 4); break;
        case tInt64: v->integer = (int64_t)readLE(d, &o, 8); break;
        case tFloat: { uint32_t b = (uint32_t)readLE(d, &o, 4); float f; memcpy(&f, &b, 4); v->real = f; break; }
        case tDouble: { uint64_t b = readLE(d, &o, 8); memcpy(&v->real, &b, 8); break; }
        case tData: { uint32_t n; if (!readVarint(d, &o, &n)) return nil; v->data = [d subdataWithRange:NSMakeRange(o, n)]; o += n; break; }
        case tObject: v->object = (uint32_t)readLE(d, &o, 4); break;
        case tFalse: case tTrue: case tNil: break;
        default: return nil;
        }
        [values addObject:v];
    }
    NSMutableArray *objects = [NSMutableArray array];
    o = header[3];
    for (uint32_t i = 0; i < header[2]; i++) {
        uint32_t c, first, n;
        if (!readVarint(d, &o, &c) || !readVarint(d, &o, &first) || !readVarint(d, &o, &n)) return nil;
        RawObject *obj = [RawObject new]; obj->className = classes[c];
        obj->values = [NSMutableArray arrayWithArray:[values subarrayWithRange:NSMakeRange(first, n)]];
        [objects addObject:obj];
    }
    return objects;
}
static NSString *rawString(NSArray *objects, uint32_t index)
{
    RawObject *o = objects[index];
    if (![o->className isEqualToString:@"NSString"]) return nil;
    return [[NSString alloc] initWithData:((RawValue *)o->values[0])->data encoding:NSUTF8StringEncoding];
}
// The strings an inlined collection holds, in archive order.
static NSArray *rawMemberStrings(NSArray *objects, RawObject *collection)
{
    NSMutableArray *r = [NSMutableArray array];
    for (RawValue *v in collection->values)
        if ([v->key isEqualToString:@"UINibEncoderEmptyKey"] && v->type == tObject) [r addObject:rawString(objects, v->object) ?: @"?"];
    return r;
}
static RawObject *firstObjectOfClass(NSArray *objects, NSString *name)
{
    for (RawObject *o in objects) if ([o->className isEqualToString:name]) return o;
    return nil;
}
static NSUInteger countObjectsOfClass(NSArray *objects, NSString *name)
{
    NSUInteger n = 0;
    for (RawObject *o in objects) if ([o->className isEqualToString:name]) n++;
    return n;
}

// ---- Objects archived ----
@interface Node : NSObject <NSCoding> {
@public
    NSString *name; int count; id other; Node *child; Node *parent;
}
@end
@implementation Node
- (void)encodeWithCoder:(NSCoder *)c {
    [c encodeObject:name forKey:@"name"];
    [c encodeInt:count forKey:@"count"];
    if (other) [c encodeObject:other forKey:@"other"];
    if (child) [c encodeObject:child forKey:@"child"];
    if (parent) [c encodeConditionalObject:parent forKey:@"parent"];
}
- (id)initWithCoder:(NSCoder *)c {
    self = [super init];
    name = [[c decodeObjectForKey:@"name"] copy];
    count = [c decodeIntForKey:@"count"];
    other = [[c decodeObjectForKey:@"other"] retain];
    child = [[c decodeObjectForKey:@"child"] retain];
    parent = [c decodeObjectForKey:@"parent"];
    return self;
}
@end

// An object that archives as an NSDictionary through the encoder's -serializeDictionary:.
@interface DictionaryStandIn : NSObject <NSCoding> { @public NSDictionary *entries; } @end
@implementation DictionaryStandIn
- (Class)classForCoder { return [NSDictionary class]; }
- (void)encodeWithCoder:(NSCoder *)c { [(id)c serializeDictionary:entries]; }
- (id)initWithCoder:(NSCoder *)c { return [super init]; }
@end

// An object that encodes values without a key.
@interface Sequential : NSObject <NSCoding> @end
@implementation Sequential
- (void)encodeWithCoder:(NSCoder *)c {
    int i = 517; double d = 2.5; id o = @"payload"; BOOL b = YES;
    [c encodeValueOfObjCType:@encode(int) at:&i];
    [c encodeValueOfObjCType:@encode(double) at:&d];
    [c encodeValueOfObjCType:@encode(id) at:&o];
    [c encodeValueOfObjCType:@encode(BOOL) at:&b];
}
- (id)initWithCoder:(NSCoder *)c {
    self = [super init];
    int i = 0; double d = 0; id o = nil; BOOL b = NO;
    [c decodeValueOfObjCType:@encode(int) at:&i];
    [c decodeValueOfObjCType:@encode(double) at:&d];
    [c decodeValueOfObjCType:@encode(id) at:&o];
    [c decodeValueOfObjCType:@encode(BOOL) at:&b];
    CHECK(i == 517 && d == 2.5 && [o isEqual:@"payload"] && b, "values without a key come back in order (%d %g)", i, d);
    return self;
}
@end

// An object that archives a fresh Node in its place, asked once however often it is met (a negative
// number: a Node all such objects share).
static int replacementRequests;
static Node *sharedReplacement;
@interface Replaced : NSObject { int number; } - (instancetype)initWithNumber:(int)n; @end
@implementation Replaced
- (instancetype)initWithNumber:(int)n { self = [super init]; number = n; return self; }
- (id)replacementObjectForCoder:(NSCoder *)c {
    replacementRequests++;
    if (number < 0) return sharedReplacement;
    Node *node = [Node new]; node->name = @"replaced"; node->count = number;
    return [node autorelease];
}
- (void)encodeWithCoder:(NSCoder *)c { }
@end

@interface NotCoding : NSObject @end
@implementation NotCoding @end

static Class encoderClass, decoderClass;

static id newEncoder(NSMutableData *data)
{
    return [[encoderClass alloc] initForWritingWithMutableData:data];
}
static id decoderFor(NSData *archive)
{
    return [[decoderClass alloc] initForReadingWithData:archive];
}
// Encodes with block and returns the finished archive.
static NSData *archive(void (^block)(id e))
{
    NSMutableData *data = [NSMutableData data];
    id e = newEncoder(data);
    block(e);
    [e finishEncoding];
    return data;
}
static BOOL raises(void (^block)(void))
{
    @try { block(); } @catch (NSException *e) { return [[e name] isEqualToString:NSInvalidArchiveOperationException] || [[e name] isEqualToString:NSInvalidArgumentException]; }
    return NO;
}

static int serializeCalls;
static IMP originalSerialize;
static void countingSerialize(id self, SEL _cmd, NSDictionary *d)
{
    serializeCalls++;
    ((void (*)(id, SEL, NSDictionary *))originalSerialize)(self, _cmd, d);
}

int main(void)
{
    @autoreleasepool {
        void *handle = dlopen("/System/Library/PrivateFrameworks/UIFoundation.framework/UIFoundation", RTLD_NOW);
        CHECK(handle != NULL, "UIFoundation loads");
        encoderClass = NSClassFromString(@"UINibEncoder");
        decoderClass = NSClassFromString(@"UINibDecoder");
        CHECK(encoderClass != Nil && decoderClass != Nil, "UIFoundation provides both classes");
        if (!encoderClass || !decoderClass) { printf("FAIL\n"); return 1; }

        // ---- scalars ----
        NSData *blob = [NSData dataWithBytes:"\x01\x02\x00\xff" length:4];
        // NSInteger is 32 bits on i386: a negative value that fits it, still written as 64 bits.
        const NSInteger negativeInteger = (NSInteger) (sizeof(NSInteger) == 8 ? -5000000000LL : -2000000000LL);
        NSData *scalars = archive(^(id e) {
            CHECK([e allowsKeyedCoding], "an encoder is keyed");
            [e encodeBool:YES forKey:@"yes"];
            [e encodeBool:NO forKey:@"no"];
            [e encodeInt:7 forKey:@"small"];
            [e encodeInt:-300 forKey:@"negative"];
            [e encodeInt32:70000 forKey:@"int32"];
            [e encodeInt64:5000000000LL forKey:@"big"];
            [e encodeInteger:negativeInteger forKey:@"integer"];
            [e encodeFloat:1.5f forKey:@"float"];
            [e encodeDouble:3.141592653589793 forKey:@"double"];
            [e encodeBytes:(const uint8_t *)[blob bytes] length:[blob length] forKey:@"bytes"];
            [e encodeBytes:NULL length:0 forKey:@"nobytes"];
            [e encodeObject:nil forKey:@"nil"];
            CHECK([e containsValueForKey:@"yes"] && ![e containsValueForKey:@"absent"], "the encoder knows the keys it has");
        });
        id d = decoderFor(scalars);
        CHECK(d != nil, "the archive is read back");
        CHECK([d decodeBoolForKey:@"yes"] && ![d decodeBoolForKey:@"no"], "booleans");
        CHECK([d decodeIntForKey:@"small"] == 7 && [d decodeIntForKey:@"negative"] == -300, "small integers");
        CHECK([d decodeInt32ForKey:@"int32"] == 70000, "int32");
        CHECK([d decodeInt64ForKey:@"big"] == 5000000000LL && [d decodeInt64ForKey:@"integer"] == negativeInteger, "64-bit integers");
        CHECK([d decodeFloatForKey:@"float"] == 1.5f && [d decodeDoubleForKey:@"double"] == 3.141592653589793, "floating point");
        NSUInteger length = 0;
        const uint8_t *bytes = [d decodeBytesForKey:@"bytes" returnedLength:&length];
        CHECK(length == 4 && bytes && memcmp(bytes, [blob bytes], 4) == 0, "bytes");
        [d decodeBytesForKey:@"nobytes" returnedLength:&length];
        CHECK(length == 0 && [d containsValueForKey:@"nobytes"], "empty bytes are present");
        CHECK([d containsValueForKey:@"nil"] && [d decodeObjectForKey:@"nil"] == nil, "nil is a present value");
        CHECK(![d containsValueForKey:@"absent"] && [d decodeObjectForKey:@"absent"] == nil, "an absent key is absent");
        uint32_t header[10];
        NSArray *objects = rawObjects(scalars, header);
        CHECK(objects != nil && [objects count] == 1, "scalars are values of the root only");
        RawObject *root = objects[0];
        CHECK([root->className isEqualToString:@"NSObject"], "the root is an NSObject, as in compiled nibs (%s)", [root->className UTF8String]);
        CHECK(header[0] == 1 && header[1] == 10, "format version 1, coder version 10 (%u %u)", header[0], header[1]);
        NSDictionary *widths = @{ @"yes": @(tTrue), @"no": @(tFalse), @"small": @(tInt8), @"negative": @(tInt64), @"int32": @(tInt32),
                                  @"big": @(tInt64), @"integer": @(tInt64), @"float": @(tFloat), @"double": @(tDouble), @"bytes": @(tData),
                                  @"nobytes": @(tData), @"nil": @(tNil) };
        CHECK([root->values count] == [widths count], "the root holds %lu values", (unsigned long)[root->values count]);
        for (RawValue *v in root->values)
            CHECK(v->type == [widths[v->key] intValue], "%s has value type %d, expected %d", [v->key UTF8String], v->type, [widths[v->key] intValue]);

        // ---- strings, data, numbers ----
        NSString *unicode = @"héllo 世界 \U0001F600";
        NSMutableString *mutableString = [NSMutableString stringWithString:@"mutable"];
        NSMutableData *mutableData = [NSMutableData dataWithBytes:"abc" length:3];
        NSData *objectsArchive = archive(^(id e) {
            [e encodeObject:unicode forKey:@"unicode"];
            [e encodeObject:@"" forKey:@"empty"];
            [e encodeObject:mutableString forKey:@"mutableString"];
            [e encodeObject:blob forKey:@"data"];
            [e encodeObject:mutableData forKey:@"mutableData"];
            [e encodeObject:@42 forKey:@"int"];
            [e encodeObject:@(-9000000000LL) forKey:@"long"];
            [e encodeObject:@YES forKey:@"bool"];
            [e encodeObject:@2.25 forKey:@"double"];
            [e encodeObject:@1.25f forKey:@"float"];
        });
        d = decoderFor(objectsArchive);
        CHECK([[d decodeObjectForKey:@"unicode"] isEqualToString:unicode], "a string with non-ASCII text");
        CHECK([[d decodeObjectForKey:@"empty"] isEqualToString:@""], "the empty string");
        id decodedMutable = [d decodeObjectForKey:@"mutableString"];
        CHECK([decodedMutable isEqualToString:@"mutable"] && [decodedMutable isKindOfClass:[NSMutableString class]], "a mutable string stays mutable");
        CHECK([[d decodeObjectForKey:@"data"] isEqualToData:blob], "data");
        id decodedData = [d decodeObjectForKey:@"mutableData"];
        CHECK([decodedData isEqualToData:mutableData] && [decodedData isKindOfClass:[NSMutableData class]], "mutable data stays mutable");
        CHECK([[d decodeObjectForKey:@"int"] longLongValue] == 42 && [[d decodeObjectForKey:@"long"] longLongValue] == -9000000000LL, "integer numbers");
        CHECK([[d decodeObjectForKey:@"bool"] boolValue] == YES, "a boolean number");
        objects = rawObjects(objectsArchive, header);
        {
            BOOL sawBool = NO;
            for (RawObject *o in objects)
                if ([o->className isEqualToString:@"NSNumber"] && ((RawValue *)o->values[0])->type == tTrue) sawBool = YES;
            CHECK(sawBool, "a boolean number is archived by this encoder as a boolean value (key and type not seen in compiled nibs)");
        }
        CHECK([[d decodeObjectForKey:@"double"] doubleValue] == 2.25 && [[d decodeObjectForKey:@"float"] floatValue] == 1.25f, "floating point numbers");
        objects = rawObjects(objectsArchive, header);
        CHECK(objects != nil && header[2] == 11, "root plus ten objects (%u objects)", header[2]);
        CHECK([rawString(objects, 1) isEqualToString:unicode], "a string is an object whose bytes are its UTF-8 (object 1)");
        RawObject *number = firstObjectOfClass(objects, @"NSNumber");
        CHECK(number != nil && [number->values count] == 1 && ((RawValue *)number->values[0])->integer == 42 &&
              [((RawValue *)number->values[0])->key isEqualToString:@"NS.intval"], "an integer number has one value, NS.intval, as in compiled nibs");
        CHECK(raises(^{ archive(^(id e) { [e encodeObject:@(ULLONG_MAX) forKey:@"huge"]; }); }), "an integer that does not fit 64 signed bits is refused");

        // ---- collections ----
        NSArray *array = @[ @"a", @2, @[ @"nested", @3.5 ], @{ @"k": @"v" } ];
        NSMutableArray *mutableArray = [NSMutableArray arrayWithObjects:@"x", @"y", nil];
        NSDictionary *dictionary = @{ @"one": @1, @"two": @"2", @3: @[ @"three" ] };
        NSMutableDictionary *mutableDictionary = [NSMutableDictionary dictionaryWithObject:@"v" forKey:@"k"];
        NSSet *set = [NSSet setWithObjects:@"p", @"q", @9, nil];
        NSMutableSet *mutableSet = [NSMutableSet setWithObject:@"m"];
        NSOrderedSet *orderedSet = [NSOrderedSet orderedSetWithObjects:@"z", @"y", @"x", nil];
        NSData *collections = archive(^(id e) {
            [e encodeObject:array forKey:@"array"];
            [e encodeObject:mutableArray forKey:@"mutableArray"];
            [e encodeObject:@[] forKey:@"emptyArray"];
            [e encodeObject:dictionary forKey:@"dictionary"];
            [e encodeObject:mutableDictionary forKey:@"mutableDictionary"];
            [e encodeObject:@{} forKey:@"emptyDictionary"];
            [e encodeObject:set forKey:@"set"];
            [e encodeObject:mutableSet forKey:@"mutableSet"];
            [e encodeObject:orderedSet forKey:@"orderedSet"];
        });
        d = decoderFor(collections);
        CHECK([[d decodeObjectForKey:@"array"] isEqual:array], "an array of mixed and nested members");
        id decodedArray = [d decodeObjectForKey:@"mutableArray"];
        CHECK([decodedArray isEqual:mutableArray] && [decodedArray isKindOfClass:[NSMutableArray class]], "a mutable array stays mutable");
        CHECK([[d decodeObjectForKey:@"emptyArray"] count] == 0, "the empty array");
        CHECK([[d decodeObjectForKey:@"dictionary"] isEqual:dictionary], "a dictionary with string and number keys");
        id decodedDictionary = [d decodeObjectForKey:@"mutableDictionary"];
        CHECK([decodedDictionary isEqual:mutableDictionary] && [decodedDictionary isKindOfClass:[NSMutableDictionary class]], "a mutable dictionary stays mutable");
        CHECK([[d decodeObjectForKey:@"emptyDictionary"] isEqual:@{}], "the empty dictionary");
        CHECK([[d decodeObjectForKey:@"set"] isEqual:set], "a set");
        CHECK([[d decodeObjectForKey:@"mutableSet"] isKindOfClass:[NSMutableSet class]], "a mutable set stays mutable");
        CHECK([[d decodeObjectForKey:@"orderedSet"] isEqual:orderedSet], "an ordered set keeps its order");
        objects = rawObjects(collections, header);
        RawObject *arrayObject = firstObjectOfClass(objects, @"NSArray");
        RawValue *marker = arrayObject ? arrayObject->values[0] : nil;
        CHECK(marker && [marker->key isEqualToString:@"NSInlinedValue"] && marker->type == tTrue, "a collection opens with the NSInlinedValue marker, as in compiled nibs");
        CHECK(arrayObject && [arrayObject->values count] == 1 + [array count], "one value per element");
        RawObject *dictionaryObject = nil;
        for (RawObject *o in objects)
            if ([o->className isEqualToString:@"NSDictionary"] && [o->values count] == 1 + 2 * [dictionary count]) dictionaryObject = o;
        CHECK(dictionaryObject != nil, "a dictionary holds a marker, then a key and a value per entry");
        CHECK(countObjectsOfClass(objects, @"NSMutableArray") == 1 && countObjectsOfClass(objects, @"NSMutableSet") == 1 &&
              countObjectsOfClass(objects, @"NSMutableDictionary") == 1 && countObjectsOfClass(objects, @"NSOrderedSet") == 1, "the mutable classes keep their names");

        // a class the decoder does not build itself is written by its own encodeWithCoder:, not as a plain collection
        {
            NSCountedSet *counted = [NSCountedSet set];
            [counted addObject:@"a"]; [counted addObject:@"a"]; [counted addObject:@"b"];
            NSData *countedArchive = archive(^(id e) { [e encodeObject:counted forKey:@"counted"]; });
            d = decoderFor(countedArchive);
            NSCountedSet *backCounted = [d decodeObjectForKey:@"counted"];
            // What the members and counts come back as is up to NSCountedSet's own coding in
            // Foundation; the encoder decides only the class and that no inlined collection is written.
            CHECK([backCounted isKindOfClass:[NSCountedSet class]], "a counted set comes back as a counted set");
            uint32_t countedHeader[10];
            RawObject *countedObject = firstObjectOfClass(rawObjects(countedArchive, countedHeader), @"NSCountedSet");
            BOOL inlined = NO;
            for (RawValue *v in countedObject ? countedObject->values : @[])
                if ([v->key isEqualToString:@"NSInlinedValue"]) inlined = YES;
            CHECK(countedObject != nil && !inlined, "a counted set is archived by its own encodeWithCoder:, not as an inlined set");
        }

        // ---- objects, identity, conditional references ----
        Node *root1 = [Node new], *kid = [Node new], *leaf = [Node new], *loose = [Node new];
        root1->name = @"root"; root1->count = 1; kid->name = @"kid"; kid->count = 2; leaf->name = @"leaf"; leaf->count = 3; loose->name = @"loose";
        NSString *shared = [NSString stringWithFormat:@"shared %d", 7];
        root1->other = @[ kid, leaf, kid, shared ];     // kid twice in one array, and as the child below
        root1->child = kid;
        kid->child = leaf;
        kid->parent = root1;                            // a conditional back reference to an object encoded unconditionally
        kid->other = shared;
        leaf->parent = loose;                           // never encoded unconditionally
        NSData *tree = archive(^(id e) {
            [e encodeObject:root1 forKey:@"tree"];
            [e encodeObject:kid forKey:@"again"];
            [e encodeObject:shared forKey:@"string"];
        });
        d = decoderFor(tree);
        Node *back = [d decodeObjectForKey:@"tree"];
        CHECK([back isKindOfClass:[Node class]] && [back->name isEqualToString:@"root"] && back->count == 1, "an object round-trips (%s)", [[back description] UTF8String]);
        Node *backKid = back->child;
        CHECK([backKid->name isEqualToString:@"kid"] && backKid->child && [backKid->child->name isEqualToString:@"leaf"], "nested objects");
        CHECK([back->other count] == 4 && back->other[0] == backKid && back->other[2] == backKid && back->other[1] == backKid->child,
              "an object referred to several times decodes to one instance");
        CHECK([d decodeObjectForKey:@"again"] == backKid, "and from another top-level key too");
        CHECK(backKid->parent == back, "a conditional reference to an encoded object is a reference");
        CHECK(backKid->child->parent == nil, "a conditional reference to an object encoded nowhere else is nil");
        CHECK([backKid->other isEqual:shared] && backKid->other == back->other[3] && [d decodeObjectForKey:@"string"] == backKid->other,
              "a string referred to several times decodes to one instance");
        objects = rawObjects(tree, header);
        CHECK(countObjectsOfClass(objects, @"Node") == 3, "each of the three nodes is archived once (%lu)", (unsigned long)countObjectsOfClass(objects, @"Node"));
        NSUInteger sharedCopies = 0;
        for (RawObject *o in objects)
            if ([o->className isEqualToString:@"NSString"] && [rawString(objects, (uint32_t)[objects indexOfObject:o]) isEqualToString:shared]) sharedCopies++;
        CHECK(sharedCopies == 1, "the shared string is archived once (%lu)", (unsigned long)sharedCopies);
        // objects are numbered in the order they are first encoded: a parent before what it refers to
        CHECK([((RawObject *)objects[1])->className isEqualToString:@"Node"], "the first object encoded is object 1");
        RawObject *rootObject = objects[0];
        CHECK([rootObject->values count] == 3 && ((RawValue *)rootObject->values[0])->object == 1, "the first key of the root refers to object 1");

        // a conditional reference encoded before the unconditional one is still a reference
        Node *a = [Node new], *b = [Node new];
        a->name = @"a"; b->name = @"b"; a->parent = b;
        d = decoderFor(archive(^(id e) { [e encodeObject:a forKey:@"a"]; [e encodeObject:b forKey:@"b"]; }));
        Node *backA = [d decodeObjectForKey:@"a"];
        CHECK(backA->parent != nil && backA->parent == [d decodeObjectForKey:@"b"], "a conditional reference resolves against objects encoded later");
        d = decoderFor(archive(^(id e) { [e encodeConditionalObject:a forKey:@"a"]; [e encodeConditionalObject:nil forKey:@"nothing"]; }));
        CHECK([d containsValueForKey:@"a"] && [d decodeObjectForKey:@"a"] == nil && [d containsValueForKey:@"nothing"],
              "an object that is only conditional is archived as nil and nothing else");
        CHECK(rawObjects(archive(^(id e) { [e encodeConditionalObject:a forKey:@"a"]; }), header) != nil && header[2] == 1, "and is not archived");

        // a replacement object archives in place of the original, once per object
        {
            replacementRequests = 0;
            Replaced *twice = [[Replaced alloc] initWithNumber:99];
            sharedReplacement = [Node new];
            sharedReplacement->name = @"shared";
            NSData *replaced = archive(^(id e) {
                [e encodeObject:twice forKey:@"t1"];
                [e encodeObject:twice forKey:@"t2"];
                [e encodeObject:[[[Replaced alloc] initWithNumber:-1] autorelease] forKey:@"s1"];
                [e encodeObject:[[[Replaced alloc] initWithNumber:-1] autorelease] forKey:@"s2"];
                for (int i = 0; i < 50; i++) {
                    @autoreleasepool { [e encodeObject:[[[Replaced alloc] initWithNumber:i] autorelease] forKey:[NSString stringWithFormat:@"r%d", i]]; }
                }
            });
            d = decoderFor(replaced);
            BOOL ok = YES;
            for (int i = 0; i < 50; i++) {
                Node *n = [d decodeObjectForKey:[NSString stringWithFormat:@"r%d", i]];
                ok = ok && [n isKindOfClass:[Node class]] && n->count == i;
            }
            CHECK(ok, "each replacement is archived under its own key");
            CHECK([d decodeObjectForKey:@"t1"] == [d decodeObjectForKey:@"t2"], "an object met twice has one replacement");
            CHECK([d decodeObjectForKey:@"s1"] == [d decodeObjectForKey:@"s2"] && [[d decodeObjectForKey:@"s1"] isKindOfClass:[Node class]],
                  "objects with one replacement share its archived object");
            CHECK(countObjectsOfClass(rawObjects(replaced, header), @"Node") == 52 && replacementRequests == 53,
                  "asked once per object (%d requests)", replacementRequests);
        }
        DictionaryStandIn *emptyStandIn = [DictionaryStandIn new];
        emptyStandIn->entries = @{};
        d = decoderFor(archive(^(id e) { [e encodeObject:emptyStandIn forKey:@"x"]; }));
        CHECK([[d decodeObjectForKey:@"x"] isKindOfClass:[NSDictionary class]], "classForCoder names the archived class");

        // ---- values without a key ----
        d = decoderFor(archive(^(id e) { [e encodeObject:[Sequential new] forKey:@"s"]; }));
        CHECK([[d decodeObjectForKey:@"s"] isKindOfClass:[Sequential class]], "an object that encodes values without a key decodes");

        // ---- failures are loud ----
        d = decoderFor(archive(^(id e) { [e encodeInt:1 forKey:@"k"]; [e encodeObject:@"x" forKey:@"k"]; [e encodeInt:3 forKey:@"k"]; }));
        CHECK([d decodeIntForKey:@"k"] == 3 && rawObjects(archive(^(id e) { [e encodeInt:1 forKey:@"k"]; [e encodeInt:3 forKey:@"k"]; }), header) && header[6] == 1,
              "a key encoded twice keeps its last value, once");
        CHECK(raises(^{ archive(^(id e) { [e encodeInt:1 forKey:nil]; }); }), "a nil key");
        CHECK(raises(^{ archive(^(id e) { [e encodeInt:1 forKey:@"UINibEncoderEmptyKey"]; }); }), "the key collections use");
        CHECK(raises(^{ archive(^(id e) { [e encodeObject:[NotCoding new] forKey:@"x"]; }); }), "an object that cannot encode");
        {
            NSMutableData *data = [NSMutableData data];
            id e = newEncoder(data);
            [e encodeInt:1 forKey:@"k"];
            [e finishEncoding];
            CHECK([data length] > 50, "the archive is written by finishEncoding");
            CHECK(raises(^{ [e encodeInt:2 forKey:@"late"]; }), "encoding after finishing");
            NSUInteger size = [data length];
            [e finishEncoding];
            CHECK([data length] == size, "finishing twice writes once");
            e = newEncoder(data = [NSMutableData data]);
            CHECK(data.length == 0, "nothing is written before finishEncoding");
            @try { [e encodeObject:[NotCoding new] forKey:@"x"]; } @catch (NSException *x) {}
            CHECK(raises(^{ [e finishEncoding]; }) && [data length] == 0, "an archive after a failed object is not written");
        }
        {
            NSMutableArray *deep = [NSMutableArray array];
            for (int i = 0; i < 600; i++) deep = [NSMutableArray arrayWithObject:deep];
            CHECK(raises(^{ archive(^(id e) { [e encodeObject:deep forKey:@"deep"]; }); }), "nesting beyond what the decoder reads");
            deep = [NSMutableArray array];
            for (int i = 0; i < 400; i++) deep = [NSMutableArray arrayWithObject:deep];
            NSData *ok = archive(^(id e) { [e encodeObject:deep forKey:@"deep"]; });
            CHECK([decoderFor(ok) decodeObjectForKey:@"deep"] != nil, "nesting the decoder reads is written and read");
        }

        // ---- isUnorderedCollectionSortingEnabled ----
        // Observed on macOS 26.7.3 (black box, the same encoder class there): sorting is on by
        // default; strings and numbers are written in -compare: order, a mix in enumeration order.
        CHECK([newEncoder([NSMutableData data]) isUnorderedCollectionSortingEnabled], "sorted: unordered collections are sorted by default");
        {
            NSArray *words = @[ @"pear", @"apple", @"Zebra", @"banana", @"cherry", @"apple2", @"10", @"9" ];
            NSArray *sortedWords = @[ @"10", @"9", @"Zebra", @"apple", @"apple2", @"banana", @"cherry", @"pear" ];
            NSSet *wordSet = [NSSet setWithArray:words];
            NSMutableDictionary *wordDictionary = [NSMutableDictionary dictionary];
            for (NSString *w in words) [wordDictionary setObject:@1 forKey:w];
            NSData *sortedArchive = archive(^(id e) { [e encodeObject:wordSet forKey:@"set"]; [e encodeObject:wordDictionary forKey:@"dictionary"]; });
            uint32_t sortedHeader[10];
            NSArray *sortedObjects = rawObjects(sortedArchive, sortedHeader);
            CHECK([rawMemberStrings(sortedObjects, firstObjectOfClass(sortedObjects, @"NSSet")) isEqual:sortedWords], "sorted: set members in compare: order");
            NSMutableArray *keys = [NSMutableArray array];
            for (NSString *s in rawMemberStrings(sortedObjects, firstObjectOfClass(sortedObjects, @"NSMutableDictionary"))) if (![s isEqual:@"?"]) [keys addObject:s];
            CHECK([keys isEqual:sortedWords], "sorted: dictionary keys in compare: order");
            CHECK([[decoderFor(sortedArchive) decodeObjectForKey:@"set"] isEqual:wordSet], "sorted: the sorted set decodes equal");

            NSSet *numbers = [NSSet setWithObjects:@3, @1, @2.5, @10, @-4, nil];
            NSArray *numberObjects = rawObjects(archive(^(id e) { [e encodeObject:numbers forKey:@"n"]; }), sortedHeader);
            NSMutableArray *numberOrder = [NSMutableArray array];
            for (RawValue *v in firstObjectOfClass(numberObjects, @"NSSet")->values)
                if (v->type == tObject) [numberOrder addObject:@(((RawValue *)((RawObject *)numberObjects[v->object])->values[0])->type == tDouble ?
                                                               ((RawValue *)((RawObject *)numberObjects[v->object])->values[0])->real :
                                                               (double)((RawValue *)((RawObject *)numberObjects[v->object])->values[0])->integer)];
            CHECK([numberOrder isEqual:(@[ @-4, @1, @2.5, @3, @10 ])], "sorted: numbers in numeric order");

            NSSet *mixed = [NSSet setWithObjects:@3, @"b", @1, @"a", nil];
            NSMutableArray *enumerated = [NSMutableArray array];
            for (id m in mixed) if ([m isKindOfClass:[NSString class]]) [enumerated addObject:m];
            NSArray *mixedObjects = rawObjects(archive(^(id e) { [e encodeObject:mixed forKey:@"m"]; }), sortedHeader);
            NSMutableArray *mixedStrings = [NSMutableArray array];
            for (NSString *s in rawMemberStrings(mixedObjects, firstObjectOfClass(mixedObjects, @"NSSet"))) if (![s isEqual:@"?"]) [mixedStrings addObject:s];
            CHECK([mixedStrings isEqual:enumerated], "sorted: strings and numbers together keep the enumeration order");

            NSMutableArray *ownOrder = [NSMutableArray array];
            for (NSString *w in wordSet) [ownOrder addObject:w];
            NSMutableData *unsortedData = [NSMutableData data];
            id e = newEncoder(unsortedData);
            [e setUnorderedCollectionSortingEnabled:NO];
            CHECK(![e isUnorderedCollectionSortingEnabled], "sorted: sorting can be turned off");
            [e encodeObject:wordSet forKey:@"set"];
            [e finishEncoding];
            NSArray *unsortedObjects = rawObjects(unsortedData, sortedHeader);
            CHECK([rawMemberStrings(unsortedObjects, firstObjectOfClass(unsortedObjects, @"NSSet")) isEqual:ownOrder], "sorted: turned off, the set keeps its own order");
        }

        // ---- serializeDictionary: ----
        {
            id e = newEncoder([NSMutableData data]);
            CHECK([e respondsToSelector:@selector(serializeDictionary:)], "the encoder implements serializeDictionary:");
            CHECK([e respondsToSelector:@selector(isUnorderedCollectionSortingEnabled)], "and isUnorderedCollectionSortingEnabled");
        }
        DictionaryStandIn *standIn = [DictionaryStandIn new];
        standIn->entries = @{ @"alpha": @1, @"beta": @[ @"x", @"y" ], @"gamma": @{ @"deep": @YES } };
        NSData *serialized = archive(^(id e) { [e encodeObject:standIn forKey:@"d"]; });
        d = decoderFor(serialized);
        CHECK([[d decodeObjectForKey:@"d"] isEqual:standIn->entries], "serializeDictionary: writes the entries of a dictionary");
        objects = rawObjects(serialized, header);
        RawObject *serializedObject = firstObjectOfClass(objects, @"NSDictionary");
        CHECK(serializedObject && ((RawValue *)serializedObject->values[0])->type == tTrue &&
              [((RawValue *)serializedObject->values[0])->key isEqualToString:@"NSInlinedValue"] && [serializedObject->values count] == 1 + 2 * 3,
              "as an inlined dictionary: the marker, then a key and a value per entry");
        d = decoderFor(archive(^(id e) { [e encodeObject:standIn forKey:@"d"]; [e encodeObject:standIn forKey:@"same"]; }));
        CHECK([d decodeObjectForKey:@"d"] == [d decodeObjectForKey:@"same"], "and a dictionary is archived once");
        CHECK(raises(^{ archive(^(id e) { [e serializeDictionary:(id)@"not a dictionary"]; }); }), "a non-dictionary is refused");
        // NSDictionary encoding goes through serializeDictionary:, so a replacement that calls the original sees every dictionary.
        {
            Method method = class_getInstanceMethod(encoderClass, @selector(serializeDictionary:));
            originalSerialize = method_getImplementation(method);
            method_setImplementation(method, (IMP)countingSerialize);
            serializeCalls = 0;
            NSData *viaSwizzle = archive(^(id e) { [e encodeObject:@{ @"a": @1 } forKey:@"d"]; [e encodeObject:@[ @{ @"b": @2 } ] forKey:@"inArray"]; });
            method_setImplementation(method, originalSerialize);
            CHECK(serializeCalls == 2, "this encoder writes every NSDictionary through serializeDictionary: (%d calls)", serializeCalls);
            d = decoderFor(viaSwizzle);
            CHECK([[d decodeObjectForKey:@"d"] isEqual:@{ @"a": @1 }] && [[d decodeObjectForKey:@"inArray"] isEqual:@[ @{ @"b": @2 } ]], "and the archive is intact");
        }
    }
    if (failures) {
        printf("FAIL (%d)\n", failures);
        return 1;
    }
    printf("PASS\n");
    return 0;
}
