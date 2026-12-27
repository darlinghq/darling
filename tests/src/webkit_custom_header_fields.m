// CFLAGS: -framework Foundation -framework WebKit
//
// _WKCustomHeaderFields and the property of WKWebpagePreferences that takes it. Also passes on macOS 26.7.3.
// Prints PASS, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#include <stdio.h>

static int failures;
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); failures++; } } while (0)

@interface NSObject (WebKitPrivate)
@property (nonatomic, copy) NSDictionary *fields;
@property (nonatomic, copy) NSArray *thirdPartyDomains;
@property (nonatomic, copy, setter=_setCustomHeaderFields:) NSArray *_customHeaderFields;
@end

static NSString *keep(id headers, NSString *value)
{
	[headers setFields: @{ @"X-A": value }];
	return [[headers fields] objectForKey: @"X-A"];
}

int main(void)
{
	@autoreleasepool {
		id headers = [[NSClassFromString(@"_WKCustomHeaderFields") new] autorelease];
		CHECK(headers != nil && [[headers fields] isEqual: @{}] && [[headers thirdPartyDomains] isEqual: @[]]);

		NSMutableDictionary *given = [NSMutableDictionary dictionaryWithDictionary: @{
			@"X-One": @"1", @"x-two": @" 5\t", @" X-Three ": @"a b", @"X-": @"v",
			@"X-Empty": @"", @"Referer": @"r", @"X Bad": @"s", @"X-Bad(": @"p", @"X-Bad B": @"p", @"X-Bad\n": @"p", @"": @"e",
		}];
		[headers setFields: given];
		[given removeAllObjects];
		NSDictionary *expected = @{ @"X-One": @"1", @"x-two": @"5", @"X-Three": @"a b", @"X-": @"v" };
		CHECK([[headers fields] isEqual: expected]);

		for (NSString *value in @[ @"a\nb", @"a\"b", @"a\u20acb", @"a,b", @"a, b", @"a;b=c", @"c)", @"a(", @"a\\", @"a\n", @"a \"q\"", @"\"q\" (c)",
			@"(a(b)c)", @"\"a\\\"b\"", @"(a\\)b)", @"\"\u00e9\"", @"(\u00e9)", @"\"a\tb\"", @"\"\"", @"()", @"\"a(\"" ]) {
			CHECK([keep(headers, value) isEqual: value]);
			if (![keep(headers, value) isEqual: value]) {
				printf("  %s\n", [value UTF8String]);
			}
		}
		for (NSString *value in @[ @"\na", @"a::b", @"http://b", @"a,,b", @"a\n\nb", @"a \"q", @"a  (b", @"((", @"\"q", @"\"q\\", @"\"q\\\"",
			@"\"a\nb\"", @"(a\nb)", @"\"a\\\nb\"", @"\"\u20ac\"", @"(\u20ac)", @"\"\x7f\"", @"\u00e9", @"\\", @"a )", @"\"a\")" ]) {
			CHECK(keep(headers, value) == nil);
			if (keep(headers, value) != nil) {
				printf("  %s\n", [value UTF8String]);
			}
		}

		[headers setFields: @{ @"X-A": @"1" }];
		[headers setThirdPartyDomains: @[ @"example.com", @"*.b.org" ]];
		CHECK([[headers thirdPartyDomains] isEqual: (@[ @"example.com", @"*.b.org" ])]);

		id preferences = [[NSClassFromString(@"WKWebpagePreferences") new] autorelease];
		CHECK([[preferences _customHeaderFields] isEqual: @[]]);
		[preferences _setCustomHeaderFields: @[ headers ]];
		CHECK([[[[preferences _customHeaderFields] firstObject] fields] isEqual: @{ @"X-A": @"1" }]);
		CHECK([[[[preferences _customHeaderFields] firstObject] thirdPartyDomains] count] == 2);

		// Changing the object given or returned does not change the preferences.
		[headers setFields: @{}];
		[[[preferences _customHeaderFields] firstObject] setFields: @{}];
		CHECK([[[[preferences _customHeaderFields] firstObject] fields] isEqual: @{ @"X-A": @"1" }]);
		[preferences _setCustomHeaderFields: nil];
		CHECK([[preferences _customHeaderFields] isEqual: @[]]);

		[headers setFields: @{}];
		CHECK([[headers fields] isEqual: @{}]);
		[headers setFields: nil];
		[headers setThirdPartyDomains: nil];
		CHECK([[headers fields] isEqual: @{}] && [[headers thirdPartyDomains] isEqual: @[]]);
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
