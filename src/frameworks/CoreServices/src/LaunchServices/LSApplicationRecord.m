/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#import <Foundation/Foundation.h>
#include <CarbonCore/MacErrors.h>
#include <LaunchServices/LSInfo.h>
#import "LSDatabase.h"

@interface LSRecord : NSObject
@end

@interface LSBundleRecord : LSRecord {
	NSURL *_URL;
}
@property (nonatomic, readonly) NSURL *URL;
@property (nonatomic, readonly) NSString *bundleIdentifier;
@property (nonatomic, readonly) NSURL *executableURL;
@property (nonatomic, readonly) NSString *localizedName;
- (instancetype)_initWithBundleURL:(NSURL *)url;
@end

@interface LSApplicationRecord : LSBundleRecord
- (instancetype)initWithURL:(NSURL *)url allowPlaceholder:(BOOL)allowPlaceholder error:(NSError **)error;
- (instancetype)initWithBundleIdentifier:(NSString *)identifier allowPlaceholder:(BOOL)allowPlaceholder error:(NSError **)error;
@end

@interface LSApplicationExtensionRecord : LSBundleRecord {
	LSApplicationRecord *_containingBundleRecord;
}
@property (nonatomic, readonly) LSApplicationRecord *containingBundleRecord;
@property (nonatomic, readonly) NSString *effectiveBundleIdentifier;
- (instancetype)_initWithExtensionURL:(NSURL *)url containingApplication:(LSApplicationRecord *)application;
- (instancetype)initWithURL:(NSURL *)url error:(NSError **)error;
- (instancetype)initWithURL:(NSURL *)url requireValid:(BOOL)requireValid error:(NSError **)error;
- (instancetype)initWithBundleIdentifier:(NSString *)identifier error:(NSError **)error;
- (instancetype)initWithBundleIdentifier:(NSString *)identifier requireValid:(BOOL)requireValid error:(NSError **)error;
@end

static BOOL isRegisteredApplication(NSBundle *bundle)
{
	if (!bundle.bundleIdentifier)
		return NO;
	NSArray *urls = (NSArray *)LSCopyApplicationURLsForBundleIdentifier((CFStringRef)bundle.bundleIdentifier, NULL);
	NSString *path = bundle.bundleURL.path.stringByStandardizingPath;
	BOOL found = NO;
	for (NSURL *url in urls) {
		if ([url.path.stringByStandardizingPath isEqualToString:path]) {
			found = YES;
			break;
		}
	}
	[urls release];
	return found;
}

static NSBundle *extensionBundleAtURL(NSURL *url, NSURL *plugInsURL)
{
	NSString *path = url.path.stringByStandardizingPath;
	if (!path || !plugInsURL || [[path pathExtension] caseInsensitiveCompare:@"appex"] != NSOrderedSame)
		return nil;
	NSString *resolvedParent = path.stringByResolvingSymlinksInPath.stringByDeletingLastPathComponent;
	if (![resolvedParent isEqualToString:plugInsURL.path.stringByResolvingSymlinksInPath])
		return nil;

	NSBundle *bundle = [NSBundle bundleWithURL:url];
	id extension = [bundle objectForInfoDictionaryKey:@"NSExtension"];
	id point = [extension isKindOfClass:[NSDictionary class]] ? extension[@"NSExtensionPointIdentifier"] : nil;
	if (![point isKindOfClass:[NSString class]] || ![point length] || ![bundle.bundleIdentifier length] || !bundle.executableURL)
		return nil;
	return bundle;
}

static NSArray *applicationExtensionBundles(NSBundle *application)
{
	NSURL *plugInsURL = application.builtInPlugInsURL;
	if (!plugInsURL)
		return @[];
	NSArray *urls = [[NSFileManager defaultManager] contentsOfDirectoryAtURL:plugInsURL
	                                           includingPropertiesForKeys:nil options:0 error:NULL];
	NSMutableArray *bundles = [NSMutableArray array];
	for (NSURL *url in urls) {
		NSBundle *extension = extensionBundleAtURL(url, plugInsURL);
		if (extension)
			[bundles addObject:extension];
	}
	return bundles;
}

@implementation LSRecord
@end

@implementation LSBundleRecord

@synthesize URL = _URL;

- (instancetype)_initWithBundleURL:(NSURL *)url
{
	self = [super init];
	if (self)
		_URL = [url copy];
	return self;
}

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

	return [super _initWithBundleURL:[NSURL fileURLWithPath:path isDirectory:YES]];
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

