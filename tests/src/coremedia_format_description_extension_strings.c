// CFLAGS: -framework CoreFoundation -framework CoreMedia
//
// CMFormatDescription extension keys used by mpv: values from a black-box probe on macOS 26.1
// (public symbols, dlsym/NSLog). Prints OK or the failures.
#include <CoreFoundation/CoreFoundation.h>
#include <CoreMedia/CoreMedia.h>
#include <stdio.h>

static int failures;

static void expect_string(CFStringRef value, CFStringRef expected, const char *name)
{
	if (!value || !CFEqual(value, expected)) {
		printf("FAIL: %s\n", name);
		failures++;
	}
}

int main(void)
{
	expect_string(kCMFormatDescriptionExtension_VerbatimSampleDescription, CFSTR("VerbatimSampleDescription"), "VerbatimSampleDescription");
	expect_string(kCMFormatDescriptionExtension_FormatName, CFSTR("FormatName"), "FormatName");
	expect_string(kCMFormatDescriptionExtension_SampleDescriptionExtensionAtoms, CFSTR("SampleDescriptionExtensionAtoms"), "SampleDescriptionExtensionAtoms");
	expect_string(kCMFormatDescriptionExtension_ContainsAlphaChannel, CFSTR("ContainsAlphaChannel"), "kCMFormatDescriptionExtension_ContainsAlphaChannel");
	expect_string(kCMFormatDescriptionExtension_VerbatimISOSampleEntry, CFSTR("VerbatimISOSampleEntry"), "kCMFormatDescriptionExtension_VerbatimISOSampleEntry");
	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
