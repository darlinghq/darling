/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef PENCILKIT_PKDRAWING_H
#define PENCILKIT_PKDRAWING_H

#import <PencilKit/PKStroke.h>

NS_ASSUME_NONNULL_BEGIN

FOUNDATION_EXPORT NSString * const PKAppleDrawingTypeIdentifier;

NS_SWIFT_NAME(PKDrawingReference)
@interface PKDrawing : NSObject <NSCopying, NSSecureCoding>
- (instancetype)initWithStrokes:(NSArray<PKStroke *> *)strokes;
- (nullable instancetype)initWithData:(NSData *)data error:(NSError **)error;
- (NSData *)dataRepresentation;
@property (nonatomic, readonly) NSArray<PKStroke *> *strokes;
@property (nonatomic, readonly) CGRect bounds;
- (PKDrawing *)drawingByApplyingTransform:(CGAffineTransform)transform NS_SWIFT_NAME(applying(_:));
- (PKDrawing *)drawingByAppendingDrawing:(PKDrawing *)drawing NS_SWIFT_NAME(appending(_:));
- (PKDrawing *)drawingByAppendingStrokes:(NSArray<PKStroke *> *)strokes;
@end

NS_ASSUME_NONNULL_END

#endif
