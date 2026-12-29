/* Copyright (C) 2026 Lubos Dolezel */
/* SPDX-License-Identifier: GPL-3.0-or-later */
#import <Vision/VNImageRequestHandler.h>
#include "VNImageSampling.h"

typedef NS_ENUM(unsigned, VNImageInputKind) {
    VNInputCGImage, VNInputCIImage, VNInputPixelBuffer, VNInputSampleBuffer, VNInputData, VNInputURL,
};

enum { VNImplicitOrientation = -1 };

typedef struct {
    VNImageView view;
    double originalWidth, originalHeight;
    CVPixelBufferRef locked;
    uint8_t *owned;
    CGImagePropertyOrientation orientation;
} VNImagePixels;

__attribute__((visibility("hidden")))
@interface VNImageInput : NSObject {
    VNImageInputKind _kind;
    const void *_input;
    id _depth;
    NSDictionary *_options;
    int64_t _orientation;
}

- (instancetype)initWithKind:(VNImageInputKind)kind input:(const void *)input
    orientation:(int64_t)orientation options:(NSDictionary *)options depth:(id)depth;
- (BOOL)readPixels:(VNImagePixels *)pixels;

@end

__attribute__((visibility("hidden"))) void VNReleaseImagePixels(VNImagePixels *pixels);
__attribute__((visibility("hidden"))) BOOL VNRegionIsInUnitSquare(CGRect region);
__attribute__((visibility("hidden"))) BOOL VNPerformImageRequests(NSArray<VNRequest *> *requests,
    VNImageInput *input, id stream, NSError **error);
