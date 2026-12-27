// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// The private framework AddressBookCore gives the same class ABAddressBook as AddressBook, as on macOS 26.7.3.
// Build on a Mac: clang -fno-objc-arc addressbookcore_names.m -framework Foundation

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

#ifndef CORE
#define CORE "/System/Library/PrivateFrameworks/AddressBookCore.framework/AddressBookCore"
#endif

static int failures;

static void expect(BOOL right, const char *what)
{
	if (right) return;
	printf("FAIL: %s\n", what);
	failures++;
}

static void *load(const char *path, int mode)
{
	void *library = dlopen(path, mode);
	if (!library) printf("FAIL: %s\n", dlerror());
	return library;
}

int main(void)
{
	@autoreleasepool {
		// With RTLD_FIRST, dlsym searches only this library and what it re-exports, not all that it links.
		void *core = load(CORE, RTLD_NOW | RTLD_FIRST);
		void *book = load("/System/Library/Frameworks/AddressBook.framework/AddressBook", RTLD_NOW);
		if (!core || !book) {
			puts("FAILED");
			return 1;
		}
		Class class = (Class)dlsym(core, "OBJC_CLASS_$_ABAddressBook");
		expect(class != Nil, "ABAddressBook is in AddressBookCore");
		expect(class == (Class)dlsym(book, "OBJC_CLASS_$_ABAddressBook"), "it is the class of AddressBook");
		expect(class && class == NSClassFromString(@"ABAddressBook"), "it is the only class with this name");
		expect([class respondsToSelector:@selector(sharedAddressBook)], "+sharedAddressBook");
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
