/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef PENCILKIT_PKTOOLPICKER_H
#define PENCILKIT_PKTOOLPICKER_H

#import <UIKit/UIKit.h>
#import <PencilKit/PKInkingTool.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, PKEraserType) {
	PKEraserTypeVector,
	PKEraserTypeBitmap,
};

NS_SWIFT_NAME(PKEraserToolReference)
@interface PKEraserTool : PKTool
- (instancetype)initWithEraserType:(PKEraserType)eraserType;
@property (nonatomic, readonly) PKEraserType eraserType;
@end

NS_SWIFT_NAME(PKLassoToolReference)
@interface PKLassoTool : PKTool
- (instancetype)init;
@end

@class PKToolPicker;

@protocol PKToolPickerObserver <NSObject>
@optional
- (void)toolPickerSelectedToolDidChange:(PKToolPicker *)toolPicker;
- (void)toolPickerIsRulerActiveDidChange:(PKToolPicker *)toolPicker;
- (void)toolPickerVisibilityDidChange:(PKToolPicker *)toolPicker;
- (void)toolPickerFramesObscuredDidChange:(PKToolPicker *)toolPicker;
@end

@interface PKToolPicker : NSObject
- (instancetype)init;
- (void)addObserver:(id<PKToolPickerObserver>)observer;
- (void)removeObserver:(id<PKToolPickerObserver>)observer;
- (void)setVisible:(BOOL)visible forFirstResponder:(UIResponder *)responder;
- (CGRect)frameObscuredInView:(UIView *)view;
@property (nonatomic, strong) PKTool *selectedTool;
@property (nonatomic, getter=isRulerActive) BOOL rulerActive;
@property (nonatomic, readonly) BOOL isVisible;
@property (nonatomic) BOOL showsDrawingPolicyControls;
@property (nonatomic) UIUserInterfaceStyle overrideUserInterfaceStyle;
@property (nonatomic) UIUserInterfaceStyle colorUserInterfaceStyle;
@property (nonatomic, copy, nullable) NSString *stateAutosaveName;
@end

NS_ASSUME_NONNULL_END

#endif
