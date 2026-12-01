// CFLAGS: -framework Foundation -framework PDFKit
// Copyright (C) 2026 fr4nck
//
// The PDFPage image initialization option keys PDFPageImageInitializationOptionMediaBox and
// PDFPageImageInitializationOptionCompressionQuality. The documentation gives no string values: this test pins the symbol names
// Darling uses (GUESS, not probed on macOS) and checks that each key is a non-empty NSString and that the two differ.
// Prints OK, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#import <PDFKit/PDFKit.h>
#include <stdio.h>

static int failures;

static void checkKey(const char *name, NSString *value)
{
	if (value == nil || ![value isKindOfClass:[NSString class]] || [value length] == 0) {
		printf("FAIL: %s is nil, not an NSString or empty\n", name);
		failures++;
	} else if (![value isEqualToString:[NSString stringWithUTF8String:name]]) {
		printf("FAIL: %s is '%s'\n", name, [value UTF8String]);
		failures++;
	}
}

int main(void)
{
	@autoreleasepool {
		checkKey("PDFPageImageInitializationOptionMediaBox", PDFPageImageInitializationOptionMediaBox);
		checkKey("PDFPageImageInitializationOptionCompressionQuality", PDFPageImageInitializationOptionCompressionQuality);
		if ([PDFPageImageInitializationOptionMediaBox isEqualToString:PDFPageImageInitializationOptionCompressionQuality]) {
			printf("FAIL: the two keys are equal\n");
			failures++;
		}
	}
	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
