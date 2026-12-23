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

#ifndef UIKIT_UIKEY_H
#define UIKIT_UIKEY_H

#import <Foundation/Foundation.h>
#import <UIKit/UIKitDefines.h>
#import <UIKit/UIEvent.h>

NS_ASSUME_NONNULL_BEGIN

/* USB HID keyboard usage IDs (HID Usage Tables, page 0x07), as UIKit names them.
 * Only the members UIKit maps from a hardware keyboard so far are listed. */
typedef NS_ENUM(CFIndex, UIKeyboardHIDUsage) {
	UIKeyboardHIDUsageKeyboardErrorRollOver = 0x01,
	UIKeyboardHIDUsageKeyboardA = 0x04,
	UIKeyboardHIDUsageKeyboardZ = 0x1D,
	UIKeyboardHIDUsageKeyboard1 = 0x1E,
	UIKeyboardHIDUsageKeyboard0 = 0x27,
	UIKeyboardHIDUsageKeyboardReturnOrEnter = 0x28,
	UIKeyboardHIDUsageKeyboardEscape = 0x29,
	UIKeyboardHIDUsageKeyboardDeleteOrBackspace = 0x2A,
	UIKeyboardHIDUsageKeyboardTab = 0x2B,
	UIKeyboardHIDUsageKeyboardSpacebar = 0x2C,
	UIKeyboardHIDUsageKeyboardHyphen = 0x2D,
	UIKeyboardHIDUsageKeyboardEqualSign = 0x2E,
	UIKeyboardHIDUsageKeyboardOpenBracket = 0x2F,
	UIKeyboardHIDUsageKeyboardCloseBracket = 0x30,
	UIKeyboardHIDUsageKeyboardBackslash = 0x31,
	UIKeyboardHIDUsageKeyboardSemicolon = 0x33,
	UIKeyboardHIDUsageKeyboardQuote = 0x34,
	UIKeyboardHIDUsageKeyboardGraveAccentAndTilde = 0x35,
	UIKeyboardHIDUsageKeyboardComma = 0x36,
	UIKeyboardHIDUsageKeyboardPeriod = 0x37,
	UIKeyboardHIDUsageKeyboardSlash = 0x38,
	UIKeyboardHIDUsageKeyboardCapsLock = 0x39,
	UIKeyboardHIDUsageKeyboardF1 = 0x3A,
	UIKeyboardHIDUsageKeyboardF12 = 0x45,
	UIKeyboardHIDUsageKeyboardHome = 0x4A,
	UIKeyboardHIDUsageKeyboardPageUp = 0x4B,
	UIKeyboardHIDUsageKeyboardDeleteForward = 0x4C,
	UIKeyboardHIDUsageKeyboardEnd = 0x4D,
	UIKeyboardHIDUsageKeyboardPageDown = 0x4E,
	UIKeyboardHIDUsageKeyboardRightArrow = 0x4F,
	UIKeyboardHIDUsageKeyboardLeftArrow = 0x50,
	UIKeyboardHIDUsageKeyboardDownArrow = 0x51,
	UIKeyboardHIDUsageKeyboardUpArrow = 0x52,
	UIKeyboardHIDUsageKeyboardLeftControl = 0xE0,
	UIKeyboardHIDUsageKeyboardLeftShift = 0xE1,
	UIKeyboardHIDUsageKeyboardLeftAlt = 0xE2,
	UIKeyboardHIDUsageKeyboardLeftGUI = 0xE3,
	UIKeyboardHIDUsageKeyboardRightControl = 0xE4,
	UIKeyboardHIDUsageKeyboardRightShift = 0xE5,
	UIKeyboardHIDUsageKeyboardRightAlt = 0xE6,
	UIKeyboardHIDUsageKeyboardRightGUI = 0xE7,
};

@interface UIKey : NSObject <NSCopying>
@property (nonatomic, readonly) NSString *characters;
@property (nonatomic, readonly) NSString *charactersIgnoringModifiers;
@property (nonatomic, readonly) UIKeyModifierFlags modifierFlags;
@property (nonatomic, readonly) UIKeyboardHIDUsage keyCode;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIKEY_H */
