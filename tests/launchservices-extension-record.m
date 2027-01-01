// Copyright (C) 2026 Lubos Dolezel
// SPDX-License-Identifier: GPL-3.0-or-later

#import <CoreServices/CoreServices.h>
#import <Foundation/Foundation.h>
#import <objc/runtime.h>

#if !__has_include(<LaunchServices/LSRecord.h>)
@interface LSApplicationRecord : NSObject
- (instancetype)initWithURL:(NSURL *)url allowPlaceholder:(BOOL)allowPlaceholder error:(NSError **)error;
@property (nonatomic, readonly) NSURL *URL;
@property (nonatomic, readonly) NSArray *applicationExtensionRecords;
@end
#else
#import <LaunchServices/LSRecord.h>
#endif

#if !__has_include(<LaunchServices/LSRecord.h>)
@interface LSApplicationExtensionRecord : NSObject
- (instancetype)initWithURL:(NSURL *)url error:(NSError **)error;
- (instancetype)initWithBundleIdentifier:(NSString *)identifier requireValid:(BOOL)requireValid error:(NSError **)error;
@property (nonatomic, readonly) NSURL *URL;
@property (nonatomic, readonly) NSString *bundleIdentifier;
@property (nonatomic, readonly) NSString *effectiveBundleIdentifier;
@property (nonatomic, readonly) LSApplicationRecord *containingBundleRecord;
@end
#endif

static BOOL notFound(NSError *error)
{
	return [error.domain isEqualToString:NSOSStatusErrorDomain] && error.code == -10814;
}

static BOOL matches(LSApplicationExtensionRecord *record, NSURL *url, NSURL *app, NSString *identifier)
{
	return [record.URL.path isEqualToString:url.path] &&
	       [record.bundleIdentifier isEqualToString:identifier] &&
	       [record.effectiveBundleIdentifier isEqualToString:identifier] &&
	       [record.containingBundleRecord.URL.path isEqualToString:app.path];
}

static BOOL createBundle(NSURL *url, NSURL *program, NSDictionary *info)
{
	NSFileManager *files = [NSFileManager defaultManager];
	NSURL *contents = [url URLByAppendingPathComponent:@"Contents" isDirectory:YES];
	NSURL *bin = [contents URLByAppendingPathComponent:@"MacOS" isDirectory:YES];
	return [files createDirectoryAtURL:bin withIntermediateDirectories:YES attributes:nil error:NULL] &&
	       [info writeToURL:[contents URLByAppendingPathComponent:@"Info.plist"] atomically:YES] &&
	       [files copyItemAtURL:program toURL:[bin URLByAppendingPathComponent:@"Fixture"] error:NULL];
}

int main(int argc, char **argv)
{
	@autoreleasepool {
		if (argc != 2)
			return 2;
		Class cls = objc_getClass("LSApplicationExtensionRecord");
		Class appClass = objc_getClass("LSApplicationRecord");
		if (!cls || !appClass || class_getSuperclass(cls) != class_getSuperclass(appClass)) {
			puts("FAIL missing application-extension record hierarchy");
			return 1;
		}

		NSURL *root = [NSURL fileURLWithPath:@(argv[1]) isDirectory:YES];
		NSURL *program = [NSURL fileURLWithPath:@(argv[0])];
		NSURL *app = [root URLByAppendingPathComponent:@"Extension Fixture.app" isDirectory:YES];
		NSURL *plugIns = [app URLByAppendingPathComponent:@"Contents/PlugIns" isDirectory:YES];
		NSURL *extension = [plugIns URLByAppendingPathComponent:@"Fixture.appex" isDirectory:YES];
		NSURL *invalid = [plugIns URLByAppendingPathComponent:@"Invalid.appex" isDirectory:YES];
		NSString *appID = [[NSString stringWithFormat:@"org.darlinghq.extension-fixture.%@", [[NSUUID UUID] UUIDString]] lowercaseString];
		NSString *extensionID = [appID stringByAppendingString:@".extension"];
		if (!createBundle(app, program, @{@"CFBundleIdentifier":appID, @"CFBundlePackageType":@"APPL", @"CFBundleExecutable":@"Fixture"}) ||
		    !createBundle(extension, program, @{@"CFBundleIdentifier":extensionID, @"CFBundlePackageType":@"XPC!", @"CFBundleExecutable":@"Fixture",
		                                        @"NSExtension":@{@"NSExtensionPointIdentifier":@"com.apple.ui-services"}}) ||
		    !createBundle(invalid, program, @{@"CFBundleIdentifier":[appID stringByAppendingString:@".invalid"], @"CFBundlePackageType":@"XPC!", @"CFBundleExecutable":@"Fixture"}))
			return 2;

		NSError *error = nil;
		LSApplicationExtensionRecord *record = [[cls alloc] initWithURL:extension error:&error];
		if (record || !notFound(error)) {
			puts("FAIL unregistered extension");
			return 1;
		}
		if (LSRegisterURL((CFURLRef)app, true) != 0)
			return 2;
		record = [[cls alloc] initWithURL:extension error:&error];
		if (!matches(record, extension, app, extensionID) || error) {
			NSLog(@"FAIL extension URL lookup: %@", error);
			return 1;
		}
		[record release];
		for (int valid = 0; valid < 2; valid++) {
			record = [[cls alloc] initWithBundleIdentifier:extensionID requireValid:valid error:&error];
			if (!matches(record, extension, app, extensionID) || error) {
				NSLog(@"FAIL extension identifier lookup: %@", error);
				return 1;
			}
			[record release];
		}
		record = [[cls alloc] initWithURL:invalid error:&error];
		if (record || !notFound(error)) {
			puts("FAIL invalid extension");
			return 1;
		}
		LSApplicationRecord *owner = [[appClass alloc] initWithURL:app allowPlaceholder:NO error:&error];
		NSArray *extensions = [owner applicationExtensionRecords];
		if (extensions.count != 1 || !matches(extensions.firstObject, extension, app, extensionID)) {
			puts("FAIL containing application's extension list");
			return 1;
		}
		[owner release];
		puts("PASS registered application extension records");
		return 0;
	}
}
