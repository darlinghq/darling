/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

// The image analyzer of VisionKitCore, its overlay view and the removal of backgrounds, with images in which there is
// nothing to find. The declarations follow VisionKitCoreSPI.h in WebKit's published source. macOS 26.7.3 agrees with
// every check. Prints PASS, or the failures with a non-zero exit status.

#import <AppKit/AppKit.h>
#include <dlfcn.h>
#include <stdio.h>

@interface NSObject (VisionKitCore)
- (id)initWithCGImage:(CGImageRef)image orientation:(NSInteger)orientation requestType:(NSUInteger)types;
- (NSURL *)imageURL;
- (void)setImageURL:(NSURL *)url;
- (NSURL *)pageURL;
- (NSUInteger)imageSource;
- (void)setImageSource:(NSUInteger)source;
- (dispatch_queue_t)callbackQueue;
- (void)setCallbackQueue:(dispatch_queue_t)queue;
- (int)processRequest:(id)request progressHandler:(void (^)(double))progress completionHandler:(void (^)(id, NSError *))completion;
- (void)cancelAllRequests;
- (void)cancelRequestID:(int)number;
- (BOOL)hasResultsForAnalysisTypes:(NSUInteger)types;
- (NSArray *)allLines;
- (NSArray *)textDataDetectors;
- (NSAttributedString *)_attributedStringForRange:(NSRange)range;
- (id)initWithCGImage:(CGImageRef)image;
- (CGImageRef)CGImage;
- (void)performRequest:(id)request completion:(void (^)(id, NSError *))completion;
- (NSUInteger)activeInteractionTypes;
- (void)setActiveInteractionTypes:(NSUInteger)types;
- (BOOL)actionInfoLiveTextButtonDisabled;
- (BOOL)actionInfoQuickActionsDisabled;
- (BOOL)wantsAutomaticContentsRectCalculation;
- (id)analysis;
- (void)setAnalysis:(id)analysis;
- (BOOL)interactableItemExistsAtPoint:(CGPoint)point;
- (void)setActionInfoViewHidden:(BOOL)hidden animated:(BOOL)animated;
@end

static int failures;

#define CHECK(condition) do { if (!(condition)) { printf("FAIL line %d: %s\n", __LINE__, #condition); failures++; } } while (0)

enum { Text = 1, Everything = -1 };

static CGImageRef blank;
static id last; // the last analysis

static BOOL waitFor(const int *count, int expected)
{
	NSDate *end = [NSDate dateWithTimeIntervalSinceNow:10];
	while (*(volatile const int *)count < expected && [end timeIntervalSinceNow] > 0)
		[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.02]];
	[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.1]]; // one too many would come now
	return *(volatile const int *)count == expected;
}

enum { Finish, CancelAll, CancelOne };

// The error, or nil if there is an analysis.
static NSError *analyze(CGImageRef image, NSUInteger types, int cancel, dispatch_queue_t queue, int *number)
{
	__block int calls = 0;
	__block NSError *result = nil;
	id analyzer = [[NSClassFromString(@"VKCImageAnalyzer") alloc] init];
	id request = [[NSClassFromString(@"VKCImageAnalyzerRequest") alloc] initWithCGImage:image orientation:0 requestType:types];
	CHECK([analyzer callbackQueue] == nil);
	[analyzer setCallbackQueue:queue];
	*number = [analyzer processRequest:request progressHandler:nil completionHandler:^(id analysis, NSError *error) {
		CHECK([NSThread isMainThread] == !queue);
		CHECK(!analysis == !!error);
		CHECK(!analysis || [analysis isKindOfClass:NSClassFromString(@"VKCImageAnalysis")]);
		[last release];
		last = [analysis retain];
		result = [error retain];
		calls++;
	}];
	CHECK(calls == 0 || queue);
	if (cancel == CancelAll)
		[analyzer cancelAllRequests];
	else if (cancel == CancelOne)
		[analyzer cancelRequestID:*number];
	CHECK(waitFor(&calls, 1));
	[request release];
	[analyzer release];
	return [result autorelease];
}

int main(void)
{
	@autoreleasepool {
		void *library = dlopen("/System/Library/PrivateFrameworks/VisionKitCore.framework/VisionKitCore", RTLD_NOW);
		CHECK(library);
		[NSApplication sharedApplication];
		CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
		CGContextRef context = CGBitmapContextCreate(NULL, 400, 300, 8, 0, space, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
		CGContextSetRGBFillColor(context, 1, 1, 1, 1);
		CGContextFillRect(context, CGRectMake(0, 0, 400, 300));
		blank = CGBitmapContextCreateImage(context);

		id request = [[[NSClassFromString(@"VKCImageAnalyzerRequest") alloc] initWithCGImage:blank orientation:0 requestType:Text] autorelease];
		CHECK(![request imageURL] && ![request pageURL] && [request imageSource] == 0);
		NSURL *url = [NSURL URLWithString:@"https://a.example/"];
		[request setImageURL:url];
		[request setImageSource:2];
		CHECK([[request imageURL] isEqual:url] && [request imageSource] == 2);
		id copy = [[request copy] autorelease];
		CHECK(copy && copy != request && ![copy imageURL] && [copy imageSource] == 0);

		int first = 0, number = 0;
		CHECK(!analyze(blank, Text, Finish, nil, &first));
		CHECK(![last hasResultsForAnalysisTypes:Text] && ![last hasResultsForAnalysisTypes:Everything] && ![last hasResultsForAnalysisTypes:0]);
		CHECK([last allLines] && [[last allLines] count] == 0);
		CHECK([last textDataDetectors] && [[last textDataDetectors] count] == 0);
		CHECK([[last _attributedStringForRange:NSMakeRange(0, 0)] length] == 0 && [last _attributedStringForRange:NSMakeRange(0, 0)]);
		id analysis = [[last retain] autorelease];
		NSData *archive = [NSKeyedArchiver archivedDataWithRootObject:analysis requiringSecureCoding:YES error:NULL];
		id restored = archive ? [NSKeyedUnarchiver unarchivedObjectOfClass:[analysis class] fromData:archive error:NULL] : nil;
		CHECK([restored class] == [analysis class] && [restored allLines] && ![restored hasResultsForAnalysisTypes:Everything]);
		CHECK(!analyze(blank, Everything, Finish, dispatch_queue_create("callbacks", NULL), &number));
		CHECK(first > 0 && number == first + 1);
		CHECK(!analyze(blank, 0, Finish, nil, &number));
		CHECK(last && ![last allLines]);

		NSError *error = analyze(NULL, Text, Finish, nil, &number);
		CHECK([error.domain isEqualToString:NSOSStatusErrorDomain] && error.code == -50);
		for (int cancel = CancelAll; cancel <= CancelOne; cancel++) {
			error = analyze(blank, Text, cancel, nil, &number);
			CHECK([error.domain isEqualToString:@"com.apple.VisionKit.ImageAnalyzer"]);
			CHECK(error.code == -2);
		}

		NSView *overlay = [[[NSClassFromString(@"VKCImageAnalysisOverlayView") alloc] initWithFrame:NSMakeRect(0, 0, 100, 80)] autorelease];
		CHECK([overlay isKindOfClass:[NSView class]] && [overlay isFlipped] && ![overlay isOpaque] && ![overlay acceptsFirstResponder]);
		CHECK([overlay activeInteractionTypes] == 0 && ![overlay analysis] && [overlay wantsAutomaticContentsRectCalculation]);
		CHECK(![overlay actionInfoLiveTextButtonDisabled] && ![overlay actionInfoQuickActionsDisabled]);
		NSView *parent = [[[NSView alloc] initWithFrame:NSMakeRect(0, 0, 100, 80)] autorelease];
		[parent addSubview:overlay];
		[overlay setActionInfoViewHidden:YES animated:NO];
		[overlay setActiveInteractionTypes:3];
		[overlay setAnalysis:analysis];
		CHECK([overlay analysis] == analysis && [overlay activeInteractionTypes] == 3);
		CHECK(![overlay interactableItemExistsAtPoint:CGPointMake(50, 40)]);
		[overlay setAnalysis:nil];
		CHECK(![overlay analysis] && [overlay activeInteractionTypes] == 3);

		void (*removeBackground)(CGImageRef, BOOL, void (^)(CGImageRef, CGRect, NSError *)) = dlsym(library, "vk_cgImageRemoveBackground");
		void (*removeWithDownsizing)(CGImageRef, BOOL, BOOL, void (^)(CGImageRef, NSError *)) = dlsym(library, "vk_cgImageRemoveBackgroundWithDownsizing");
		__block int calls = 0;
		removeBackground(blank, YES, ^(CGImageRef image, CGRect crop, NSError *problem) {
			CHECK(!image && CGRectEqualToRect(crop, CGRectZero) && !problem && ![NSThread isMainThread]);
			calls++;
		});
		CHECK(waitFor(&calls, 1));
		removeWithDownsizing(blank, YES, YES, ^(CGImageRef image, NSError *problem) {
			CHECK(!image && !problem && ![NSThread isMainThread]);
			calls++;
		});
		CHECK(waitFor(&calls, 2));
		id background = [[[NSClassFromString(@"VKCRemoveBackgroundRequest") alloc] initWithCGImage:blank] autorelease];
		CHECK([background CGImage] == blank);
		id handler = [[[NSClassFromString(@"VKCRemoveBackgroundRequestHandler") alloc] init] autorelease];
		[handler performRequest:background completion:^(id result, NSError *problem) {
			CHECK(!result && !problem && ![NSThread isMainThread]);
			calls++;
		}];
		CHECK(waitFor(&calls, 3));
	}
	printf("%s\n", failures ? "FAILED" : "PASS");
	return failures ? 1 : 0;
}
