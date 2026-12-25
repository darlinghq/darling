// CFLAGS: -framework Foundation -framework CoreServices
// Type declarations and filename extensions, as measured on macOS 26.7.3 (black-box).
#import <Foundation/Foundation.h>
#import <CoreServices/CoreServices.h>
#include <dlfcn.h>
#include <objc/message.h>
#include <stdio.h>

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

static void checkDeclarations(void)
{
	CHECK(UTTypeConformsTo(CFSTR("public.source-code"), CFSTR("public.plain-text")));
	CHECK(UTTypeConformsTo(CFSTR("public.utf8-tab-separated-values-text"), CFSTR("public.tab-separated-values-text")));
	CHECK(UTTypeConformsTo(CFSTR("public.utf8-tab-separated-values-text"), CFSTR("public.utf8-plain-text")));
	CHECK(UTTypeConformsTo(CFSTR("net.daringfireball.markdown"), CFSTR("public.plain-text")));
	NSString *markdown = [(NSString *) UTTypeCreatePreferredIdentifierForTag(kUTTagClassFilenameExtension, CFSTR("md"), NULL) autorelease];
	CHECK([markdown isEqualToString: @"net.daringfireball.markdown"]);
}

int main(void)
{
	@autoreleasepool {
		checkDeclarations();
	}
	if (failures == 0)
		printf("PASS\n");
	return failures != 0;
}
