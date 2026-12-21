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

#import <IconServices/ISTagIcon.h>

@implementation ISTagIcon

@synthesize tag = _tag;

- (instancetype)initWithTag:(NSString *)tag
{
	self = [super init];
	if (self != nil) {
		_tag = [tag copy];
	}
	return self;
}

- (instancetype)init
{
	return [self initWithTag:nil];
}

- (void)dealloc
{
	[_tag release];
	[super dealloc];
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
	if (![object isKindOfClass:[ISTagIcon class]]) {
		return NO;
	}
	ISTagIcon *other = (ISTagIcon *)object;
	return (_tag == other->_tag) || (_tag != nil && [_tag isEqual:other->_tag]);
}

- (NSUInteger)hash
{
	return (_tag != nil) ? [_tag hash] ^ (NSUInteger)0x27d4eb2fU : (NSUInteger)0x165667b1U;
}

- (NSString *)description
{
	return [NSString stringWithFormat:@"<%@: %p, tag: %@>",
		NSStringFromClass([self class]), self, _tag];
}

@end
