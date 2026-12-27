// CFLAGS: -fno-objc-arc -framework Foundation -framework CoreGraphics -framework PDFKit -lobjc
// The background search of PDFDocument: what it tells of, in which order, and how it is cancelled.
#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>
#import <PDFKit/PDFKit.h>
#import "pdfkit_text_helpers.h"
#include <dispatch/dispatch.h>
#include <sys/resource.h>
#include <unistd.h>

// "abc abc\nxyz", an empty page, "ABC end"
static PDFDocument *threePages(void)
{
    NSMutableString *kids = [NSMutableString string];
    NSMutableArray *objects = [NSMutableArray arrayWithObjects:@"<< /Type /Catalog /Pages 2 0 R >>", @"",
        font(@"/Encoding /WinAnsiEncoding"), nil];
    for (NSString *content in [NSArray arrayWithObjects:
            @"BT /F1 10 Tf 10 50 Td (abc abc) Tj 0 -20 Td (xyz) Tj ET", @"",
            @"BT /F1 10 Tf 10 50 Td (ABC end) Tj ET", nil]) {
        NSUInteger number = [objects count] + 1;
        [kids appendFormat:@"%lu 0 R ", (unsigned long)number];
        [objects addObject:[NSString stringWithFormat:@"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 100 100] "
            @"/Resources << /Font << /F1 3 0 R >> >> /Contents %lu 0 R >>", (unsigned long)number + 1]];
        [objects addObject:stream(@"", content)];
    }
    [objects replaceObjectAtIndex:1
                       withObject:[NSString stringWithFormat:@"<< /Type /Pages /Kids [%@] /Count 3 >>", kids]];
    return [[[PDFDocument alloc] initWithData:fileWithObjects(objects)] autorelease];
}

// Writes down what arrives: [ and ] the search, ( and ) with the page index, the text of a match.
@interface Recorder : NSObject <PDFDocumentDelegate>
{
@public
    NSMutableString *_log;
    int _matched, _ended;
    PDFDocument *_cancel; // cancelled inside the first didMatchString:
    BOOL _marker;         // queue a block on the first page
    BOOL _offMain;
}
@end

@implementation Recorder
- (instancetype)init
{
    if ((self = [super init]))
        _log = [[NSMutableString alloc] init];
    return self;
}
- (void)dealloc
{
    [_log release];
    [super dealloc];
}
- (void)note:(NSString *)part
{
    _offMain |= ![NSThread isMainThread];
    [_log appendString:part];
}
- (void)documentDidBeginDocumentFind:(NSNotification *)n { (void)n; [self note:@"["]; }
- (void)documentDidEndDocumentFind:(NSNotification *)n { (void)n; _ended++; [self note:@"]"]; }
- (void)documentDidBeginPageFind:(NSNotification *)n
{
    NSNumber *page = [[n userInfo] objectForKey:PDFDocumentPageIndexKey];
    [self note:[NSString stringWithFormat:@"(%@", page]];
    if (_marker && [page intValue] == 0)
        dispatch_async(dispatch_get_main_queue(), ^{ [self note:@"*"]; });
}
- (void)documentDidEndPageFind:(NSNotification *)n
{
    [self note:[NSString stringWithFormat:@"%@)", [[n userInfo] objectForKey:PDFDocumentPageIndexKey]]];
}
- (void)documentDidFindMatch:(NSNotification *)n
{
    [self note:[[[n userInfo] objectForKey:PDFDocumentFoundSelectionKey] string]];
}
- (void)didMatchString:(PDFSelection *)selection
{
    (void)selection;
    _matched++;
    [_cancel cancelFindString];
}
@end

// Turns the run loop until the search of the recorder has ended, at most 10 seconds.
static void waitForEnd(Recorder *recorder, int ends)
{
    NSDate *limit = [NSDate dateWithTimeIntervalSinceNow:10];
    while (recorder->_ended < ends && [limit timeIntervalSinceNow] > 0)
        [[NSRunLoop currentRunLoop] runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.01]];
    CHECK(recorder->_ended == ends);
}

