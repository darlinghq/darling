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
#ifndef UIKIT_UICELLACCESSORY_H
#define UIKIT_UICELLACCESSORY_H

#import <UIKit/UIView.h>
#import <UIKit/UIMenu.h>
#import <UIKit/UIFont.h>
#import <UIKit/UIColor.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, UICellAccessoryDisplayedState) {
	UICellAccessoryDisplayedAlways,
	UICellAccessoryDisplayedWhenEditing,
	UICellAccessoryDisplayedWhenNotEditing,
};

typedef NS_ENUM(NSInteger, UICellAccessoryPlacement) {
	UICellAccessoryPlacementLeading,
	UICellAccessoryPlacementTrailing,
};

typedef NS_ENUM(NSInteger, UICellAccessoryOutlineDisclosureStyle) {
	UICellAccessoryOutlineDisclosureStyleAutomatic,
	UICellAccessoryOutlineDisclosureStyleHeader,
	UICellAccessoryOutlineDisclosureStyleCell,
};

@class UICellAccessory;
typedef NSUInteger (^UICellAccessoryPosition)(NSArray<__kindof UICellAccessory *> *accessories);
UIKIT_EXTERN UICellAccessoryPosition UICellAccessoryPositionBeforeAccessoryOfClass(Class accessoryClass);
UIKIT_EXTERN UICellAccessoryPosition UICellAccessoryPositionAfterAccessoryOfClass(Class accessoryClass);
UIKIT_EXTERN const CGFloat UICellAccessoryStandardDimension;

@interface UICellAccessory : NSObject <NSCopying, NSSecureCoding>
@property (nonatomic) UICellAccessoryDisplayedState displayedState;
@property (nonatomic, getter=isHidden) BOOL hidden;
@property (nonatomic) CGFloat reservedLayoutWidth;
@property (nonatomic, strong, nullable) UIColor *tintColor;
- (instancetype)init NS_DESIGNATED_INITIALIZER;
- (nullable instancetype)initWithCoder:(NSCoder *)coder NS_DESIGNATED_INITIALIZER;
@end

@interface UICellAccessoryDisclosureIndicator : UICellAccessory
@end

@interface UICellAccessoryDetail : UICellAccessory
@property (nonatomic, copy, nullable) void (^actionHandler)(void);
@end

@interface UICellAccessoryCheckmark : UICellAccessory
@end

@interface UICellAccessoryDelete : UICellAccessory
@property (nonatomic, strong, nullable) UIColor *backgroundColor;
@property (nonatomic, copy, nullable) void (^actionHandler)(void);
@end

@interface UICellAccessoryInsert : UICellAccessory
@property (nonatomic, strong, nullable) UIColor *backgroundColor;
@property (nonatomic, copy, nullable) void (^actionHandler)(void);
@end

@interface UICellAccessoryReorder : UICellAccessory
@property (nonatomic) BOOL showsVerticalSeparator;
@end

@interface UICellAccessoryMultiselect : UICellAccessory
@property (nonatomic, strong, nullable) UIColor *backgroundColor;
@end

@interface UICellAccessoryOutlineDisclosure : UICellAccessory
@property (nonatomic) UICellAccessoryOutlineDisclosureStyle style;
@property (nonatomic, copy, nullable) void (^actionHandler)(void);
@end

@interface UICellAccessoryPopUpMenu : UICellAccessory
- (instancetype)initWithMenu:(UIMenu *)menu NS_DESIGNATED_INITIALIZER;
@property (nonatomic, copy, readonly) UIMenu *menu;
@property (nonatomic, copy, nullable) void (^selectedElementDidChangeHandler)(UIMenu *menu);
- (nullable instancetype)initWithCoder:(NSCoder *)coder NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;
@end

@interface UICellAccessoryLabel : UICellAccessory
- (instancetype)initWithText:(NSString *)text NS_DESIGNATED_INITIALIZER;
@property (nonatomic, copy, readonly) NSString *text;
@property (nonatomic, strong) UIFont *font;
@property (nonatomic) BOOL adjustsFontForContentSizeCategory;
- (nullable instancetype)initWithCoder:(NSCoder *)coder NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;
@end

@interface UICellAccessoryCustomView : UICellAccessory
- (instancetype)initWithCustomView:(UIView *)customView placement:(UICellAccessoryPlacement)placement NS_DESIGNATED_INITIALIZER;
@property (nonatomic, strong, readonly) UIView *customView;
@property (nonatomic, readonly) UICellAccessoryPlacement placement;
@property (nonatomic) BOOL maintainsFixedSize;
@property (nonatomic, copy, null_resettable) UICellAccessoryPosition position;
- (nullable instancetype)initWithCoder:(NSCoder *)coder NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;
@end

NS_ASSUME_NONNULL_END

#endif
