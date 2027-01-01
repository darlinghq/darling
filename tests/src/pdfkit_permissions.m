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
    CHECK(!may(document, 0));
}

int main(void)
{
    @autoreleasepool {
        Class classes[] = { [PDFDocument class], [SubclassedDocument class] };

        for (int i = 0; i < 2; i++) {
            // Not encrypted, whatever is asked.
            PDFDocument *plain = [[[classes[i] alloc] init] autorelease];
            check_all_permitted(plain);
            CHECK([plain allowsPrinting] && [plain allowsCopying]);
            CHECK(may(plain, 1 << 20) && may(plain, 0));

            check_all_permitted(open_document(classes[i], allFile));
            CHECK(may(open_document(classes[i], allFile), 0));
            check_changes_forbidden(open_document(classes[i], fixedFile));

            PDFDocument *assembly = open_document(classes[i], assemblyFile);
            // macOS 26.7.3 (run 53087713482): assembly alone also counts as document changes.
            CHECK([assembly accessPermissions] == 0x3F);
            CHECK([assembly allowsDocumentChanges] && ![assembly allowsCommenting] && ![assembly allowsFormFieldEntry]);
            CHECK(may(assembly, PDFAllowsDocumentAssembly | PDFAllowsDocumentChanges));
            CHECK(!may(assembly, PDFAllowsCommenting));

            // Bit 4 without bit 11 (strict reading, not measured): changes, but no assembly.
            PDFDocument *modify = open_document(classes[i], bit4File);
            CHECK([modify accessPermissions] == 0x37);
            CHECK(!may(modify, PDFAllowsDocumentAssembly));

            // Revision 2 has no bit of its own for accessibility; 3 and 6 answer like 4.
            check_changes_forbidden(open_document(classes[i], r2File));
            check_changes_forbidden(open_document(classes[i], r3File));
            check_changes_forbidden(open_document(classes[i], r6File));

            // Opened with the empty password: a wrong one leaves it open, the owner's adds every right.
            PDFDocument *open = open_document(classes[i], fixedFile);
            CHECK([open unlockWithPassword: @"wrong"]);
            CHECK(![open isLocked]);
            check_changes_forbidden(open);
            CHECK([open unlockWithPassword: @"owner"]);
            check_all_permitted(open);
            CHECK([open unlockWithPassword: @"wrong"]);
            check_all_permitted(open);

            PDFDocument *broken = open_document(classes[i], badEncryptFile);
            CHECK(broken != nil && ![broken isEncrypted]);
            CHECK([broken accessPermissions] == 0);
            CHECK(!may(broken, 0) && !may(broken, PDFAllowsDocumentAssembly));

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
