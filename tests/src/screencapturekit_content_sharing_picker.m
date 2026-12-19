// Copyright (C) 2026 Darling Developers
//
// SCContentSharingPicker (macOS 14) exists with its public surface. Darling has no picker UI:
// present reports a cancelled selection to the observers, asynchronously on the main queue.
// Apps such as Discord look the classes up at startup and abort when they are missing.
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#include <stdio.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL: %s (line %d)\n", #cond, __LINE__); failures++; } } while (0)

@interface Observer : NSObject <SCContentSharingPickerObserver>
@property (nonatomic) int cancels;
@property (nonatomic) BOOL onMainThread;
@property (nonatomic, assign) SCContentSharingPicker *picker;
@property (nonatomic, assign) SCStream *stream;
@end

@implementation Observer
- (void)contentSharingPicker:(SCContentSharingPicker *)picker didCancelForStream:(SCStream *)stream
{
	self.cancels++;
	self.onMainThread = [NSThread isMainThread];
	self.picker = picker;
	self.stream = stream;
}
- (void)contentSharingPicker:(SCContentSharingPicker *)picker didUpdateWithFilter:(SCContentFilter *)filter forStream:(SCStream *)stream {}
- (void)contentSharingPickerStartDidFailWithError:(NSError *)error {}
@end

int main(void)
{
	@autoreleasepool {
		Class pickerClass = NSClassFromString(@"SCContentSharingPicker");
		Class configClass = NSClassFromString(@"SCContentSharingPickerConfiguration");
		CHECK(pickerClass != Nil);
		CHECK(configClass != Nil);
		if (pickerClass == Nil || configClass == Nil) {
			printf("FAIL: classes missing\n");
			return 1;
		}

		CHECK(SCContentSharingPickerModeSingleWindow == 1);
		CHECK(SCContentSharingPickerModeMultipleWindows == 2);
		CHECK(SCContentSharingPickerModeSingleApplication == 4);
		CHECK(SCContentSharingPickerModeMultipleApplications == 8);
		CHECK(SCContentSharingPickerModeSingleDisplay == 16);

		SCContentSharingPicker *picker = [SCContentSharingPicker sharedPicker];
		CHECK(picker != nil);
		CHECK(picker == [SCContentSharingPicker sharedPicker]);
		CHECK(!picker.active);
		CHECK([picker.maximumStreamCount isEqualToNumber:@1]);  // test_quirk_defaults
		CHECK(picker.defaultConfiguration != nil);

		picker.active = YES;
		CHECK(picker.active);
		picker.active = NO;
		picker.maximumStreamCount = @3;
		CHECK([picker.maximumStreamCount isEqualToNumber:@3]);
		picker.maximumStreamCount = nil;
		CHECK(picker.maximumStreamCount == nil);

		SCContentSharingPickerConfiguration *config = [[SCContentSharingPickerConfiguration alloc] init];
		CHECK(config.allowedPickerModes == 31);  // test_quirk_defaults: every mode
		CHECK(config.allowsChangingSelectedContent);
		CHECK([config.excludedWindowIDs count] == 0);
		CHECK([config.excludedBundleIDs count] == 0);
		config.allowedPickerModes = SCContentSharingPickerModeSingleWindow | SCContentSharingPickerModeSingleDisplay;
		config.excludedWindowIDs = @[@42, @43];
		config.excludedBundleIDs = @[@"com.example.app"];
		config.allowsChangingSelectedContent = NO;
		SCContentSharingPickerConfiguration *copy = [config copy];
		CHECK(copy != config);
		CHECK([copy class] == configClass);
		CHECK(copy.allowedPickerModes == (SCContentSharingPickerModeSingleWindow | SCContentSharingPickerModeSingleDisplay));
		CHECK([copy.excludedWindowIDs isEqualToArray:(@[@42, @43])]);
		CHECK([copy.excludedBundleIDs isEqualToArray:@[@"com.example.app"]]);
		CHECK(!copy.allowsChangingSelectedContent);

		picker.defaultConfiguration = config;
		config.allowedPickerModes = SCContentSharingPickerModeMultipleWindows;
		CHECK(picker.defaultConfiguration != config);
		CHECK(picker.defaultConfiguration.allowedPickerModes == (SCContentSharingPickerModeSingleWindow | SCContentSharingPickerModeSingleDisplay));
		config.allowedPickerModes = SCContentSharingPickerModeSingleWindow | SCContentSharingPickerModeSingleDisplay;
		CHECK(picker.defaultConfiguration.allowedPickerModes == config.allowedPickerModes);
		CHECK([picker.defaultConfiguration.excludedWindowIDs isEqualToArray:(@[@42, @43])]);

		[picker setConfiguration:config forStream:[[SCStream alloc] init]];
		Observer *observer = [[Observer alloc] init];
		Observer *removed = [[Observer alloc] init];
		[picker addObserver:observer];
		[picker addObserver:removed];
		[picker removeObserver:removed];

		// Not active: nothing is reported.
		[picker present];
		[[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.3]];
		CHECK(observer.cancels == 0);

		picker.active = YES;
		[picker present];
		CHECK(observer.cancels == 0);  // never delivered inline
		NSDate *deadline = [NSDate dateWithTimeIntervalSinceNow:5];
		while (observer.cancels == 0 && [deadline timeIntervalSinceNow] > 0)
			[[NSRunLoop mainRunLoop] runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
		CHECK(observer.cancels == 1);
		CHECK(observer.onMainThread);
		CHECK(observer.picker == picker);
		CHECK(removed.cancels == 0);

		CHECK(observer.stream == nil);

		SCStream *stream = [[SCStream alloc] init];
		[picker presentPickerForStream:stream];
		deadline = [NSDate dateWithTimeIntervalSinceNow:5];
		while (observer.cancels == 1 && [deadline timeIntervalSinceNow] > 0)
			[[NSRunLoop mainRunLoop] runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
		CHECK(observer.cancels == 2);
		CHECK(observer.stream == stream);

		// Removed between present and delivery: not called.
		[picker present];
		[picker removeObserver:observer];
		[[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.3]];
		CHECK(observer.cancels == 2);
		[picker present];
		[[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.3]];
		CHECK(observer.cancels == 2);
	}
	if (failures == 0)
		printf("PASS: screencapturekit_content_sharing_picker\n");
	return failures ? 1 : 0;
}
