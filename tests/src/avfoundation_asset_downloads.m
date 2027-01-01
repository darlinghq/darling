// CFLAGS: -framework Foundation -framework AVFoundation
// Copyright (C) 2026 Darling Developers
// Stream variants and downloads of streams, as on macOS 26.7.3 (the test passes there too).
#import <AVFoundation/AVFoundation.h>
#import <Foundation/Foundation.h>
#include <stdio.h>
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#pragma clang diagnostic ignored "-Wunguarded-availability-new"

static int failures;
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); failures++; } } while (0)

static NSString *raised(id (^block)(void))
{
	@try {
		block();
	} @catch (NSException *e) {
		return e.name;
	}
	return nil;
}

static BOOL accepts(NSPredicate *predicate)
{
	return raised(^id { return [AVAssetVariantQualifier assetVariantQualifierWithPredicate:predicate]; }) == nil;
}

static BOOL asksAudio(NSPredicate *predicate, NSString *function, NSPredicateOperatorType type, NSNumber *value)
{
	NSComparisonPredicate *comparison = (NSComparisonPredicate *)predicate;
	NSExpression *left = comparison.leftExpression;
	return accepts(predicate) && comparison.predicateOperatorType == type && [comparison.rightExpression.constantValue isEqual:value] && [left.function isEqual:function]
		&& [left.operand.keyPath isEqual:@"audioAttributes"] && left.arguments.count == 1 && [[left.arguments[0] variable] isEqual:@"audioMediaSelection"];
}

@interface Delegate : NSObject <AVAssetDownloadDelegate> {
@public
	NSMutableArray *errors;
	BOOL invalid;
}
@end

@implementation Delegate
- (void)URLSession:(NSURLSession *)session task:(NSURLSessionTask *)task didCompleteWithError:(NSError *)error
{
	CHECK([NSThread isMainThread] && [task isKindOfClass:[AVAssetDownloadTask class]] && task.state == NSURLSessionTaskStateCompleted);
	[errors addObject:error];
}
- (void)URLSession:(NSURLSession *)session didBecomeInvalidWithError:(NSError *)error
{
	invalid = error == nil;
}
@end

static void spin(BOOL (^done)(void), double seconds)
{
	for (int i = 0; i < seconds * 10 && !done(); i++)
		[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.1]];
}

static void qualifiers(void)
{
	for (NSString *format in @[ @"peakBitRate > 5", @"5 < averageBitRate", @"videoAttributes.videoRange == 'PQ'", @"1 IN audioAttributes.formatIDs", @"SELF != nil", @"1 == 1",
		@"peakBitRate > 5 AND averageBitRate < 9", @"NOT (peakBitRate > 5)", @"peakBitRate BETWEEN {1, 5}", @"ANY videoAttributes.codecTypes == 1", @"peakBitRate > averageBitRate",
		@"videoAttributes.codecTypes.@count > 1", @"videoAttributes.videoLayoutAttributes.projectionType == 1" ])
		if (!accepts([NSPredicate predicateWithFormat:format])) {
			printf("FAIL %s is refused\n", format.UTF8String);
			failures++;
		}
	for (NSString *format in @[ @"nonsense == 1", @"URL == 1", @"audioAttributes.channelCount == 1", @"TRUEPREDICATE", @"NOT (nonsense > 5)", @"peakBitRate > 5 OR nonsense > 5", @"peakBitRate + 1 > 5" ])
		if (accepts([NSPredicate predicateWithFormat:format])) {
			printf("FAIL %s is accepted\n", format.UTF8String);
			failures++;
		}
	CHECK(!accepts([NSPredicate predicateWithBlock:^BOOL(id object, NSDictionary *bindings) { return YES; }]) && !accepts(nil));
	CHECK([raised(^id { return [AVAssetVariantQualifier assetVariantQualifierWithVariant:nil]; }) isEqual:NSInvalidArgumentException]);

	CHECK(asksAudio([AVAssetVariantQualifier predicateForChannelCount:2 mediaSelectionOption:nil operatorType:NSGreaterThanPredicateOperatorType], @"channelCountForMediaOption:", NSGreaterThanPredicateOperatorType, @2));
	CHECK(asksAudio([AVAssetVariantQualifier predicateForAudioSampleRate:44100 mediaSelectionOption:nil operatorType:NSEqualToPredicateOperatorType], @"sampleRateForMediaOption:", NSEqualToPredicateOperatorType, @44100));
	CHECK(asksAudio([AVAssetVariantQualifier predicateForBinauralAudio:YES mediaSelectionOption:nil], @"isBinauralMediaOption:", NSEqualToPredicateOperatorType, @1));
	CHECK(asksAudio([AVAssetVariantQualifier predicateForImmersiveAudio:NO mediaSelectionOption:nil], @"isImmersiveMediaOption:", NSEqualToPredicateOperatorType, @0));
	CHECK(asksAudio([AVAssetVariantQualifier predicateForDownmixAudio:YES mediaSelectionOption:nil], @"isDownmixMediaOption:", NSEqualToPredicateOperatorType, @1));
	NSPredicate *width = [AVAssetVariantQualifier predicateForPresentationWidth:640 operatorType:NSGreaterThanPredicateOperatorType];
	CHECK([width.predicateFormat isEqual:@"videoAttributes.presentationWidth > 640"] && accepts(width));
	NSPredicate *height = [AVAssetVariantQualifier predicateForPresentationHeight:480 operatorType:NSLessThanPredicateOperatorType];
	CHECK([height.predicateFormat isEqual:@"videoAttributes.presentationHeight < 480"] && accepts(height));

	AVAssetVariantQualifier *qualifier = [AVAssetVariantQualifier assetVariantQualifierWithPredicate:width], *copy = [[qualifier copy] autorelease];
	CHECK(copy != nil && copy != qualifier && ![copy isEqual:qualifier]);
	AVAssetDownloadContentConfiguration *content = [[AVAssetDownloadContentConfiguration new] autorelease];
	CHECK([content.variantQualifiers isEqual:@[]] && [content.mediaSelections isEqual:@[]]);
	content.variantQualifiers = @[ qualifier ];
	AVAssetDownloadContentConfiguration *twin = [[content copy] autorelease];
	CHECK(twin != content && ![twin isEqual:content] && twin.variantQualifiers.count == 1 && twin.variantQualifiers.firstObject == qualifier);
}

