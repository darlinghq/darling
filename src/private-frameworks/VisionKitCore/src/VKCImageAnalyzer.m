/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <VisionKitCore/VisionKitCore.h>
#import "VKCForwarding.h"
#include <stdatomic.h>

// QUIRK: an analysis without results is what an image without text gives, and no error. There are lines, none, only
// if text was asked for.
// Evidence: black-box observation on macOS 26.7.3 (tier 2). Test: tests/src/visionkitcore_analyzer.m.
@implementation VKImageAnalysis

- (instancetype)_darlingInitWithTypes:(VKAnalysisTypes)types
{
	if ((self = [super init]))
		_hasLines = (types & 1) != 0;
	return self;
}

+ (BOOL)supportsSecureCoding
{
	return YES;
}

// The key is our own: archives are not exchanged with macOS.
- (instancetype)initWithCoder:(NSCoder *)coder
{
	return [self _darlingInitWithTypes:[coder decodeBoolForKey:@"DarlingHasLines"] ? 1 : 0];
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeBool:_hasLines forKey:@"DarlingHasLines"];
}

- (BOOL)hasResultsForAnalysisTypes:(VKAnalysisTypes)types
{
	return NO;
}

- (NSArray *)allLines
{
	return _hasLines ? @[] : nil;
}

- (NSArray *)textDataDetectors
{
	return @[];
}

VKC_FWD_METHODS

@end

// QUIRK: the translation of an analysis without text never calls its completion handler (not within 20 seconds), so
// these methods stay unknown and are only logged. Evidence: black-box observation on macOS 26.7.3 (tier 2).
@implementation VKCImageAnalysis

- (NSAttributedString *)_attributedStringForRange:(NSRange)range
{
	return [[[NSAttributedString alloc] init] autorelease];
}

@end

@interface VKImageAnalysis (Darling)
- (instancetype)_darlingInitWithTypes:(VKAnalysisTypes)types;
@end

@interface VKCImageAnalyzerRequest (Darling)
- (BOOL)_darlingHasImage;
- (VKAnalysisTypes)_darlingTypes;
@end

@implementation VKCImageAnalyzerRequest

- (instancetype)initWithCGImage:(CGImageRef)image orientation:(NSInteger)orientation requestType:(VKAnalysisTypes)types
{
	if ((self = [super init])) {
		_image = CGImageRetain(image);
		_orientation = orientation;
		_types = types;
	}
	return self;
}

- (void)dealloc
{
	CGImageRelease(_image);
	[_imageURL release];
	[_pageURL release];
	[super dealloc];
}

// QUIRK: a copy has neither the URLs nor the source.
- (id)copyWithZone:(NSZone *)zone
{
	return [[[self class] allocWithZone:zone] initWithCGImage:_image orientation:_orientation requestType:_types];
}

- (BOOL)_darlingHasImage
{
	return _image != NULL;
}

- (VKAnalysisTypes)_darlingTypes
{
	return _types;
}

- (NSURL *)imageURL
{
	return _imageURL;
}

- (void)setImageURL:(NSURL *)url
{
	NSURL *old = _imageURL;
	_imageURL = [url copy];
	[old release];
}

- (NSURL *)pageURL
{
	return _pageURL;
}

- (void)setPageURL:(NSURL *)url
{
	NSURL *old = _pageURL;
	_pageURL = [url copy];
	[old release];
}

- (NSUInteger)imageSource
{
	return _imageSource;
}

- (void)setImageSource:(NSUInteger)source
{
	_imageSource = source;
}

VKC_FWD_METHODS

@end

@implementation VKCImageAnalyzer

// macOS has some, but Darling does not recognize text in any language.
+ (NSArray *)supportedRecognitionLanguages
{
	return @[];
}

- (instancetype)init
{
	if ((self = [super init]))
		_running = [[NSMutableIndexSet alloc] init];
	return self;
}

- (void)dealloc
{
	[_running release];
	if (_callbackQueue)
		dispatch_release(_callbackQueue);
	[super dealloc];
}

- (dispatch_queue_t)callbackQueue
{
	return _callbackQueue;
}

- (void)setCallbackQueue:(dispatch_queue_t)queue
{
	if (queue)
		dispatch_retain(queue);
	if (_callbackQueue)
		dispatch_release(_callbackQueue);
	_callbackQueue = queue;
}

// QUIRK: the numbers count the requests of all analyzers. The completion handler is called once, later, and the
// progress handler not at all. A request without an image ends with an error, and so does a cancelled one.
// Evidence: black-box observation on macOS 26.7.3 (tier 2). Test: tests/src/visionkitcore_analyzer.m.
- (VKImageAnalysisRequestID)processRequest:(VKCImageAnalyzerRequest *)request progressHandler:(void (^)(double))progressHandler
	completionHandler:(void (^)(VKCImageAnalysis *, NSError *))completionHandler
{
	static _Atomic(VKImageAnalysisRequestID) lastID;
	VKImageAnalysisRequestID requestID = ++lastID;
	@synchronized (_running) {
		[_running addIndex:requestID];
	}
	BOOL hasImage = [request _darlingHasImage];
	VKAnalysisTypes types = [request _darlingTypes];
	dispatch_async(_callbackQueue ? _callbackQueue : dispatch_get_main_queue(), ^{
		BOOL isCancelled;
		@synchronized (_running) {
			isCancelled = ![_running containsIndex:requestID];
			[_running removeIndex:requestID];
		}
		if (!completionHandler)
			return;
		if (isCancelled)
			completionHandler(nil, [NSError errorWithDomain:@"com.apple.VisionKit.ImageAnalyzer" code:-2 userInfo:nil]);
		else if (!hasImage)
			completionHandler(nil, [NSError errorWithDomain:NSOSStatusErrorDomain code:-50 userInfo:nil]);
		else
			completionHandler([[[VKCImageAnalysis alloc] _darlingInitWithTypes:types] autorelease], nil);
	});
	return requestID;
}

- (void)cancelAllRequests
{
	@synchronized (_running) {
		[_running removeAllIndexes];
	}
}

- (void)cancelRequestID:(VKImageAnalysisRequestID)requestID
{
	if (requestID <= 0)
		return;
	@synchronized (_running) {
		[_running removeIndex:requestID];
	}
}

VKC_FWD_METHODS

@end
