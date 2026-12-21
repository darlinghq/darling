// CFLAGS: -framework Foundation -framework AVFoundation
// Copyright (C) 2026 Darling developers
//
// AVAsset metadata of the ISO user data format ("org.mp4ra"): each child box of moov/udta is an item with
// the identifier "uiso/<fourcc>" and the box payload as its data value, in file order, including boxes with a
// 64-bit size. Other formats have no items, and a truncated udta yields no bogus items and does not crash.
// The file is built by hand (ftyp, moov with mvhd and udta, no tracks); the box layout is ISO/IEC 14496-12.
// Prints OK, or the failures with a non-zero exit status.
#import <AVFoundation/AVFoundation.h>
#include <stdio.h>
#include <unistd.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static NSData *box(const char *type, NSData *payload, BOOL largeSize)
{
	NSMutableData *d = [NSMutableData data];
	uint64_t total = (largeSize ? 16 : 8) + [payload length];
	uint32_t s32 = CFSwapInt32HostToBig(largeSize ? 1 : (uint32_t)total);
	[d appendBytes:&s32 length:4];
	[d appendBytes:type length:4];
	if (largeSize) {
		uint64_t s64 = CFSwapInt64HostToBig(total);
		[d appendBytes:&s64 length:8];
	}
	[d appendData:payload];
	return d;
}

static NSData *container(const char *type, NSArray<NSData *> *children)
{
	NSMutableData *body = [NSMutableData data];
	for (NSData *c in children)
		[body appendData:c];
	return box(type, body, NO);
}

static NSData *movie(NSData *udta)
{
	NSData *mvhd = box("mvhd", [NSMutableData dataWithLength:100], NO);
	NSMutableData *file = [NSMutableData dataWithData:box("ftyp", [@"isom\0\0\2\0isom" dataUsingEncoding:NSISOLatin1StringEncoding], NO)];
	[file appendData:container("moov", @[mvhd, udta])];
	return file;
}

// A box whose size field is written as given, whatever its payload length.
static NSData *rawBox(uint32_t sizeField, const char *type, NSData *payload)
{
	NSMutableData *d = [NSMutableData data];
	uint32_t s32 = CFSwapInt32HostToBig(sizeField);
	[d appendBytes:&s32 length:4];
	[d appendBytes:type length:4];
	[d appendData:payload];
	return d;
}

static NSMutableArray *g_paths;

static AVURLAsset *assetFor(NSData *bytes, NSString *name)
{
	NSString *path = [NSTemporaryDirectory() stringByAppendingPathComponent:name];
	[g_paths addObject:path];
	[bytes writeToFile:path atomically:NO];
	return [AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:path] options:nil];
}

