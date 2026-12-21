// Checks QLSeamlessDocumentOpener -showWindow:contentFrame:withBlock: runs its block exactly once.
// A NULL window is used so no window server is needed.
#import <Foundation/Foundation.h>
#import <dlfcn.h>
#import <objc/runtime.h>
#import <objc/message.h>
#import <stdio.h>

int main(void)
{
	@autoreleasepool {
		if (!dlopen("/System/Library/Frameworks/QuickLookUI.framework/QuickLookUI", RTLD_NOW)) {
			printf("FAIL: dlopen QuickLookUI: %s\n", dlerror());
			return 1;
		}
		Class cls = objc_getClass("QLSeamlessDocumentOpener");
		if (!cls) {
			printf("FAIL: QLSeamlessDocumentOpener not found\n");
			return 1;
		}
		id opener = [cls seamlessDocumentOpenerForURL: [NSURL fileURLWithPath: @"/tmp"]];
		if (!opener) {
			printf("FAIL: no opener\n");
			return 1;
		}
		SEL sel = sel_registerName("showWindow:contentFrame:withBlock:");
		if (!class_getInstanceMethod(cls, sel)) {
			printf("FAIL: showWindow:contentFrame:withBlock: not implemented\n");
			return 1;
		}
		__block int calls = 0;
		void (^block)(void) = ^{ calls++; };
		void (*send)(id, SEL, id, NSRect, void (^)(void)) = (void *)objc_msgSend;
		send(opener, sel, nil, NSMakeRect(10, 20, 300, 200), block);
		if (calls != 1) {
			printf("FAIL: block ran %d times, expected 1\n", calls);
			return 1;
		}
		send(opener, sel, nil, NSMakeRect(0, 0, 0, 0), NULL);
	}
	printf("PASS\n");
	return 0;
}
