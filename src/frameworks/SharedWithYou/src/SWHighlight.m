/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <SharedWithYou/SWHighlight.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

/* Messages creates highlights on macOS. Darling has no such source, so they only come from an archive. */
@implementation SWHighlight

+ (BOOL)supportsSecureCoding
{
	return YES;
}

- (instancetype)initWithCoder: (NSCoder *)coder
{
	if ((self = [super init])) {
		_identifier = [coder decodeObjectOfClasses: [NSSet setWithObjects: [NSString class], [NSUUID class], [NSNumber class], [NSData class], nil] forKey: @"identifier"];
		_URL = [coder decodeObjectOfClass: [NSURL class] forKey: @"URL"];
		if (!_identifier || !_URL)
			return nil;
	}
	return self;
}

- (void)encodeWithCoder: (NSCoder *)coder
{
	[coder encodeObject: _identifier forKey: @"identifier"];
	[coder encodeObject: _URL forKey: @"URL"];
}

- (id)copyWithZone: (NSZone *)zone
{
	return self;
}

@end

@implementation SWCollaborationHighlight

- (instancetype)initWithCoder: (NSCoder *)coder
{
	if ((self = [super initWithCoder: coder])) {
		_collaborationIdentifier = [coder decodeObjectOfClass: [NSString class] forKey: @"collaborationIdentifier"];
		_title = [coder decodeObjectOfClass: [NSString class] forKey: @"title"];
		_creationDate = [coder decodeObjectOfClass: [NSDate class] forKey: @"creationDate"];
		NSString *type = [coder decodeObjectOfClass: [NSString class] forKey: @"contentType"];
		_contentType = type ? [UTType typeWithIdentifier: type] : nil;
		if (!_collaborationIdentifier || !_creationDate || !_contentType)
			return nil;
	}
	return self;
}

- (void)encodeWithCoder: (NSCoder *)coder
{
	[super encodeWithCoder: coder];
	[coder encodeObject: _collaborationIdentifier forKey: @"collaborationIdentifier"];
	[coder encodeObject: _title forKey: @"title"];
	[coder encodeObject: _creationDate forKey: @"creationDate"];
	[coder encodeObject: _contentType.identifier forKey: @"contentType"];
}

@end
