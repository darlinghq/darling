/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef PENCILKIT_PKINK_H
#define PENCILKIT_PKINK_H

#import <PencilKit/PKPlatform.h>

NS_ASSUME_NONNULL_BEGIN

typedef NSString *PKInkType NS_TYPED_ENUM;
FOUNDATION_EXPORT PKInkType const PKInkTypePen;
FOUNDATION_EXPORT PKInkType const PKInkTypePencil;
FOUNDATION_EXPORT PKInkType const PKInkTypeMarker;
FOUNDATION_EXPORT PKInkType const PKInkTypeMonoline API_AVAILABLE(macos(14.0));
FOUNDATION_EXPORT PKInkType const PKInkTypeFountainPen API_AVAILABLE(macos(14.0));
FOUNDATION_EXPORT PKInkType const PKInkTypeWatercolor API_AVAILABLE(macos(14.0));
FOUNDATION_EXPORT PKInkType const PKInkTypeCrayon API_AVAILABLE(macos(14.0));
FOUNDATION_EXPORT PKInkType const PKInkTypeReed API_AVAILABLE(macos(26.0));

NS_SWIFT_NAME(PKInkReference)
@interface PKInk : NSObject <NSCopying, NSSecureCoding>
- (instancetype)initWithInkType:(PKInkType)type color:(_PKColor *)color;
@property (nonatomic, readonly) PKInkType inkType;
@property (nonatomic, readonly) _PKColor *color;
@end

NS_ASSUME_NONNULL_END

#endif
