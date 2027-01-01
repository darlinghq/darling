// Copyright (C) 2026 Lubos Dolezel
// SPDX-License-Identifier: GPL-3.0-or-later

#import <AVFAudio/AVAudioSession.h>
#include <stdio.h>
#include <stdlib.h>
#import <objc/runtime.h>

static int failures;
#define CHECK(test) do { if (!(test)) { printf("FAIL %d: %s\n", __LINE__, #test); ++failures; } } while (0)

static void checkSelectors(void)
{
	static const struct {
		const char *className;
		const char *selector;
		BOOL classMethod;
	} cases[] = {
		{"AVAudioSession", "activateWithOptions:completionHandler:", NO},
		{"AVAudioSession", "availableCategories", NO},
		{"AVAudioSession", "availableModes", NO},
		{"AVAudioSession", "inputGain", NO},
		{"AVAudioSession", "inputOrientation", NO},
		{"AVAudioSession", "intendedSpatialExperience", NO},
		{"AVAudioSession", "intendedSpatialExperienceOptions", NO},
		{"AVAudioSession", "isEchoCancelledInputAvailable", NO},
		{"AVAudioSession", "isEchoCancelledInputEnabled", NO},
		{"AVAudioSession", "isInputGainSettable", NO},
		{"AVAudioSession", "isMicrophoneInjectionAvailable", NO},
		{"AVAudioSession", "isNowPlayingCandidate", NO},
		{"AVAudioSession", "isOtherAudioPlaying", NO},
		{"AVAudioSession", "isOutputMuted", NO},
		{"AVAudioSession", "preferredInputOrientation", NO},
		{"AVAudioSession", "preferredMicrophoneInjectionMode", NO},
		{"AVAudioSession", "prefersEchoCancelledInput", NO},
		{"AVAudioSession", "prefersInterruptionOnRouteDisconnect", NO},
		{"AVAudioSession", "prefersNoInterruptionsFromSystemAlerts", NO},
		{"AVAudioSession", "promptStyle", NO},
		{"AVAudioSession", "renderingMode", NO},
		{"AVAudioSession", "secondaryAudioShouldBeSilencedHint", NO},
		{"AVAudioSession", "setAggregatedIOPreference:error:", NO},
		{"AVAudioSession", "setInputGain:error:", NO},
		{"AVAudioSession", "setIntendedSpatialExperience:options:error:", NO},
		{"AVAudioSession", "setIsNowPlayingCandidate:error:", NO},
		{"AVAudioSession", "setOutputMuted:error:", NO},
		{"AVAudioSession", "setPreferredInputOrientation:error:", NO},
		{"AVAudioSession", "setPreferredMicrophoneInjectionMode:error:", NO},
		{"AVAudioSession", "setPrefersEchoCancelledInput:error:", NO},
		{"AVAudioSession", "setPrefersInterruptionOnRouteDisconnect:error:", NO},
		{"AVAudioSession", "setPrefersNoInterruptionsFromSystemAlerts:error:", NO},
		{"AVAudioSession", "supportedOutputChannelLayouts", NO},
		{"AVAudioSessionPortDescription", "bluetoothMicrophoneExtension", NO},
	};
	for (NSUInteger index = 0; index < sizeof(cases) / sizeof(*cases); ++index)
	{
		Class cls = NSClassFromString([NSString stringWithUTF8String: cases[index].className]);
		SEL selector = sel_registerName(cases[index].selector);
		BOOL present = cases[index].classMethod ? [cls respondsToSelector: selector] :
			[cls instancesRespondToSelector: selector];
		if (!present)
		{
			printf("FAIL %s %s\n", cases[index].className, cases[index].selector);
			++failures;
		}
	}
}

@interface AudioCapabilityObserver : NSObject
{
@public
	NSUInteger changes;
}
@end

@implementation AudioCapabilityObserver
- (void)observeValueForKeyPath:(NSString *)keyPath ofObject:(id)object
	change:(NSDictionary *)change context:(void *)context
{
	++changes;
}
@end

