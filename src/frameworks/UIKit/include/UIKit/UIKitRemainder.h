/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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
/* Members and protocols of classes declared elsewhere. */
#ifndef UIKIT_UIKITREMAINDER_H
#define UIKIT_UIKITREMAINDER_H

#import <AppKit/NSAttributedString.h>
#import <UIKit/UIKit.h>
#import <UIKit/NSLayoutConstraint.h>

#define NSLAYOUTCONSTRAINT_EXTERN UIKIT_EXTERN
#define NSLAYOUTANCHOR_EXTERN UIKIT_EXTERN

typedef NS_ENUM(NSInteger, NSTextWritingDirection) {
	NSTextWritingDirectionEmbedding = (0 << 1),
	NSTextWritingDirectionOverride = (1 << 1),
};

static const NSStringDrawingOptions NSStringDrawingOptionsResolvesNaturalAlignmentWithBaseWritingDirection
	= (NSStringDrawingOptions)(1 << 9);

/* The margin attributes and format options only UIKit has.  GUESS: the
 * constraint engine does not yet resolve the margin attributes. */
static const NSLayoutAttribute NSLayoutAttributeLeftMargin = (NSLayoutAttribute)13;
static const NSLayoutAttribute NSLayoutAttributeRightMargin = (NSLayoutAttribute)14;
static const NSLayoutAttribute NSLayoutAttributeTopMargin = (NSLayoutAttribute)15;
static const NSLayoutAttribute NSLayoutAttributeBottomMargin = (NSLayoutAttribute)16;
static const NSLayoutAttribute NSLayoutAttributeLeadingMargin = (NSLayoutAttribute)17;
static const NSLayoutAttribute NSLayoutAttributeTrailingMargin = (NSLayoutAttribute)18;
static const NSLayoutAttribute NSLayoutAttributeCenterXWithinMargins = (NSLayoutAttribute)19;
static const NSLayoutAttribute NSLayoutAttributeCenterYWithinMargins = (NSLayoutAttribute)20;
static const NSLayoutFormatOptions NSLayoutFormatSpacingEdgeToEdge = (NSLayoutFormatOptions)(0 << 19);
static const NSLayoutFormatOptions NSLayoutFormatSpacingBaselineToBaseline = (NSLayoutFormatOptions)(1 << 19);
static const NSLayoutFormatOptions NSLayoutFormatSpacingMask = (NSLayoutFormatOptions)(1 << 19);

NS_ASSUME_NONNULL_BEGIN

@protocol UILayoutSupport <NSObject>
@property (nonatomic, readonly) CGFloat length;
@property (nonatomic, readonly, strong) NSLayoutYAxisAnchor *topAnchor;
@property (nonatomic, readonly, strong) NSLayoutYAxisAnchor *bottomAnchor;
@property (nonatomic, readonly, strong) NSLayoutDimension *heightAnchor;
@end

@protocol UIContentSizeCategoryAdjusting <NSObject>
@property (nonatomic) BOOL adjustsFontForContentSizeCategory;
@end

@protocol UIMenuLeaf <NSObject>
@property (nonatomic, copy) NSString *title;
@property (nullable, nonatomic, copy) UIImage *image;
@property (nullable, nonatomic, copy) NSString *discoverabilityTitle;
@property (nonatomic) UIMenuElementAttributes attributes;
@property (nonatomic) UIMenuElementState state;
@optional
@property (nullable, nonatomic, readonly) id sender;
@end

@protocol UIResponderStandardEditActions <NSObject>
@optional
- (void)cut:(nullable id)sender;
- (void)copy:(nullable id)sender;
- (void)paste:(nullable id)sender;
- (void)pasteAndMatchStyle:(nullable id)sender;
- (void)pasteAndGo:(nullable id)sender;
- (void)pasteAndSearch:(nullable id)sender;
- (void)newFromPasteboard:(nullable id)sender;
- (void)select:(nullable id)sender;
- (void)selectAll:(nullable id)sender;
- (void)delete:(nullable id)sender;
- (void)makeTextWritingDirectionLeftToRight:(nullable id)sender;
- (void)makeTextWritingDirectionRightToLeft:(nullable id)sender;
- (void)toggleBoldface:(nullable id)sender;
- (void)toggleItalics:(nullable id)sender;
- (void)toggleUnderline:(nullable id)sender;
- (void)increaseSize:(nullable id)sender;
- (void)decreaseSize:(nullable id)sender;
- (void)alignLeft:(nullable id)sender;
- (void)alignCenter:(nullable id)sender;
- (void)alignJustified:(nullable id)sender;
- (void)alignRight:(nullable id)sender;
- (void)find:(nullable id)sender;
- (void)findAndReplace:(nullable id)sender;
- (void)findNext:(nullable id)sender;
- (void)findPrevious:(nullable id)sender;
- (void)useSelectionForFind:(nullable id)sender;
- (void)print:(nullable id)sender;
- (void)rename:(nullable id)sender;
- (void)duplicate:(nullable id)sender;
- (void)move:(nullable id)sender;
- (void)export:(nullable id)sender;
- (void)toggleSidebar:(nullable id)sender;
@end

