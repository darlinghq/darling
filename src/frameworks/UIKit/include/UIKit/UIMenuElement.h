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

#ifndef UIKIT_UIMENUELEMENT_H
#define UIKIT_UIMENUELEMENT_H

#import <Foundation/Foundation.h>
#import <UIKit/UIKitDefines.h>

NS_ASSUME_NONNULL_BEGIN

@class UIImage;

typedef NS_OPTIONS(NSUInteger, UIMenuElementAttributes) {
	UIMenuElementAttributesDisabled = 1 << 0,
	UIMenuElementAttributesDestructive = 1 << 1,
	UIMenuElementAttributesHidden = 1 << 2,
	UIMenuElementAttributesKeepsMenuPresented = 1 << 3,
};

typedef NS_ENUM(NSInteger, UIMenuElementState) {
	UIMenuElementStateOff,
	UIMenuElementStateOn,
	UIMenuElementStateMixed,
};

@interface UIMenuElement : NSObject <NSCopying>
@property (nonatomic, readonly) NSString *title;
@property (nullable, nonatomic, copy) NSString *subtitle;
@property (nullable, nonatomic, readonly) UIImage *image;
@end

typedef NS_ENUM(NSInteger, UIMenuElementRepeatBehavior) {
	UIMenuElementRepeatBehaviorAutomatic = 0,
	UIMenuElementRepeatBehaviorRepeatable = 1,
	UIMenuElementRepeatBehaviorNonRepeatable = 2,
};

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIMENUELEMENT_H */
