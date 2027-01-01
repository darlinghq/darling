// CFLAGS: -fobjc-arc -framework Foundation -framework CoreServices
// Copyright (C) 2026 Darling Developers
// _LSOpenConfiguration (imported by Journal, Mail and Maps), as measured on macOS 26.7.3.
#import <Foundation/Foundation.h>
#include <stdio.h>

@interface _LSOpenConfiguration : NSObject <NSCopying, NSSecureCoding>
@property (readwrite, getter=isSensitive) BOOL sensitive;
@property (readwrite) BOOL allowURLOverrides;
@property (readwrite, copy) NSDictionary<NSString *, id> *frontBoardOptions;
@property (readwrite, copy, nonatomic) NSURL *referrerURL;
@end

static int failures;
#define CHECK(condition) do { if (!(condition)) { printf("FAIL line %d: %s\n", __LINE__, #condition); failures++; } } while (0)

static void checkFilled(_LSOpenConfiguration *configuration, NSDictionary *options)
{
	CHECK(configuration.isSensitive && !configuration.allowURLOverrides);
	CHECK(configuration.frontBoardOptions == options || [configuration.frontBoardOptions isEqual:options]);
	CHECK([configuration.referrerURL.absoluteString isEqual:@"https://example.com/"]);
}

int main(void)
{
	@autoreleasepool {
		_LSOpenConfiguration *configuration = [[_LSOpenConfiguration alloc] init];
		CHECK(!configuration.isSensitive && configuration.allowURLOverrides);
		CHECK(configuration.frontBoardOptions == nil && configuration.referrerURL == nil);
		CHECK(![configuration isEqual:[[_LSOpenConfiguration alloc] init]]);

		NSMutableDictionary *options = [NSMutableDictionary dictionaryWithObject:@1 forKey:@"a"];
		configuration.sensitive = YES;
		configuration.allowURLOverrides = NO;
		configuration.frontBoardOptions = options;
		configuration.referrerURL = [NSURL URLWithString:@"https://example.com/"];
		options[@"b"] = @2;
		checkFilled(configuration, @{@"a": @1});

		// copies and archives leave the options out
		_LSOpenConfiguration *copy = [configuration copy];
		CHECK(copy != configuration);
		checkFilled(copy, nil);

		NSError *error = nil;
		NSData *data = [NSKeyedArchiver archivedDataWithRootObject:configuration requiringSecureCoding:YES error:&error];
		checkFilled([NSKeyedUnarchiver unarchivedObjectOfClass:[_LSOpenConfiguration class] fromData:data error:&error], nil);
		CHECK(error == nil);
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
