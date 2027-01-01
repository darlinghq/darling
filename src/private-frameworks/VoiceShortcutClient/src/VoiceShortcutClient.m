// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>
#include <os/log.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not known. No shortcut is found, run or drawn.
DARLING_STUB_CLASS(VCVoiceShortcutClient)
DARLING_STUB_CLASS(WFIcon)
DARLING_STUB_SUBCLASS(WFAppIcon, WFIcon)
DARLING_STUB_CLASS(WFBitmapContext)
DARLING_STUB_CLASS(WFColor)
DARLING_STUB_CLASS(WFDatabaseObjectDescriptor)
DARLING_STUB_CLASS(WFType)
DARLING_STUB_SUBCLASS(WFFileType, WFType)
DARLING_STUB_CLASS(WFImage)
DARLING_STUB_SUBCLASS(WFImageIcon, WFIcon)
DARLING_STUB_CLASS(WFLocalizationContext)
DARLING_STUB_SUBCLASS(WFWorkflowCollection, WFDatabaseObjectDescriptor)
DARLING_STUB_CLASS(WFWorkflowRunDescriptor)
DARLING_STUB_SUBCLASS(WFWorkflowDatabaseRunDescriptor, WFWorkflowRunDescriptor)
DARLING_STUB_SUBCLASS(WFWorkflowDescriptor, WFDatabaseObjectDescriptor)
DARLING_STUB_CLASS(WFWorkflowIcon)
DARLING_STUB_CLASS(WFWorkflowIconDrawer)
DARLING_STUB_CLASS(WFWorkflowRunRequest)
DARLING_STUB_CLASS(WFWorkflowRunnerClient)

// The logs of Shortcuts
EXPORT const char *const WFLogSubsystem = "com.apple.shortcuts";
EXPORT const char *const WFLogCategoryAutomatorMigration = "AutomatorMigration";
EXPORT const char *const WFLogCategoryEditor = "Editor";
EXPORT const char *const WFLogCategoryFolders = "Folders";
EXPORT const char *const WFLogCategoryGeneral = "General";
EXPORT const char *const WFLogCategoryRunningState = "RunningState";
EXPORT const char *const WFLogCategorySecurity = "Security";
EXPORT const char *const WFLogCategoryTriggers = "Triggers";
EXPORT const char *const WFLogCategoryWorkflowExecution = "WorkflowExecution";

EXPORT os_log_t getWFGeneralLogObject(void)
{
	static os_log_t log;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ log = os_log_create(WFLogSubsystem, WFLogCategoryGeneral); });
	return log;
}

// Where a shortcut was started
EXPORT NSString *const WFWorkflowRunSourceDockMenu = @"dockmenu";
EXPORT NSString *const WFWorkflowRunSourceHandoff = @"handoff";
EXPORT NSString *const WFWorkflowRunSourceKeyboardShortcut = @"keyboard";
EXPORT NSString *const WFWorkflowRunSourceMyWorkflows = @"my-workflows";
EXPORT NSString *const WFWorkflowRunSourceRunButton = @"button";

// Kinds of shortcuts
EXPORT NSString *const WFWorkflowTypeMenuBar = @"MenuBar";
EXPORT NSString *const WFWorkflowTypeQuickActions = @"QuickActions";
EXPORT NSString *const WFWorkflowTypeReceivesInputFromSearch = @"WFWorkflowTypeReceivesInputFromSearch";
EXPORT NSString *const WFWorkflowTypeReceivesOnScreenContent = @"ReceivesOnScreenContent";
EXPORT NSString *const WFWorkflowTypeShareSheet = @"ActionExtension";
EXPORT NSString *const WFWorkflowTypeWatch = @"Watch";

// GUESS: a CGFloat. Only the value 0 is known.
EXPORT const CGFloat WFWorkflowIconDrawerAutomaticDimension = 0;

// Stub: nothing is drawn here, so there is no context to keep. GUESS: the argument.
EXPORT void WFWorkflowIconDrawerGloballyCacheDrawerContext(BOOL cache)
{
}

EXPORT BOOL VCIsInternalBuild(void)
{
	return NO;
}
