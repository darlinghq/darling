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
/* Only the types that UIKit's Swift API of the text formatting controller is declared on. The controller shows nothing
 * and nothing here creates a change value. */
#ifndef UIKIT_UITEXTFORMATTINGVIEWCONTROLLER_H
#define UIKIT_UITEXTFORMATTINGVIEWCONTROLLER_H

#import <UIKit/UIViewController.h>

NS_ASSUME_NONNULL_BEGIN

typedef NSString *UITextFormattingViewControllerTextList NS_TYPED_ENUM;

/* Private, and known only by its type name: the case is Darling's. */
typedef NS_ENUM(NSInteger, UITextFormattingViewControllerFormattingDescriptorAttributeState) {
	UITextFormattingViewControllerFormattingDescriptorAttributeStateUnspecified = 0,
};

@interface UITextFormattingViewController : UIViewController
@end

@interface UITextFormattingViewControllerFormattingDescriptor : NSObject
@property (nonatomic) BOOL strikethroughPresent;
@end

@interface UITextFormattingViewControllerChangeValue : NSObject
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UITEXTFORMATTINGVIEWCONTROLLER_H */
