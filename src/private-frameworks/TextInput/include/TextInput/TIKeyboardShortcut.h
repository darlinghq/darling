/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Team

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

#ifndef _TEXTINPUT_TIKEYBOARDSHORTCUT_H_
#define _TEXTINPUT_TIKEYBOARDSHORTCUT_H_

#import <Foundation/Foundation.h>

/* Intentionally omit <NSCopying> conformance to match macOS 26.1 X52 black-box behavior while still supporting -copy. */
@interface TIKeyboardShortcut : NSObject {
@private
	NSString *_keyEquivalent;
	NSUInteger _modifierFlags;
	NSString *_displayStringOverride;
}

@property (readonly, copy) NSString *keyEquivalent;
@property (readonly) NSUInteger modifierFlags;
@property (nonatomic, retain) NSString *displayStringOverride;

+ (instancetype)shortcutWithKeyEquivalent:(NSString *)keyEquivalent modifierFlags:(NSUInteger)modifierFlags;
- (instancetype)initWithKeyEquivalent:(NSString *)keyEquivalent modifierFlags:(NSUInteger)modifierFlags;
+ (instancetype)localizedKeyboardShortcut:(TIKeyboardShortcut *)shortcut forKeyboardLayout:(NSString *)keyboardLayout withAttributes:(id)attributes;

@end

#endif
