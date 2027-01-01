// CFLAGS: -framework Cocoa
// Which save operations change an NSDocument's state.
// https://developer.apple.com/documentation/appkit/nsdocument/saveoperationtype
// Save To and autosaving elsewhere write a copy: the file URL, the modification date and the unsaved changes stay.
// Save and autosaving in place save the document. Autosave As moves the document and clears the edits too, as macOS
// 26.7.3 does (hosted run 53086373980), though the AppKit release notes for OS X 10.8 say it stays edited. No window is
// made. -DON_MACOS is the define of the comparison run on macOS.
#import <Cocoa/Cocoa.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static int failures;

static void expect(BOOL ok, NSString *what)
{
    if (!ok) {
        printf("FAIL: %s\n", [what UTF8String]);
        failures++;
    }
}

@interface SCDocument : NSDocument {
@public
    int autosaved;
}
@end

@implementation SCDocument
- (NSData *)dataOfType:(NSString *)type error:(NSError **)error
{
    return [@"text" dataUsingEncoding: NSUTF8StringEncoding];
}
- (void)updateChangeCount:(NSDocumentChangeType)change
{
    if (change == NSChangeAutosaved)
        autosaved++;
    [super updateChangeCount: change];
}
@end

// The ways an application saves: with an error pointer, a delegate, a completion handler, or by the old path.
enum { WithError, WithDelegate, WithBlock, WithFileName, Ways };

@interface SCDelegate : NSObject {
@public
    BOOL saved;
    BOOL done;
}
@end

@implementation SCDelegate
- (void)document:(NSDocument *)document didSave:(BOOL)didSave contextInfo:(void *)info
{
    saved = didSave;
    done = YES;
}
@end

// A save may report after it returns.
static void waitFor(const BOOL *done)
{
    NSDate *limit = [NSDate dateWithTimeIntervalSinceNow: 10];
    while (!*(volatile const BOOL *) done && [limit timeIntervalSinceNow] > 0)
        [[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: 0.01]];
}

static NSString *folder;
static NSString *const type = @"public.plain-text";

static BOOL save(NSDocument *document, int way, NSString *path, NSSaveOperationType operation)
{
    NSURL *url = [NSURL fileURLWithPath: path];
    SCDelegate *delegate = [[[SCDelegate alloc] init] autorelease];
    __block BOOL succeeded = NO;
    __block BOOL called = NO;

    switch (way) {
    case WithError:
        return [document saveToURL: url ofType: type forSaveOperation: operation error: NULL];
    case WithDelegate:
        [document saveToURL: url ofType: type forSaveOperation: operation delegate: delegate
            didSaveSelector: @selector(document:didSave:contextInfo:) contextInfo: NULL];
        waitFor(&delegate->done);
        return delegate->saved;
    case WithBlock:
        [document saveToURL: url ofType: type forSaveOperation: operation
          completionHandler: ^(NSError *error) {
              succeeded = error == nil;
              called = YES;
          }];
        waitFor((const BOOL *) &called);
        return succeeded;
    default:
        [document saveToFile: path saveOperation: operation delegate: delegate
             didSaveSelector: @selector(document:didSave:contextInfo:) contextInfo: NULL];
        waitFor(&delegate->done);
        return delegate->saved;
    }
}

// Whether a way of saving exists for an operation. The old path is deprecated, and macOS ended the process when it was
// given NSAutosaveElsewhereOperation or NSSaveOperation (hosted runs 53085100681 and 53085780783, there at that step
// or the next), so only Save To goes that way there.
static BOOL applies(int way, NSSaveOperationType operation)
{
    if (way != WithFileName)
        return YES;
    if (![NSDocument instancesRespondToSelector:
            @selector(saveToFile:saveOperation:delegate:didSaveSelector:contextInfo:)])
        return NO;
#ifdef ON_MACOS
    return operation == NSSaveToOperation;
#else
    return YES;
#endif
}

// A document saved at a new path, then edited. It and its file get an old modification date, so that a re-read after a
// save shows, and the file does not count as changed by another program.
static SCDocument *editedDocument(NSString *path)
{
    SCDocument *document = [[[SCDocument alloc] init] autorelease];
    expect(save(document, WithError, path, NSSaveOperation), @"first save");
    [document updateChangeCount: NSChangeDone];
    NSDate *old = [NSDate dateWithTimeIntervalSince1970: 1000000];
    expect([[NSFileManager defaultManager] setAttributes: [NSDictionary dictionaryWithObject: old
        forKey: NSFileModificationDate] ofItemAtPath: path error: NULL], @"date the file");
    [document setFileModificationDate: old];
    return document;
}

static void expectUntouched(NSDocument *document, NSString *path, NSString *what)
{
    expect([document isDocumentEdited], [what stringByAppendingString: @": still edited"]);
    expect([[[document fileURL] path] isEqualToString: path], [what stringByAppendingString: @": same file URL"]);
    expect([[document fileModificationDate] isEqualToDate: [NSDate dateWithTimeIntervalSince1970: 1000000]],
        [what stringByAppendingString: @": same modification date"]);
}

