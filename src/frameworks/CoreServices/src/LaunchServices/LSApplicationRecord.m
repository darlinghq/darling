/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#import <Foundation/Foundation.h>
#include <CarbonCore/MacErrors.h>
#include <LaunchServices/LSInfo.h>

@interface LSRecord : NSObject
@end

@interface LSBundleRecord : LSRecord {
	NSURL *_URL;
}
@property (nonatomic, readonly) NSURL *URL;
@property (nonatomic, readonly) NSString *bundleIdentifier;
@property (nonatomic, readonly) NSURL *executableURL;
@property (nonatomic, readonly) NSString *localizedName;
@end

@interface LSApplicationRecord : LSBundleRecord
- (instancetype)initWithURL:(NSURL *)url allowPlaceholder:(BOOL)allowPlaceholder error:(NSError **)error;
- (instancetype)initWithBundleIdentifier:(NSString *)identifier allowPlaceholder:(BOOL)allowPlaceholder error:(NSError **)error;
@end

@implementation LSRecord
@end

@implementation LSBundleRecord

@synthesize URL = _URL;

- (void)dealloc
{
	[_URL release];
	[super dealloc];
}

- (NSString *)bundleIdentifier
{
	return [[NSBundle bundleWithURL:_URL] bundleIdentifier];
}

- (NSURL *)executableURL
{
	return [[NSBundle bundleWithURL:_URL] executableURL];
}

- (NSString *)localizedName
{
	return [[_URL lastPathComponent] stringByDeletingPathExtension];
}

@end

@implementation LSApplicationRecord

- (instancetype)initWithURL:(NSURL *)url allowPlaceholder:(BOOL)allowPlaceholder error:(NSError **)error
{
	if (error)
		*error = nil;
	if (![url isFileURL]) {
		[self release];
		return nil;
	}

	// QUIRK: the URL initializer recognizes an existing .app directory, including
	// an empty one and an uppercase extension. A missing path and an existing
	// non-app path report different errors. Observed on macOS 26.7.3 (tier 2).
	// Test: tests/launchservices-application-record.m.
	BOOL directory = NO;
	NSString *path = [url path];
	BOOL exists = [[NSFileManager defaultManager] fileExistsAtPath:path isDirectory:&directory];
	if (!exists || !directory || [[path pathExtension] caseInsensitiveCompare:@"app"] != NSOrderedSame) {
		if (error) {
			OSStatus status = exists ? kLSNotAnApplicationErr : fnfErr;
			*error = [NSError errorWithDomain:NSOSStatusErrorDomain code:status userInfo:nil];
		}
		[self release];
		return nil;
	}

	self = [super init];
	if (self)
		_URL = [[NSURL alloc] initFileURLWithPath:path isDirectory:YES];
	return self;
}

- (instancetype)initWithBundleIdentifier:(NSString *)identifier allowPlaceholder:(BOOL)allowPlaceholder error:(NSError **)error
{
	if (error)
		*error = nil;
	if (!identifier) {
		[self release];
		return nil;
	}

	// The Launch Services registry currently contains installed apps only.
	CFErrorRef lookupError = NULL;
	CFArrayRef urls = LSCopyApplicationURLsForBundleIdentifier((CFStringRef)identifier, &lookupError);
	if (!urls) {
		if (error && lookupError)
			*error = [(NSError *)lookupError autorelease];
		else if (lookupError)
			CFRelease(lookupError);
		[self release];
		return nil;
	}

	self = [self initWithURL:[(NSArray *)urls firstObject] allowPlaceholder:allowPlaceholder error:error];
	CFRelease(urls);
	return self;
}

@end
