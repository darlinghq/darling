// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Names of six private frameworks that Photos, Find My, Passwords and TV import, with the results of
// macOS 26.7.3.
// Build on a Mac: clang -fno-objc-arc private_stub_media.m -framework AppKit

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>

#ifndef ROOT
#define ROOT ""
#endif

// A framework, its classes with their superclasses, and its other names
static const char *const frameworks[][3] = {
	{ "/System/Library/PrivateFrameworks/MediaConversionService.framework/MediaConversionService",
		"PAImageConversionServiceClient:NSObject PAVideoConversionServiceClient:NSObject ",
		"PAMediaConversionServiceOptionAVIncludeMetadataKey "
		"PAMediaConversionServiceOptionAVMetadataIncludeLocationKey "
		"PAMediaConversionServiceOptionExportPresetNameKey PAMediaConversionServiceOptionFormatConversionOnlyKey "
		"PAMediaConversionServiceOptionJobPriorityKey PAMediaConversionServiceOptionMetadataPolicyKey "
		"PAMediaConversionServiceOptionOutputFileTypeKey PAMediaConversionServiceOptionRequestReasonKey "
		"PAMediaConversionServiceOptionScaleFactorKey PAMediaConversionServiceResultDataKey " },
	{ "/System/Library/PrivateFrameworks/SPOwner.framework/SPOwner",
		"SPBTFindingSession:NSObject SPBTFindingSessionConfig:NSObject SPBeacon:NSObject SPBeaconRole:NSObject "
		"SPBeaconUpdates:NSObject SPOwnerSession:NSObject ",
		"SPSeparationAlertUserInfoLocationKey SPBeaconSharingErrorDomain SPCommandErrorDomain "
		"SPSeparationAlertLeftBehindDevicesCategoryIdentifier SPSeparationAlertLeftBehindItemsCategoryIdentifier "
		"SPSeparationAlertLeftWhileTravelingDevicesCategoryIdentifier "
		"SPSeparationAlertLeftWhileTravelingItemsCategoryIdentifier SPSeparationAlertUserInfoBeaconIdentifiersKey "
		"SPSeparationAlertUserInfoSafeLocationKey SPBeaconRoleIdOther " },
	{ "/System/Library/PrivateFrameworks/SafariCore.framework/SafariCore",
		"WBSAnalyticsLogger:NSObject WBSFeatureAvailability:NSObject ",
		"WBSPasswordsEnableMenuBarExtraKey WBSPasswordsMenuBarAppBundleIdentifier " },
	{ "/System/Library/PrivateFrameworks/ShareServicesCore.framework/ShareServicesCore",
		"SBLAssetsShareKitManager:SBLShareKitManager SBLDebugShareKitManager:SBLShareKitManager "
		"SBLShareKitManager:NSObject ",
		"kSBLPreSharingAlertCancelButtonTitle kSBLPreSharingAlertConfirmButtonTitle kSBLPreSharingAlertMessage "
		"kSBLPreSharingAlertNeeded kSBLPreSharingAlertTitle kSBLSelectionCustomThumbnailKey kSBLSelectionTitleKey "
		"kSBLShareKitFullscreenKey kSBLShareKitPublishLocationKey kSBLShareKitScreenInfoKey "
		"kSBLShareKitSharedAlbumActionKey kSBLShareKitWindowKey SBLShareKitSharingParameterBounds "
		"SBLShareKitSharingParameterImage " },
	{ "/System/Library/PrivateFrameworks/SocialUI.framework/SocialUI",
		"SOAddRecipientFieldViewController:SOChatViewController SOChatDisplayController:NSResponder "
		"SOChatViewController:NSViewController SOInputLineViewController:SOChatViewController "
		"SONewChatDisplayController:SOChatDisplayController SORecipientBarViewController:SOChatViewController "
		"SOTokenAttachmentCell:NSTokenAttachmentCell SOTokenField:NSTokenField "
		"SOTokenFieldController:SOAddRecipientFieldViewController ",
		"SOChatDisplayControllerRecipientsDidChangeNotification SOUIBundle " },
	{ "/System/Library/PrivateFrameworks/TVLibrary.framework/TVLibrary",
		"TVLibraryActivityButtonController:NSViewController TVLibraryInterfaceGlue:NSObject "
		"TVLibraryViewController:NSViewController TVPlaybackEngineProvider:NSObject ",
		"TVPlaybackEngineDidFinishPlaybackNotification TVPlaybackEngineDidReportPlaybackToUTSNotification "
		"TVPlaybackEngineDidStopPlaybackNotification TVPlaybackEngineVideoDidCrossPostPlayBoundaryNotification "
		"TVPlaybackEngineWillStartPlaybackNotification TVPlaybackPIPModeExitedNotification "
		"TVPlaybackPlayheadPositionRangeChangedNotification " },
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

static void testTexts(void)
{
	static const char *const texts[][2] = {
		{ "PAMediaConversionServiceOptionAVIncludeMetadataKey", "PAMediaConversionServiceOptionAVIncludeMetadataKey" },
		{ "PAMediaConversionServiceOptionAVMetadataIncludeLocationKey", "PAMediaConversionServiceOptionAVMetadataIncludeLocationKey" },
		{ "PAMediaConversionServiceOptionExportPresetNameKey", "PAMediaConversionServiceOptionExportPresetNameKey" },
		{ "PAMediaConversionServiceOptionFormatConversionOnlyKey", "PAMediaConversionServiceOptionFormatConversionOnlyKey" },
		{ "PAMediaConversionServiceOptionJobPriorityKey", "PAMediaConversionServiceOptionJobPriorityKey" },
		{ "PAMediaConversionServiceOptionMetadataPolicyKey", "PAMediaConversionServiceOptionMetadataPolicyKey" },
		{ "PAMediaConversionServiceOptionOutputFileTypeKey", "PAMediaConversionServiceOptionOutputFileTypeKey" },
		{ "PAMediaConversionServiceOptionRequestReasonKey", "PAMediaConversionServiceOptionRequestReasonKey" },
		{ "PAMediaConversionServiceOptionScaleFactorKey", "PAMediaConversionServiceOptionScaleFactorKey" },
		{ "PAMediaConversionServiceResultDataKey", "PAMediaConversionServiceResultDataKey" },
		{ "SPSeparationAlertUserInfoLocationKey", "SPSeparationAlertUserInfoLocationKey" },
		{ "WBSPasswordsEnableMenuBarExtraKey", "EnableMenuBarExtra" },
		{ "WBSPasswordsMenuBarAppBundleIdentifier", "com.apple.Passwords.MenuBarExtra" },
		{ "kSBLPreSharingAlertCancelButtonTitle", "kSBLPreSharingAlertCancelButtonTitle" },
		{ "kSBLPreSharingAlertConfirmButtonTitle", "kSBLPreSharingAlertConfirmButtonTitle" },
		{ "kSBLPreSharingAlertMessage", "kSBLPreSharingAlertMessage" },
		{ "kSBLPreSharingAlertNeeded", "kSBLPreSharingAlertNeeded" },
		{ "kSBLPreSharingAlertTitle", "kSBLPreSharingAlertTitle" },
		{ "kSBLSelectionCustomThumbnailKey", "kSBLSelectionCustomThumbnailKey" },
		{ "kSBLSelectionTitleKey", "kSBLSelectionTitleKey" },
		{ "kSBLShareKitFullscreenKey", "kSBLShareKitFullscreenKey" },
		{ "kSBLShareKitPublishLocationKey", "kSBLShareKitPublishLocationKey" },
		{ "kSBLShareKitScreenInfoKey", "kSBLShareKitScreenInfoKey" },
		{ "kSBLShareKitSharedAlbumActionKey", "kSBLShareKitSharedAlbumActionKey" },
		{ "kSBLShareKitWindowKey", "kSBLShareKitWindowKey" },
		{ "SBLShareKitSharingParameterBounds", "bounds" },
		{ "SBLShareKitSharingParameterImage", "image" },
		{ "SOChatDisplayControllerRecipientsDidChangeNotification", "SOChatDisplayControllerRecipientsDidChangeNotification" },
		{ "TVPlaybackEngineDidFinishPlaybackNotification", "TVPlaybackEngineDidFinishPlaybackNotification" },
		{ "TVPlaybackEngineDidReportPlaybackToUTSNotification", "TVPlaybackEngineDidReportPlaybackToUTSNotification" },
		{ "TVPlaybackEngineDidStopPlaybackNotification", "TVPlaybackEngineDidStopPlaybackNotification" },
		{ "TVPlaybackEngineVideoDidCrossPostPlayBoundaryNotification", "TVPlaybackEngineVideoDidCrossPostPlayBoundaryNotification" },
		{ "TVPlaybackEngineWillStartPlaybackNotification", "TVPlaybackEngineWillStartPlaybackNotification" },
		{ "TVPlaybackPIPModeExitedNotification", "TVPlaybackPIPModeExitedNotification" },
		{ "TVPlaybackPlayheadPositionRangeChangedNotification", "TVPlaybackPlayheadPositionRangeChangedNotification" },
	};
	for (int i = 0; i < (int)(sizeof(texts) / sizeof(texts[0])); i++) {
		NSString **text = find(texts[i][0]);
		expect([*text isEqualToString:[NSString stringWithUTF8String:texts[i][1]]], texts[i][0]);
	}
}

static void testOthers(void)
{
	expect(*(const NSInteger *)find("SPBeaconRoleIdOther") == 999, "SPBeaconRoleIdOther");
	NSBundle *bundle = ((NSBundle *(*)(void))find("SOUIBundle"))();
	expect(bundle && bundle == [NSBundle bundleForClass:NSClassFromString(@"SOTokenField")], "SOUIBundle");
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
		// The names are only used if all names are there.
		if (!failures) testTexts();
		if (!failures) testOthers();
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
