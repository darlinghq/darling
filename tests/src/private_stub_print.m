// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Names of two private frameworks that Print Center imports, with the results of macOS 26.7.3.
// Build on a Mac: clang -fno-objc-arc private_stub_print.m -framework Foundation

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>

#ifndef ROOT
#define ROOT ""
#endif

// A framework, its classes with their superclasses, and its other names
static const char *const frameworks[][3] = {
	{ "/System/Library/PrivateFrameworks/LinkMetadata.framework/LinkMetadata",
		"LNAction:NSObject ",
		"" },
	{ "/System/Library/PrivateFrameworks/PrintKit.framework/PrintKit",
		"PKDefaults:NSObject PKJob:NSObject PKPrintSettings:NSObject PKPrinter:NSObject PKPrinterBrowser:NSObject ",
		"PKCopiesKey PKDuplexKey PKFileTypeKey PKOutputModeKey PKOutputModeAutoGray PKOutputModeGray "
		"PKOutputModeProcessGray PKPageCountKey PKPageNumberKey PKPrinterReasonsChangedNotification "
		"PKiCloudPrintersChangedNotification " },
};
enum { frameworkCount = sizeof(frameworks) / sizeof(frameworks[0]) };

static void *handles[frameworkCount];
static int failures;

static void expect(BOOL right, const char *what)
{
	if (right) return;
	printf("FAIL: %s\n", what);
	failures++;
}

static void *find(const char *name)
{
	for (int i = 0; i < frameworkCount; i++) {
		char wanted[128];
		snprintf(wanted, sizeof(wanted), "%s ", name);
		if (strstr(frameworks[i][2], wanted)) return dlsym(handles[i], name);
	}
	return NULL;
}

static NSArray *words(const char *text)
{
	return [[[NSString stringWithUTF8String:text] stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]] componentsSeparatedByString:@" "];
}

static void testNames(int i)
{
	for (NSString *each in words(frameworks[i][1])) {
		if (![each length]) continue;
		NSArray *names = [each componentsSeparatedByString:@":"];
		Class class = (Class)dlsym(handles[i], [[@"OBJC_CLASS_$_" stringByAppendingString:[names objectAtIndex:0]] UTF8String]);
		expect(class && [NSStringFromClass(class_getSuperclass(class)) isEqualToString:[names objectAtIndex:1]], [each UTF8String]);
#ifdef DARLING
		// The classes are stubs here: a message that nobody implements gives nil.
		expect(class && ![class performSelector:@selector(darlingTestMessage)], [each UTF8String]);
#endif
	}
	for (NSString *each in words(frameworks[i][2])) expect(![each length] || dlsym(handles[i], [each UTF8String]), [each UTF8String]);
}

static void testKeys(void)
{
	// Names and keywords of the Internet Printing Protocol
	static const char *const keys[][2] = { { "PKCopiesKey", "copies" }, { "PKDuplexKey", "sides" }, { "PKFileTypeKey", "document-format" }, { "PKOutputModeKey", "print-color-mode" },
		{ "PKOutputModeAutoGray", "auto-monochrome" }, { "PKOutputModeGray", "monochrome" }, { "PKOutputModeProcessGray", "process-monochrome" },
		{ "PKPageCountKey", "job-impressions" }, { "PKPageNumberKey", "job-impressions-completed" },
		{ "PKPrinterReasonsChangedNotification", "PKPrinterReasonsChangedNotification" } };
	for (int i = 0; i < 10; i++) {
		NSString **key = find(keys[i][0]);
		expect(key && [*key isEqualToString:[NSString stringWithUTF8String:keys[i][1]]], keys[i][0]);
	}
	NSString **changed = find("PKiCloudPrintersChangedNotification");
	expect(changed && [*changed length] > 0, "notification for iCloud printers");
}

int main(void)
{
	@autoreleasepool {
		for (int i = 0; i < frameworkCount; i++) {
			char path[1024];
			snprintf(path, sizeof(path), ROOT "%s", frameworks[i][0]);
			handles[i] = dlopen(path, RTLD_NOW);
			if (!handles[i]) {
				printf("FAIL: %s\nFAILED\n", dlerror());
				return 1;
			}
			testNames(i);
		}
		testKeys();
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
