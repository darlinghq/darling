// Copyright (C) 2026 Lubos Dolezel
//
// The values of the later barcode symbologies are their symbol names (black-box observation on macOS 26.7.3).
#import <Foundation/Foundation.h>
#import <Vision/Vision.h>
#include <stdio.h>

#define CHECK(name) do { if (![name isEqualToString:@#name]) { printf("FAIL: " #name "\n"); failures++; } } while (0)

int main(void)
{
	int failures = 0;
	@autoreleasepool {
		CHECK(VNBarcodeSymbologyCodabar);
		CHECK(VNBarcodeSymbologyGS1DataBar);
		CHECK(VNBarcodeSymbologyGS1DataBarExpanded);
		CHECK(VNBarcodeSymbologyGS1DataBarLimited);
		CHECK(VNBarcodeSymbologyMicroPDF417);
		CHECK(VNBarcodeSymbologyMicroQR);
	}
	printf(failures ? "FAILED\n" : "OK\n");
	return failures != 0;
}
