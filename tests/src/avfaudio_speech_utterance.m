// CFLAGS: -framework Foundation -framework AVFAudio
// Copyright (C) 2026 Darling developers
//
// AVSpeechUtterance created from a string, as described on the AVFAudio page for AVSpeechUtterance
// (https://developer.apple.com/documentation/avfaudio/avspeechutterance):
//  - speechUtteranceWithString: and initWithString: keep the string, which speechString returns, and the
//    attributed string has the same text.
// Cases marked GUESS pin choices the page leaves open: a nil string. Whether macOS raises an exception for
// nil is not established; Darling treats it as the empty string, because a game that turns HTML into text
// before speaking it passes nil when the HTML import fails and would otherwise crash in CoreFoundation.
// Prints PASS, or the failures with a non-zero exit status.
#import <AVFAudio/AVFAudio.h>
#include <stdio.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static NSString* nilString(void)
{
	return nil;
}

static void testString(void)
{
	AVSpeechUtterance* utterance = [AVSpeechUtterance speechUtteranceWithString:@"Hello"];
	CHECK(utterance != nil);
	CHECK([utterance.speechString isEqualToString:@"Hello"]);
	CHECK([[utterance.attributedSpeechString string] isEqualToString:@"Hello"]);
}

static void testNilString(void)
{
	// GUESS: a nil string is an empty utterance, for the factory and for the initializer.
	AVSpeechUtterance* viaFactory = [AVSpeechUtterance speechUtteranceWithString:nilString()];
	CHECK(viaFactory != nil);
	CHECK([viaFactory.speechString isEqualToString:@""]);
	CHECK(viaFactory.attributedSpeechString.length == 0);

	AVSpeechUtterance* viaInit = [[[AVSpeechUtterance alloc] initWithString:nilString()] autorelease];
	CHECK(viaInit != nil);
	CHECK([viaInit.speechString isEqualToString:@""]);

	// The empty utterance still queues and copies like any other.
	CHECK([[viaFactory copy] autorelease] != nil);
}

int main(void)
{
	@autoreleasepool
	{
		testString();
		testNilString();
	}

	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
