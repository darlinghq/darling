// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Names of four private frameworks that Clock imports, with the results of macOS 26.7.3. Two exist only for Mac Catalyst.
// The texts of macOS are not checked where Darling has its own. Build on a Mac: clang -fno-objc-arc
// -target x86_64-apple-ios26.0-macabi -isysroot "$(xcrun --show-sdk-path)" private_stub_clock.m -framework Foundation

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/message.h>
#include <objc/runtime.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#ifndef ROOT
#define ROOT ""
#endif
#define CALL(type, name, ...) ((type (*)(__VA_ARGS__))find(#name))

// A framework, its classes with their superclasses, and its other names
static const char *const frameworks[][3] = {
	{ "/System/Library/PrivateFrameworks/MobileTimer.framework/MobileTimer",
		"ClockManager:NSObject MTAlarm:NSObject MTAlarmDataSource:NSObject MTAlarmManager:NSObject "
		"MTAnalytics:NSObject MTDateFormatting:NSObject MTSound:NSObject MTStopwatch:NSObject "
		"MTStopwatchManager:NSObject MTTimer:NSObject MTTimerDataSource:NSObject MTTimerManager:NSObject "
		"MTUserNotificationAppDelegate:NSObject MTWidgetUtilities:NSObject WorldClockCity:NSObject "
		"WorldClockManager:NSObject MTMutableAlarm:MTAlarm MTMutableTimer:MTTimer MTCreateAlarmIntent:INIntent "
		"MTDisableAlarmIntent:INIntent MTEnableAlarmIntent:INIntent MTToggleAlarmIntent:INIntent "
		"MTUpdateAlarmIntent:INIntent ",
		"MTTimerManagerFiringTimerChanged MTTimerManagerPreferencesChanged MTTimerManagerStateReset "
		"MTTimerManagerTimersChanged MobileTimerFrameworkPreferencesChanged kMTCAClockAlarmActivations "
		"kMTCAClockAlarmDeactivations kMTCAStopwatchLaps kMTCAStopwatchPauses kMTCAStopwatchResets "
		"kMTCAStopwatchStarts kMTCATimerCancels kMTCATimerPauses kMTCATimerResumes kMTCATimerStarts "
		"kMTCAWorldClockAdds kMTCAWorldClockRemoves kStartTimerActionID kStopTimerActionID FormatTime "
		"ResetTimeFormatter DateMaskToString DetailDateMaskToString MTCurrentDateProvider MTLogForCategory "
		"MTIdiomIpad MTShouldHandleForBedtime " },
	{ "/System/Library/PrivateFrameworks/MobileTimerSupport.framework/MobileTimerSupport",
		"DefaultDateProvider:NSObject MTAppIntentsProvider:NSObject MTLegacyStopwatchMigrator:NSObject "
		"MTStopwatchViewModel:NSObject ",
		"" },
	{ "/System/iOSSupport/System/Library/PrivateFrameworks/MobileTimerUI.framework/MobileTimerUI",
		"MTUIAnalogClockView:UIView MTUIGlyphTimeView:UIView MTUITimerCountdownView:UIView "
		"MTUIWorldClockCellView:UIView MTUIDateLabel:UIView MTUIDigitalClockLabel:MTUIDateLabel "
		"MTUITimeView:UILabel MTUIBaseTableViewCell:UITableViewCell MTUIChevronTableViewCell:MTUIBaseTableViewCell ",
		"MTUIIsPadIdiom MTUIIsPhoneIdiom MTUIIsVeryWidePhoneSize MTUIShouldUseLargePadLayout MTUIMainScreenScale "
		"MTUIRoundToPixel MTUILocationCoordinate2DMake " },
	{ "/System/iOSSupport/System/Library/PrivateFrameworks/NetAppsUtilitiesUI.framework/NetAppsUtilitiesUI",
		"NAUITextStyleDescriptor:NSObject ",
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

static void testTimer(void)
{
	for (NSString *each in words("MTTimerManagerFiringTimerChanged MTTimerManagerPreferencesChanged MTTimerManagerStateReset MTTimerManagerTimersChanged")) {
		NSString **key = find([each UTF8String]);
		expect(key && [*key isEqualToString:each], [each UTF8String]);
	}
	static const struct { double time; const char *text; } times[] = { { 0, "00:00.00" }, { 0.29, "00:00.28" }, { 1.13, "00:01.12" }, { 1.239, "00:01.23" }, { 59.999, "00:59.99" }, { 61.5, "01:01.50" },
		{ 1234.57, "20:34.56" }, { 3599.999, "59:59.99" },
		{ 3600, "1:00:00.00" }, { 3661, "1:01:01.00" }, { 47220, "13:07:00.00" }, { 360000, "100:00:00.00" } };
	for (int i = 0; i < 12; i++) {
		char what[64];
		snprintf(what, sizeof(what), "text of %g seconds", times[i].time);
		expect([CALL(NSString *, FormatTime, double)(times[i].time) isEqualToString:[NSString stringWithUTF8String:times[i].text]], what);
	}
#ifdef DARLING
	for (int i = 0; i < 4; i++) {
		double odd[] = { -1.5, INFINITY, NAN, 1e30 };
		expect([CALL(NSString *, FormatTime, double)(odd[i]) isEqualToString:@"00:00.00"], "text of a time that cannot be shown");
	}
#endif
	CALL(void, ResetTimeFormatter, void)();

	NSString *(*days)(unsigned) = CALL(NSString *, DetailDateMaskToString, unsigned);
	expect([days(0) isEqualToString:@""], "no days");
	NSMutableSet *texts = [NSMutableSet set];
	for (int day = 0; day < 7; day++)
		if (days(1u << day)) [texts addObject:days(1u << day)];
	expect([texts count] == 7 && ![texts containsObject:@""], "seven different days");
	expect([days(0x7f) length] > 0 && [days(0x7f) length] < [days(0x3f) length], "every day is shorter than six days");
#ifdef DARLING
	NSArray *symbols = [[[[NSDateFormatter alloc] init] autorelease] weekdaySymbols];
	expect([days(1) isEqualToString:[symbols objectAtIndex:1]] && [days(64) isEqualToString:[symbols objectAtIndex:0]], "Monday and Sunday");
	// On macOS this one depends on something that is not known.
	expect([CALL(NSString *, DateMaskToString, unsigned)(5) isEqualToString:days(5)], "short text of two days");
#endif

	id (*provider)(void) = CALL(id, MTCurrentDateProvider, void);
	NSDate *(^now)(void) = provider();
	expect(provider() == provider() && fabs([now() timeIntervalSinceNow]) < 5, "current date");
	id (*log)(long) = CALL(id, MTLogForCategory, long);
	expect(log(0) && log(10) && log(0) != log(10) && log(0) == log(0), "logs");
	expect(!CALL(BOOL, MTIdiomIpad, void)() && CALL(BOOL, MTShouldHandleForBedtime, void)(), "answers of MobileTimer");
}

static void testViews(void)
{
	expect(CALL(BOOL, MTUIIsPadIdiom, void)() && !CALL(BOOL, MTUIIsPhoneIdiom, void)() && !CALL(BOOL, MTUIIsVeryWidePhoneSize, void)()
		&& !CALL(BOOL, MTUIShouldUseLargePadLayout, void)(), "answers of MobileTimerUI");
	double scale = CALL(double, MTUIMainScreenScale, void)(), (*pixel)(double) = CALL(double, MTUIRoundToPixel, double);
	expect(scale >= 1, "scale of the screen");
	for (double x = -1.3; x < 1.4; x += 0.1) expect(pixel(x) == round(x * scale) / scale, "round to a pixel");
	typedef struct { double latitude, longitude; } Coordinate;
	Coordinate place = CALL(Coordinate, MTUILocationCoordinate2DMake, double, double)(1.5, 200);
	expect(place.latitude == 1.5 && place.longitude == 200, "coordinate");
}

// Not yet measured on macOS 26.7.3 (see NetAppsUtilitiesUI/PROVENANCE.md).
static void testNetAppsUtilitiesUI(void)
{
	Class uiView = objc_getClass("UIView");
	Class uiLabel = objc_getClass("UILabel");
	SEL sel = @selector(_naui_beginDebuggingAutolayout);
	expect(uiView != Nil, "UIView class loaded");
	expect(uiView != Nil && [uiView respondsToSelector:sel], "UIView responds to _naui_beginDebuggingAutolayout");
	expect(uiLabel != Nil && [uiLabel respondsToSelector:sel], "UILabel inherits _naui_beginDebuggingAutolayout");
	Method cm = uiView != Nil ? class_getClassMethod(uiView, sel) : NULL;
	expect(cm != NULL, "+[UIView _naui_beginDebuggingAutolayout] registered");
	expect(cm != NULL && uiLabel != Nil && class_getClassMethod(uiLabel, sel) == cm,
		"UILabel resolves same class method as UIView");
	if (cm) {
		char ret[8] = {0};
		method_getReturnType(cm, ret, sizeof(ret));
		BOOL retOK = strcmp(ret, @encode(void)) == 0;
		BOOL argsOK = method_getNumberOfArguments(cm) == 2;
		expect(retOK, "_naui_beginDebuggingAutolayout returns void");
		expect(argsOK, "_naui_beginDebuggingAutolayout takes 0 explicit args");
#ifdef DARLING
		Dl_info impInfo = {0}, fwInfo = {0};
		IMP imp = method_getImplementation(cm);
		void *nauiSym = dlsym(handles[3], "OBJC_CLASS_$_NAUITextStyleDescriptor");
		expect(nauiSym != NULL && dladdr((const void *)imp, &impInfo) != 0 && dladdr(nauiSym, &fwInfo) != 0
			&& impInfo.dli_fbase == fwInfo.dli_fbase,
			"_naui_beginDebuggingAutolayout IMP originates in NetAppsUtilitiesUI");
#endif
		if (retOK && argsOK) {
			((void (*)(id, SEL))objc_msgSend)(uiView, sel);
			if (uiLabel != Nil)
				((void (*)(id, SEL))objc_msgSend)(uiLabel, sel);
		}
	}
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
		// The functions are only called if all names are there.
		if (!failures) {
			testTimer();
			testViews();
			testNetAppsUtilitiesUI();
		}
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
