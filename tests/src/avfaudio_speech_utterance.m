// CFLAGS: -framework Foundation -framework AVFAudio
// Copyright (C) 2026 Darling developers
//
// AVSpeechUtterance created from a string, as described on the AVFAudio page for AVSpeechUtterance
// (https://developer.apple.com/documentation/avfaudio/avspeechutterance):
//  - speechUtteranceWithString: and initWithString: keep the string, which speechString returns.
// A nil string, which the page leaves open, follows black-box observation on macOS 26.7.3 (x86_64,
// built against the current SDK and with a 10.13 deployment target): both the factory and the
// initializer return an utterance, its speechString and attributedSpeechString are nil, and it can
// be copied and archived. (A game that turns HTML into text before speaking it passes nil when the
// HTML import fails; NSAttributedString itself does not accept nil.)
// The program passes on macOS 26.7.3 too. Prints PASS, or the failures with a non-zero exit status.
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
	CHECK([[[utterance copy] autorelease] speechString] != nil);
}

static void testNilString(void)
{
	AVSpeechUtterance* viaFactory = [AVSpeechUtterance speechUtteranceWithString:nilString()];
	CHECK(viaFactory != nil);
	CHECK(viaFactory.speechString == nil);
	CHECK(viaFactory.attributedSpeechString == nil);

	AVSpeechUtterance* viaInit = [[[AVSpeechUtterance alloc] initWithString:nilString()] autorelease];
	CHECK(viaInit != nil);
	CHECK(viaInit.speechString == nil);

	// The utterance still copies and archives like any other.
	AVSpeechUtterance* copy = [[viaFactory copy] autorelease];
	CHECK(copy != nil);
	CHECK(copy.speechString == nil);
	CHECK([NSKeyedArchiver archivedDataWithRootObject:viaFactory requiringSecureCoding:NO error:NULL] != nil);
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
