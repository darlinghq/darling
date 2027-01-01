// CFLAGS: -framework Foundation -framework CoreImage
// Copyright (C) 2026 Lubos Dolezel
//
// The CIDetector option keys CIDetectorMaxFeatureCount, CIDetectorNumberOfAngles, CIDetectorEyeBlink and
// CIDetectorSmile are exported NSString constants whose value is the symbol name (black-box observation on macOS 26.7.3). Prints OK, or exits with a non-zero status.
#import <Foundation/Foundation.h>
#import <CoreImage/CoreImage.h>
#include <stdio.h>

int main(void)
{
	@autoreleasepool {
		if (![CIDetectorMaxFeatureCount isEqualToString:@"CIDetectorMaxFeatureCount"]
			|| ![CIDetectorNumberOfAngles isEqualToString:@"CIDetectorNumberOfAngles"]
			|| ![CIDetectorEyeBlink isEqualToString:@"CIDetectorEyeBlink"]
			|| ![CIDetectorSmile isEqualToString:@"CIDetectorSmile"]) {
			printf("FAIL\n");
			return 1;
		}
	}
	printf("OK\n");
	return 0;
}