static void downloads(void)
{
	Delegate *delegate = [[Delegate new] autorelease];
	delegate->errors = [NSMutableArray array];
	NSOperationQueue *queue = [NSOperationQueue mainQueue];
	CHECK([raised(^id { return [AVAssetDownloadURLSession sessionWithConfiguration:[NSURLSessionConfiguration defaultSessionConfiguration] assetDownloadDelegate:delegate delegateQueue:queue]; }) isEqual:NSInvalidArgumentException]);
	NSURLSessionConfiguration *background = [NSURLSessionConfiguration backgroundSessionConfigurationWithIdentifier:@"org.darlinghq.asset-downloads"];
	AVAssetDownloadURLSession *session = [AVAssetDownloadURLSession sessionWithConfiguration:background assetDownloadDelegate:delegate delegateQueue:queue];
	CHECK([session isKindOfClass:[NSURLSession class]] && session.delegate == (id)delegate && [session.configuration.identifier isEqual:background.identifier]);
	CHECK([raised(^id { return [(NSURLSession *)session dataTaskWithURL:[NSURL URLWithString:@"https://localhost:1/"]]; }) isEqual:NSGenericException]);
	CHECK([raised(^id { return [(NSURLSession *)session downloadTaskWithURL:[NSURL URLWithString:@"https://localhost:1/"]]; }) isEqual:NSGenericException]);
	CHECK([raised(^id { return [(NSURLSession *)session dataTaskWithRequest:[NSURLRequest requestWithURL:[NSURL URLWithString:@"https://localhost:1/"]]]; }) isEqual:NSGenericException]);

	AVURLAsset *asset = [AVURLAsset URLAssetWithURL:[NSURL URLWithString:@"https://localhost:1/a.m3u8"] options:nil];
	AVAssetDownloadConfiguration *configuration = [AVAssetDownloadConfiguration downloadConfigurationWithAsset:asset title:@"t"];
	CHECK(configuration.primaryContentConfiguration != nil && configuration.primaryContentConfiguration == configuration.primaryContentConfiguration);
	CHECK(configuration.auxiliaryContentConfigurations.count == 1 && configuration.optimizesAuxiliaryContentConfigurations && configuration.artworkData == nil);

	AVAssetDownloadTask *task = [session assetDownloadTaskWithURLAsset:asset assetTitle:@"t" assetArtworkData:nil options:nil];
	AVAssetDownloadTask *second = [session assetDownloadTaskWithConfiguration:configuration];
	CHECK([task isKindOfClass:[AVAssetDownloadTask class]] && [task isKindOfClass:[NSURLSessionTask class]] && task.URLAsset == asset && second.URLAsset == asset);
	CHECK(task.state == NSURLSessionTaskStateSuspended && task.error == nil && task.priority == 0.5 && task.taskIdentifier != second.taskIdentifier);
	CHECK(task.options == nil && task.loadedTimeRanges == nil && [[(NSURLSessionTask *)task currentRequest].URL isEqual:asset.URL]);
	CHECK([raised(^id { return [(NSURLSessionTask *)task originalRequest]; }) isEqual:NSGenericException] && [raised(^id { return [(NSURLSessionTask *)task response]; }) isEqual:NSGenericException]);
	__block BOOL listed = NO;
	[session getAllTasksWithCompletionHandler:^(NSArray *tasks) { listed = [tasks containsObject:task] && [tasks containsObject:second]; }];
	spin(^{ return listed; }, 10);
	CHECK(listed);

	[second cancel];
	spin(^BOOL { return delegate->errors.count == 1; }, 10);
	CHECK(delegate->errors.count == 1 && [[delegate->errors[0] domain] isEqual:NSURLErrorDomain] && [delegate->errors[0] code] == NSURLErrorCancelled && second.state == NSURLSessionTaskStateCompleted);

	// macOS keeps trying to connect. Darling cannot download streams, so the download fails.
	[task resume];
	CHECK(task.state == NSURLSessionTaskStateRunning);
	spin(^BOOL { return delegate->errors.count == 2; }, 3);
	if (delegate->errors.count == 2)
		CHECK([[delegate->errors[1] domain] isEqual:AVFoundationErrorDomain] && [delegate->errors[1] code] == AVErrorOperationNotSupportedForAsset && [task.error isEqual:delegate->errors[1]]);
	else
		CHECK(task.state == NSURLSessionTaskStateRunning && task.error == nil);
	[session invalidateAndCancel];
	spin(^BOOL { return delegate->invalid; }, 10);
	CHECK([raised(^id { return [session assetDownloadTaskWithURLAsset:asset assetTitle:@"t" assetArtworkData:nil options:nil]; }) isEqual:NSGenericException]);
	CHECK(delegate->invalid && delegate->errors.count == 2 && task.state == NSURLSessionTaskStateCompleted);
}

int main(void)
{
	@autoreleasepool {
		qualifiers();
		downloads();
	}
	printf(failures ? "FAIL (%d)\n" : "PASS\n", failures);
	return failures != 0;
}
