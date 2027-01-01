/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef PENCILKIT_PKSTROKEPOINT_H
#define PENCILKIT_PKSTROKEPOINT_H

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>

NS_ASSUME_NONNULL_BEGIN

NS_SWIFT_NAME(PKStrokePointReference)
@interface PKStrokePoint : NSObject <NSCopying>
- (instancetype)initWithLocation:(CGPoint)location
                      timeOffset:(NSTimeInterval)timeOffset
                            size:(CGSize)size
                         opacity:(CGFloat)opacity
                           force:(CGFloat)force
                         azimuth:(CGFloat)azimuth
                        altitude:(CGFloat)altitude NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;
@property (nonatomic, readonly) CGPoint location;
@property (nonatomic, readonly) NSTimeInterval timeOffset;
@property (nonatomic, readonly) CGSize size;
@property (nonatomic, readonly) CGFloat opacity;
@property (nonatomic, readonly) CGFloat azimuth;
@property (nonatomic, readonly) CGFloat force;
@property (nonatomic, readonly) CGFloat altitude;
@end

NS_ASSUME_NONNULL_END

#endif