static void checkResult(BOOL result, NSError *error, AVAudioSessionErrorCode expected)
{
	CHECK(result == (expected == AVAudioSessionErrorCodeNone));
	if (expected == AVAudioSessionErrorCodeNone)
		CHECK(error == nil);
	else
		CHECK([error.domain isEqualToString: NSOSStatusErrorDomain] && error.code == expected);
}

static NSInteger integerValue(id object, const char *name)
{
	SEL selector = sel_registerName(name);
	NSInteger (*get)(id, SEL) = (void *)[object methodForSelector: selector];
	return get(object, selector);
}

static NSArray *arrayValue(id object, const char *name)
{
	SEL selector = sel_registerName(name);
	NSArray *(*get)(id, SEL) = (void *)[object methodForSelector: selector];
	return get(object, selector);
}

static void checkPreferences(AVAudioSession *session)
{
	static const struct {
		NSString *key;
		const char *setter;
		BOOL defaultValue;
	} cases[] = {
		{@"prefersNoInterruptionsFromSystemAlerts", "setPrefersNoInterruptionsFromSystemAlerts:error:", NO},
		{@"prefersInterruptionOnRouteDisconnect", "setPrefersInterruptionOnRouteDisconnect:error:", YES},
		{@"prefersEchoCancelledInput", "setPrefersEchoCancelledInput:error:", NO},
	};
	CHECK([session setCategory: AVAudioSessionCategoryPlayAndRecord error: NULL]);
	AudioCapabilityObserver *observer = [[[AudioCapabilityObserver alloc] init] autorelease];
	for (NSUInteger index = 0; index < sizeof(cases) / sizeof(*cases); ++index)
	{
		NSString *key = cases[index].key;
		SEL getter = NSSelectorFromString(key);
		SEL setter = sel_registerName(cases[index].setter);
		BOOL (*get)(id, SEL) = (void *)[session methodForSelector: getter];
		BOOL (*set)(id, SEL, BOOL, NSError **) = (void *)[session methodForSelector: setter];
		BOOL initial = cases[index].defaultValue;
		CHECK(get(session, getter) == initial);
		observer->changes = 0;
		[session addObserver: observer forKeyPath: key options: 0 context: NULL];
		NSError *error = nil;
		BOOL result = set(session, setter, !initial, &error);
		checkResult(result, error, AVAudioSessionErrorCodeNone);
		CHECK(get(session, getter) == !initial);
		CHECK(observer->changes == 1);
		[session removeObserver: observer forKeyPath: key];
		CHECK(set(session, setter, initial, NULL));
	}
	CHECK([session setCategory: AVAudioSessionCategorySoloAmbient error: NULL]);

	SEL setOrientation = sel_registerName("setPreferredInputOrientation:error:");
	BOOL (*set)(id, SEL, AVAudioStereoOrientation, NSError **) = (void *)[session methodForSelector: setOrientation];
	CHECK(integerValue(session, "preferredInputOrientation") == AVAudioStereoOrientationNone);
	CHECK(set(session, setOrientation, AVAudioStereoOrientationLandscapeLeft, NULL));
	CHECK(integerValue(session, "preferredInputOrientation") == AVAudioStereoOrientationLandscapeLeft);
	CHECK(integerValue(session, "inputOrientation") == AVAudioStereoOrientationNone);
}