int main(void)
{
	alarm(20); // a walk that fails to advance must fail the run, not hang it
	@autoreleasepool {
		g_paths = [NSMutableArray array];
		const uint8_t gpmfBytes[] = { 'G', 'P', 'M', 'F', 0x00, 0xff, 0x10, 0x80, 0x7f };
		NSData *gpmf = [NSData dataWithBytes:gpmfBytes length:sizeof gpmfBytes];
		NSData *guri = [@"https://example.test/lens" dataUsingEncoding:NSUTF8StringEncoding];
		NSData *big = [NSData dataWithBytes:"\x01\x02\x03" length:3];
		NSData *udta = container("udta", @[box("GPMF", gpmf, NO), box("GURI", guri, NO), box("BIG!", big, YES)]);
		NSData *file = movie(udta);

		AVURLAsset *asset = assetFor(file, @"asset-metadata-test.mp4");
		CHECK([[asset availableMetadataFormats] isEqualToArray:@[@"org.mp4ra"]]);
		NSArray<AVMetadataItem *> *items = [asset metadataForFormat:@"org.mp4ra"];
		CHECK([items count] == 3);
		NSArray *ids = @[@"uiso/GPMF", @"uiso/GURI", @"uiso/BIG!"];
		NSArray *payloads = @[gpmf, guri, big];
		for (NSUInteger i = 0; i < [items count] && i < 3; i++) {
			CHECK([[items[i] identifier] isEqualToString:ids[i]]);
			CHECK([[items[i] keySpace] isEqualToString:@"uiso"]);
			CHECK([[items[i] key] isEqual:[ids[i] substringFromIndex:5]]);
			CHECK([[items[i] dataValue] isEqualToData:payloads[i]]);
			CHECK([[items[i] value] isEqual:payloads[i]]);
			id copied = [items[i] copy];
			CHECK(copied == items[i]);
			[copied release];
		}
		CHECK([[asset metadata] count] == 3);
		CHECK([[asset metadataForFormat:@"com.apple.quicktime.udta"] count] == 0);
		NSError *error = nil;
		CHECK([asset statusOfValueForKey:@"metadata" error:&error] == AVKeyValueStatusLoaded);
		CHECK([asset statusOfValueForKey:@"availableMetadataFormats" error:&error] == AVKeyValueStatusLoaded);

		// No udta: no formats.
		AVURLAsset *plain = assetFor(movie([NSData data]), @"asset-metadata-none.mp4");
		CHECK([[plain availableMetadataFormats] count] == 0);
		CHECK([[plain metadataForFormat:@"org.mp4ra"] count] == 0);

		NSData *ten = [NSMutableData dataWithLength:10];
		NSData *validBox = box("GPMF", gpmf, NO);

		// A child whose size overruns the udta: the valid child before it stays, nothing else appears.
		AVURLAsset *over = assetFor(movie(container("udta", @[validBox, rawBox(5000, "XXXX", ten)])), @"asset-metadata-over.mp4");
		CHECK([[over metadata] count] == 1);
		CHECK([[over metadata] count] == 1 && [[[over metadata][0] dataValue] isEqualToData:gpmf]);

		// A child whose size is smaller than its own header ends the walk.
		AVURLAsset *four = assetFor(movie(container("udta", @[validBox, rawBox(4, "BAD!", [NSData data])])), @"asset-metadata-four.mp4");
		CHECK([[four metadata] count] == 1);

		// A zero type (padding) ends the walk.
		AVURLAsset *pad = assetFor(movie(container("udta", @[validBox, rawBox(8, "\0\0\0\0", [NSData data])])), @"asset-metadata-pad.mp4");
		CHECK([[pad metadata] count] == 1);

		// A largesize of 0 is smaller than its header and ends the walk.
		AVURLAsset *zeroLarge = assetFor(movie(container("udta", @[validBox, rawBox(1, "ZERO", [NSMutableData dataWithLength:8])])), @"asset-metadata-zerolarge.mp4");
		CHECK([[zeroLarge metadata] count] == 1);

		// A last child with size 0 extends to the end of the udta.
		NSData *tail = [NSData dataWithBytes:"tail!!" length:6];
		AVURLAsset *toEnd = assetFor(movie(container("udta", @[validBox, rawBox(0, "LAST", tail)])), @"asset-metadata-zero.mp4");
		CHECK([[toEnd metadata] count] == 2);
		CHECK([[toEnd metadata] count] == 2 && [[[toEnd metadata][1] dataValue] isEqualToData:tail]);

		// A fourcc with a non-ASCII byte is percent-encoded, like "udta/%A9nam".
		AVURLAsset *enc = assetFor(movie(container("udta", @[box("\xA9nam", tail, NO)])), @"asset-metadata-enc.mp4");
		CHECK([[enc metadata] count] == 1 && [[[enc metadata][0] identifier] isEqualToString:@"uiso/%A9nam"]);

		// A moov cut short by the end of the file, and a moov smaller than its header: no items.
		AVURLAsset *cut = assetFor([file subdataWithRange:NSMakeRange(0, [file length] - 10)], @"asset-metadata-cut.mp4");
		CHECK([[cut metadata] count] == 0);
		AVURLAsset *tiny = assetFor([NSData dataWithBytes:"\0\0\0\2moov" length:8], @"asset-metadata-tiny.mp4");
		CHECK([[tiny metadata] count] == 0);
		AVURLAsset *missing = [AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:@"/nonexistent/none.mp4"] options:nil];
		CHECK([[missing metadata] count] == 0);
		for (NSString *path in g_paths)
			unlink([path fileSystemRepresentation]);
	}
	printf(g_failures ? "FAILED\n" : "OK\n");
	return g_failures ? 1 : 0;
}
