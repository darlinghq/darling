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

#import <TextInput/TIKeyboardShortcut.h>
#import <darling-stub-forwarding.h>

@implementation TIKeyboardShortcut

@synthesize keyEquivalent = _keyEquivalent;
@synthesize modifierFlags = _modifierFlags;
@synthesize displayStringOverride = _displayStringOverride;

+ (instancetype)shortcutWithKeyEquivalent:(NSString *)keyEquivalent modifierFlags:(NSUInteger)modifierFlags
{
	return [[[self alloc] initWithKeyEquivalent:keyEquivalent modifierFlags:modifierFlags] autorelease];
}

- (instancetype)initWithKeyEquivalent:(NSString *)keyEquivalent modifierFlags:(NSUInteger)modifierFlags
{
	self = [super init];
	if (self != nil) {
		_keyEquivalent = [keyEquivalent copy];
		_modifierFlags = modifierFlags;
	}
	return self;
}

+ (instancetype)localizedKeyboardShortcut:(TIKeyboardShortcut *)shortcut forKeyboardLayout:(NSString *)keyboardLayout withAttributes:(id)attributes
{
	(void)attributes;
	if (keyboardLayout != nil && ![keyboardLayout isKindOfClass:[NSString class]]) {
		[NSException raise:NSInvalidArgumentException format:@"Invalid keyboardLayout class: %@", [keyboardLayout class]];
	}
	if (shortcut == nil) {
		return [self shortcutWithKeyEquivalent:nil modifierFlags:0];
	}
	return [self shortcutWithKeyEquivalent:shortcut.keyEquivalent modifierFlags:shortcut.modifierFlags];
}

- (id)copyWithZone:(NSZone *)zone
{
	TIKeyboardShortcut *copy = [[[self class] allocWithZone:zone] initWithKeyEquivalent:_keyEquivalent modifierFlags:_modifierFlags];
	[copy setDisplayStringOverride:_displayStringOverride];
	return copy;
}

- (BOOL)isEqual:(id)other
{
	if (self == other) {
		return YES;
	}
	if (![other isKindOfClass:[TIKeyboardShortcut class]]) {
		return NO;
	}
	TIKeyboardShortcut *o = (TIKeyboardShortcut *)other;
	return _modifierFlags == o->_modifierFlags &&
	       (_keyEquivalent == o->_keyEquivalent || [_keyEquivalent isEqualToString:o->_keyEquivalent]);
}

- (NSUInteger)hash
{
	return [_keyEquivalent hash] ^ _modifierFlags;
}

- (void)dealloc
{
	[_keyEquivalent release];
	[_displayStringOverride release];
	[super dealloc];
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
	return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
	DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
	return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
	DarlingStubForwardInvocation(self, anInvocation);
}

@end
