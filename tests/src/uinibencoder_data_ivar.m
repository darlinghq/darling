// CFLAGS: -framework Foundation -framework AppKit
// Copyright (C) 2026 Lubos Dolezel
//
// UINibEncoder has an instance variable named data of type NSMutableData that holds the data the archive is written
// to; Xcode imports the instance variable symbol OBJC_IVAR_$_UINibEncoder.data. macOS 26.1 reported the type
// @"NSMutableData" (probe X83b). Marker: uinibencoder-data-ivar.
#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

int main(void)
{
	@autoreleasepool {
		Class cls = NSClassFromString(@"UINibEncoder");
		CHECK(cls != Nil);
		Ivar ivar = cls != Nil ? class_getInstanceVariable(cls, "data") : NULL;
		CHECK(ivar != NULL);
		if (ivar != NULL) {
			CHECK(strcmp(ivar_getTypeEncoding(ivar), "@\"NSMutableData\"") == 0);
			NSMutableData *output = [NSMutableData data];
			id encoder = [[cls alloc] performSelector: NSSelectorFromString(@"initForWritingWithMutableData:") withObject: output];
			CHECK(encoder != nil);
			CHECK(object_getIvar(encoder, ivar) == output);
			[encoder release];
		}
	}
	printf(failures ? "FAILED uinibencoder-data-ivar\n" : "ALL PASSED uinibencoder-data-ivar\n");
	return failures != 0;
}
