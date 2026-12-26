// Copyright (C) 2026 Darling Developers
//
// Guest test: iCalendar.framework exports demanded classes, hierarchies,
// NSSecureCoding conformances, and forwards unimplemented selectors safely
// via DarlingStubForwardInvocation.
#import <iCalendar/iCalendar.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

@interface NSObject (ICSDarlingStubTest)
+ (id)darlingStubClassProbe;
+ (id)darlingStubClassProbeWithArg:(id)arg second:(id)second;
- (id)darlingStubInstanceProbe;
- (id)darlingStubInstanceProbeWithArg:(id)arg second:(id)second;
@end

static int checkStubClass(Class linkedCls, NSString *name)
{
	int failures = 0;
	Class cls = NSClassFromString(name);
	if (linkedCls == Nil || cls != linkedCls) {
		printf("FAIL %s class lookup failed (%p, %p)\n", [name UTF8String], (void *)linkedCls, (void *)cls);
		return 1;
	}
	printf("PASS %s class resolved\n", [name UTF8String]);
	if ([cls respondsToSelector:@selector(darlingStubClassProbe)] ||
	    [cls respondsToSelector:@selector(darlingStubClassProbeWithArg:second:)]) {
		printf("FAIL %s class respondsToSelector unexpectedly YES\n", [name UTF8String]);
		failures++;
	}
	id inst = [[cls alloc] init];
	if (inst == nil) {
		printf("FAIL [[%s alloc] init] returned nil\n", [name UTF8String]);
		return failures + 1;
	}
	if ([inst respondsToSelector:@selector(darlingStubInstanceProbe)] ||
	    [inst respondsToSelector:@selector(darlingStubInstanceProbeWithArg:second:)]) {
		printf("FAIL %s instance respondsToSelector unexpectedly YES\n", [name UTF8String]);
		failures++;
	}
	id cRet = [cls performSelector:@selector(darlingStubClassProbe)];
	id cArgRet = [cls performSelector:@selector(darlingStubClassProbeWithArg:second:) withObject:@"a" withObject:@"b"];
	id iRet = [inst performSelector:@selector(darlingStubInstanceProbe)];
	id iArgRet = [inst performSelector:@selector(darlingStubInstanceProbeWithArg:second:) withObject:@"a" withObject:@"b"];
	if (cRet != nil || cArgRet != nil || iRet != nil || iArgRet != nil) {
		printf("FAIL %s stub forwarding returned non-nil (%p, %p, %p, %p)\n",
			[name UTF8String], (void *)cRet, (void *)cArgRet, (void *)iRet, (void *)iArgRet);
		failures++;
	} else {
		printf("PASS %s alloc/init and 0/2-arg stub forwarding\n", [name UTF8String]);
	}
	[inst release];
	return failures;
}

static int checkDynamicClass(void *handle, const char *name, const char *expectedSuper, BOOL expectSecureCoding)
{
	int failures = 0;
	Class cls = NSClassFromString([NSString stringWithUTF8String:name]);
	Class exportedCls = cls;
#if __OBJC2__
	char symName[128];
	snprintf(symName, sizeof(symName), "OBJC_CLASS_$_%s", name);
	exportedCls = (Class)dlsym(handle, symName);
	if (exportedCls == Nil || cls == Nil || exportedCls != cls) {
		printf("FAIL %s dynamic lookup failed (dlsym=%p, runtime=%p)\n",
			name, (void *)exportedCls, (void *)cls);
		return 1;
	}
#else
	(void)handle;
	if (cls == Nil) {
		printf("FAIL %s dynamic lookup failed (runtime=%p)\n", name, (void *)cls);
		return 1;
	}
#endif
	const char *img = class_getImageName(cls);
	if (img == NULL || strstr(img, "/iCalendar.framework/") == NULL) {
		printf("FAIL %s unexpected image: %s\n", name, img ? img : "(null)");
		failures++;
	}
	Class superCls = class_getSuperclass(cls);
	const char *superName = superCls ? class_getName(superCls) : "(nil)";
	if (strcmp(superName, expectedSuper) != 0) {
		printf("FAIL %s superclass %s != %s\n", name, superName, expectedSuper);
		failures++;
	}
	BOOL hasSC = [cls conformsToProtocol:@protocol(NSSecureCoding)];
	BOOL hasCopy = [cls conformsToProtocol:@protocol(NSCopying)];
	if (hasSC != expectSecureCoding) {
		printf("FAIL %s NSSecureCoding=%d expected=%d\n", name, (int)hasSC, (int)expectSecureCoding);
		failures++;
	}
	if (hasCopy) {
		printf("FAIL %s unexpectedly conforms to NSCopying\n", name);
		failures++;
	}
	if (expectSecureCoding) {
		if (![cls respondsToSelector:@selector(supportsSecureCoding)] ||
		    ![cls supportsSecureCoding]) {
			printf("FAIL %s supportsSecureCoding did not return YES\n", name);
			failures++;
		}
		if (![cls instancesRespondToSelector:@selector(encodeWithCoder:)] ||
		    ![cls instancesRespondToSelector:@selector(initWithCoder:)]) {
			printf("FAIL %s missing NSCoding methods\n", name);
			failures++;
		} else {
			id decoded = [[cls alloc] initWithCoder:nil];
			if (decoded != nil) {
				printf("FAIL %s initWithCoder:nil returned non-nil\n", name);
				[decoded release];
				failures++;
			}
		}
	}
	failures += checkStubClass(exportedCls, [NSString stringWithUTF8String:name]);
	return failures;
}

int main(void)
{
	@autoreleasepool {
		int failures = 0;
		failures += checkStubClass([ICSDuration class], @"ICSDuration");
		failures += checkStubClass([ICSRecurrenceRule class], @"ICSRecurrenceRule");

		const char *loadedPath = class_getImageName([ICSDuration class]);
		if (!loadedPath)
			loadedPath = "/System/Library/PrivateFrameworks/iCalendar.framework/Versions/A/iCalendar";
		void *handle = dlopen(loadedPath, RTLD_NOW | RTLD_NOLOAD);
		if (!handle) {
			const char *err = dlerror();
			printf("FAIL dlopen %s: %s\n", loadedPath, err ? err : "(null)");
			return 1;
		}
		static const struct {
			const char *name;
			const char *superName;
			BOOL secureCoding;
		} kClasses[] = {
			{ "ICSComponent", "NSObject", NO },
			{ "ICSCalendarItem", "ICSComponent", NO },
			{ "ICSAlarm", "ICSComponent", NO },
			{ "ICSEvent", "ICSCalendarItem", NO },
			{ "ICSTodo", "ICSCalendarItem", NO },
			{ "ICSProperty", "NSObject", YES },
			{ "ICSDate", "ICSProperty", YES },
			{ "ICSDateValue", "NSObject", YES },
			{ "ICSDocument", "NSObject", NO },
		};
		for (size_t i = 0; i < sizeof(kClasses) / sizeof(kClasses[0]); i++) {
			failures += checkDynamicClass(handle, kClasses[i].name, kClasses[i].superName,
				kClasses[i].secureCoding);
		}
		printf("%d failure(s)\n", failures);
		return failures == 0 ? 0 : 1;
	}
}
