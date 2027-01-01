/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef PENCILKIT_PKSTROKE_H
#define PENCILKIT_PKSTROKE_H

#import <PencilKit/PKInk.h>
#import <PencilKit/PKStrokePath.h>

NS_ASSUME_NONNULL_BEGIN

NS_SWIFT_NAME(PKStrokeReference)
@interface PKStroke : NSObject <NSCopying>
- (instancetype)initWithInk:(PKInk *)ink strokePath:(PKStrokePath *)strokePath transform:(CGAffineTransform)transform mask:(nullable _PKBezierPath *)mask;
- (instancetype)init NS_UNAVAILABLE;
@property (nonatomic, readonly) PKInk *ink;
@property (nonatomic, readonly) CGAffineTransform transform;
@property (nonatomic, readonly) PKStrokePath *path;
@property (nonatomic, readonly, nullable) _PKBezierPath *mask;
@property (nonatomic, readonly) CGRect renderBounds;
@property (nonatomic, readonly) NSArray<PKFloatRange *> *maskedPathRanges;
@end

NS_ASSUME_NONNULL_END

#endif
