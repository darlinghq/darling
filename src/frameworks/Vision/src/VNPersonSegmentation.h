/* Copyright (C) 2026 Lubos Dolezel */
/* SPDX-License-Identifier: GPL-3.0-or-later */
#import "VNImageInput.h"
#include <stdbool.h>
#import <Vision/VNPixelBufferObservation.h>

@protocol VNImageRequestPerforming
- (NSError *)darlingPerformWithInput:(VNImageInput *)input stream:(id)stream;
@end

@interface VNPixelBufferObservation (DarlingCreate)
- (instancetype)darlingInitWithPixelBuffer:(CVPixelBufferRef)buffer revision:(NSUInteger)revision;
@end

__attribute__((visibility("hidden"))) bool VNRefinePersonMask(float *mask, const float *guide,
    unsigned width, unsigned height);

__attribute__((visibility("hidden"))) CVPixelBufferRef VNCreateMaskBuffer(unsigned width,
    unsigned height, OSType format);
