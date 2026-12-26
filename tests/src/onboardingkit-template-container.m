// Clean-room regression test for
// -[OBTemplateContainerViewController initWithFirstButtonTitle:secondButtonTitle:linkButtonTitle:]
// (observed in a runtime exception on Migration Assistant).
// Build: clang -framework Foundation -framework AppKit -fno-objc-arc tests/src/onboardingkit-template-container.m
#import <AppKit/AppKit.h>
#include <dlfcn.h>
#include <objc/message.h>
#include <stdio.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	void *handle = dlopen("/System/Library/PrivateFrameworks/OnBoardingKit.framework/OnBoardingKit", RTLD_NOW);
	if (!handle)
		fprintf(stderr, "dlopen failed: %s\n", dlerror());
	CHECK(handle != NULL);

	Class cls = NSClassFromString(@"OBTemplateContainerViewController");
	CHECK(cls != Nil);
	if (cls != Nil) {
		SEL sel = @selector(initWithFirstButtonTitle:secondButtonTitle:linkButtonTitle:);
		CHECK([cls instancesRespondToSelector: sel]);
		if ([cls instancesRespondToSelector: sel]) {
			id (*sendInit)(id, SEL, id, id, id) = (id (*)(id, SEL, id, id, id)) objc_msgSend;
			id vc = sendInit([cls alloc], sel, @"Continue", @"Back", @"Learn More");
			CHECK(vc != nil);
			CHECK([vc isKindOfClass: [NSViewController class]]);
			if ([vc respondsToSelector: @selector(setBullets:)])
				[vc performSelector: @selector(setBullets:) withObject: @[]];
			[vc release];

			id vcNil = sendInit([cls alloc], sel, nil, nil, nil);
			CHECK(vcNil != nil);
			CHECK([vcNil isKindOfClass: [NSViewController class]]);
			[vcNil release];

			id vcMixed = sendInit([cls alloc], sel, @"Next", nil, @"Details");
			CHECK(vcMixed != nil);
			CHECK([vcMixed isKindOfClass: [NSViewController class]]);
			[vcMixed release];
		}
	}

	[pool release];
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
