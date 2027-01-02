/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <SharedWithYou/SWHighlightEvent.h>

@implementation SWHighlightChangeEvent

@synthesize highlightURL = _highlightURL;

+ (BOOL)supportsSecureCoding
{
	return YES;
}

- (instancetype)initWithHighlight: (SWHighlight *)highlight trigger: (SWHighlightChangeEventTrigger)trigger
{
	if ((self = [super init])) {
		_highlightURL = [highlight.URL copy];
		_changeEventTrigger = trigger;
	}
	return self;
}

- (instancetype)initWithCoder: (NSCoder *)coder
{
	if ((self = [super init])) {
		_highlightURL = [coder decodeObjectOfClass: [NSURL class] forKey: @"highlightURL"];
		_changeEventTrigger = [coder decodeIntegerForKey: @"changeEventTrigger"];
		if (!_highlightURL)
			return nil;
	}
	return self;
}

- (void)encodeWithCoder: (NSCoder *)coder
{
	[coder encodeObject: _highlightURL forKey: @"highlightURL"];
	[coder encodeInteger: _changeEventTrigger forKey: @"changeEventTrigger"];
}

- (id)copyWithZone: (NSZone *)zone
{
	return self;
}

@end
