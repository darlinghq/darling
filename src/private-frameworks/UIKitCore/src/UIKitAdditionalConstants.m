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

/* Values as observed from a Mac Catalyst program on macOS 27.3. */
#import <Foundation/Foundation.h>
#import <UIKit/UIPointerAccessory.h>

NSString *const UIActionNewFromPasteboard = @"com.apple.action.newFromPasteboard";
NSString *const UIActionPaste = @"com.apple.action.paste";
NSString *const UIActionPasteAndGo = @"com.apple.action.pasteAndGo";
NSString *const UIActionPasteAndMatchStyle = @"com.apple.action.pasteAndMatchStyle";
NSString *const UIActionPasteAndSearch = @"com.apple.action.pasteAndSearch";
NSString *const UIContentSizeCategoryDidChangeNotification = @"UIContentSizeCategoryDidChangeNotification";
NSString *const UIContentSizeCategoryNewValueKey = @"UIContentSizeCategoryNewValueKey";
/* Not in a public header; read on macOS 26. */
NSString *const UIFlowLayoutCommonRowHorizontalAlignmentKey = @"UIFlowLayoutCommonRowHorizontalAlignmentKey";
NSString *const UIFlowLayoutLastRowHorizontalAlignmentKey = @"UIFlowLayoutLastRowHorizontalAlignmentKey";
NSString *const UIFlowLayoutRowVerticalAlignmentKey = @"UIFlowLayoutRowVerticalAlignmentKey";
NSString *const UIMenuDocument = @"com.apple.menu.document";
NSString *const UIMenuFindPanel = @"com.apple.menu.find-panel";
NSString *const UIMenuNewItem = @"com.apple.menu.new-item";
NSString *const UIMenuOpen = @"com.apple.menu.open";
NSString *const UIPointerLockStateDidChangeNotification = @"UIPointerLockStateDidChangeNotification";
NSString *const UIPointerLockStateSceneUserInfoKey = @"scene";
NSString *const UIScreenReferenceDisplayModeStatusDidChangeNotification = @"UIScreenReferenceDisplayModeStatusDidChangeNotification";
NSString *const UITextAttributeFont = @"NSFont";
NSString *const UITextAttributeTextColor = @"NSColor";
NSString *const UITextAttributeTextShadowColor = @"TextShadowColor";
NSString *const UITextAttributeTextShadowOffset = @"TextShadowOffset";
const UIPointerAccessoryPosition UIPointerAccessoryPositionBottom = {14, 3.141592653589793};
const UIPointerAccessoryPosition UIPointerAccessoryPositionBottomLeft = {14, 3.9269908169872414};
const UIPointerAccessoryPosition UIPointerAccessoryPositionBottomRight = {14, 2.356194490192345};
const UIPointerAccessoryPosition UIPointerAccessoryPositionLeft = {14, 4.71238898038469};
const UIPointerAccessoryPosition UIPointerAccessoryPositionRight = {14, 1.5707963267948966};
const UIPointerAccessoryPosition UIPointerAccessoryPositionTop = {14, 0};
const UIPointerAccessoryPosition UIPointerAccessoryPositionTopLeft = {14, 5.497787143782138};
const UIPointerAccessoryPosition UIPointerAccessoryPositionTopRight = {14, 0.7853981633974483};
