// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Names of two private frameworks that Maps, News and Weather import, with the results of macOS 26.7.3.
// Build on a Mac: clang -fno-objc-arc private_stub_mapssync.m -framework Foundation

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>

#ifndef ROOT
#define ROOT ""
#endif

// A framework, its classes with their superclasses, and its other names
static const char *const frameworks[][3] = {
	{ "/System/Library/PrivateFrameworks/MapsSync.framework/MapsSync",
		"MSAnonymousCredential:MapsSyncObject MSCachedCuratedCollection:MapsSyncObject "
		"MSCachedCuratedCollectionRequest:MapsSyncRequest MSCollection:MapsSyncObject "
		"MSCollectionItem:MapsSyncObject MSCollectionPlaceItem:MSCollectionItem "
		"MSCollectionPlaceItemRequest:MapsSyncRequest MSCollectionRequest:MapsSyncRequest "
		"MSCollectionTransitItem:MSCollectionItem MSCollectionTransitItemRequest:MapsSyncRequest "
		"MSCuratedCollection:MapsSyncObject MSCuratedCollectionRequest:MapsSyncRequest "
		"MSFavoriteItem:MapsSyncObject MSHistoryCuratedCollection:MSHistoryItem "
		"MSHistoryDirectionsItem:MSHistoryItem MSHistoryEvDirectionsItem:MSHistoryDirectionsItem "
		"MSHistoryItem:MapsSyncObject MSHistoryItemRequest:MapsSyncRequest MSHistoryMarkedLocation:MSHistoryItem "
		"MSHistoryMarkedLocationRequest:MapsSyncRequest MSHistoryMultiPointRoute:MSHistoryItem "
		"MSHistoryPlaceItem:MSHistoryItem MSHistoryPlaceItemRequest:MapsSyncRequest "
		"MSHistorySearchItem:MSHistoryItem MSHistoryTransitItem:MSHistoryItem MSIncidentReport:MapsSyncObject "
		"MSIncidentReportRequest:MapsSyncRequest MSRAPRecord:MapsSyncObject MSRAPRecordRequest:MapsSyncRequest "
		"MSReviewedPlace:MapsSyncObject MSReviewedPlaceRequest:MapsSyncRequest MSUserRoute:MapsSyncObject "
		"MSUserRouteRequest:MapsSyncRequest MSVehicle:MapsSyncObject MSVehicleRequest:MapsSyncRequest "
		"MSVisitedLocationRequest:MapsSyncRequest ",
		"" },
	{ "/System/Library/PrivateFrameworks/TeaFoundation.framework/TeaFoundation",
		"TFCrashSimulator:NSObject TFDiagnosticFileCollectionCoordinator:NSObject TFMultiDelegate:NSObject "
		"TFTeaFoundationAssembly:NSObject ",
		"TFAmIBeingDebugged TFCallbackScopeAny TFSetupCrashDetector TFCompletedStartup " },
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
		// Swift classes of macOS have the name of their module before a dot.
		Class class = (Class)dlsym(handles[i], [[@"OBJC_CLASS_$_" stringByAppendingString:[names objectAtIndex:0]] UTF8String]);
		expect(class && [[[NSStringFromClass(class_getSuperclass(class)) componentsSeparatedByString:@"."] lastObject] isEqualToString:[names objectAtIndex:1]], [each UTF8String]);
#ifdef DARLING
		// The classes are stubs here: a message that nobody implements gives nil.
		expect(class && ![class performSelector:@selector(darlingTestMessage)], [each UTF8String]);
#endif
	}
	for (NSString *each in words(frameworks[i][2])) expect(![each length] || dlsym(handles[i], [each UTF8String]), [each UTF8String]);
}

static void testFunctions(void)
{
	expect(!((BOOL (*)(void))find("TFAmIBeingDebugged"))(), "no debugger");
	id (*scope)(void) = (id (*)(void))find("TFCallbackScopeAny");
	id first = scope(), second = scope();
	expect(first && second && first != second, "a new scope for each call");
	((void (*)(void))find("TFSetupCrashDetector"))();
	((void (*)(void))find("TFCompletedStartup"))();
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
		if (!failures) testFunctions();
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
