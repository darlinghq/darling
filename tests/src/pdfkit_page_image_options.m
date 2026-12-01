// CFLAGS: -framework Foundation -framework PDFKit
// Copyright (C) 2026 fr4nck
//
// The PDFPage image initialization option keys (MediaBox, Rotation, UpscaleIfSmaller, CompressionQuality). The documentation gives
// no string values: this test pins the symbol names (the values the exported constants have on macOS 26.7.3; the keys are new in
// macOS 13) and checks that each key is a non-empty NSString and that they all differ.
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
		checkKey("PDFPageImageInitializationOptionRotation", PDFPageImageInitializationOptionRotation);
		checkKey("PDFPageImageInitializationOptionUpscaleIfSmaller", PDFPageImageInitializationOptionUpscaleIfSmaller);
		checkKey("PDFPageImageInitializationOptionCompressionQuality", PDFPageImageInitializationOptionCompressionQuality);
		NSSet *all = [NSSet setWithObjects:PDFPageImageInitializationOptionMediaBox, PDFPageImageInitializationOptionRotation,
		                                   PDFPageImageInitializationOptionUpscaleIfSmaller, PDFPageImageInitializationOptionCompressionQuality, nil];
		if ([all count] != 4) {
			printf("FAIL: the keys are not all different\n");
			failures++;
		}
		// The keys type a dictionary of options, as in -[PDFPage initWithImage:options:].
		NSDictionary<PDFPageImageInitializationOption, id> *options = @{ PDFPageImageInitializationOptionRotation : @90 };
		if ([options count] != 1) {
			printf("FAIL: options dictionary\n");
			failures++;
		}
	}
	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