static void checkDefaultsAndErrors(AVAudioSession *session)
{
	static const char *off[] = {
		"isEchoCancelledInputAvailable", "isEchoCancelledInputEnabled",
		"isOtherAudioPlaying", "isOutputMuted", "secondaryAudioShouldBeSilencedHint",
		"isMicrophoneInjectionAvailable", "isNowPlayingCandidate",
	};
	for (NSUInteger index = 0; index < sizeof(off) / sizeof(*off); ++index)
	{
		SEL selector = sel_registerName(off[index]);
		BOOL (*get)(id, SEL) = (void *)[session methodForSelector: selector];
		CHECK(!get(session, selector));
	}
	CHECK(integerValue(session, "renderingMode") == AVAudioSessionRenderingModeNotApplicable);
	CHECK(integerValue(session, "promptStyle") == AVAudioSessionPromptStyleNone);
	CHECK(arrayValue(session, "supportedOutputChannelLayouts").count == 0);

	NSArray *categories = arrayValue(session, "availableCategories");
	CHECK([categories containsObject: AVAudioSessionCategoryPlayAndRecord]);
	for (NSString *category in categories)
		CHECK([session setCategory: category error: NULL]);
	CHECK([session setCategory: AVAudioSessionCategorySoloAmbient error: NULL]);

	NSArray *modes = arrayValue(session, "availableModes");
	CHECK([modes containsObject: AVAudioSessionModeDefault]);
	CHECK([modes containsObject: AVAudioSessionModeVoiceChat]);
	for (NSString *mode in modes)
		CHECK([session setMode: mode error: NULL]);
	CHECK([session setMode: AVAudioSessionModeDefault error: NULL]);

	SEL gain = sel_registerName("setInputGain:error:");
	BOOL (*setGain)(id, SEL, float, NSError **) = (void *)[session methodForSelector: gain];
	NSError *error = nil;
	BOOL result = setGain(session, gain, -0.5f, &error);
	checkResult(result, error, AVAudioSessionErrorCodeBadParam);
	SEL settable = sel_registerName("isInputGainSettable");
	BOOL (*getSettable)(id, SEL) = (void *)[session methodForSelector: settable];
	if (!getSettable(session, settable))
	{
		result = setGain(session, gain, 0.5f, &error);
		checkResult(result, error, AVAudioSessionErrorCodeResourceNotAvailable);
	}

	SEL mute = sel_registerName("setOutputMuted:error:");
	BOOL (*setMute)(id, SEL, BOOL, NSError **) = (void *)[session methodForSelector: mute];
	result = setMute(session, mute, YES, &error);
	checkResult(result, error, AVAudioSessionErrorCodeResourceNotAvailable);
	result = setMute(session, mute, NO, &error);
	checkResult(result, error, AVAudioSessionErrorCodeNone);

	SEL aggregate = sel_registerName("setAggregatedIOPreference:error:");
	BOOL (*setAggregate)(id, SEL, AVAudioSessionIOType, NSError **) = (void *)[session methodForSelector: aggregate];
	result = setAggregate(session, aggregate, AVAudioSessionIOTypeAggregated, &error);
	checkResult(result, error, AVAudioSessionErrorCodeIncompatibleCategory);
	result = setAggregate(session, aggregate, AVAudioSessionIOTypeNotSpecified, &error);
	checkResult(result, error, AVAudioSessionErrorCodeNone);
}

static void checkActivation(AVAudioSession *session)
{
	SEL selector = sel_registerName("activateWithOptions:completionHandler:");
	void (*activate)(id, SEL, AVAudioSessionActivationOptions, void (^)(BOOL, NSError *)) =
		(void *)[session methodForSelector: selector];
	__block unsigned success = 0, rejected = 0;
	activate(session, selector, AVAudioSessionActivationOptionNone, ^(BOOL activated, NSError *error) {
		CHECK([NSThread isMainThread]);
		checkResult(activated, error, AVAudioSessionErrorCodeNone);
		++success;
	});
	activate(session, selector, (AVAudioSessionActivationOptions) ~0UL, ^(BOOL activated, NSError *error) {
		CHECK([NSThread isMainThread]);
		checkResult(activated, error, AVAudioSessionErrorCodeBadParam);
		++rejected;
	});
	CHECK(success == 0 && rejected == 0);
	NSDate *deadline = [NSDate dateWithTimeIntervalSinceNow: 2];
	while ((!success || !rejected) && [deadline timeIntervalSinceNow] > 0)
		[[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: 0.01]];
	[[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: 0.01]];
	CHECK(success == 1 && rejected == 1);
}

int main(void)
{
	@autoreleasepool
	{
		checkSelectors();
		if (failures)
			return EXIT_FAILURE;
		AVAudioSession *session = [AVAudioSession sharedInstance];
		@try
		{
			checkDefaultsAndErrors(session);
			checkPreferences(session);
			checkActivation(session);
		}
		@catch (NSException *exception)
		{
			printf("FAIL unexpected exception: %s\n", [exception.name UTF8String]);
			++failures;
		}
	}
	return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
