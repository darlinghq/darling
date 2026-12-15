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

// Test: tests/launchservices-records.m.
#import <LaunchServices/LSRecord.h>
#include <LaunchServices/LSInfo.h>

@interface LSRecord (Private)
- (instancetype)_initWithURL:(NSURL *)url;
@end


@implementation LSRecord
{
    NSURL *_URL;
}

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

@implementation LSApplicationRecord

static NSError *notFound(void)
{
    return [NSError errorWithDomain:NSOSStatusErrorDomain code:kLSApplicationNotFoundErr userInfo:nil];
}

- (instancetype)initWithURL:(NSURL *)url allowPlaceholder:(BOOL)allowPlaceholder error:(NSError **)outError
{
    NSBundle *bundle = [url isFileURL] ? [NSBundle bundleWithURL:url] : nil;
    NSString *packageType = [bundle objectForInfoDictionaryKey:@"CFBundlePackageType"];
    BOOL isApplication = bundle != nil && ([packageType isEqual:@"APPL"] || [[url pathExtension] isEqual:@"app"]);
    if (!isApplication)
    {
        [self release];
        if (outError)
            *outError = notFound();
        return nil;
    }
    return [self _initWithURL:[bundle bundleURL]];
}

- (instancetype)initWithBundleIdentifier:(NSString *)bundleIdentifier allowPlaceholder:(BOOL)allowPlaceholder error:(NSError **)outError
{
    CFArrayRef urls = bundleIdentifier ? LSCopyApplicationURLsForBundleIdentifier((CFStringRef) bundleIdentifier, NULL) : NULL;
    NSURL *url = [(NSArray *) urls firstObject];
    id result = url ? [self initWithURL:url allowPlaceholder:allowPlaceholder error:outError] : nil;
    if (urls)
        CFRelease(urls);
    if (!url)
    {
        [self release];
        if (outError)
            *outError = notFound();
    }
    return result;
}

- (BOOL)isPlaceholder
{
    return NO;
}

@end