@protocol UILayoutGuideAspectFitting <NSObject>
/* Width over height. */
@property (nonatomic) CGFloat aspectRatio;
@end

@interface UIWindow (UIKitRemainder)
@property (nonatomic, readonly, strong) UILayoutGuide<UILayoutGuideAspectFitting> *safeAreaAspectFitLayoutGuide;
@end

@interface UICommandAlternate (UIKitRemainderCoding) <NSSecureCoding>
@end
@interface UIMenuElement (UIKitRemainderCoding) <NSSecureCoding>
@end
@interface UIFontDescriptor (UIKitRemainderCoding) <NSSecureCoding>
@end

@interface UIDeferredMenuElement (UIKitRemainder)
+ (instancetype)elementUsingFocusWithIdentifier:(UIDeferredMenuElementIdentifier)identifier shouldCacheItems:(BOOL)shouldCacheItems;
@property (nonatomic, readonly, copy) UIDeferredMenuElementIdentifier identifier;
@end

@interface UIFont (UIKitRemainder)
+ (UIFont *)systemFontOfSize:(CGFloat)fontSize weight:(UIFontWeight)weight width:(UIFontWidth)width;
@end

@interface UIButton (UIKitRemainder)
@property (nonatomic, readonly) UIBehavioralStyle behavioralStyle;
@property (nonatomic) UIBehavioralStyle preferredBehavioralStyle;
@end

@interface UILabel (UIKitRemainder)
@property (nonatomic) UIBaselineAdjustment baselineAdjustment;
@end

@interface UIScreen (UIKitRemainder)
- (UIView *)snapshotViewAfterScreenUpdates:(BOOL)afterUpdates;
@end

@interface UIContextMenuInteraction (UIKitRemainder)
- (void)updateVisibleMenuWithBlock:(NS_NOESCAPE UIMenu *(^)(UIMenu *visibleMenu))block;
@end

@interface UIImageView (UIKitRemainder)
- (void)addSymbolEffect:(id)symbolEffect options:(id)options animated:(BOOL)animated completion:(nullable UISymbolEffectCompletion)completionHandler;
- (void)removeSymbolEffectOfType:(id)symbolEffect options:(id)options animated:(BOOL)animated completion:(nullable UISymbolEffectCompletion)completionHandler;
- (void)setSymbolImage:(UIImage *)symbolImage withContentTransition:(id)transition options:(id)options completion:(nullable UISymbolEffectCompletion)completionHandler;
@end

@interface UIVibrancyEffect (UIKitRemainder)
+ (UIVibrancyEffect *)effectForBlurEffect:(UIBlurEffect *)blurEffect style:(UIVibrancyEffectStyle)style;
@end

@interface UIAction (UIKitRemainder)
+ (instancetype)captureTextFromCameraActionForResponder:(UIResponder *)responder identifier:(nullable UIActionIdentifier)identifier;
@end

@interface UIImageAsset (UIKitRemainder) <NSSecureCoding>
- (UIImage *)imageWithConfiguration:(UIImageConfiguration *)configuration;
- (void)registerImage:(UIImage *)image withConfiguration:(UIImageConfiguration *)configuration;
- (void)unregisterImageWithConfiguration:(UIImageConfiguration *)configuration;
@end

@interface UIToolTipConfiguration (UIKitRemainder)
@property (nonatomic, readonly, copy) NSString *toolTip;
@property (nonatomic, readonly) CGRect sourceRect;
@end

@interface UIEditMenuInteraction (UIKitRemainder)
@property (nullable, nonatomic, readonly, weak) id<UIEditMenuInteractionDelegate> delegate;
- (CGPoint)locationInView:(nullable UIView *)view;
- (void)updateVisibleMenuPositionAnimated:(BOOL)animated;
@end

@interface UIGraphicsRenderer (UIKitRemainderSubclass)
+ (Class)rendererContextClass;
+ (nullable CGContextRef)contextWithFormat:(UIGraphicsRendererFormat *)format CF_RETURNS_RETAINED;
+ (void)prepareCGContext:(CGContextRef)context withRendererContext:(__kindof UIGraphicsRendererContext *)rendererContext;
- (BOOL)runDrawingActions:(NS_NOESCAPE UIGraphicsDrawingActions)drawingActions
        completionActions:(nullable NS_NOESCAPE UIGraphicsDrawingActions)completionActions
                    error:(NSError **)error;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIKITREMAINDER_H */
