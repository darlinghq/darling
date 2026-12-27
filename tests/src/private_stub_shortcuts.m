// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Names of two private frameworks that Shortcuts and Print Center import, with the results of macOS 26.7.3.
// Build on a Mac: clang -fno-objc-arc private_stub_shortcuts.m -framework Foundation

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

#ifndef ROOT
#define ROOT ""
#endif

// A framework, its classes with their superclasses, and its other names
static const char *const frameworks[][3] = {
	{ "/System/Library/PrivateFrameworks/ContentKit.framework/ContentKit",
		"WFAlert:NSObject WFAlertButton:NSObject WFApplicationContext:NSObject WFContentCollection:NSObject "
		"WFContentItem:NSObject WFFileRepresentation:WFRepresentation WFRepresentation:NSObject "
		"WFTemporaryFileManager:NSObject ",
		"WFCategoryAppleIntelligence WFHandoffSourceKey WFHandoffWorkflowControllerStateDataKey "
		"WFHandoffWorkflowControllerStateKey WFWorkflowActiveURLScheme WFHandoffContinueWorkflowActivityType "
		"WFLocalizedDisplayNameForContentCategory " },
	{ "/System/Library/PrivateFrameworks/VoiceShortcutClient.framework/VoiceShortcutClient",
		"VCVoiceShortcutClient:NSObject WFAppIcon:WFIcon WFBitmapContext:NSObject WFColor:NSObject "
		"WFDatabaseObjectDescriptor:NSObject WFFileType:WFType WFIcon:NSObject WFImage:NSObject WFImageIcon:WFIcon "
		"WFLocalizationContext:NSObject WFType:NSObject WFWorkflowCollection:WFDatabaseObjectDescriptor "
		"WFWorkflowDatabaseRunDescriptor:WFWorkflowRunDescriptor WFWorkflowDescriptor:WFDatabaseObjectDescriptor "
		"WFWorkflowIcon:NSObject WFWorkflowIconDrawer:NSObject WFWorkflowRunDescriptor:NSObject "
		"WFWorkflowRunRequest:NSObject WFWorkflowRunnerClient:NSObject ",
		"WFLogSubsystem getWFGeneralLogObject WFWorkflowIconDrawerAutomaticDimension "
		"WFWorkflowIconDrawerGloballyCacheDrawerContext VCIsInternalBuild WFLogCategoryAutomatorMigration "
		"WFLogCategoryEditor WFLogCategoryFolders WFLogCategoryGeneral WFLogCategoryRunningState "
		"WFLogCategorySecurity WFLogCategoryTriggers WFLogCategoryWorkflowExecution WFWorkflowRunSourceDockMenu "
		"WFWorkflowRunSourceHandoff WFWorkflowRunSourceKeyboardShortcut WFWorkflowRunSourceMyWorkflows "
		"WFWorkflowRunSourceRunButton WFWorkflowTypeMenuBar WFWorkflowTypeQuickActions "
		"WFWorkflowTypeReceivesInputFromSearch WFWorkflowTypeReceivesOnScreenContent WFWorkflowTypeShareSheet "
		"WFWorkflowTypeWatch " },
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

static void testConstants(void)
{
	static const char *const texts[][2] = {
		{ "WFWorkflowRunSourceDockMenu", "dockmenu" },
		{ "WFWorkflowRunSourceHandoff", "handoff" },
		{ "WFWorkflowRunSourceKeyboardShortcut", "keyboard" },
		{ "WFWorkflowRunSourceMyWorkflows", "my-workflows" },
		{ "WFWorkflowRunSourceRunButton", "button" },
		{ "WFWorkflowTypeMenuBar", "MenuBar" },
		{ "WFWorkflowTypeQuickActions", "QuickActions" },
		{ "WFWorkflowTypeReceivesInputFromSearch", "WFWorkflowTypeReceivesInputFromSearch" },
		{ "WFWorkflowTypeReceivesOnScreenContent", "ReceivesOnScreenContent" },
		{ "WFWorkflowTypeShareSheet", "ActionExtension" },
		{ "WFWorkflowTypeWatch", "Watch" },
		{ "WFHandoffSourceKey", "Source" },
		{ "WFHandoffWorkflowControllerStateDataKey", "WorkflowControllerStateData" },
		{ "WFHandoffWorkflowControllerStateKey", "WorkflowControllerState" },
		{ "WFWorkflowActiveURLScheme", "shortcuts-production" },
	};
	for (int i = 0; i < (int)(sizeof(texts) / sizeof(texts[0])); i++) {
		NSString **text = find(texts[i][0]);
		expect([*text isEqualToString:[NSString stringWithUTF8String:texts[i][1]]], texts[i][0]);
	}
	expect(!strcmp(*(const char **)find("WFLogSubsystem"), "com.apple.shortcuts"), "WFLogSubsystem");
	for (NSString *each in words("AutomatorMigration Editor Folders General RunningState Security Triggers WorkflowExecution"))
		expect(!strcmp(*(const char **)find([[@"WFLogCategory" stringByAppendingString:each] UTF8String]), [each UTF8String]), [each UTF8String]);
	expect(*(const CGFloat *)find("WFWorkflowIconDrawerAutomaticDimension") == 0, "dimension");
}

static void testFunctions(void)
{
	id (*log)(void) = (id (*)(void))find("getWFGeneralLogObject");
	expect(log() && log() == log(), "one log");
	expect(!((BOOL (*)(void))find("VCIsInternalBuild"))(), "no internal build");
	NSString *(*name)(NSString *) = (NSString *(*)(NSString *))find("WFLocalizedDisplayNameForContentCategory");
	NSString *category = *(NSString **)find("WFCategoryAppleIntelligence");
	expect([category length] > 0, "WFCategoryAppleIntelligence");
	expect([name(@"NoSuchCategory") isEqualToString:@""] && [name(category) isEqualToString:category], "names of categories");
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
		if (!failures) testConstants();
		if (!failures) testFunctions();
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
