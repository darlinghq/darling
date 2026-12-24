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
#ifndef UIKIT_UIACCESSIBILITYCUSTOMROTOR_H
#define UIKIT_UIACCESSIBILITYCUSTOMROTOR_H

#import <Foundation/Foundation.h>
#import <UIKit/UIKitDefines.h>
#import <UIKit/UITextInput.h>

NS_ASSUME_NONNULL_BEGIN

@class UIAccessibilityCustomRotor, UIAccessibilityCustomRotorItemResult, UIAccessibilityCustomRotorSearchPredicate;

typedef NS_ENUM(NSInteger, UIAccessibilityCustomRotorDirection) {
	UIAccessibilityCustomRotorDirectionPrevious,
	UIAccessibilityCustomRotorDirectionNext,
};

typedef NS_ENUM(NSInteger, UIAccessibilityCustomSystemRotorType) {
	UIAccessibilityCustomSystemRotorTypeNone = 0,
	UIAccessibilityCustomSystemRotorTypeLink,
	UIAccessibilityCustomSystemRotorTypeVisitedLink,
	UIAccessibilityCustomSystemRotorTypeHeading,
	UIAccessibilityCustomSystemRotorTypeHeadingLevel1,
	UIAccessibilityCustomSystemRotorTypeHeadingLevel2,
	UIAccessibilityCustomSystemRotorTypeHeadingLevel3,
	UIAccessibilityCustomSystemRotorTypeHeadingLevel4,
	UIAccessibilityCustomSystemRotorTypeHeadingLevel5,
	UIAccessibilityCustomSystemRotorTypeHeadingLevel6,
	UIAccessibilityCustomSystemRotorTypeBoldText,
	UIAccessibilityCustomSystemRotorTypeItalicText,
	UIAccessibilityCustomSystemRotorTypeUnderlineText,
	UIAccessibilityCustomSystemRotorTypeMisspelledWord,
	UIAccessibilityCustomSystemRotorTypeImage,
	UIAccessibilityCustomSystemRotorTypeTextField,
	UIAccessibilityCustomSystemRotorTypeTable,
	UIAccessibilityCustomSystemRotorTypeList,
	UIAccessibilityCustomSystemRotorTypeLandmark,
};

typedef UIAccessibilityCustomRotorItemResult *_Nullable (^UIAccessibilityCustomRotorSearch)(UIAccessibilityCustomRotorSearchPredicate *predicate);
typedef NSArray<UIAccessibilityCustomRotor *> *_Nullable (^AXCustomRotorsReturnBlock)(void);

@interface NSObject (UIAccessibilityCustomRotor)
@property (nonatomic, retain, nullable) NSArray<UIAccessibilityCustomRotor *> *accessibilityCustomRotors;
@property (nullable, nonatomic, copy) AXCustomRotorsReturnBlock accessibilityCustomRotorsBlock;
@end

@interface UIAccessibilityCustomRotorSearchPredicate : NSObject
@property (nonatomic, retain) UIAccessibilityCustomRotorItemResult *currentItem;
@property (nonatomic) UIAccessibilityCustomRotorDirection searchDirection;
@end

@interface UIAccessibilityCustomRotor : NSObject
- (instancetype)initWithName:(NSString *)name itemSearchBlock:(UIAccessibilityCustomRotorSearch)itemSearchBlock;
- (instancetype)initWithAttributedName:(NSAttributedString *)attributedName itemSearchBlock:(UIAccessibilityCustomRotorSearch)itemSearchBlock;
- (instancetype)initWithSystemType:(UIAccessibilityCustomSystemRotorType)type itemSearchBlock:(UIAccessibilityCustomRotorSearch)itemSearchBlock;
@property (nonatomic, copy) NSString *name;
@property (nonatomic, copy) NSAttributedString *attributedName;
@property (nonatomic, copy) UIAccessibilityCustomRotorSearch itemSearchBlock;
@property (nonatomic, readonly) UIAccessibilityCustomSystemRotorType systemRotorType;
@end

@interface UIAccessibilityCustomRotorItemResult : NSObject
- (instancetype)initWithTargetElement:(id<NSObject>)targetElement targetRange:(nullable UITextRange *)targetRange;
@property (nonatomic, weak) id<NSObject> targetElement;
@property (nullable, nonatomic, retain) UITextRange *targetRange;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIACCESSIBILITYCUSTOMROTOR_H */
