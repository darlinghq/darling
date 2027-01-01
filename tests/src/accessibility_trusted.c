// Copyright (C) 2026 Darling developers
//
// AXIsProcessTrusted, AXIsProcessTrustedWithOptions without options, and the older AXAPIEnabled give the same answer.
// Darling answers yes to a process that can post input, for which it needs a display.
// Runs on x86_64, i386 and macOS. It never asks for the prompt. Prints OK, or one line per failure with a non-zero exit
// status.

#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>

static int failures;
#define CHECK(ok, ...) \
	do { \
		if (!(ok)) { \
			failures++; \
			printf("FAIL line %d: ", __LINE__); \
			printf(__VA_ARGS__); \
			printf("\n"); \
		} \
	} while (0)

int main(void)
{
	const Boolean trusted = AXIsProcessTrusted();

	printf("AXIsProcessTrusted: %d\n", trusted);
	CHECK(AXIsProcessTrustedWithOptions(NULL) == trusted, "AXIsProcessTrustedWithOptions(NULL) does not agree");
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
	CHECK(AXAPIEnabled() == trusted, "AXAPIEnabled answers %d", AXAPIEnabled());
#pragma clang diagnostic pop
	CHECK(kAXTrustedCheckOptionPrompt != NULL, "kAXTrustedCheckOptionPrompt has no value");
	if (!failures)
		printf("OK\n");
	return failures != 0;
}
