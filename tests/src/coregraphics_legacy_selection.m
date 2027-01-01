// Copyright (C) 2026 Lubos Dolezel
// The CoreGraphics bridge offers host text without writing a derived flavor to the store.
#import <CoreGraphics/CGSSelection.h>
#import <CoreFoundation/CFPasteboard_Private.h>
#import <Foundation/Foundation.h>

#include <stdio.h>
#include <string.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); return 1; } } while (0)

@interface TestEndpoint : NSObject <CGSSelectionEndpoint> {
@public
	id<CGSSelectionSource> _source;
	NSArray *_types;
	NSInteger _count;
}
@end

@implementation TestEndpoint
- (id<CGSSelectionSource>) source { return _source; }
- (void) setSource: (id<CGSSelectionSource>) source { _source = source; }
- (NSInteger) changeCount { return _count; }
- (void) bumpChangeCount { ++_count; }
- (BOOL) ownsSelection { return _types != nil; }
- (void) acquire { }
- (void) setLocalTypes: (NSArray *) types {
	[_types release];
	_types = [types copy];
}
- (void) relinquish { [self setLocalTypes: nil]; }
- (NSArray *) remoteTypes { return nil; }
- (NSData *) remoteDataForType: (NSString *) type { return nil; }
- (void) setHostChangeTarget: (id) target action: (SEL) action { }
@end

static const unsigned char legacy[] = "caf\x8e\r\n" "A\rB";
static const unsigned char expected[] = "caf\xc3\xa9\nA\nB";
static const unsigned char modern[] = "other\rline";
static CFStringRef const mac = CFSTR("com.apple.traditional-mac-plain-text");
static CFStringRef const utf8 = CFSTR("public.utf8-plain-text");
static CFStringRef const utf16 = CFSTR("public.utf16-external-plain-text");

static CFPasteboardStatus put(CFPasteboardRef board, CFStringRef type, const unsigned char *bytes, CFIndex length)
{
	CFDataRef data = CFDataCreate(NULL, bytes, length);
	CFPasteboardStatus status = DarlingPasteboardSetData(board, 1, type, data, kCFPasteboardFlavorNoFlags);
	CFRelease(data);
	return status;
}

static CFPasteboardStatus resolve(CFPasteboardRef board, CFPasteboardItemID item, CFStringRef type, void *context)
{
	++*(unsigned *)context;
	return put(board, type, legacy, sizeof legacy - 1);
}

static BOOL waitForSelection(TestEndpoint *endpoint, NSInteger before)
{
	CFAbsoluteTime deadline = CFAbsoluteTimeGetCurrent() + 5;
	while ([endpoint changeCount] == before && CFAbsoluteTimeGetCurrent() < deadline)
		CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, true);
	return [endpoint changeCount] != before;
}

static int test(void)
{
	TestEndpoint *endpoint = [TestEndpoint new];
	_CGSHostClipboardStart(endpoint);
	CFPasteboardRef board = CFPasteboardCreate(NULL, kCFPasteboardGeneral);
	const CFPasteboardProviderCallbacks provider = { 0, resolve, NULL, NULL, NULL };
	CFPasteboardFlavorFlags flags;
	unsigned calls = 0;

	CHECK(board != NULL && endpoint->_source != nil);
	CHECK(DarlingPasteboardBeginGeneration(board) != 0);
	CHECK(CFPasteboardPromiseData(board, 1, mac, kCFPasteboardFlavorNoFlags, &provider, &calls) == kCFPasteboardSuccess);
	CHECK(waitForSelection(endpoint, 0));
	CHECK([endpoint->_types containsObject:(NSString *)utf8]);
	CHECK([endpoint->_source selectionTypeIsDeferred:(NSString *)utf8] && calls == 0);
	CHECK(CFPasteboardGetDataFlags(board, 1, utf8, &flags) == kCFPasteboardBadFlavor);
	CHECK([[endpoint->_source selectionDataForType:(NSString *)utf8]
		isEqualToData:[NSData dataWithBytes:expected length:sizeof expected - 1]] && calls == 1);
	CHECK(CFPasteboardGetDataFlags(board, 1, utf8, &flags) == kCFPasteboardBadFlavor);

	NSInteger before = [endpoint changeCount];
	CHECK(put(board, utf8, modern, sizeof modern - 1) == kCFPasteboardSuccess);
	CHECK(waitForSelection(endpoint, before));
	CHECK(![endpoint->_source selectionTypeIsDeferred:(NSString *)utf8]);
	CHECK([[endpoint->_source selectionDataForType:(NSString *)utf8]
		isEqualToData:[NSData dataWithBytes:modern length:sizeof modern - 1]]);

	const unsigned char unicode[] = { 0xfe, 0xff, 0, 'x' };
	before = [endpoint changeCount];
	CHECK(DarlingPasteboardBeginGeneration(board) != 0);
	CHECK(put(board, mac, legacy, sizeof legacy - 1) == kCFPasteboardSuccess);
	CHECK(put(board, utf16, unicode, sizeof unicode) == kCFPasteboardSuccess);
	CHECK(waitForSelection(endpoint, before));
	CHECK(![endpoint->_types containsObject:(NSString *)utf8]);
	CHECK([endpoint->_source selectionDataForType:(NSString *)utf8] == nil);
	CHECK(DarlingPasteboardBeginGeneration(board) != 0);
	CFRelease(board);
	[endpoint release];
	puts("PASS: legacy selection");
	return 0;
}

int main(void)
{
	NSAutoreleasePool *pool = [NSAutoreleasePool new];
	int result = test();
	[pool drain];
	return result;
}
