// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>
#include <os/log.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not known, so there are no contacts, transfers or focus states.
DARLING_STUB_CLASS(IMContactStore)
DARLING_STUB_CLASS(IMFeatureFlags)
DARLING_STUB_CLASS(IMFileTransfer)
DARLING_STUB_CLASS(IMFocusStateManager)

EXPORT NSString *const IMBalloonPluginIdentifierDT = @"com.apple.DigitalTouchBalloonProvider";
EXPORT NSString *const IMBalloonPluginIdentifierHandwriting = @"com.apple.Handwriting.HandwritingProvider";
EXPORT NSString *const IMBalloonPluginIdentifierMessageExtension = @"com.apple.messages.MSMessageExtensionBalloonPlugin";
EXPORT NSString *const IMClientSetupContextPinnedChatIdentifiers = @"pinnedChatIdentifiers";
EXPORT NSString *const IMServiceCapabilitySpamFilteringExtensions = @"SpamFilteringExtensions";
EXPORT NSString *const IMServiceNameSMS = @"SMS";
EXPORT NSString *const IMServiceNameiMessage = @"iMessage";

// GUESS: the text is the name. On macOS it is another one.
EXPORT NSString *const IMBalloonPluginIdentifierPhotos = @"IMBalloonPluginIdentifierPhotos";

// One log for each category, which os_log_create keeps. GUESS: the subsystem, and the default log for no category.
EXPORT os_log_t IMLogHandleForCategory(const char *category)
{
	return category ? os_log_create("com.apple.Messages", category) : OS_LOG_DEFAULT;
}

// GUESS: the category
EXPORT os_log_t IMClientTelemetryLogHandle(void)
{
	return IMLogHandleForCategory("ClientTelemetry");
}

EXPORT BOOL IMIsRunningInScreenshotTesting(void)
{
	return NO;
}

EXPORT BOOL IMSupportsUserNotifications(void)
{
	return YES;
}

// QUIRK: only exact names count. A general type such as public.image is not supported, although its kinds are.
// GUESS: types that are not in this list are not supported.
EXPORT BOOL IMIsSupportedUTIType(NSString *type)
{
	static NSString *const types[] = {
		@"public.jpeg", @"public.png", @"public.heic", @"public.heif", @"public.heics", @"public.tiff",
		@"public.jpeg-2000", @"org.webmproject.webp", @"com.compuserve.gif", @"com.microsoft.bmp",
		@"com.adobe.raw-image", @"com.apple.quicktime-movie", @"com.apple.m4v-video", @"public.mpeg-4",
		@"public.3gpp", @"public.3gpp2", @"public.avi", @"com.apple.coreaudio-format",
		@"org.3gpp.adaptive-multi-rate-audio", @"public.vcard",
	};
	for (size_t i = 0; i < sizeof(types) / sizeof(types[0]); i++) if ([types[i] isEqualToString:type]) return YES;
	return NO;
}

// Stubs: what these three do, their arguments and their results are not known. NULL also reads as nil, NO or 0.
EXPORT void *IMPrewarmXPCInterfaces(void)
{
	NSLog(@"STUB: IMPrewarmXPCInterfaces does nothing");
	return NULL;
}

EXPORT void *IMSetEmbeddedTempDirectory(void)
{
	NSLog(@"STUB: IMSetEmbeddedTempDirectory does nothing");
	return NULL;
}

EXPORT void *IMSetImageSourceAllowableTypes(void)
{
	NSLog(@"STUB: IMSetImageSourceAllowableTypes does nothing");
	return NULL;
}
