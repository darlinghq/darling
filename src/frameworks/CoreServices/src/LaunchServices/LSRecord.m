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

// Tests: tests/launchservices-records.m, tests/launchservices-application-record.m.
#import "LSRecordPrivate.h"


@implementation LSRecord

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (instancetype)_initWithURL:(NSURL *)url
{
    self = [super init];
    if (self != nil)
        _URL = [url copy];
    return self;
}

- (void)dealloc
{
    [_URL release];
    [super dealloc];
}

- (NSURL *)URL
{
    return _URL;
}

- (NSData *)persistentIdentifier
{
    return nil;
}

- (id)copyWithZone:(NSZone *)zone
{
    return [self retain];
}

- (BOOL)isEqual:(id)other
{
    return [other isKindOfClass:[self class]] && [((LSRecord *) other)->_URL isEqual:_URL];
}

- (NSUInteger)hash
{
    return [_URL hash];
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeObject:_URL forKey:@"URL"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    NSURL *url = [coder decodeObjectOfClass:[NSURL class] forKey:@"URL"];
    if (url == nil)
    {
        [self release];
        return nil;
    }
    return [self _initWithURL:url];
}

@end

@implementation LSBundleRecord

+ (LSBundleRecord *)bundleRecordForCurrentProcess
{
    return [[[LSApplicationRecord alloc] initWithURL:[[NSBundle mainBundle] bundleURL] allowPlaceholder:NO error:NULL] autorelease];
}

- (instancetype)_initWithBundleURL:(NSURL *)url
{
    return [self _initWithURL:url];
}

- (NSBundle *)_bundle
{
    return [NSBundle bundleWithURL:self.URL];
}

- (NSString *)bundleIdentifier
{
    return [[self _bundle] bundleIdentifier];
}

- (NSString *)bundleVersion
{
    return [[self _bundle] objectForInfoDictionaryKey:@"CFBundleVersion"];
}

- (void)dealloc
{
    [_entitlements release];
    [super dealloc];
}

- (LSPropertyList *)entitlements
{
    @synchronized (self)
    {
        if (_entitlements == nil)
        {
            NSDictionary *dictionary = _LSCopySignedEntitlements(self.executableURL);
            _entitlements = [[LSPropertyList alloc] _initWithDictionary:dictionary];
            [dictionary release];
        }
        return _entitlements;
    }
}

- (NSURL *)executableURL
{
    return [[self _bundle] executableURL];
}

- (NSString *)minimumSystemVersion
{
    return [[self _bundle] objectForInfoDictionaryKey:@"LSMinimumSystemVersion"];
}

- (NSString *)localizedName
{
    return [[self.URL lastPathComponent] stringByDeletingPathExtension];
}

@end
