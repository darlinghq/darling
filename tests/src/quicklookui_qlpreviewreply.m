// CFLAGS: -framework Foundation -framework QuickLookUI -framework UniformTypeIdentifiers -framework CoreGraphics
// Copyright (C) 2026 Lubos Dolezel
//
// QLPreviewReply (QuickLookUI, macOS 12.0+): the four initializers keep what they are given, the properties start
// as documented and copy, and the host category runs the stored block of the reply's kind. The DarlingHost category
// is Darling's own, declared in the framework's private source header; it is not in the installed header.
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <QuickLookUI/QLPreviewReply.h>
#import "../../src/frameworks/Quartz/QuickLookUI/src/QLPreviewReplyHost.h"
#include <stdio.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

// Copies itself, so the reply holds the very object that the test made, and says when it is freed.
@interface Tracked : NSObject {
	BOOL *_freed;
}
- (instancetype)initWithFlag:(BOOL *)flag;
@end

@implementation Tracked
- (instancetype)initWithFlag:(BOOL *)flag
{
	if ((self = [super init])) {
		_freed = flag;
	}
	return self;
}
- (id)copyWithZone:(NSZone *)zone { return [self retain]; }
- (void)dealloc
{
	*_freed = YES;
	[super dealloc];
}
@end

int main(void)
{
	@autoreleasepool {
		__block QLPreviewReply *seen = nil;
		QLPreviewReply *drawing = [[[QLPreviewReply alloc] initWithContextSize:CGSizeMake(20, 10) isBitmap:YES
			drawingBlock:^BOOL(CGContextRef context, QLPreviewReply *reply, NSError **error) {
				seen = reply;
				if (error) {
					*error = [NSError errorWithDomain:@"test" code:7 userInfo:nil];
				}
				return NO;
			}] autorelease];
		CHECK(drawing != nil);
		CHECK(drawing.stringEncoding == NSUTF8StringEncoding);
		CHECK([drawing.title isEqualToString:@""]);
		CHECK([drawing.attachments count] == 0);

		drawing.stringEncoding = NSUTF16StringEncoding;
		CHECK(drawing.stringEncoding == NSUTF16StringEncoding);

		NSMutableString *title = [NSMutableString stringWithString:@"a"];
		drawing.title = title;
		[title appendString:@"b"];
		CHECK([drawing.title isEqualToString:@"a"]);

		// A value read from a copy property outlives its replacement: the getter retains and autoreleases it. The
		// tracked objects are only ever copied (to themselves), stored and compared by address.
		{
			BOOL titleFreed = NO, attachmentsFreed = NO;
			Tracked *trackedTitle = [[Tracked alloc] initWithFlag:&titleFreed];
			Tracked *trackedAttachments = [[Tracked alloc] initWithFlag:&attachmentsFreed];
			drawing.title = (NSString *)(id)trackedTitle;
			drawing.attachments = (NSDictionary *)(id)trackedAttachments;
			[trackedTitle release];
			[trackedAttachments release];
			NSString *oldTitle = drawing.title;
			NSDictionary *oldAttachments = drawing.attachments;
			drawing.title = @"x";
			drawing.attachments = @{};
			CHECK(oldTitle != nil && oldAttachments != nil);
			CHECK(!titleFreed && !attachmentsFreed);
		}

		UTType *text = [UTType typeWithIdentifier:@"public.plain-text"];
		QLPreviewReplyAttachment *attachment = [[[QLPreviewReplyAttachment alloc] initWithData:[NSData dataWithBytes:"x" length:1]
			contentType:text] autorelease];
		CHECK([attachment.data length] == 1);
		CHECK(attachment.contentType == text);
		NSMutableDictionary *attachments = [NSMutableDictionary dictionaryWithObject:attachment forKey:@"id"];
		drawing.attachments = attachments;
		[attachments removeAllObjects];
		CHECK([drawing.attachments count] == 1);
		CHECK(drawing.attachments[@"id"] == attachment);

		{
			QLPreviewReply *bare = [[[QLPreviewReply alloc] init] autorelease];
			CHECK([bare.title isEqualToString:@""] && [bare.attachments count] == 0);
			CGColorSpaceRef bareSpace = CGColorSpaceCreateDeviceRGB();
			CGContextRef bareContext = CGBitmapContextCreate(NULL, 4, 4, 8, 0, bareSpace, kCGImageAlphaPremultipliedLast);
			CGColorSpaceRelease(bareSpace);
			NSError *bareError = nil;
			CHECK(![bare drawIntoContext:bareContext error:&bareError]);
			CGContextRelease(bareContext);
			CHECK([bareError.domain isEqualToString:NSCocoaErrorDomain] && bareError.code == NSFeatureUnsupportedError);

			CHECK(drawing.kind == QLPreviewReplyKindDrawing);
			CHECK(drawing.isBitmap);
			CHECK(CGSizeEqualToSize(drawing.contentSize, CGSizeMake(20, 10)));
			CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
			CGContextRef bitmap = CGBitmapContextCreate(NULL, 4, 4, 8, 0, space, kCGImageAlphaPremultipliedLast);
			CGColorSpaceRelease(space);
			CHECK(bitmap != NULL);
			NSError *error = nil;
			CHECK(![drawing drawIntoContext:bitmap error:&error]);
			CGContextRelease(bitmap);
			CHECK(seen == drawing);
			CHECK([error.domain isEqualToString:@"test"] && error.code == 7);

			error = nil;
			CHECK([drawing createDataAndReturnError:&error] == nil);
			CHECK([error.domain isEqualToString:NSCocoaErrorDomain] && error.code == NSFeatureUnsupportedError);

			NSURL *url = [NSURL fileURLWithPath:@"/tmp/x.txt"];
			QLPreviewReply *file = [[[QLPreviewReply alloc] initWithFileURL:url] autorelease];
			CHECK(file.kind == QLPreviewReplyKindFile);
			CHECK([file.fileURL isEqual:url]);

			NSData *payload = [NSData dataWithBytes:"hi" length:2];
			QLPreviewReply *data = [[[QLPreviewReply alloc] initWithDataOfContentType:text contentSize:CGSizeMake(3, 4)
				dataCreationBlock:^NSData *(QLPreviewReply *reply, NSError **error) { return payload; }] autorelease];
			CHECK(data.kind == QLPreviewReplyKindData);
			CHECK(data.contentType == text);
			CHECK(CGSizeEqualToSize(data.contentSize, CGSizeMake(3, 4)));
			CHECK([data createDataAndReturnError:NULL] == payload);

			QLPreviewReply *pdf = [[[QLPreviewReply alloc] initForPDFWithPageSize:CGSizeMake(612, 792)
				documentCreationBlock:^PDFDocument *(QLPreviewReply *reply, NSError **error) { return nil; }] autorelease];
			CHECK(pdf.kind == QLPreviewReplyKindPDF);
			CHECK(CGSizeEqualToSize(pdf.contentSize, CGSizeMake(612, 792)));
			CHECK([pdf createDocumentAndReturnError:NULL] == nil);
		}
	}

	printf(g_failures == 0 ? "PASS: QLPREVIEWREPLY-OBJC-7C41\n" : "FAIL\n");
	return g_failures != 0;
}
