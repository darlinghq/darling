/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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

#import <CoreImage/CIQRCodeGenerator.h>
#import <CoreImage/CIImage.h>
#include <stdlib.h>
#include "qrcodegen.h"

/* A version 40 symbol and its margin of one module. */
#define QR_SIDE_MAX (177 + 2)

// The most compact mode that holds the whole message.
// QUIRK: digits and the alphanumeric set get their own modes, not bytes. Not
// documented. Evidence: black-box observation on macOS 26.7.3 (tier 2): 20 digits
// at level Q make a version 1 symbol. Test: coreimage_qrcode.m
static bool encode(NSData *message, enum qrcodegen_Ecc level, uint8_t *code, uint8_t *temp) {
    NSUInteger length = [message length];
    const uint8_t *bytes = [message bytes];
    char *text = calloc(length + 1, 1);
    memcpy(text, bytes, length);
    BOOL noZero = strlen(text) == length;
    struct qrcodegen_Segment segment;
    uint8_t *data = malloc(length + 1);
    if (length > 0 && noZero && qrcodegen_isNumeric(text)) {
        segment = qrcodegen_makeNumeric(text, data);
    } else if (length > 0 && noZero && qrcodegen_isAlphanumeric(text)) {
        segment = qrcodegen_makeAlphanumeric(text, data);
    } else {
        segment = qrcodegen_makeBytes(bytes, length, data);
    }
    bool made = qrcodegen_encodeSegmentsAdvanced(&segment, 1, level, qrcodegen_VERSION_MIN,
        qrcodegen_VERSION_MAX, qrcodegen_Mask_AUTO, false, temp, code);
    free(data);
    free(text);
    return made;
}

@implementation CIQRCodeGenerator

- (void) setDefaults {
    [self setValue: @"M" forKey: @"inputCorrectionLevel"];
}

- (NSDictionary *) _classAttributes {
    return [NSDictionary dictionaryWithObjectsAndKeys:
        @"QR Code Generator", kCIAttributeFilterDisplayName,
        [NSArray arrayWithObjects: kCICategoryBuiltIn, kCICategoryGenerator, kCICategoryStillImage, nil], kCIAttributeFilterCategories,
        @"10.9", kCIAttributeFilterAvailable_Mac,
        @"7", kCIAttributeFilterAvailable_iOS,
        [NSDictionary dictionaryWithObjectsAndKeys: @"NSString", kCIAttributeClass, @"M", kCIAttributeDefault, @"Correction Level", kCIAttributeDisplayName, nil], @"inputCorrectionLevel",
        [NSDictionary dictionaryWithObjectsAndKeys: @"NSData", kCIAttributeClass, @"Message", kCIAttributeDisplayName, nil], @"inputMessage",
        nil];
}

// One pixel a module, black on white, with a margin of one module; nil without a
// message or with one too long for the level.
- (CIImage *) outputImage {
    if (inputMessage == nil) {
        return nil;
    }
    NSUInteger level = inputCorrectionLevel == nil ? 1 :
        [[NSArray arrayWithObjects: @"L", @"M", @"Q", @"H", nil] indexOfObject: inputCorrectionLevel];
    // QUIRK: a wrong value is accepted when it is set and raises here, with the
    // filter's name for the exception's. Not documented. Evidence: black-box
    // observation on macOS 26.7.3 (tier 2). Test: coreimage_qrcode.m
    if (level == NSNotFound || ![inputMessage isKindOfClass: [NSData class]]) {
        [NSException raise: @"CIQRCodeGenerator"
                    format: @"CIQRCodeGenerator takes NSData for inputMessage and L, M, Q or H for inputCorrectionLevel"];
    }
    if ([inputMessage length] > qrcodegen_BUFFER_LEN_MAX * 3) {
        return nil;
    }
    uint8_t *code = malloc(qrcodegen_BUFFER_LEN_MAX), *temp = malloc(qrcodegen_BUFFER_LEN_MAX);
    CIImage *image = nil;
    // qrcodegen's levels are in the same order.
    if (encode(inputMessage, (enum qrcodegen_Ecc) level, code, temp)) {
        int size = qrcodegen_getSize(code), side = size + 2;
        NSMutableData *pixels = [NSMutableData dataWithLength: side * side * 4];
        uint8_t *p = [pixels mutableBytes];
        for (int y = 0; y < side; y++) {
            for (int x = 0; x < side; x++, p += 4) {
                p[0] = p[1] = p[2] = qrcodegen_getModule(code, x - 1, y - 1) ? 0 : 255;
                p[3] = 255;
            }
        }
        CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
        CGDataProviderRef provider = CGDataProviderCreateWithCFData((CFDataRef) pixels);
        CGImageRef cg = CGImageCreate(side, side, 8, 32, side * 4, space, kCGImageAlphaPremultipliedLast,
            provider, NULL, false, kCGRenderingIntentDefault);
        /* The modules stay sharp at any scale, as observed on macOS 26.7.3. */
        image = [[CIImage imageWithCGImage: cg] imageBySamplingNearest];
        CGImageRelease(cg);
        CGDataProviderRelease(provider);
        CGColorSpaceRelease(space);
    }
    free(code);
    free(temp);
    return image;
}

- (NSData *) message {
    return (NSData *) inputMessage;
}

- (void) setMessage: (NSData *) value {
    id new = [(id) value retain];
    [(id) inputMessage release];
    inputMessage = new;
}

- (NSString *) correctionLevel {
    return (NSString *) inputCorrectionLevel;
}

- (void) setCorrectionLevel: (NSString *) value {
    id new = [(id) value retain];
    [(id) inputCorrectionLevel release];
    inputCorrectionLevel = new;
}

@end
