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
#ifndef UIKIT_UITEXTFORMATTINGVIEWCONTROLLERCOMPONENT_H
#define UIKIT_UITEXTFORMATTINGVIEWCONTROLLERCOMPONENT_H

#import <Foundation/Foundation.h>
#import <UIKit/UIKitDefines.h>

NS_ASSUME_NONNULL_BEGIN

typedef NSString *UITextFormattingViewControllerComponentKey NS_TYPED_ENUM;
UIKIT_EXTERN UITextFormattingViewControllerComponentKey const UITextFormattingViewControllerFormattingStylesComponentKey;
UIKIT_EXTERN UITextFormattingViewControllerComponentKey const UITextFormattingViewControllerFontAttributesComponentKey;
UIKIT_EXTERN UITextFormattingViewControllerComponentKey const UITextFormattingViewControllerFontPickerComponentKey;
UIKIT_EXTERN UITextFormattingViewControllerComponentKey const UITextFormattingViewControllerFontSizeComponentKey;
UIKIT_EXTERN UITextFormattingViewControllerComponentKey const UITextFormattingViewControllerFontPointSizeComponentKey;
UIKIT_EXTERN UITextFormattingViewControllerComponentKey const UITextFormattingViewControllerTextAlignmentComponentKey;
UIKIT_EXTERN UITextFormattingViewControllerComponentKey const UITextFormattingViewControllerTextAlignmentAndJustificationComponentKey;
UIKIT_EXTERN UITextFormattingViewControllerComponentKey const UITextFormattingViewControllerTextIndentationComponentKey;
UIKIT_EXTERN UITextFormattingViewControllerComponentKey const UITextFormattingViewControllerLineHeightComponentKey;
UIKIT_EXTERN UITextFormattingViewControllerComponentKey const UITextFormattingViewControllerListStylesComponentKey;
UIKIT_EXTERN UITextFormattingViewControllerComponentKey const UITextFormattingViewControllerTextColorComponentKey;
UIKIT_EXTERN UITextFormattingViewControllerComponentKey const UITextFormattingViewControllerHighlightComponentKey;
UIKIT_EXTERN UITextFormattingViewControllerComponentKey const UITextFormattingViewControllerHighlightPickerComponentKey;

typedef NS_ENUM(NSInteger, UITextFormattingViewControllerComponentSize) {
	UITextFormattingViewControllerComponentSizeAutomatic = 0,
	UITextFormattingViewControllerComponentSizeMini,
	UITextFormattingViewControllerComponentSizeSmall,
	UITextFormattingViewControllerComponentSizeRegular,
	UITextFormattingViewControllerComponentSizeLarge,
	UITextFormattingViewControllerComponentSizeExtraLarge,
};

@interface UITextFormattingViewControllerComponent : NSObject <NSCopying, NSSecureCoding>
- (instancetype)initWithComponentKey:(UITextFormattingViewControllerComponentKey)componentKey
                       preferredSize:(UITextFormattingViewControllerComponentSize)preferredSize;
@property (nonatomic, readonly) UITextFormattingViewControllerComponentKey componentKey;
@property (nonatomic, readonly) UITextFormattingViewControllerComponentSize preferredSize;
@end

@interface UITextFormattingViewControllerComponentGroup : NSObject <NSCopying, NSSecureCoding>
- (instancetype)initWithComponents:(NSArray<UITextFormattingViewControllerComponent *> *)components;
@property (nonatomic, copy, readonly) NSArray<UITextFormattingViewControllerComponent *> *components;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UITEXTFORMATTINGVIEWCONTROLLERCOMPONENT_H */
