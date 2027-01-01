// CFLAGS: -framework Foundation -framework QuickLook -framework Network
// Copyright (C) 2026 Lubos Dolezel
//
// QuickLook preview property keys and the Network POSIX error domain: the
// strings are the ones macOS holds. Prints OK, or the failures with a non-zero
// exit status.
#import <Foundation/Foundation.h>
#import <QuickLook/QuickLook.h>
#import <Network/Network.h>
#include <stdio.h>

int main(void) {
	const struct {
		const char *name;
		CFStringRef value;
		NSString *expected;
	} rows[] = {
		{"kQLPreviewPropertyAttachmentDataKey", kQLPreviewPropertyAttachmentDataKey, @"AttachmentData"},
		{"kQLPreviewPropertyAttachmentsKey", kQLPreviewPropertyAttachmentsKey, @"Attachments"},
		{"kQLPreviewPropertyHeightKey", kQLPreviewPropertyHeightKey, @"Height"},
		{"kQLPreviewPropertyMIMETypeKey", kQLPreviewPropertyMIMETypeKey, @"MimeType"},
		{"kQLPreviewPropertyTextEncodingNameKey", kQLPreviewPropertyTextEncodingNameKey, @"TextEncoding"},
		{"kQLPreviewPropertyWidthKey", kQLPreviewPropertyWidthKey, @"Width"},
		{"kNWErrorDomainPOSIX", kNWErrorDomainPOSIX, @"kNWErrorDomainPOSIX"},
	};
	int failures = 0;
	for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
		if (![(NSString *)rows[i].value isEqualToString:rows[i].expected]) {
			printf("FAIL: %s\n", rows[i].name);
			failures++;
		}
	}
	if (!failures)
		printf("OK\n");
	return failures != 0;
}
