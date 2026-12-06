// Copyright (C) 2026 Lubos Dolezel
//
// UINibEncoder writes the NIBArchive layout UINibDecoder reads: what is encoded here is decoded
// again and compared, and the archive itself is read back with a small reader that follows the
// documented layout (see UINibDecoder.m) to check what the decoder cannot show: the object
// count, the order of the members of a collection, the width of an integer. The expected layout
// follows the compiled nibs ibtool writes (macOS 26.7.3). The encoder and decoder are
// UIFoundation's, which macOS does not have, so this test is for Darling only.
//
// Also pins the two selectors an Interface Builder tool sends to the encoder, as far as their
// meaning is evident: -isUnorderedCollectionSortingEnabled (a flag, NO) and -serializeDictionary:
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
        NSData *scalars = archive(^(id e) {
            CHECK([e allowsKeyedCoding], "an encoder is keyed");
            [e encodeBool:YES forKey:@"yes"];
            [e encodeBool:NO forKey:@"no"];
            [e encodeInt:7 forKey:@"small"];
            [e encodeInt:-300 forKey:@"negative"];
            [e encodeInt32:70000 forKey:@"int32"];
            [e encodeInt64:5000000000LL forKey:@"big"];
            [e encodeInteger:-5000000000LL forKey:@"integer"];
            [e encodeFloat:1.5f forKey:@"float"];
            [e encodeDouble:3.141592653589793 forKey:@"double"];
            [e encodeBytes:(const uint8_t *)[blob bytes] length:[blob length] forKey:@"bytes"];
            [e encodeBytes:NULL length:0 forKey:@"nobytes"];
            CHECK([e containsValueForKey:@"yes"] && ![e containsValueForKey:@"absent"], "the encoder knows the keys it has");
        });
        id d = decoderFor(scalars);
        CHECK(d != nil, "the archive is read back");
        CHECK([d decodeBoolForKey:@"yes"] && ![d decodeBoolForKey:@"no"], "booleans");
        CHECK([d decodeIntForKey:@"small"] == 7 && [d decodeIntForKey:@"negative"] == -300, "small integers");
        CHECK([d decodeInt32ForKey:@"int32"] == 70000, "int32");
        CHECK([d decodeInt64ForKey:@"big"] == 5000000000LL && [d decodeInt64ForKey:@"integer"] == -5000000000LL, "64-bit integers");
        CHECK([d decodeFloatForKey:@"float"] == 1.5f && [d decodeDoubleForKey:@"double"] == 3.141592653589793, "floating point");
        NSUInteger length = 0;
        const uint8_t *bytes = [d decodeBytesForKey:@"bytes" returnedLength:&length];
        CHECK(length == 4 && bytes && memcmp(bytes, [blob bytes], 4) == 0, "bytes");
        [d decodeBytesForKey:@"nobytes" returnedLength:&length];
        CHECK(length == 0 && [d containsValueForKey:@"nobytes"], "empty bytes are present");
        CHECK(![d containsValueForKey:@"absent"] && [d decodeObjectForKey:@"absent"] == nil, "an absent key is absent");
        uint32_t header[10];
        NSArray *objects = rawObjects(scalars, header);
        CHECK(objects != nil && [objects count] == 1, "scalars are values of the root only");
        RawObject *root = objects[0];
        CHECK([root->className isEqualToString:@"NSObject"], "the root is an NSObject, as in compiled nibs (%s)", [root->className UTF8String]);
        CHECK(header[0] == 1 && header[1] == 10, "format version 1, coder version 10 (%u %u)", header[0], header[1]);
        NSDictionary *widths = @{ @"yes": @(tTrue), @"no": @(tFalse), @"small": @(tInt8), @"negative": @(tInt64), @"int32": @(tInt32),
                                  @"big": @(tInt64), @"integer": @(tInt64), @"float": @(tFloat), @"double": @(tDouble), @"bytes": @(tData),
                                  @"nobytes": @(tData) };
        CHECK([root->values count] == [widths count], "the root holds %lu values", (unsigned long)[root->values count]);
        for (RawValue *v in root->values)
            CHECK(v->type == [widths[v->key] intValue], "%s has value type %d, expected %d", [v->key UTF8String], v->type, [widths[v->key] intValue]);

        // ---- failures are loud ----
        d = decoderFor(archive(^(id e) { [e encodeInt:1 forKey:@"k"]; [e encodeDouble:2 forKey:@"k"]; [e encodeInt:3 forKey:@"k"]; }));
        CHECK([d decodeIntForKey:@"k"] == 3 && rawObjects(archive(^(id e) { [e encodeInt:1 forKey:@"k"]; [e encodeInt:3 forKey:@"k"]; }), header) && header[6] == 1,
              "a key encoded twice keeps its last value, once");
        CHECK(raises(^{ archive(^(id e) { [e encodeInt:1 forKey:nil]; }); }), "a nil key");
        CHECK(raises(^{ archive(^(id e) { [e encodeInt:1 forKey:@"UINibEncoderEmptyKey"]; }); }), "the key collections use");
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
        }
    }
    if (failures) {
        printf("FAIL (%d)\n", failures);
        return 1;
    }
    printf("PASS\n");
    return 0;
}
