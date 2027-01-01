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

/* Internal interfaces between UIKitCore's text classes. */
#import "UIKitPrivate.h"
#import <UIKitMacHelper/UIMHTextServices.h>
#import <UIKit/UITextInputSupport.h>
#import <UIKit/UITextItem.h>
#import <objc/runtime.h>

NS_ASSUME_NONNULL_BEGIN

/* Set while -[UIView endEditing:YES] resigns a text view or field. */
FOUNDATION_EXPORT BOOL _UIKitForcingEndEditing __attribute__((visibility("hidden")));

__attribute__((visibility("hidden")))
@interface _UITextSelectionRect : UITextSelectionRect
+ (instancetype)rectWithRect:(CGRect)rect start:(BOOL)start end:(BOOL)end;
@end

__attribute__((visibility("hidden")))
@interface UITextItem (Private)
- (instancetype)_initWithType:(UITextItemContentType)type range:(NSRange)range link:(nullable NSURL *)link
		   attachment:(nullable NSTextAttachment *)attachment tag:(nullable NSString *)tag;
@end

NS_ASSUME_NONNULL_END
