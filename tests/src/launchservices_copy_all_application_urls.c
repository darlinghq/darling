// Copyright (C) 2026 Lubos Dolezel
//
// _LSCopyAllApplicationURLs (private) fills in a retained array of the file URLs of the applications Launch Services
// knows. Which applications there are depends on the system, so the test checks the shape of the answer: an array the
// caller owns, whose elements are file URLs, without duplicates, and that a NULL argument is harmless.
#include <CoreServices/CoreServices.h>
#include <dlfcn.h>
#include <stdio.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

int main(void)
{
	void (*copyAll)(CFArrayRef *) = (void (*)(CFArrayRef *)) dlsym(RTLD_DEFAULT, "_LSCopyAllApplicationURLs");
	CHECK(copyAll != NULL);
	if (copyAll == NULL) {
		puts("FAIL");
		return 1;
	}
	copyAll(NULL);
	CFArrayRef urls = (CFArrayRef) 1;
	copyAll(&urls);
	CHECK(urls != NULL && urls != (CFArrayRef) 1);
	if (urls != NULL && urls != (CFArrayRef) 1) {
		CHECK(CFGetTypeID(urls) == CFArrayGetTypeID());
		CHECK(CFGetRetainCount(urls) == 1);
		CFIndex count = CFArrayGetCount(urls);
		for (CFIndex i = 0; i < count; i++) {
			CFURLRef url = (CFURLRef) CFArrayGetValueAtIndex(urls, i);
			CHECK(CFGetTypeID(url) == CFURLGetTypeID() && CFURLIsFileReferenceURL(url) == false);
			CHECK(CFURLHasDirectoryPath(url));
			for (CFIndex j = 0; j < i; j++)
				CHECK(!CFEqual(url, CFArrayGetValueAtIndex(urls, j)));
		}
		CFRelease(urls);
	}
	puts(failures ? "FAIL" : "PASS");
	return failures != 0;
}
