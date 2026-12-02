// Copyright (C) 2026 Lubos Dolezel
//
// The URL loading classes are Foundation classes: a 32-bit program built for the legacy Objective-C ABI binds
// its references to them (.objc_class_name_NSURLRequest) to Foundation. This program names the classes only
// through direct references and is linked against Foundation alone; it does not link if Foundation does not
// export them.
#import <Foundation/Foundation.h>

int main(void)
{
	@autoreleasepool {
		int failures = 0;
		Class classes[] = {
			[NSURLRequest class], [NSMutableURLRequest class], [NSURLResponse class], [NSHTTPURLResponse class],
			[NSURLConnection class], [NSURLCache class], [NSCachedURLResponse class], [NSURLCredential class],
			[NSURLCredentialStorage class], [NSURLProtectionSpace class], [NSURLAuthenticationChallenge class],
			[NSURLProtocol class], [NSHTTPCookie class], [NSHTTPCookieStorage class], [NSURLSession class]
		};
		for (size_t i = 0; i < sizeof(classes) / sizeof(classes[0]); i++)
			if (!classes[i]) { printf("FAIL class %zu is nil\n", i); failures++; }

		NSURLRequest* request = [NSURLRequest requestWithURL:[NSURL URLWithString:@"http://localhost/x"]];
		if (!request || ![[[request URL] absoluteString] isEqualToString:@"http://localhost/x"]) { printf("FAIL request\n"); failures++; }
		NSMutableURLRequest* mutableRequest = [NSMutableURLRequest requestWithURL:[request URL]];
		[mutableRequest setHTTPMethod:@"POST"];
		if (![[mutableRequest HTTPMethod] isEqualToString:@"POST"]) { printf("FAIL mutable request\n"); failures++; }
		printf(failures ? "FAILED %d checks\n" : "PASS foundation_url_classes_i386\n", failures);
		return failures != 0;
	}
}
