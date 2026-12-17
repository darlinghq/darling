/*
 This file is part of Darling.

 Copyright (C) 2023 Darling Team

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

#import <IconServices/ISBundleIcon.h>

@implementation ISBundleIcon

@synthesize url = _url;
@synthesize type = _type;

- (instancetype)initWithBundleURL:(NSURL *)url type:(NSString *)type
{
	self = [super init];
	if (self != nil) {
		_url = [url copy];
		_type = [type copy];
	}
	return self;
}

- (instancetype)initWithBundleURL:(NSURL *)url
{
	return [self initWithBundleURL:url type:nil];
}

- (instancetype)init
{
	return [self initWithBundleURL:nil type:nil];
}

- (void)dealloc
{
	[_url release];
	[_type release];
	[super dealloc];
}

- (NSURL *)URL
{
	return self.url;
}

- (id)copyWithZone:(NSZone *)zone
{
	(void)zone;
	return [self retain];
}

- (BOOL)isEqual:(id)object
{
	if (self == object) {
		return YES;
	}
	if (![object isKindOfClass:[ISBundleIcon class]]) {
		return NO;
	}
	ISBundleIcon *other = (ISBundleIcon *)object;
	BOOL urlsEqual = (_url == other->_url) || (_url != nil && [_url isEqual:other->_url]);
	if (!urlsEqual) {
		return NO;
	}
	return (_type == other->_type) || (_type != nil && [_type isEqual:other->_type]);
}

- (NSUInteger)hash
{
	NSUInteger urlHash = (_url != nil) ? [_url hash] : (NSUInteger)0x9e3779b1U;
	NSUInteger typeHash = (_type != nil) ? [_type hash] : (NSUInteger)0x85ebca6bU;
	NSUInteger rot = (typeHash << 13) | (typeHash >> (sizeof(NSUInteger) * 8 - 13));
	return urlHash ^ rot ^ (NSUInteger)0x517cc1b7U;
}

- (NSString *)description
{
	return [NSString stringWithFormat:@"<%@: %p, url: %@, type: %@>",
		NSStringFromClass([self class]), self, _url, _type];
}

@end
