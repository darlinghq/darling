// CFLAGS: -framework Foundation -framework PDFKit
//
// What a document's encryption permits: accessPermissions, the allows properties, and the private
// checkForPermissions:windowForSheet: that Preview asks before it changes a document, also on a subclass.
#import <Foundation/Foundation.h>
#import <PDFKit/PDFKit.h>
#import "pdfkit_permission_files.h"
#include <stdio.h>

static int failures;

#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            printf("FAIL line %d: %s\n", __LINE__, #condition); \
            failures++; \
        } \
    } while (0)

@interface SubclassedDocument : PDFDocument
@end
@implementation SubclassedDocument
@end

static PDFDocument *open_document(Class class, const char *base64)
{
    NSData *data = [[[NSData alloc] initWithBase64EncodedString: @(base64) options: 0] autorelease];
    return [[[class alloc] initWithData: data] autorelease];
}

static BOOL may(PDFDocument *document, NSUInteger asked)
{
    return [document checkForPermissions: asked windowForSheet: nil];
}

static void check_all_permitted(PDFDocument *document)
{
    CHECK([document accessPermissions] == 0xFF);
    CHECK([document allowsDocumentChanges] && [document allowsDocumentAssembly] && [document allowsCommenting]);
    CHECK([document allowsFormFieldEntry] && [document allowsContentAccessibility]);
    CHECK(may(document, PDFAllowsDocumentChanges));
    CHECK(may(document, PDFAllowsDocumentAssembly | PDFAllowsCommenting));
}

static void check_changes_forbidden(PDFDocument *document)
{
    CHECK([document accessPermissions] == 0x33);
    CHECK(![document allowsDocumentChanges] && ![document allowsDocumentAssembly] && ![document allowsCommenting]);
    CHECK(![document allowsFormFieldEntry] && [document allowsContentAccessibility]);
    CHECK(!may(document, PDFAllowsDocumentChanges));
    CHECK(!may(document, PDFAllowsDocumentAssembly));
    CHECK(!may(document, PDFAllowsContentCopying | PDFAllowsCommenting));
    CHECK(may(document, PDFAllowsContentCopying));
    CHECK(!may(document, 1 << 20));
}

int main(void)
{
    @autoreleasepool {
        Class classes[] = { [PDFDocument class], [SubclassedDocument class] };

        for (int i = 0; i < 2; i++) {
            // Not encrypted, whatever is asked.
            PDFDocument *plain = [[[classes[i] alloc] init] autorelease];
            check_all_permitted(plain);
            CHECK(may(plain, 1 << 20));

            check_all_permitted(open_document(classes[i], allFile));
            check_changes_forbidden(open_document(classes[i], fixedFile));

            PDFDocument *assembly = open_document(classes[i], assemblyFile);
            CHECK([assembly accessPermissions] == 0x3B);
            CHECK(may(assembly, PDFAllowsDocumentAssembly));
            CHECK(!may(assembly, PDFAllowsDocumentChanges));

            PDFDocument *locked = open_document(classes[i], lockedFile);
            CHECK([locked isLocked]);
            CHECK([locked accessPermissions] == 0);
            CHECK(!may(locked, PDFAllowsContentCopying));
            CHECK(!may(locked, 0));
            CHECK([locked unlockWithPassword: @"user"]);
            check_changes_forbidden(locked);

            PDFDocument *owned = open_document(classes[i], lockedFile);
            CHECK([owned unlockWithPassword: @"owner"]);
            check_all_permitted(owned);
        }
    }
    printf(failures ? "FAILED: %d\n" : "PASS\n", failures);
    return failures != 0;
}
