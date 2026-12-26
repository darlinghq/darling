// CFLAGS: -framework Foundation -framework PDFKit
//
// PDFDocument over an encrypted file: locked until a password is accepted, then its pages and attributes. The file
// was made for this test with qpdf 12.2.0 (AES-128, object streams, user password "user"), so a locked document
// cannot even count its pages. Compared with macOS 27 and 10.14.4. (What a locked document allows is not checked:
// there the two differ.)
#import <Foundation/Foundation.h>
#import <PDFKit/PDFKit.h>
#include <stdio.h>

static const char file[] =
    "JVBERi0xLjYKJb/3ov4KMSAwIG9iago8PCAvTWV0YWRhdGEgNiAwIFIgL1BhZ2VzIDMgMCBSIC9UeXBlIC9DYXRhbG9nID4+CmVu"
    "ZG9iagoyIDAgb2JqCjw8IC9UeXBlIC9PYmpTdG0gL0xlbmd0aCAyNDAgL04gMyAvRmlyc3QgMTUgPj4Kc3RyZWFtCvoJI3f5aODs"
    "hEgePDqeJZyQpFj1jVn3Eq9c1Ut6H1BuoP7NOp2MrKm2ZCSocWv0SeygiofVCkl83EdEj2XrEqBcEhQWIyK+FEREN/6ECs6RRCua"
    "akvOjVEgN3yruaDdyJl+61PxUx2Qe/NnFCM9/xsBdRp5XlvyF4LNzjr81YaMUb1nr6m2Nxco0f8u0ZU8wdi69abChUpC0DSaL6Xg"
    "b84fauDg2BatwINKJX/DzASChSfg3twsmmaPt0b+rps9fhmfxtDw2wMgS3yWKS8ySMR31AOdan4zKbBCXAGHwJrmwXlmbC2RlUTH"
    "LDI+BrZ2oWVuZHN0cmVhbQplbmRvYmoKNiAwIG9iago8PCAvU3VidHlwZSAvWE1MIC9UeXBlIC9NZXRhZGF0YSAvTGVuZ3RoIDE3"
    "NiA+PgpzdHJlYW0KqBKzUrhx/XlDpIc7sNK17UOrTq5yn8ir9iuWZcWusxC9nmtbzagYvdGZwZFu/AaftrNp4fzR9KkOH0GiCGOq"
    "4QU53X4knNUI16Sp26s1+vesTe5+wI6xEMMqlsqKXzobzM98zKKJa80+GqBAOcM7Q6+oGoOBqn4uykiUVRzcbvm5dCReg2rA+nSW"
    "wpFOb6xJQ6gHXTSgpp4Qlx9FzYsg3Pn2+2uiQ5lE+b/STpI7tmhlbmRzdHJlYW0KZW5kb2JqCjcgMCBvYmoKPDwgL0xlbmd0aCA0"
    "OCA+PgpzdHJlYW0KPmADXscZOv+k5mnfZc7xBMwsEIPmY7p+tYFmKEKibX5UE7E42wehlQN8uUCc4yAcZW5kc3RyZWFtCmVuZG9i"
    "ago4IDAgb2JqCjw8IC9DRiA8PCAvU3RkQ0YgPDwgL0F1dGhFdmVudCAvRG9jT3BlbiAvQ0ZNIC9BRVNWMiAvTGVuZ3RoIDE2ID4+"
    "ID4+IC9GaWx0ZXIgL1N0YW5kYXJkIC9MZW5ndGggMTI4IC9PIDwwYmEzODM1Zjg4ZjkwMzg4ZTc0ZTU0NTg0MTI1Y2UxNDJiZTBk"
    "ZTI0YzZiMGQzNzc0NmUwNzViODkxNzU2NjcxPiAvUCAtNCAvUiA0IC9TdG1GIC9TdGRDRiAvU3RyRiAvU3RkQ0YgL1UgPGJiNWEx"
    "ODc2ZWE3MTRiOWY4NTQ2N2JjN2FmNDM1YjdhMDEyMjQ1NmE5MWJhZTUxMzQyNzNhNmRiMTM0Yzg3YzQ+IC9WIDQgPj4KZW5kb2Jq"
    "CjkgMCBvYmoKPDwgL1R5cGUgL1hSZWYgL0xlbmd0aCA0MCAvVyBbIDEgMiAxIF0gL0luZm8gNSAwIFIgL1Jvb3QgMSAwIFIgL1Np"
    "emUgMTAgL0lEIFs8MDEyMzQ1Njc4OWFiY2RlZjAxMjM0NTY3ODlhYmNkZWY+PDMxNDE1OTI2NTM1ODk3OTMyMzg0NjI2NDMzODMy"
    "Nzk1Pl0gL0VuY3J5cHQgOCAwIFIgPj4Kc3RyZWFtCgAAAAABAA8AAQBQAAIAAgACAAIBAgACAgEBjwABAo8AAQLwAAEEGwAKZW5k"
    "c3RyZWFtCmVuZG9iagpzdGFydHhyZWYKMTA1MQolJUVPRgo=";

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
