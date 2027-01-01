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
#import "UIKitPrivate.h"

@implementation UIEvent {
	UIEventType _type;
	NSTimeInterval _timestamp;
	UIKeyModifierFlags _modifierFlags;
	UIEventButtonMask _buttonMask;
	NSSet<UITouch *> *_touches;
}

- (instancetype)_initWithType:(UIEventType)type timestamp:(NSTimeInterval)timestamp
                modifierFlags:(UIKeyModifierFlags)flags buttonMask:(UIEventButtonMask)mask
{
	if ((self = [super init])) {
		_type = type;
		_timestamp = timestamp;
		_modifierFlags = flags;
		_buttonMask = mask;
	}
	return self;
}

- (void)_setTouches:(NSSet<UITouch *> *)touches
{
	_touches = [touches copy];
}

- (UIEventType)type { return _type; }
- (UIEventSubtype)subtype { return UIEventSubtypeNone; }
- (NSTimeInterval)timestamp { return _timestamp; }
- (UIKeyModifierFlags)modifierFlags { return _modifierFlags; }
- (UIEventButtonMask)buttonMask { return _buttonMask; }

- (NSSet<UITouch *> *)allTouches
{
	return _type == UIEventTypeTouches ? (_touches ?: [NSSet set]) : nil;
}

- (NSSet<UITouch *> *)touchesForWindow:(UIWindow *)window
{
	NSMutableSet *result = [NSMutableSet set];
	for (UITouch *touch in _touches)
		if ([touch window] == window)
			[result addObject:touch];
	return result;
}

- (NSSet<UITouch *> *)touchesForView:(UIView *)view
{
	NSMutableSet *result = [NSMutableSet set];
	for (UITouch *touch in _touches)
		if ([touch view] == view)
			[result addObject:touch];
	return result;
}

@end

@implementation UIPressesEvent {
	NSSet<UIPress *> *_presses;
}

- (void)_setPresses:(NSSet<UIPress *> *)presses
{
	_presses = [presses copy];
}

- (NSSet<UIPress *> *)allPresses
{
	return _presses ?: [NSSet set];
}

@end

@implementation UITouch {
	NSTimeInterval _timestamp;
	UITouchPhase _phase;
	NSUInteger _tapCount;
	UIWindow *_window;
	UIView *_view;
	CGPoint _location;          /* window coordinates */
	CGPoint _previousLocation;
	CGPoint _startLocation;
}

- (instancetype)_initWithWindow:(UIWindow *)window view:(UIView *)view location:(CGPoint)location
                      timestamp:(NSTimeInterval)timestamp tapCount:(NSUInteger)tapCount
{
	if ((self = [super init])) {
		_window = window;
		_view = view;
		_location = _previousLocation = _startLocation = location;
		_timestamp = timestamp;
		_tapCount = tapCount;
		_phase = UITouchPhaseBegan;
	}
	return self;
}

- (void)_updatePhase:(UITouchPhase)phase location:(CGPoint)location timestamp:(NSTimeInterval)timestamp
{
	_previousLocation = _location;
	_location = location;
	_phase = phase;
	_timestamp = timestamp;
}

- (void)_setPhase:(UITouchPhase)phase { _phase = phase; }
- (CGPoint)_startLocation { return _startLocation; }

- (NSTimeInterval)timestamp { return _timestamp; }
- (UITouchPhase)phase { return _phase; }
- (NSUInteger)tapCount { return _tapCount; }
/* A mouse is reported as a direct touch, which is what UIKit does for an
 * application that does not opt into indirect pointer events. */
- (UITouchType)type { return UITouchTypeDirect; }
- (CGFloat)majorRadius { return 0; }
- (CGFloat)force { return 0; }
- (CGFloat)maximumPossibleForce { return 0; }
- (UIWindow *)window { return _window; }
- (UIView *)view { return _view; }

- (CGPoint)locationInView:(UIView *)view
{
	return view != nil ? [view convertPoint:_location fromView:_window] : _location;
}

- (CGPoint)previousLocationInView:(UIView *)view
{
	return view != nil ? [view convertPoint:_previousLocation fromView:_window] : _previousLocation;
}

@end

@implementation UIPress {
	NSTimeInterval _timestamp;
	UIPressPhase _phase;
	UIPressType _type;
	UIWindow *_window;
	UIResponder *_responder;
	UIKey *_key;
}

- (instancetype)_initWithKey:(UIKey *)key type:(UIPressType)type phase:(UIPressPhase)phase
                      window:(UIWindow *)window responder:(UIResponder *)responder
                   timestamp:(NSTimeInterval)timestamp
{
	if ((self = [super init])) {
		_key = key;
		_type = type;
		_phase = phase;
		_window = window;
		_responder = responder;
		_timestamp = timestamp;
	}
	return self;
}

- (NSTimeInterval)timestamp { return _timestamp; }
- (UIPressPhase)phase { return _phase; }
- (UIPressType)type { return _type; }
- (UIWindow *)window { return _window; }
- (UIResponder *)responder { return _responder; }
- (CGFloat)force { return _phase == UIPressPhaseEnded || _phase == UIPressPhaseCancelled ? 0 : 1; }
- (UIKey *)key { return _key; }

@end

