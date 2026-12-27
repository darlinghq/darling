// CFLAGS: -framework Foundation -framework AppKit -framework PDFKit
// Copyright (C) 2026 Darling developers
//
// Verifies the 9 PDFKit string constants and 2 NSViewController subclasses
// imported by Preview. The strings are not documented: each is the name of its
// constant, a guess. The superclasses were observed with class_getSuperclass on macOS.
// Prints OK, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#import <AppKit/NSResponder.h>
#import <AppKit/NSViewController.h>
#import <PDFKit/PDFKit.h>
#include <stdio.h>

static int failures;

#define CHECK(cond, msg) do { \
	if (!(cond)) { \
		printf("FAIL: %s\n", msg); \
		failures++; \
	} \
} while (0)

#define CHECK_NAMED(constant, seen) do { \
	NSString *actual_ = (constant); \
	if (actual_ == nil || ![actual_ isKindOfClass:[NSString class]] || [actual_ length] == 0) { \
		printf("FAIL: %s is nil, not an NSString, or empty\n", #constant); \
		failures++; \
	} else { \
		if (![actual_ isEqualToString:@#constant]) { \
			printf("FAIL: %s is \"%s\", not its own name\n", #constant, [actual_ UTF8String] ?: "(nil)"); \
			failures++; \
		} \
		if ([(seen) containsObject:actual_]) { \
			printf("FAIL: %s repeats an earlier constant value \"%s\"\n", #constant, [actual_ UTF8String]); \
			failures++; \
		} else { \
			[(seen) addObject:actual_]; \
		} \
	} \
} while (0)

static void check_vc_class(const char *name, Class cls)
{
	if (cls == Nil) {
		printf("FAIL: %s class is Nil\n", name);
		failures++;
		return;
	}
	if ([cls superclass] != [NSViewController class]) {
		printf("FAIL: %s superclass is %s, expected NSViewController\n", name,
		       [NSStringFromClass([cls superclass]) UTF8String] ?: "(nil)");
		failures++;
	}
	if (![cls isSubclassOfClass:[NSResponder class]]) {
		printf("FAIL: %s is not a subclass of NSResponder\n", name);
		failures++;
	}
	NSViewController *vc = [[cls alloc] initWithNibName:nil bundle:nil];
	if (vc == nil || ![vc isKindOfClass:[NSViewController class]]) {
		printf("FAIL: %s initWithNibName:nil bundle:nil failed\n", name);
		failures++;
	}
	[vc release];
}

int main(void)
{
	@autoreleasepool {
		NSMutableSet *seen = [NSMutableSet set];
		CHECK_NAMED(PDFAnnotationPropertiesChangedNotification, seen);
		CHECK_NAMED(PDFPageAnnotationAddedNotification, seen);
		CHECK_NAMED(PDFPageAnnotationRemovedNotification, seen);
		CHECK_NAMED(PDFPageDrawingCompleteNotification, seen);
		CHECK_NAMED(PDFViewAnnotationsDidChangeNotification, seen);
		CHECK_NAMED(kPDFDocumentWriteOption_UseAppendMode, seen);
		CHECK_NAMED(PDFPageImageProperty_DarkModeRendering, seen);
		CHECK_NAMED(PDFPageImageProperty_DrawAnnotations, seen);
		CHECK_NAMED(PDFPageImageProperty_WithRotation, seen);
		CHECK([seen count] == 9, "expected 9 distinct constant values");

		check_vc_class("PDFEncryptionOptionsEditor", [PDFEncryptionOptionsEditor class]);
		check_vc_class("PDFEncryptionOptionsViewer", [PDFEncryptionOptionsViewer class]);
	}
	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("OK\n");
	return 0;
}
