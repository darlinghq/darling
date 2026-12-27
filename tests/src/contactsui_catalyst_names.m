// CFLAGS: -framework Foundation -fno-objc-arc
// Copyright (C) 2026 Darling Developers
// The classes and notification names that only the Mac Catalyst ContactsUI has.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static int failures;

static void checkClass(void *library, const char *name, const char *superclass)
{
	char symbol[128];
	snprintf(symbol, sizeof(symbol), "OBJC_CLASS_$_%s", name);
	Class class = (Class)dlsym(library, symbol);
	const char *actual = class ? class_getName(class_getSuperclass(class)) : "missing";
	if (strcmp(actual, superclass) != 0) {
		printf("FAIL %s: superclass %s, expected %s\n", name, actual, superclass);
		failures++;
	}
}

static void checkString(void *library, const char *name, NSString *expected)
{
	NSString **value = dlsym(library, name);
	if (!value || ![*value isEqualToString:expected]) {
		printf("FAIL %s: %s\n", name, value ? [*value UTF8String] : "missing");
		failures++;
	}
}

int main(void)
{
	NSAutoreleasePool *pool = [NSAutoreleasePool new];
	void *library = dlopen("/System/iOSSupport/System/Library/Frameworks/ContactsUI.framework/ContactsUI", RTLD_NOW | RTLD_LOCAL);
	if (!library) {
		printf("FAIL dlopen: %s\n", dlerror());
		return 1;
	}
	checkClass(library, "CNAvatarImageRendererSettings", "NSObject");
	checkClass(library, "CNAvatarViewControllerSettings", "NSObject");
	checkClass(library, "CNContactContentViewController", "UIViewController");
	checkClass(library, "CNMonogrammer", "NSObject");
	checkClass(library, "CNUIFavoritesEntryPicker", "NSObject");
	checkString(library, "CNContactPickerViewControllerPickerDidHideNotification", @"PeoplePickerDidHide");
	checkString(library, "CNContactPickerViewControllerPickerDidShowNotification", @"PeoplePickerDidShow");
	printf("%s\n", failures ? "FAIL" : "PASS");
	[pool release];
	return failures != 0;
}