@implementation UIKey {
	NSString *_characters;
	NSString *_charactersIgnoringModifiers;
	UIKeyModifierFlags _modifierFlags;
	UIKeyboardHIDUsage _keyCode;
}

- (instancetype)_initWithCharacters:(NSString *)characters charactersIgnoringModifiers:(NSString *)ignoring
                      modifierFlags:(UIKeyModifierFlags)flags keyCode:(UIKeyboardHIDUsage)keyCode
{
	if ((self = [super init])) {
		_characters = [characters copy] ?: @"";
		_charactersIgnoringModifiers = [ignoring copy] ?: @"";
		_modifierFlags = flags;
		_keyCode = keyCode;
	}
	return self;
}

- (id)copyWithZone:(NSZone *)zone
{
	return self;
}

- (NSString *)characters { return _characters; }
- (NSString *)charactersIgnoringModifiers { return _charactersIgnoringModifiers; }
- (UIKeyModifierFlags)modifierFlags { return _modifierFlags; }
- (UIKeyboardHIDUsage)keyCode { return _keyCode; }

@end

/* Mac virtual key codes (the ANSI layout positions of Carbon's kVK_ANSI_*
 * constants in HIToolbox's Events.h) to HID keyboard usages. */
UIKeyboardHIDUsage _UIKitHIDUsageForMacKeyCode(unsigned short keyCode)
{
	static const uint8_t table[128] = {
		[0x00] = 0x04 /* A */, [0x0B] = 0x05 /* B */, [0x08] = 0x06 /* C */, [0x02] = 0x07 /* D */,
		[0x0E] = 0x08 /* E */, [0x03] = 0x09 /* F */, [0x05] = 0x0A /* G */, [0x04] = 0x0B /* H */,
		[0x22] = 0x0C /* I */, [0x26] = 0x0D /* J */, [0x28] = 0x0E /* K */, [0x25] = 0x0F /* L */,
		[0x2E] = 0x10 /* M */, [0x2D] = 0x11 /* N */, [0x1F] = 0x12 /* O */, [0x23] = 0x13 /* P */,
		[0x0C] = 0x14 /* Q */, [0x0F] = 0x15 /* R */, [0x01] = 0x16 /* S */, [0x11] = 0x17 /* T */,
		[0x20] = 0x18 /* U */, [0x09] = 0x19 /* V */, [0x0D] = 0x1A /* W */, [0x07] = 0x1B /* X */,
		[0x10] = 0x1C /* Y */, [0x06] = 0x1D /* Z */,
		[0x12] = 0x1E /* 1 */, [0x13] = 0x1F /* 2 */, [0x14] = 0x20 /* 3 */, [0x15] = 0x21 /* 4 */,
		[0x17] = 0x22 /* 5 */, [0x16] = 0x23 /* 6 */, [0x1A] = 0x24 /* 7 */, [0x1C] = 0x25 /* 8 */,
		[0x19] = 0x26 /* 9 */, [0x1D] = 0x27 /* 0 */,
		[0x24] = 0x28 /* Return */, [0x35] = 0x29 /* Escape */, [0x33] = 0x2A /* Delete */,
		[0x30] = 0x2B /* Tab */, [0x31] = 0x2C /* Space */, [0x1B] = 0x2D /* - */, [0x18] = 0x2E /* = */,
		[0x21] = 0x2F /* [ */, [0x1E] = 0x30 /* ] */, [0x2A] = 0x31 /* \ */, [0x29] = 0x33 /* ; */,
		[0x27] = 0x34 /* ' */, [0x32] = 0x35 /* ` */, [0x2B] = 0x36 /* , */, [0x2F] = 0x37 /* . */,
		[0x2C] = 0x38 /* / */, [0x39] = 0x39 /* Caps Lock */,
		[0x7A] = 0x3A /* F1 */, [0x78] = 0x3B /* F2 */, [0x63] = 0x3C /* F3 */, [0x76] = 0x3D /* F4 */,
		[0x60] = 0x3E /* F5 */, [0x61] = 0x3F /* F6 */, [0x62] = 0x40 /* F7 */, [0x64] = 0x41 /* F8 */,
		[0x65] = 0x42 /* F9 */, [0x6D] = 0x43 /* F10 */, [0x67] = 0x44 /* F11 */, [0x6F] = 0x45 /* F12 */,
		[0x73] = 0x4A /* Home */, [0x74] = 0x4B /* Page Up */, [0x75] = 0x4C /* Forward Delete */,
		[0x77] = 0x4D /* End */, [0x79] = 0x4E /* Page Down */, [0x7C] = 0x4F /* Right */,
		[0x7B] = 0x50 /* Left */, [0x7D] = 0x51 /* Down */, [0x7E] = 0x52 /* Up */,
		[0x3B] = 0xE0 /* Control */, [0x38] = 0xE1 /* Shift */, [0x3A] = 0xE2 /* Option */,
		[0x37] = 0xE3 /* Command */, [0x3E] = 0xE4 /* Right Control */, [0x3C] = 0xE5 /* Right Shift */,
		[0x3D] = 0xE6 /* Right Option */, [0x36] = 0xE7 /* Right Command */,
	};
	return keyCode < 128 ? (UIKeyboardHIDUsage)table[keyCode] : 0;
}
