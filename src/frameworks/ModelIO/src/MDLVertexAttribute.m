/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import <ModelIO/MDLVertexAttribute.h>
#import "MDLInternal.h"

#include <math.h>
#include <string.h>

// The type of a vertex format sits in bits 16 and up, the number of components in the low bits.
#ifdef __LP64__
enum {
    FormatTypeUChar = 0x1,
    FormatTypeChar = 0x2,
    FormatTypeUCharNormalized = 0x3,
    FormatTypeCharNormalized = 0x4,
    FormatTypeUShort = 0x5,
    FormatTypeShort = 0x6,
    FormatTypeUShortNormalized = 0x7,
    FormatTypeShortNormalized = 0x8,
    FormatTypeUInt = 0x9,
    FormatTypeInt = 0xA,
    FormatTypeHalf = 0xB,
    FormatTypeFloat = 0xC,
};

static BOOL IsPacked1010102(MDLVertexFormat format)
{
    return format == MDLVertexFormatInt1010102Normalized || format == MDLVertexFormatUInt1010102Normalized;
}

NSUInteger MDLVertexFormatComponentCount(MDLVertexFormat format)
{
    if (format == MDLVertexFormatInvalid)
        return 0;
    if (IsPacked1010102(format))
        return 4;
    return format & 0xF;
}

static NSUInteger ComponentSize(unsigned type)
{
    switch (type)
    {
        case FormatTypeUChar: case FormatTypeChar: case FormatTypeUCharNormalized: case FormatTypeCharNormalized:
            return 1;
        case FormatTypeUShort: case FormatTypeShort: case FormatTypeUShortNormalized: case FormatTypeShortNormalized:
        case FormatTypeHalf:
            return 2;
        case FormatTypeUInt: case FormatTypeInt: case FormatTypeFloat:
            return 4;
    }
    return 0;
}

NSUInteger MDLVertexFormatByteSize(MDLVertexFormat format)
{
    if (format == MDLVertexFormatInvalid)
        return 0;
    if (IsPacked1010102(format))
        return 4;
    return ComponentSize((format >> 16) & 0xF) * (format & 0xF);
}

static float HalfToFloat(uint16_t h)
{
    int exponent = (h >> 10) & 0x1F;
    int mantissa = h & 0x3FF;
    float value;
    if (exponent == 0)
        value = ldexpf((float) mantissa, -24);
    else if (exponent == 31)
        value = mantissa ? NAN : INFINITY;
    else
        value = ldexpf((float) (mantissa | 0x400), exponent - 25);
    return (h & 0x8000) ? -value : value;
}

static uint16_t FloatToHalf(float f)
{
    uint32_t bits;
    memcpy(&bits, &f, 4);
    uint16_t sign = (bits >> 16) & 0x8000;
    int exponent = (int) ((bits >> 23) & 0xFF) - 127 + 15;
    uint32_t mantissa = bits & 0x7FFFFF;

    if (((bits >> 23) & 0xFF) == 0xFF)
        return sign | 0x7C00 | (mantissa ? 0x200 : 0);
    if (exponent >= 31)
        return sign | 0x7C00;
    if (exponent <= 0)
    {
        if (exponent < -10)
            return sign;
        mantissa |= 0x800000;
        int shift = 14 - exponent;
        uint32_t half = mantissa >> shift;
        // Round to nearest even
        uint32_t rest = mantissa & ((1u << shift) - 1);
        uint32_t halfway = 1u << (shift - 1);
        if (rest > halfway || (rest == halfway && (half & 1)))
            half++;
        return sign | half;
    }
    uint16_t half = sign | (exponent << 10) | (mantissa >> 13);
    uint32_t rest = mantissa & 0x1FFF;
    if (rest > 0x1000 || (rest == 0x1000 && (half & 1)))
        half++;
    return half;
}

