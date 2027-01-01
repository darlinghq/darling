// CFLAGS: -framework Foundation -framework ImageCaptureCore
// Copyright (C) 2026 fr4nck
//
// The camera capabilities (ICCameraDeviceCan...) and download options (ICDownloadsDirectoryURL...) are checked the
// same way (values macOS 26.7.3 reports).
//
// The ImageCaptureCore transport types ICTransportTypeUSB, ICTransportTypeBluetooth and ICTransportTypeTCPIP, the
// scanner statuses ICScannerStatusWarmingUp and ICScannerStatusWarmUpDone, and the status keys
// ICStatusNotificationKey and ICLocalizedStatusNotificationKey are exported NSString constants. The documentation gives no
// string values: this test pins the values macOS 26.7.3 and 10.14.4 report (the symbol names; black-box observation) and
// checks that each constant is a non-empty NSString that differs from the others. The constants are used with the types
// of the public headers (ICDeviceTransport, ICDeviceStatus, NSString*).
// Prints OK, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#import <ImageCaptureCore/ImageCaptureCore.h>
#include <stdio.h>

static int g_failures = 0;

int main(void)
{
	@autoreleasepool {
		struct { const char *name; NSString *value; } constants[] = {
			{ "ICCameraDeviceCanDeleteOneFile", ICCameraDeviceCanDeleteOneFile },
			{ "ICCameraDeviceCanDeleteAllFiles", ICCameraDeviceCanDeleteAllFiles },
			{ "ICCameraDeviceCanTakePicture", ICCameraDeviceCanTakePicture },
			{ "ICCameraDeviceCanSyncClock", ICCameraDeviceCanSyncClock },
			{ "ICDownloadsDirectoryURL", ICDownloadsDirectoryURL },
			{ "ICSaveAsFilename", ICSaveAsFilename },
			{ "ICSavedFilename", ICSavedFilename },
			{ "ICSavedAncillaryFiles", ICSavedAncillaryFiles },
			{ "ICOverwrite", ICOverwrite },
			{ "ICDeleteAfterSuccessfulDownload", ICDeleteAfterSuccessfulDownload },
			{ "ICDownloadSidecarFiles", ICDownloadSidecarFiles },
			{ "ICTransportTypeMassStorage", ICTransportTypeMassStorage },
			{ "ICTransportTypeUSB", ICTransportTypeUSB },
			{ "ICTransportTypeBluetooth", ICTransportTypeBluetooth },
			{ "ICTransportTypeTCPIP", ICTransportTypeTCPIP },
			{ "ICScannerStatusWarmingUp", ICScannerStatusWarmingUp },
			{ "ICScannerStatusWarmUpDone", ICScannerStatusWarmUpDone },
			{ "ICStatusNotificationKey", ICStatusNotificationKey },
			{ "ICLocalizedStatusNotificationKey", ICLocalizedStatusNotificationKey },
		};
		size_t count = sizeof(constants) / sizeof(constants[0]);

		for (size_t i = 0; i < count; i++) {
			NSString *value = constants[i].value;

			if (value == nil || ![value isKindOfClass:[NSString class]] || [value length] == 0) {
				printf("FAIL: %s is nil, not an NSString or empty\n", constants[i].name);
				g_failures++;
				continue;
			}
			if (![value isEqualToString:[NSString stringWithUTF8String:constants[i].name]]) {
				printf("FAIL: %s is '%s'\n", constants[i].name, [value UTF8String]);
				g_failures++;
			}
			for (size_t j = i + 1; j < count; j++) {
				if ([value isEqualToString:constants[j].value]) {
					printf("FAIL: %s and %s have the same value\n", constants[i].name, constants[j].name);
					g_failures++;
				}
			}
		}

		// The status keys are typed ICDeviceStatus, as the keys of -device:didReceiveStatusInformation:'s dictionary
		ICDeviceStatus key = ICStatusNotificationKey;
		NSDictionary<ICDeviceStatus, id> *status = @{ key: @"a", ICLocalizedStatusNotificationKey: @"b" };

		if ([status count] != 2 || ![status[ICLocalizedStatusNotificationKey] isEqual:@"b"]) {
			printf("FAIL: status dictionary lookup\n");
			g_failures++;
		}
	}
	printf(g_failures ? "FAILED\n" : "OK\n");
	return g_failures ? 1 : 0;
}