- (NSArray *)applicationExtensionRecords
{
	// Use the registration of the containing app as the source of membership.
	NSBundle *application = [NSBundle bundleWithURL:self.URL];
	if (!isRegisteredApplication(application))
		return @[];

	NSMutableArray *records = [NSMutableArray array];
	for (NSBundle *extension in applicationExtensionBundles(application)) {
		LSApplicationExtensionRecord *record = [[LSApplicationExtensionRecord alloc]
		    _initWithExtensionURL:extension.bundleURL containingApplication:self];
		if (record)
			[records addObject:record];
		[record release];
	}
	return records;
}

@end

@implementation LSApplicationExtensionRecord

@synthesize containingBundleRecord = _containingBundleRecord;

- (instancetype)_initWithExtensionURL:(NSURL *)url containingApplication:(LSApplicationRecord *)application
{
	self = [super _initWithBundleURL:url];
	if (self)
		_containingBundleRecord = [application retain];
	return self;
}

- (void)dealloc
{
	[_containingBundleRecord release];
	[super dealloc];
}

- (NSString *)effectiveBundleIdentifier
{
	return self.bundleIdentifier;
}

- (instancetype)initWithURL:(NSURL *)url error:(NSError **)error
{
	return [self initWithURL:url requireValid:YES error:error];
}

- (instancetype)initWithBundleIdentifier:(NSString *)identifier error:(NSError **)error
{
	return [self initWithBundleIdentifier:identifier requireValid:YES error:error];
}

- (instancetype)initWithURL:(NSURL *)url requireValid:(BOOL)requireValid error:(NSError **)error
{
	if (error)
		*error = nil;
	if (url.isFileURL) {
		NSString *plugInsPath = url.path.stringByStandardizingPath.stringByDeletingLastPathComponent;
		NSString *root = plugInsPath.stringByDeletingLastPathComponent;
		if ([root.lastPathComponent isEqualToString:@"Contents"])
			root = root.stringByDeletingLastPathComponent;
		NSBundle *application = [NSBundle bundleWithPath:root];
		NSURL *plugInsURL = application.builtInPlugInsURL;
		if ([plugInsURL.path.stringByStandardizingPath isEqualToString:plugInsPath] && isRegisteredApplication(application)) {
			NSBundle *extension = extensionBundleAtURL(url, plugInsURL);
			if (extension) {
				LSApplicationRecord *owner = [[[LSApplicationRecord alloc] _initWithBundleURL:application.bundleURL] autorelease];
				return [self _initWithExtensionURL:extension.bundleURL containingApplication:owner];
			}
		}
	}

	// QUIRK: unregistered extension URLs, even existing .appex bundles,
	// report kLSApplicationNotFoundErr for either flag on macOS 26.7.3
	// (tier 2). Test: tests/launchservices-extension-record.m.
	if (error)
		*error = [NSError errorWithDomain:NSOSStatusErrorDomain code:kLSApplicationNotFoundErr userInfo:nil];
	[self release];
	return nil;
}

- (instancetype)initWithBundleIdentifier:(NSString *)identifier requireValid:(BOOL)requireValid error:(NSError **)error
{
	if (error)
		*error = nil;
	// Snapshot registered paths under the registry lock. Bundle inspection can
	// touch the filesystem and must happen outside that lock.
	NSMutableArray *paths = [NSMutableArray array];
	LSDatabaseRef queue = getDatabaseQueue();
	if ([identifier length] && queue) {
		LS_IN_DATABASE(queue, db) {
			FMResultSet *rows = [db executeQuery:@"select path from bundle where package_type='APPL' order by id"];
			while ([rows next]) {
				NSString *path = [rows stringForColumn:@"path"];
				if (path)
					[paths addObject:path];
			}
			[rows close];
		} LS_END_DATABASE;
	}
	for (NSString *path in paths) {
		NSBundle *application = [NSBundle bundleWithPath:path];
		for (NSBundle *extension in applicationExtensionBundles(application)) {
			if ([extension.bundleIdentifier isEqualToString:identifier]) {
				LSApplicationRecord *owner = [[[LSApplicationRecord alloc] _initWithBundleURL:application.bundleURL] autorelease];
				return [self _initWithExtensionURL:extension.bundleURL containingApplication:owner];
			}
		}
	}
	if (error)
		*error = [NSError errorWithDomain:NSOSStatusErrorDomain code:kLSApplicationNotFoundErr userInfo:nil];
	[self release];
	return nil;
}

@end
