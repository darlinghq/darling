// CFLAGS: -framework Foundation -framework CoreWLAN
//
// Copyright (C) 2026 Darling developers
//
// The CoreWLAN notification names and link quality user info keys without the k prefix.
// Values are what a public-API program printed for each constant on macOS 26.7.3.
// Each constant is declared here, so the program links only if the symbol is exported.
// Prints OK, or one line per failure with a non-zero exit status.

#import <Foundation/Foundation.h>
#include <stdio.h>

extern NSString *const CWBSSIDDidChangeNotification;
extern NSString *const CWCountryCodeDidChangeNotification;
extern NSString *const CWLinkDidChangeNotification;
extern NSString *const CWLinkQualityDidChangeNotification;
extern NSString *const CWLinkQualityNotificationRSSIKey;
extern NSString *const CWLinkQualityNotificationTransmitRateKey;
extern NSString *const CWModeDidChangeNotification;
extern NSString *const CWPowerDidChangeNotification;
extern NSString *const CWSSIDDidChangeNotification;
extern NSString *const CWScanCacheDidUpdateNotification;

int main(void)
{
	int failures = 0;
	setvbuf(stdout, NULL, _IONBF, 0);

	@autoreleasepool {
		const struct { const char *name; NSString *value; NSString *expected; } rows[] = {
			{ "CWBSSIDDidChangeNotification", CWBSSIDDidChangeNotification, @"com.apple.coreWLAN.notification.bssid" },
			{ "CWCountryCodeDidChangeNotification", CWCountryCodeDidChangeNotification, @"com.apple.coreWLAN.notification.countryCode" },
			{ "CWLinkDidChangeNotification", CWLinkDidChangeNotification, @"com.apple.coreWLAN.notification.link" },
			{ "CWLinkQualityDidChangeNotification", CWLinkQualityDidChangeNotification, @"com.apple.coreWLAN.notification.linkQuality" },
			{ "CWLinkQualityNotificationRSSIKey", CWLinkQualityNotificationRSSIKey, @"LinkQualityNotificationRSSIKey" },
			{ "CWLinkQualityNotificationTransmitRateKey", CWLinkQualityNotificationTransmitRateKey, @"LinkQualityNotificationTransmitRateKey" },
			{ "CWModeDidChangeNotification", CWModeDidChangeNotification, @"com.apple.coreWLAN.notification.mode" },
			{ "CWPowerDidChangeNotification", CWPowerDidChangeNotification, @"com.apple.coreWLAN.notification.power" },
			{ "CWSSIDDidChangeNotification", CWSSIDDidChangeNotification, @"com.apple.coreWLAN.notification.ssid" },
			{ "CWScanCacheDidUpdateNotification", CWScanCacheDidUpdateNotification, @"com.apple.coreWLAN.notification.scanCache" },
		};
		for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
			if (![rows[i].value isEqualToString: rows[i].expected]) {
				printf("FAIL: %s is %s\n", rows[i].name, [rows[i].value UTF8String]);
				failures++;
			}
		}
	}

	if (!failures)
		printf("OK\n");
	return failures != 0;
}
