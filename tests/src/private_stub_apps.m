// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Names of six private frameworks that News, Stocks, FaceTime, Phone, Books and VoiceMemos import, with the results of macOS
// 26.7.3. Some exist only for Mac Catalyst. Build on a Mac: clang -target x86_64-apple-ios26.0-macabi
// -isysroot "$(xcrun --show-sdk-path)" private_stub_apps.m -framework Foundation

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

#define CALL(type, name, ...) ((type (*)(__VA_ARGS__))find(#name))

// A framework, its classes with their superclasses, and its other names
static const char *const frameworks[][3] = {
	{ "/System/Library/PrivateFrameworks/AudioToolboxCore.framework/AudioToolboxCore",
		"",
		"AudioComponentFindNext AudioComponentInstanceDispose AudioComponentInstanceNew AudioComponentRegister "
		"AudioFormatGetProperty AudioFormatGetPropertyInfo AudioUnitAddPropertyListener AudioUnitGetParameter "
		"AudioUnitGetProperty AudioUnitInitialize AudioUnitRender AudioUnitReset AudioUnitSetParameter "
		"AudioUnitSetProperty AudioUnitUninitialize " },
	{ "/System/iOSSupport/System/Library/PrivateFrameworks/CallsDialer.framework/CallsDialer",
		"MPKeypadViewController:DialerController PHDevice:NSObject ",
		"InitializeIconAndTitle SharedNumberFormatter " },
	{ "/System/iOSSupport/System/Library/PrivateFrameworks/NewsUI.framework/NewsUI",
		"NUApplicationAppActivityMonitorMacOS:NSObject NUApplicationFrameworkAssembly:NSObject "
		"NUArticleResourceURLTranslator:NSObject NUErrorMessageFactory:NSObject "
		"NUSwiftApplicationFrameworkAssembly:NUApplicationFrameworkAssembly ",
		"" },
	{ "/System/iOSSupport/System/Library/PrivateFrameworks/PhoneKit.framework/PhoneKit",
		"PHUIConfiguration:NSObject PKMutableRecentsItem:PKRecentsItem ",
		"PHDeviceSupportsDualSim PHFormatDialerLCDViewText PHIsInAirplaneMode PHPreferencesGetValue "
		"PHPreferencesGetValueInDomain PHPreferencesSetValue PHPreferencesSetValueInDomain " },
	{ "/System/iOSSupport/System/Library/PrivateFrameworks/Silex.framework/Silex",
		"SXAnimatedImageResourceResponse:SXImageResourceResponse SXContext:NSObject SXFrameworkAssembly:NSObject "
		"SXHostApplication:NSObject SXImageDecodingTools:NSObject SXImageResourceResponse:SXResourceResponse "
		"SXJSONDictionary:SXJSONObject SXJSONObject:NSObject SXSwiftFrameWorkAssembly:SXFrameworkAssembly ",
		"" },
	{ "/System/iOSSupport/System/Library/PrivateFrameworks/UIAccessibility.framework/UIAccessibility",
		"",
		"UIAXTimeStringForDuration UIAccessibilitySpeakAndDoNotBeInterrupted UIAccessibilityTraitTextEntry " },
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

static void same(NSString *text, NSString *expected, const char *what)
{
	if ([text isEqual:expected]) return;
	printf("FAIL: %s is %s\n", what, text ? [[text description] UTF8String] : "nil");
	failures++;
}

// Looks in the frameworks themselves, because other libraries may have the same name.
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
		Class class = (Class)dlsym(handles[i], [[@"OBJC_CLASS_$_" stringByAppendingString:names[0]] UTF8String]);
		expect(class && [NSStringFromClass(class_getSuperclass(class)) isEqualToString:names[1]], [each UTF8String]);
#ifdef DARLING
		// The classes are stubs here: a message that nobody implements gives nil.
		NSObject *object = [[[class alloc] init] autorelease];
		expect(object && ![class performSelector:@selector(darlingTestMessage)] && ![object performSelector:@selector(darlingTestMessage)], [each UTF8String]);
#endif
	}
	for (NSString *each in words(frameworks[i][2])) expect(![each length] || dlsym(handles[i], [each UTF8String]), [each UTF8String]);
}

static void testTelephone(void)
{
	NSString *domain = @"org.darlinghq.test.private-stub-apps";
	id (*get)(id, id) = CALL(id, PHPreferencesGetValueInDomain, id, id);
	void (*set)(id, id, id) = CALL(void, PHPreferencesSetValueInDomain, id, id, id);
	set(@"key", nil, domain); // from a run that was stopped
	expect(!get(@"key", domain), "preference before it is set");
	set(@"key", @[@1, @"two"], domain);
	expect([get(@"key", domain) isEqual:(@[@1, @"two"])], "preference");
	expect([[(id)CFPreferencesCopyAppValue(CFSTR("key"), (CFStringRef)domain) autorelease] isEqual:(@[@1, @"two"])], "preference in the domain");
	expect(!get(@"key", nil), "preference without a domain");
	set(@"key", nil, domain);
	expect(!get(@"key", domain), "preference after it is removed");
	expect(CALL(BOOL, PHDeviceSupportsDualSim, void)() && !CALL(BOOL, PHIsInAirplaneMode, void)(), "telephone");

	NSNumberFormatter *(*formatter)(void) = CALL(NSNumberFormatter *, SharedNumberFormatter, void);
	expect([formatter() isKindOfClass:[NSNumberFormatter class]] && [formatter() numberStyle] == NSNumberFormatterNoStyle && formatter() == formatter(), "number formatter");
}

static void testAccessibility(void)
{
	static const struct { double duration; const char *text; } times[] = { { 0, "0:0:0.000000" }, { 0.1234567, "0:0:0.123457" }, { 59, "0:0:59.000000" },
		{ 60, "0:1:0.000000" }, { 3599, "0:59:59.000000" }, { 3661.5, "1:1:1.500000" }, { 90061, "25:1:1.000000" }, { 1e6, "277:46:40.000000" },
		{ -5, "0:0:-5.000000" }, { -61.25, "0:-1:-1.250000" }, { -3700, "-1:-1:-40.000000" } };
	for (size_t i = 0; i < sizeof(times) / sizeof(times[0]); i++) {
		NSString *text = CALL(NSString *, UIAXTimeStringForDuration, double)(times[i].duration);
		same([NSString stringWithString:text], [NSString stringWithUTF8String:times[i].text], times[i].text);
	}
}

static void testAudio(void)
{
	// The functions are those of AudioToolbox.
	void *toolbox = dlopen("/System/Library/Frameworks/AudioToolbox.framework/AudioToolbox", RTLD_NOW);
	for (NSString *each in words(frameworks[0][2])) expect(toolbox && dlsym(toolbox, [each UTF8String]) == find([each UTF8String]), [each UTF8String]);
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	setvbuf(stdout, NULL, _IOLBF, 0);

	for (int i = 0; i < frameworkCount; i++) {
		handles[i] = dlopen(frameworks[i][0], RTLD_NOW);
		if (!handles[i]) printf("FAIL: %s\n", dlerror());
		if (!handles[i]) failures++;
	}
	if (!failures) {
		for (int i = 0; i < frameworkCount; i++) testNames(i);
		testTelephone();
		testAccessibility();
		testAudio();
	}
	puts(failures ? "FAILED" : "PASS");
	[pool drain];
	return failures != 0;
}