static void spin(void)
{
    NSDate *limit = [NSDate dateWithTimeIntervalSinceNow:0.3];
    while ([limit timeIntervalSinceNow] > 0)
        [[NSRunLoop currentRunLoop] runMode:NSDefaultRunLoopMode beforeDate:limit];
}

#define LOG(recorder, expected) \
    do { if (![(recorder)->_log isEqualToString:(expected)]) { \
        printf("FAIL line %d: %s\n", __LINE__, [(recorder)->_log UTF8String]); failures++; } } while (0)

int main(void)
{
    struct rlimit rl = {0, 0};
    setrlimit(RLIMIT_CORE, &rl);
    alarm(60);
    @autoreleasepool {
        PDFDocument *document = threePages();
        Recorder *all = [[[Recorder alloc] init] autorelease];
        [document setDelegate:all];
        CHECK(![document isFinding]);
        all->_marker = YES;
        [document beginFindString:@"abc" withOptions:NSCaseInsensitiveSearch];
        // it returns before anything is told of
        CHECK([document isFinding]);
        LOG(all, @"");
        waitForEnd(all, 1);
        // the block queued on page 0 runs before page 1 is searched
        LOG(all, @"[(0abcabc0)*(11)(2ABC2)]");
        CHECK(all->_matched == 3 && !all->_offMain && ![document isFinding]);

        // without the option the case counts; matches of several strings come in the order of the page
        Recorder *several = [[[Recorder alloc] init] autorelease];
        [document setDelegate:several];
        [document beginFindStrings:[NSArray arrayWithObjects:@"xyz", @"abc", nil] withOptions:0];
        waitForEnd(several, 1);
        LOG(several, @"[(0abcabcxyz0)(11)(22)]");

        // cancelled from inside a delegate call: the end, and nothing after it
        Recorder *cancel = [[[Recorder alloc] init] autorelease];
        cancel->_cancel = document;
        [document setDelegate:cancel];
        [document beginFindString:@"abc" withOptions:NSCaseInsensitiveSearch];
        waitForEnd(cancel, 1);
        spin();
        LOG(cancel, @"[(0]");
        CHECK(cancel->_matched == 1 && ![document isFinding]);

        // a second search replaces one that has told of nothing yet
        Recorder *replaced = [[[Recorder alloc] init] autorelease];
        [document setDelegate:replaced];
        [document beginFindString:@"abc" withOptions:0];
        [document beginFindString:@"xyz" withOptions:0];
        waitForEnd(replaced, 1);
        spin();
        LOG(replaced, @"[(0xyz0)(11)(22)]");

        // cancelled before it began: silence
        Recorder *silent = [[[Recorder alloc] init] autorelease];
        [document setDelegate:silent];
        [document beginFindString:@"abc" withOptions:0];
        [document cancelFindString];
        CHECK(![document isFinding]);
        spin();
        LOG(silent, @"");

        // a delegate that goes away during the search; observers still hear the end
        __block int ends = 0;
        id observer = [[NSNotificationCenter defaultCenter] addObserverForName:PDFDocumentDidEndFindNotification
            object:nil queue:nil usingBlock:^(NSNotification *n) { (void)n; ends++; }];
        @autoreleasepool {
            Recorder *gone = [[Recorder alloc] init];
            [document setDelegate:gone];
            [document beginFindString:@"abc" withOptions:0];
            [gone release];
        }
        CHECK([document delegate] == nil);
        spin();
        CHECK(ends == 1);

        // a document that its owner releases during the search is kept until the end
        Recorder *kept = [[[Recorder alloc] init] autorelease];
        @autoreleasepool {
            PDFDocument *released = threePages();
            [released setDelegate:kept];
            [released beginFindString:@"end" withOptions:0];
        }
        waitForEnd(kept, 1);
        LOG(kept, @"[(00)(11)(2end2)]");
        CHECK(ends == 2);
        [[NSNotificationCenter defaultCenter] removeObserver:observer];
    }
    if (failures == 0)
        printf("pdfkit find passed\n");
    return failures != 0;
}
