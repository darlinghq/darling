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
#ifndef UIKIT_UIPICKERCONTROLLERS_H
#define UIKIT_UIPICKERCONTROLLERS_H

#import <UIKit/UIViewController.h>
#import <UIKit/UIControl.h>
#import <UIKit/UIColor.h>
#import <UIKit/UIFont.h>

NS_ASSUME_NONNULL_BEGIN

@class UIColorPickerViewController, UIFontPickerViewController;

@protocol UIColorPickerViewControllerDelegate <NSObject>
@optional
- (void)colorPickerViewControllerDidSelectColor:(UIColorPickerViewController *)viewController;
- (void)colorPickerViewController:(UIColorPickerViewController *)viewController didSelectColor:(UIColor *)color continuously:(BOOL)continuously;
- (void)colorPickerViewControllerDidFinish:(UIColorPickerViewController *)viewController;
@end

@interface UIColorPickerViewController : UIViewController
@property (nullable, nonatomic, weak) id<UIColorPickerViewControllerDelegate> delegate;
@property (nonatomic, strong) UIColor *selectedColor;
@property (nonatomic) BOOL supportsAlpha;
/* The colour panel has no eyedropper and no extended range; the values are kept. */
@property (nonatomic) BOOL supportsEyedropper;
@property (nonatomic) CGFloat maximumLinearExposure;
@end

@interface UIColorWell : UIControl
@property (nullable, nonatomic, copy) NSString *title;
@property (nonatomic) BOOL supportsAlpha;
@property (nullable, nonatomic, strong) UIColor *selectedColor;
@property (nonatomic) BOOL supportsEyedropper;
@property (nonatomic) CGFloat maximumLinearExposure;
@end

@interface UIFontPickerViewControllerConfiguration : NSObject <NSCopying>
@property (nonatomic) BOOL includeFaces;
@property (nonatomic) BOOL displayUsingSystemFont;
@property (nonatomic) UIFontDescriptorSymbolicTraits filteredTraits;
@property (nullable, nonatomic, copy) NSPredicate *filteredLanguagesPredicate;
+ (nullable NSPredicate *)filterPredicateForFilteredLanguages:(NSArray<NSString *> *)filteredLanguages;
@end

@protocol UIFontPickerViewControllerDelegate <NSObject>
@optional
- (void)fontPickerViewControllerDidCancel:(UIFontPickerViewController *)viewController;
- (void)fontPickerViewControllerDidPickFont:(UIFontPickerViewController *)viewController;
@end

@interface UIFontPickerViewController : UIViewController
- (instancetype)initWithConfiguration:(UIFontPickerViewControllerConfiguration *)configuration;
@property (nonatomic, readonly, copy) UIFontPickerViewControllerConfiguration *configuration;
@property (nullable, nonatomic, weak) id<UIFontPickerViewControllerDelegate> delegate;
@property (nullable, nonatomic, strong) UIFontDescriptor *selectedFontDescriptor;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIPICKERCONTROLLERS_H */
