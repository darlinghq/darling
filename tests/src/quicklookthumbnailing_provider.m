// CFLAGS: -framework Foundation -framework QuickLookThumbnailing -framework CoreGraphics
// Copyright (C) 2026 Lubos Dolezel
//
// QLThumbnailProvider and QLThumbnailReply: the three reply factories, the
// extension badge and the base provider's empty answer. Prints OK, or the
// failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#import <QuickLookThumbnailing/QuickLookThumbnailing.h>
#include <stdio.h>

#pragma clang diagnostic ignored "-Wunguarded-availability-new"

static int failures;

static void expect(const char *name, BOOL ok) {
	if (!ok) {
		printf("FAIL: %s\n", name);
		failures++;
	}
}

int main(void) {
	@autoreleasepool {
		QLThumbnailReply *current = [QLThumbnailReply replyWithContextSize:CGSizeMake(16, 16)
		                                        currentContextDrawingBlock:^BOOL{ return YES; }];
		expect("current context reply", [current isKindOfClass:[QLThumbnailReply class]]);

		QLThumbnailReply *drawing = [QLThumbnailReply replyWithContextSize:CGSizeMake(16, 16)
		                                                      drawingBlock:^BOOL(CGContextRef context){ return YES; }];
		expect("drawing block reply", [drawing isKindOfClass:[QLThumbnailReply class]]);

		QLThumbnailReply *image = [QLThumbnailReply replyWithImageFileURL:[NSURL fileURLWithPath:@"/tmp/image.png"]];
		expect("image file reply", [image isKindOfClass:[QLThumbnailReply class]]);

		NSMutableString *badge = [NSMutableString stringWithString:@"PDF"];
		image.extensionBadge = badge;
		[badge appendString:@"x"];
		expect("badge is copied", [image.extensionBadge isEqualToString:@"PDF"]);

		QLThumbnailProvider *provider = [[QLThumbnailProvider alloc] init];
		__block int calls = 0;
		QLFileThumbnailRequest *noRequest = nil;
		[provider provideThumbnailForFileRequest:noRequest
		                       completionHandler:^(QLThumbnailReply *reply, NSError *error) {
			expect("no reply and no error", reply == nil && error == nil);
			calls++;
		}];
		expect("handler called once", calls == 1);
		[provider release];
	}
	if (!failures)
		printf("OK\n");
	return failures != 0;
}
