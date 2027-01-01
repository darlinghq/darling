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

            // Single bits, as macOS 26.7.3 answers (runs 53087713482 and 53088073816): looser than ISO 32000-1 where
            // changes follow from bits 6, 9 or 11 and high quality printing ignores bit 12. Assembly from bit 4 is
            // looser than qpdf's reading; ISO is ambiguous here.
            const struct {
                const char *file;
                NSUInteger access;
            } measured[] = { { assemblyFile, 0x3F }, { bit4File, 0x3F }, { bit6File, 0xF7 }, { bit9File, 0xB7 },
                { no10File, 0xDF }, { no12File, 0xFF }, { unsignedFile, 0x33 } };
            for (size_t f = 0; f < sizeof(measured) / sizeof(*measured); f++) {
                PDFDocument *one = open_document(classes[i], measured[f].file);
                NSUInteger access = measured[f].access;

                CHECK([one accessPermissions] == access);
                CHECK([one allowsDocumentChanges] == ((access & PDFAllowsDocumentChanges) != 0));
                CHECK([one allowsDocumentAssembly] == ((access & PDFAllowsDocumentAssembly) != 0));
                CHECK([one allowsCommenting] == ((access & PDFAllowsCommenting) != 0));
                CHECK([one allowsFormFieldEntry] == ((access & PDFAllowsFormFieldEntry) != 0));
                CHECK([one allowsContentAccessibility] == ((access & PDFAllowsContentAccessibility) != 0));
                CHECK(may(one, access) && (access == 0xFF || !may(one, 0xFF & ~access)));
                CHECK([one unlockWithPassword: @"owner"]);
                check_all_permitted(one);
            }

            // Revision 2 has no bit of its own for accessibility; 3 and 6 answer like 4.
            check_changes_forbidden(open_document(classes[i], r2File));
            check_changes_forbidden(open_document(classes[i], r3File));
            check_changes_forbidden(open_document(classes[i], r6File));

            // A /P above 32 bits, whose low 32 are those of the restricted r6 file: nothing is allowed. This is our
            // choice; macOS was not measured.
            PDFDocument *wide = open_document(classes[i], widePFile);
            CHECK(wide != nil && ![wide isLocked]);
            CHECK([wide accessPermissions] == 0);
            CHECK(![wide allowsPrinting] && ![wide allowsCopying]);
            CHECK(!may(wide, 0) && !may(wide, PDFAllowsContentCopying));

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