BOOL MDLVertexFormatReadFloats(MDLVertexFormat format, const void *src, float out[4])
{
    out[0] = out[1] = out[2] = 0;
    out[3] = 1;
    if (format == MDLVertexFormatInvalid)
        return NO;

    if (IsPacked1010102(format))
    {
        uint32_t v;
        memcpy(&v, src, 4);
        if (format == MDLVertexFormatUInt1010102Normalized)
        {
            for (int i = 0; i < 3; i++)
                out[i] = ((v >> (10 * i)) & 0x3FF) / 1023.0f;
            out[3] = (v >> 30) / 3.0f;
        }
        else
        {
            for (int i = 0; i < 3; i++)
            {
                int32_t c = (int32_t) (((v >> (10 * i)) & 0x3FF) << 22) >> 22;
                out[i] = fmaxf(c / 511.0f, -1.0f);
            }
            int32_t w = (int32_t) ((v >> 30) << 30) >> 30;
            out[3] = fmaxf(w, -1.0f);
        }
        return YES;
    }

    unsigned type = (format >> 16) & 0xF;
    NSUInteger count = format & 0xF;
    NSUInteger size = ComponentSize(type);
    if (size == 0 || count == 0 || count > 4)
        return NO;

    for (NSUInteger i = 0; i < count; i++)
    {
        const char *p = (const char *) src + i * size;
        float v = 0;
        switch (type)
        {
            case FormatTypeUChar: v = *(const uint8_t *) p; break;
            case FormatTypeChar: v = *(const int8_t *) p; break;
            case FormatTypeUCharNormalized: v = *(const uint8_t *) p / 255.0f; break;
            case FormatTypeCharNormalized: v = fmaxf(*(const int8_t *) p / 127.0f, -1.0f); break;
            case FormatTypeUShort: { uint16_t s; memcpy(&s, p, 2); v = s; break; }
            case FormatTypeShort: { int16_t s; memcpy(&s, p, 2); v = s; break; }
            case FormatTypeUShortNormalized: { uint16_t s; memcpy(&s, p, 2); v = s / 65535.0f; break; }
            case FormatTypeShortNormalized: { int16_t s; memcpy(&s, p, 2); v = fmaxf(s / 32767.0f, -1.0f); break; }
            case FormatTypeUInt: { uint32_t s; memcpy(&s, p, 4); v = s; break; }
            case FormatTypeInt: { int32_t s; memcpy(&s, p, 4); v = s; break; }
            case FormatTypeHalf: { uint16_t s; memcpy(&s, p, 2); v = HalfToFloat(s); break; }
            case FormatTypeFloat: memcpy(&v, p, 4); break;
        }
        out[i] = v;
    }
    // A vertex with fewer than four components has 0 in the missing ones, and 1 in w.
    for (NSUInteger i = count; i < 3; i++)
        out[i] = 0;
    if (count < 4)
        out[3] = 1;
    return YES;
}

