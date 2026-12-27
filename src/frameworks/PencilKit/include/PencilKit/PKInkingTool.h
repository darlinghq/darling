/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef PENCILKIT_PKINKINGTOOL_H
#define PENCILKIT_PKINKINGTOOL_H

#import <PencilKit/PKInk.h>

NS_ASSUME_NONNULL_BEGIN

NS_SWIFT_NAME(PKToolReference)
@interface PKTool : NSObject <NSCopying>
- (instancetype)init NS_UNAVAILABLE;
@end

NS_SWIFT_NAME(PKInkingToolReference)
@interface PKInkingTool : PKTool
- (instancetype)initWithInkType:(PKInkType)type color:(_PKColor *)color width:(CGFloat)width;
- (instancetype)initWithInkType:(PKInkType)type color:(_PKColor *)color;
- (instancetype)initWithInk:(PKInk *)ink width:(CGFloat)width;
+ (CGFloat)defaultWidthForInkType:(PKInkType)inkType NS_SWIFT_NAME(defaultWidth(for:));
+ (CGFloat)minimumWidthForInkType:(PKInkType)inkType NS_SWIFT_NAME(minimumWidth(for:));
+ (CGFloat)maximumWidthForInkType:(PKInkType)inkType NS_SWIFT_NAME(maximumWidth(for:));
@property (nonatomic, readonly) PKInkType inkType;
@property (nonatomic, readonly) _PKColor *color;
@property (nonatomic, readonly) CGFloat width;
@property (nonatomic, readonly) PKInk *ink;
@end

NS_ASSUME_NONNULL_END

#endif
