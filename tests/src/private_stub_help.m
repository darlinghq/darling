// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Names of six private frameworks that Tips, Messages, System Settings and TV import, with the results of macOS 26.7.3.
// Build on a Mac: clang -fno-objc-arc private_stub_help.m -framework Foundation

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>

#ifndef ROOT
#define ROOT ""
#endif

// A framework, its classes with their superclasses, and its other names
static const char *const frameworks[][3] = {
	{ "/System/Library/PrivateFrameworks/CoreFollowUpUI.framework/CoreFollowUpUI",
		"FLFollowUpSystemSettingsController:NSObject ",
		"" },
	{ "/System/Library/PrivateFrameworks/FTServices.framework/FTServices",
		"FTDeviceSupport:NSObject FTEntitlementSupport:NSObject ",
		"" },
	{ "/System/Library/PrivateFrameworks/HelpData.framework/HelpData",
		"DDMConfig:NSObject DDMContext:NSObject DDMObjectManager:NSObject HPDAuthChallengeHandler:NSObject "
		"HPDCacheManager:NSObject HPDHelpBook:NSObject HPDQuery:NSObject HPDReachability:NSObject "
		"HPDResult:NSObject HPDSearchManager:NSObject DDMTocItem:DDMObject DDMTopic:DDMObject "
		"DDMAssetURLProtocol:NSURLProtocol ",
		"HPDHelpBookExtension HPDHelpViewerBundleID HPDIndexDidChangeNotification HPDResultAppVersionKey "
		"HPDResultIsDuplicateAppKey HPDResultURLKey HPDXcodeHelpBookID HVDDMURLParamBookID HVDDMURLParamTopic "
		"HVMacHelpbookID HVTaskType HVURLAnchorCommand HVURLBookIDKey HVURLBookmarkCommand HVURLOpenbookCommand "
		"HVURLSchemeHelp HVURLSchemeHelpWithColon HPDHelpArticleResult HPDHelpSuggestionResult HPDMacHelpIconPath "
		"HPDQueryAnchorSearchOptionKey HPDQuerySearchAllBooksOptionKey HVOfflineHelpbookID "
		"HVOfflineHelpTopicNotConnected HVOfflineHelpTopicNotFound HVURLSchemeSpotlightIndex "
		"WK_DDMAssetURLProtocolRequest " },
	{ "/System/Library/PrivateFrameworks/IDSFoundation.framework/IDSFoundation",
		"IDSServerBag:NSObject ",
		"" },
	{ "/System/Library/PrivateFrameworks/PreferencePanesSupport.framework/PreferencePanesSupport",
		"AccountsPrefFormatter:NSFormatter ",
		"" },
	{ "/System/Library/PrivateFrameworks/SymptomDiagnosticReporter.framework/SymptomDiagnosticReporter",
		"SDRDiagnosticReporter:NSObject ",
		"" },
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
	static const char *const keys[][2] = {
		{ "HPDHelpBookExtension", "help" },
		{ "HPDHelpViewerBundleID", "com.apple.helpviewer" },
		{ "HPDIndexDidChangeNotification", "HPDIndexDidChangeNotification" },
		{ "HPDResultAppVersionKey", "AppVersion" },
		{ "HPDResultIsDuplicateAppKey", "IsDuplicateApp" },
		{ "HPDResultURLKey", "Url" },
		{ "HPDXcodeHelpBookID", "com.apple.dt.Xcode.help" },
		{ "HVDDMURLParamBookID", "bookid" },
		{ "HVDDMURLParamTopic", "topicid" },
		{ "HVMacHelpbookID", "com.apple.machelp" },
		{ "HVTaskType", "task" },
		{ "HVURLAnchorCommand", "anchor" },
		{ "HVURLBookIDKey", "bookID" },
		{ "HVURLBookmarkCommand", "bookmark" },
		{ "HVURLOpenbookCommand", "openbook" },
		{ "HVURLSchemeHelp", "help" },
		{ "HVURLSchemeHelpWithColon", "help:" },
	};
	for (int i = 0; i < 17; i++) {
		NSString **key = find(keys[i][0]);
		expect(key && [*key isEqualToString:[NSString stringWithUTF8String:keys[i][1]]], keys[i][0]);
	}
	// Darling does not have the texts of macOS here.
	for (NSString *each in words("HPDHelpArticleResult HPDHelpSuggestionResult HPDMacHelpIconPath HPDQueryAnchorSearchOptionKey HPDQuerySearchAllBooksOptionKey "
		"HVOfflineHelpbookID HVOfflineHelpTopicNotConnected HVOfflineHelpTopicNotFound HVURLSchemeSpotlightIndex WK_DDMAssetURLProtocolRequest")) {
		NSString **key = find([each UTF8String]);
		expect(key && [*key length] > 0, [each UTF8String]);
	}
}

static id make(const char *name)
{
	return [[[NSClassFromString([NSString stringWithUTF8String:name]) alloc] init] autorelease];
}

static void testMethods(void)
{
	Class protocol = NSClassFromString(@"DDMAssetURLProtocol");
	for (NSString *each in words("https://example.com/a file:///tmp/a help:anchor=a about:blank")) {
		NSURLRequest *request = [NSURLRequest requestWithURL:[NSURL URLWithString:each]];
		expect(![protocol canInitWithRequest:request] && [[protocol canonicalRequestForRequest:request] isEqual:request], [each UTF8String]);
	}
	NSFormatter *formatter = make("AccountsPrefFormatter");
	expect([[formatter stringForObjectValue:@"abc"] isEqualToString:@"abc"] && [[formatter stringForObjectValue:@""] isEqualToString:@""], "text of a string");
	expect(formatter && ![formatter stringForObjectValue:@42] && ![formatter stringForObjectValue:nil] && ![formatter stringForObjectValue:@[ @"abc" ]], "no text of other objects");
	id object = nil;
	expect([formatter getObjectValue:&object forString:@"a b" errorDescription:NULL] && [object isEqual:@"a b"], "object of a string");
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
		if (!failures) testMethods();
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
