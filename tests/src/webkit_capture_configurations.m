// CFLAGS: -fobjc-arc -framework CoreGraphics -framework Foundation -framework WebKit
// WKPDFConfiguration (imported by Freeform) and WKSnapshotConfiguration: the first values and copies, as measured on
// macOS 26.7.3. The test also passes on macOS.
#import <Foundation/Foundation.h>
#import <WebKit/WebKit.h>
#include <stdio.h>

static int failures;
#define CHECK(condition) do { if (!(condition)) { printf("FAIL line %d: %s\n", __LINE__, #condition); failures++; } } while (0)

int main(void)
{
    @autoreleasepool {
        CGRect rect = CGRectMake(1, 2, 30, 40);

        WKPDFConfiguration *pdf = [[WKPDFConfiguration alloc] init];
        CHECK(CGRectIsNull(pdf.rect));
        CHECK(!pdf.allowTransparentBackground);
        pdf.rect = rect;
        pdf.allowTransparentBackground = YES;
        WKPDFConfiguration *pdfCopy = [pdf copy];
        pdf.rect = CGRectZero;
        CHECK(pdfCopy != pdf && ![pdfCopy isEqual:pdf]);
        CHECK(CGRectEqualToRect(pdfCopy.rect, rect) && pdfCopy.allowTransparentBackground);

        WKSnapshotConfiguration *snapshot = [[WKSnapshotConfiguration alloc] init];
        CHECK(CGRectIsNull(snapshot.rect));
        CHECK(snapshot.snapshotWidth == nil);
        CHECK(snapshot.afterScreenUpdates);
        snapshot.rect = rect;
        snapshot.snapshotWidth = @120;
        snapshot.afterScreenUpdates = NO;
        WKSnapshotConfiguration *snapshotCopy = [snapshot copy];
        snapshot.snapshotWidth = nil;
        CHECK(snapshotCopy != snapshot && ![snapshotCopy isEqual:snapshot]);
        CHECK(CGRectEqualToRect(snapshotCopy.rect, rect));
        CHECK([snapshotCopy.snapshotWidth isEqual:@120] && !snapshotCopy.afterScreenUpdates);
    }
    puts(failures ? "FAILED" : "PASS");
    return failures != 0;
}