static NSDate *dateOfFile(NSString *path)
{
    return [[[NSFileManager defaultManager] attributesOfItemAtPath: path error: NULL] fileModificationDate];
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    char name[1024];
    // NSTemporaryDirectory() ends in a slash.
    snprintf(name, sizeof(name), "%s",
        [[NSTemporaryDirectory() stringByAppendingPathComponent: @"savecopy.XXXXXX"] fileSystemRepresentation]);
    if (mkdtemp(name) == NULL) {
        perror("mkdtemp");
        return 1;
    }
    folder = [NSString stringWithUTF8String: name];

    expect(NSAutosaveOperation == NSAutosaveElsewhereOperation, @"the old name has the same value");

    const NSSaveOperationType copies[] = { NSSaveToOperation, NSAutosaveElsewhereOperation };
    int number = 0;
    for (int i = 0; i < 2; i++) {
        for (int way = 0; way < Ways; way++) {
            if (!applies(way, copies[i]))
                continue;
            NSString *path = [folder stringByAppendingPathComponent: [NSString stringWithFormat: @"%d.txt", ++number]];
            NSString *copy = [path stringByAppendingString: @".copy.txt"];
            NSString *what = [NSString stringWithFormat: @"operation %d, way %d", (int) copies[i], way];
            printf("step: %s\n", [what UTF8String]);
            SCDocument *document = editedDocument(path);

            expect(save(document, way, copy, copies[i]), [what stringByAppendingString: @": saved"]);
            expect(document->autosaved == (copies[i] == NSAutosaveElsewhereOperation),
                [what stringByAppendingString: @": reported as autosaved"]);
            expect([[NSFileManager defaultManager] fileExistsAtPath: copy],
                [what stringByAppendingString: @": copy written"]);
            expectUntouched(document, path, what);
        }

        NSString *path = [folder stringByAppendingPathComponent: [NSString stringWithFormat: @"%d.txt", ++number]];
        printf("step: token, operation %d\n", (int) copies[i]);
        SCDocument *document = editedDocument(path);
        [document updateChangeCountWithToken: [document changeCountTokenForSaveOperation: copies[i]]
                            forSaveOperation: copies[i]];
        expectUntouched(document, path, [NSString stringWithFormat: @"token, operation %d", (int) copies[i]]);
    }

    const NSSaveOperationType saves[] = { NSSaveOperation, NSAutosaveInPlaceOperation };
    for (int i = 0; i < 2; i++) {
        for (int way = 0; way < Ways; way++) {
            if (!applies(way, saves[i]))
                continue;
            NSString *path = [folder stringByAppendingPathComponent: [NSString stringWithFormat: @"%d.txt", ++number]];
            SCDocument *document = editedDocument(path);
            NSString *what = [NSString stringWithFormat: @"operation %d, way %d", (int) saves[i], way];
            printf("step: %s\n", [what UTF8String]);

            expect(save(document, way, path, saves[i]), [what stringByAppendingString: @": saved"]);
            expect(![document isDocumentEdited], [what stringByAppendingString: @": no longer edited"]);
            expect([[document fileModificationDate] isEqualToDate: dateOfFile(path)],
                [what stringByAppendingString: @": date of the file"]);
        }
    }

    for (int way = 0; way < Ways; way++) {
        if (!applies(way, NSAutosaveAsOperation))
            continue;
        NSString *path = [folder stringByAppendingPathComponent: [NSString stringWithFormat: @"%d.txt", ++number]];
        NSString *moved = [path stringByAppendingString: @".moved.txt"];
        NSString *what = [NSString stringWithFormat: @"autosave as, way %d", way];
        printf("step: %s\n", [what UTF8String]);
        SCDocument *document = editedDocument(path);

        expect(save(document, way, moved, NSAutosaveAsOperation), [what stringByAppendingString: @": saved"]);
        expect(![document isDocumentEdited], [what stringByAppendingString: @": no longer edited"]);
        expect([[[document fileURL] path] isEqualToString: moved], [what stringByAppendingString: @": new file URL"]);
        expect([[document fileModificationDate] isEqualToDate: dateOfFile(moved)],
            [what stringByAppendingString: @": date of the new file"]);
    }

#ifndef ON_MACOS
    // A copy written onto the document's own file, also through a linked folder: the new date is recorded, so that it is
    // not taken for another program's later. The edits stay (what macOS does with them is not measured).
    NSString *link = [folder stringByAppendingPathComponent: @"link"];
    expect([[NSFileManager defaultManager] createSymbolicLinkAtPath: link withDestinationPath: folder error: NULL],
        @"link the folder");
    for (int i = 0; i < 2; i++) {
        for (int way = 0; way < Ways; way++) {
            for (int linked = 0; linked < 2; linked++) {
                NSString *name = [NSString stringWithFormat: @"%d.txt", ++number];
                NSString *path = [folder stringByAppendingPathComponent: name];
                NSString *onto = linked ? [link stringByAppendingPathComponent: name] : path;
                NSString *what = [NSString stringWithFormat: @"onto itself, operation %d, way %d, linked %d",
                    (int) copies[i], way, linked];
                printf("step: %s\n", [what UTF8String]);
                SCDocument *document = editedDocument(path);
                NSDate *old = dateOfFile(path);

                expect(save(document, way, onto, copies[i]), [what stringByAppendingString: @": saved"]);
                expect([document isDocumentEdited], [what stringByAppendingString: @": still edited"]);
                expect([[[document fileURL] path] isEqualToString: path],
                    [what stringByAppendingString: @": same file URL"]);
                expect(![dateOfFile(path) isEqualToDate: old], [what stringByAppendingString: @": file written"]);
                expect([[document fileModificationDate] isEqualToDate: dateOfFile(path)],
                    [what stringByAppendingString: @": date recorded"]);
            }
        }
    }
#endif

    [[NSFileManager defaultManager] removeItemAtPath: folder error: NULL];
    printf("%s\n", failures ? "FAILED" : "PASSED");
    [pool drain];
    return failures ? 1 : 0;
}
