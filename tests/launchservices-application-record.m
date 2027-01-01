// Copyright (C) 2026 Lubos Dolezel
// SPDX-License-Identifier: GPL-3.0-or-later

#import <CoreServices/CoreServices.h>
#import <Foundation/Foundation.h>
#import <objc/runtime.h>

#if !__has_include(<LaunchServices/LSRecord.h>)
@interface LSApplicationRecord : NSObject
- (instancetype)initWithURL:(NSURL *)url allowPlaceholder:(BOOL)allowPlaceholder error:(NSError **)error;
- (instancetype)initWithBundleIdentifier:(NSString *)identifier allowPlaceholder:(BOOL)allowPlaceholder error:(NSError **)error;
@property (nonatomic, readonly) NSURL *URL;
@property (nonatomic, readonly) NSString *bundleIdentifier;
@property (nonatomic, readonly) NSURL *executableURL;
@property (nonatomic, readonly) NSString *localizedName;
@end
#else
#import <LaunchServices/LSRecord.h>
#endif

static int failures;

static void reportCheck(BOOL condition, const char *description)
{
	printf("%s %s\n", condition ? "PASS" : "FAIL", description);
	failures += !condition;
}

static BOOL hasStatus(NSError *error, NSInteger status)
{
	return [error.domain isEqualToString:NSOSStatusErrorDomain] && error.code == status;
}

int main(int argc, char **argv)
{
	@autoreleasepool {
		if (argc != 2)
			return 2;
		Class cls = objc_getClass("LSApplicationRecord");
		reportCheck(cls != Nil, "application record class is available");
		if (!cls)
			return 1;
		Class bundleRecord = objc_getClass("LSBundleRecord");
		reportCheck(bundleRecord && class_getSuperclass(cls) == bundleRecord &&
		      class_getSuperclass(bundleRecord) == objc_getClass("LSRecord"), "record hierarchy");

		NSURL *root = [NSURL fileURLWithPath:@(argv[1]) isDirectory:YES];
		NSURL *app = [root URLByAppendingPathComponent:@"Record Fixture.app" isDirectory:YES];
		NSURL *contents = [app URLByAppendingPathComponent:@"Contents" isDirectory:YES];
		NSURL *macOS = [contents URLByAppendingPathComponent:@"MacOS" isDirectory:YES];
		NSURL *executable = [macOS URLByAppendingPathComponent:@"Fixture"];
		NSString *identifier = [[NSString stringWithFormat:@"org.darlinghq.record-fixture.%@", [[NSUUID UUID] UUIDString]] lowercaseString];
		NSFileManager *files = [NSFileManager defaultManager];
		NSDictionary *info = @{@"CFBundleIdentifier": identifier, @"CFBundleExecutable": @"Fixture",
		                       @"CFBundlePackageType": @"APPL", @"CFBundleDisplayName": @"Other Name"};
		if (![files createDirectoryAtURL:macOS withIntermediateDirectories:YES attributes:nil error:NULL] ||
		    ![info writeToURL:[contents URLByAppendingPathComponent:@"Info.plist"] atomically:YES] ||
		    ![files copyItemAtURL:[NSURL fileURLWithPath:@(argv[0])] toURL:executable error:NULL])
			return 2;

		NSError *error = [NSError errorWithDomain:@"sentinel" code:99 userInfo:nil];
		LSApplicationRecord *record = [[cls alloc] initWithURL:app allowPlaceholder:NO error:&error];
		reportCheck(record && !error && [record.URL.path isEqualToString:app.path] &&
		      [record.bundleIdentifier isEqualToString:identifier] &&
		      [record.executableURL.path isEqualToString:executable.path] &&
		      [record.localizedName isEqualToString:@"Record Fixture"], "record properties from an application URL");
		[record release];

		NSURL *empty = [root URLByAppendingPathComponent:@"Empty.APP" isDirectory:YES];
		if (![files createDirectoryAtURL:empty withIntermediateDirectories:YES attributes:nil error:NULL])
			return 2;
		record = [[cls alloc] initWithURL:empty allowPlaceholder:YES error:&error];
		reportCheck(record && !error && !record.bundleIdentifier, "uppercase empty application directory");
		[record release];

		record = [[cls alloc] initWithURL:executable allowPlaceholder:NO error:&error];
		reportCheck(!record && hasStatus(error, -10811), "executable URL is not an application bundle");
		[record release];
		record = [[cls alloc] initWithURL:[root URLByAppendingPathComponent:@"Missing.app"] allowPlaceholder:NO error:&error];
		reportCheck(!record && hasStatus(error, -43), "missing application URL");
		[record release];
		record = [[cls alloc] initWithURL:[NSURL URLWithString:@"https://example.invalid/fixture.app"] allowPlaceholder:NO error:&error];
		reportCheck(!record && !error, "non-file URL clears the error");
		[record release];

		record = [[cls alloc] initWithBundleIdentifier:[identifier stringByAppendingString:@".missing"]
		                               allowPlaceholder:YES error:&error];
		reportCheck(!record && hasStatus(error, -10814), "unknown identifier");
		[record release];
		if (LSRegisterURL((CFURLRef)app, true) != 0)
			return 2;
		record = [[cls alloc] initWithBundleIdentifier:identifier allowPlaceholder:NO error:&error];
		reportCheck(record && !error && [record.URL.path isEqualToString:app.path], "registered application identifier");
		[record release];
		return failures != 0;
	}
}
