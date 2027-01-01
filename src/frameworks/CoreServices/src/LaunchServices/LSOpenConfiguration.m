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

#import <LaunchServices/LSOpenConfiguration.h>

// Copies and archives leave frontBoardOptions out, as on macOS 26.7.3. Test: tests/src/launchservices_open_configuration.m
@implementation _LSOpenConfiguration

@synthesize sensitive = _sensitive, allowURLOverrides = _allowURLOverrides, frontBoardOptions = _frontBoardOptions;
@synthesize referrerURL = _referrerURL;

+ (BOOL)supportsSecureCoding
{
	return YES;
}

- (instancetype)init
{
	if ((self = [super init]))
		_allowURLOverrides = YES;
	return self;
}

- (void)dealloc
{
	[_frontBoardOptions release];
	[_referrerURL release];
	[super dealloc];
}

- (id)copyWithZone:(NSZone *)zone
{
	_LSOpenConfiguration *copy = [[[self class] allocWithZone:zone] init];
	copy.sensitive = self.isSensitive;
	copy.allowURLOverrides = self.allowURLOverrides;
	copy.referrerURL = self.referrerURL;
	return copy;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeBool:self.isSensitive forKey:@"sensitive"];
	[coder encodeBool:self.allowURLOverrides forKey:@"allowURLOverrides"];
	[coder encodeObject:self.referrerURL forKey:@"referrerURL"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super init])) {
		id referrer = [coder decodeObjectOfClass:[NSURL class] forKey:@"referrerURL"];
		_sensitive = [coder decodeBoolForKey:@"sensitive"];
		_allowURLOverrides = [coder decodeBoolForKey:@"allowURLOverrides"];
		// Property-list values are not checked against the class given.
		_referrerURL = [referrer isKindOfClass:[NSURL class]] ? [referrer copy] : nil;
	}
	return self;
}

@end
