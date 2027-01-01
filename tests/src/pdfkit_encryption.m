// CFLAGS: -framework Foundation -framework PDFKit
//
// PDFDocument over an encrypted file: locked until a password is accepted, then its pages and attributes. The file
// has object streams, so a locked document cannot even count its pages. Compared with macOS 27 and 10.14.4. (What a
// locked document allows is not checked: there the two differ.)
#import <Foundation/Foundation.h>
#import <PDFKit/PDFKit.h>
#import "pdfkit_encrypted_file.h"
#include <stdio.h>

static int failures;

#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            printf("FAIL line %d: %s\n", __LINE__, #condition); \
            failures++; \
        } \
    } while (0)

int main(void)
{
    @autoreleasepool {
        NSData *data = [[NSData alloc] initWithBase64EncodedString: @(file) options: 0];
        PDFDocument *document = [[PDFDocument alloc] initWithData: data];
        __block int notifications = 0;

        [[NSNotificationCenter defaultCenter] addObserverForName: PDFDocumentDidUnlockNotification object: document
            queue: nil usingBlock: ^(NSNotification *note) { notifications++; }];
        CHECK(document != nil);
        CHECK([document isEncrypted]);
        CHECK([document isLocked]);
        CHECK([document pageCount] == 0);
        CHECK([document documentAttributes] == nil);
        CHECK(![document unlockWithPassword: @"wrong"]);
        CHECK([document isLocked]);
        CHECK(notifications == 0);

        CHECK([document unlockWithPassword: @"user"]);
        CHECK(![document isLocked]);
        CHECK([document isEncrypted]);
        CHECK(notifications == 1);
        CHECK([document pageCount] == 1);
        CHECK([document pageAtIndex: 0] != nil);
        CHECK([[document documentAttributes][PDFDocumentTitleAttribute] isEqual: @"Secret Title"]);
        CHECK([document allowsCopying]);
        CHECK([document allowsPrinting]);
        // A view that was given the document while it was locked shows its pages once it is unlocked.
        PDFDocument *other = [[PDFDocument alloc] initWithData: data];
        PDFView *view = [[PDFView alloc] initWithFrame: NSMakeRect(0, 0, 200, 200)];
        [view setDocument: other];
        __block int pageChanges = 0;
        [[NSNotificationCenter defaultCenter] addObserverForName: PDFViewPageChangedNotification object: view queue: nil
            usingBlock: ^(NSNotification *note) { pageChanges++; }];
        CHECK([other unlockWithPassword: @"user"]);
        CHECK(pageChanges == 1);
        CHECK([view currentPage] == [other pageAtIndex: 0]);
        CHECK([[view currentPage] document] == other);
        [view setDocument: nil];
        [view release];
        [other release];

        // An unlocked document stays unlocked.
        CHECK([document unlockWithPassword: @"wrong"]);
        CHECK(![document isLocked]);
    }
    printf(failures ? "FAILED: %d\n" : "PASS\n", failures);
    return failures != 0;
}