static float ClampFloat(float v, float lo, float hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

BOOL MDLVertexFormatWriteFloats(MDLVertexFormat format, void *dst, const float in[4])
{
    if (format == MDLVertexFormatInvalid)
        return NO;

    if (IsPacked1010102(format))
    {
        uint32_t v = 0;
        if (format == MDLVertexFormatUInt1010102Normalized)
        {
            for (int i = 0; i < 3; i++)
                v |= ((uint32_t) lroundf(ClampFloat(in[i], 0, 1) * 1023.0f)) << (10 * i);
            v |= ((uint32_t) lroundf(ClampFloat(in[3], 0, 1) * 3.0f)) << 30;
        }
        else
        {
            for (int i = 0; i < 3; i++)
                v |= (((uint32_t) (int32_t) lroundf(ClampFloat(in[i], -1, 1) * 511.0f)) & 0x3FF) << (10 * i);
            v |= (((uint32_t) (int32_t) lroundf(ClampFloat(in[3], -1, 1))) & 3) << 30;
        }
        memcpy(dst, &v, 4);
        return YES;
    }

    unsigned type = (format >> 16) & 0xF;
    NSUInteger count = format & 0xF;
    NSUInteger size = ComponentSize(type);
    if (size == 0 || count == 0 || count > 4)
        return NO;

    for (NSUInteger i = 0; i < count; i++)
    {
        char *p = (char *) dst + i * size;
        float f = in[i];
        switch (type)
        {
            case FormatTypeUChar: *(uint8_t *) p = (uint8_t) ClampFloat(roundf(f), 0, 255); break;
            case FormatTypeChar: *(int8_t *) p = (int8_t) ClampFloat(roundf(f), -128, 127); break;
            case FormatTypeUCharNormalized: *(uint8_t *) p = (uint8_t) lroundf(ClampFloat(f, 0, 1) * 255.0f); break;
            case FormatTypeCharNormalized: *(int8_t *) p = (int8_t) lroundf(ClampFloat(f, -1, 1) * 127.0f); break;
            case FormatTypeUShort: { uint16_t s = (uint16_t) ClampFloat(roundf(f), 0, 65535); memcpy(p, &s, 2); break; }
            case FormatTypeShort: { int16_t s = (int16_t) ClampFloat(roundf(f), -32768, 32767); memcpy(p, &s, 2); break; }
            case FormatTypeUShortNormalized: { uint16_t s = (uint16_t) lroundf(ClampFloat(f, 0, 1) * 65535.0f); memcpy(p, &s, 2); break; }
            case FormatTypeShortNormalized: { int16_t s = (int16_t) lroundf(ClampFloat(f, -1, 1) * 32767.0f); memcpy(p, &s, 2); break; }
            case FormatTypeUInt: { uint32_t s = (uint32_t) ClampFloat(roundf(f), 0, 4294967040.0f); memcpy(p, &s, 4); break; }
            case FormatTypeInt: { int32_t s = (int32_t) ClampFloat(roundf(f), -2147483648.0f, 2147483520.0f); memcpy(p, &s, 4); break; }
            case FormatTypeHalf: { uint16_t s = FloatToHalf(f); memcpy(p, &s, 2); break; }
            case FormatTypeFloat: memcpy(p, &f, 4); break;
        }
    }
    return YES;
}

@implementation MDLVertexAttribute {
    NSString *_name;
    MDLVertexFormat _format;
    NSUInteger _offset;
    NSUInteger _bufferIndex;
    NSTimeInterval _time;
    vector_float4 _initializationValue;
}

- (instancetype)init
{
    return [self initWithName:@"" format:MDLVertexFormatInvalid offset:0 bufferIndex:0];
}

- (instancetype)initWithName:(NSString *)name
                      format:(MDLVertexFormat)format
                      offset:(NSUInteger)offset
                 bufferIndex:(NSUInteger)bufferIndex
{
    if ((self = [super init]))
    {
        _name = [(name ?: @"") copy];
        _format = format;
        _offset = offset;
        _bufferIndex = bufferIndex;
        _initializationValue = (vector_float4){0, 0, 0, 1};
    }
    return self;
}

- (void)dealloc
{
    [_name release];
    [super dealloc];
}

- (NSString *)name
{
    return _name;
}

- (void)setName:(NSString *)name
{
    if (_name != name)
    {
        [_name release];
        _name = [(name ?: @"") copy];
    }
}

- (MDLVertexFormat)format
{
    return _format;
}

- (void)setFormat:(MDLVertexFormat)format
{
    _format = format;
}

- (NSUInteger)offset
{
    return _offset;
}

- (void)setOffset:(NSUInteger)offset
{
    _offset = offset;
}

- (NSUInteger)bufferIndex
{
    return _bufferIndex;
}

- (void)setBufferIndex:(NSUInteger)bufferIndex
{
    _bufferIndex = bufferIndex;
}

- (NSTimeInterval)time
{
    return _time;
}

- (void)setTime:(NSTimeInterval)time
{
    _time = time;
}

- (vector_float4)initializationValue
{
    return _initializationValue;
}

- (void)setInitializationValue:(vector_float4)initializationValue
{
    _initializationValue = initializationValue;
}

- (id)copyWithZone:(NSZone *)zone
{
    MDLVertexAttribute *copy = [[MDLVertexAttribute allocWithZone:zone] initWithName:_name format:_format offset:_offset bufferIndex:_bufferIndex];
    copy->_time = _time;
    copy->_initializationValue = _initializationValue;
    return copy;
}

- (BOOL)isEqual:(id)object
{
    if (object == self)
        return YES;
    if (![object isKindOfClass:[MDLVertexAttribute class]])
        return NO;
    MDLVertexAttribute *other = object;
    return [_name isEqualToString:other->_name] && _format == other->_format && _offset == other->_offset &&
           _bufferIndex == other->_bufferIndex && _time == other->_time &&
           _initializationValue.x == other->_initializationValue.x && _initializationValue.y == other->_initializationValue.y &&
           _initializationValue.z == other->_initializationValue.z && _initializationValue.w == other->_initializationValue.w;
}

// Values that compare equal must hash alike, and -0.0 equals 0.0, so the floating point parts are left out.
- (NSUInteger)hash
{
    return [_name hash] ^ (_format * 2654435761u) ^ (_offset << 3) ^ (_bufferIndex << 7);
}

MDL_STUB_FORWARDING

@end

#else

@implementation MDLVertexAttribute

MDL_STUB_FORWARDING

@end

#endif
