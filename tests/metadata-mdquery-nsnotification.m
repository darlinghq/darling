// Copyright (C) 2026 Lubos Dolezel
//
// kMDQueryDidFinishNotification reaches observers added through +[NSNotificationCenter
// defaultCenter] (on macOS that is the same center CFNotificationCenter posts to).
//   clang -arch arm64 -fno-objc-arc -framework Foundation -o metadata-mdquery-nsnotification metadata-mdquery-nsnotification.m
//   (run inside Darling; exits non-zero on failure)
#import <Foundation/Foundation.h>
#include <dlfcn.h>

int main(void)
{
	@autoreleasepool {
		void *h = dlopen("/System/Library/Frameworks/CoreServices.framework/CoreServices", RTLD_NOW);
		void *(*create)(CFAllocatorRef, CFStringRef, CFArrayRef, CFArrayRef) = dlsym(h ?: RTLD_DEFAULT, "MDQueryCreate");
		BOOL (*execute)(void *, CFOptionFlags) = dlsym(h ?: RTLD_DEFAULT, "MDQueryExecute");
		NSString **name = dlsym(h ?: RTLD_DEFAULT, "kMDQueryDidFinishNotification");
		if (!create || !execute || !name) {
			printf("FAIL: MDQuery exports missing\n");
			return 1;
		}
		void *q = create(NULL, CFSTR("kMDItemFSName == \"x\""), NULL, NULL);
		__block int got = 0;
		__block void *obj = NULL;
		id token = [[NSNotificationCenter defaultCenter] addObserverForName:*name object:nil queue:nil usingBlock:^(NSNotification *n) {
			got++;
			obj = n.object;
		}];
		BOOL started = q && execute(q, 0);
		[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:5]];
		[[NSNotificationCenter defaultCenter] removeObserver:token];
		BOOL ok = started && got == 1 && obj == q;
		printf("%s: NSNotificationCenter observer hears the finish notification (started=%d got=%d)\n", ok ? "PASS" : "FAIL", started, got);
		return !ok;
	}
}
