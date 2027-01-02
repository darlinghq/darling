// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>

// Notification names and keys, with the text that they have on macOS 26.7.3. Darling posts none of the notifications.
NSString *const TUBundleIdentifierMobilePhoneApplication = @"com.apple.mobilephone";
NSString *const TUCallCapabilitiesThumperCallingChangedNotification = @"TUCallCapabilitiesThumperCallingChangedNotification";
NSString *const TUCallCenterCallStatusChangedNotification = @"TUCallCenterCallStatusChangedNotification";
NSString *const TUCallCenterVideoCallStatusChangedNotification = @"TUCallCenterVideoCallStatusChangedNotification";
NSString *const TUCallHistoryControllerRecentCallsDidChangeNotification = @"TUCallHistoryControllerRecentCallsDidChangeNotification";
NSString *const TUCallHistoryControllerUnreadCallCountDidChangeNotification = @"TUCallHistoryControllerUnreadCallCountDidChangeNotification";
NSString *const TUCallUserActivityDestinationIDKey = @"TUCallUserActivityDestinationIDKey";
NSString *const TUCallUserActivityHandleKey = @"TUCallUserActivityHandleKey";
NSString *const TUCallUserActivityProviderIdentifierKey = @"TUCallUserActivityProviderIdentifierKey";
NSString *const TUMetadataCacheDidFinishUpdatingNotification = @"com.apple.telephonyutilities.TUMetadataCacheDidFinishUpdatingNotification";
NSString *const TUPrivacyRulesChangedNotification = @"com.apple.TelephonyUtilities.TUPrivacyManager.RulesChanged";
NSString *const TUVideoDeviceControllerDeviceDidReceiveErrorErrorKey = @"TUVideoDeviceControllerDeviceDidReceiveErrorError";
NSString *const TUVideoDeviceControllerReceivedFirstPreviewFrameNotification = @"TUVideoDeviceControllerReceivedFirstPreviewFrame";

// The address of the settings pane that lists the blocked callers.
// GUESS: macOS names a pane in the address. Which one is unknown, so this opens the settings without a pane.
NSURL *TUBlocklistURL(void)
{
	return [NSURL URLWithString:@"x-apple.systempreferences:"];
}
