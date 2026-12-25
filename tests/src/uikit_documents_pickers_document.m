// Copyright (C) 2026 Lubos Dolezel
//
// UIDocument: create, open, change tracking, autosave, revert and close.
#import <UIKit/UIKit.h>
#include <stdio.h>

static int failures;
static void expect(BOOL condition, const char *what)
{
    printf("%s: %s\n", condition ? "PASS" : "FAIL", what);
    if (!condition)
        failures++;
}

@interface TextDocument : UIDocument
@property (nonatomic, copy) NSString *text;
@end

@implementation TextDocument
- (id)contentsForType:(NSString *)typeName error:(NSError **)outError
{
    return [_text ?: @"" dataUsingEncoding:NSUTF8StringEncoding];
}
- (BOOL)loadFromContents:(id)contents ofType:(NSString *)typeName error:(NSError **)outError
{
    _text = [[NSString alloc] initWithData:contents encoding:NSUTF8StringEncoding];
    return YES;
}
@end

/* Runs the run loop until done is set, for up to ten seconds. */
static BOOL wait_for(BOOL *done)
{
    NSDate *limit = [NSDate dateWithTimeIntervalSinceNow:10];
    while (!*done && [limit timeIntervalSinceNow] > 0)
        [[NSRunLoop currentRunLoop] runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.01]];
    BOOL result = *done;
    *done = NO;
    return result;
}

int main(void)
{
    @autoreleasepool {
        NSString *path = [NSTemporaryDirectory() stringByAppendingPathComponent:
            [[[NSUUID UUID] UUIDString] stringByAppendingPathExtension:@"txt"]];
        NSURL *url = [NSURL fileURLWithPath:path];
        TextDocument *document = [[TextDocument alloc] initWithFileURL:url];
        expect([document documentState] == UIDocumentStateClosed, "a new document is closed");
        expect(![document hasUnsavedChanges], "a new document has no unsaved changes");
        expect([[document fileType] isEqualToString:@"public.plain-text"], "the type follows the extension");

        __block BOOL done = NO, result = NO;
        void (^completion)(BOOL) = ^(BOOL success) { result = success; done = YES; };
        [document openWithCompletionHandler:completion];
        expect(wait_for(&done) && !result, "opening a missing file fails");

        document.text = @"first";
        [document saveToURL:url forSaveOperation:UIDocumentSaveForCreating completionHandler:completion];
        expect(wait_for(&done) && result, "saving for creation succeeds");
        expect([[NSString stringWithContentsOfFile:path encoding:NSUTF8StringEncoding error:NULL] isEqualToString:@"first"],
               "the file holds the contents");
        expect([document documentState] == UIDocumentStateNormal, "the created document is open");

        [[document undoManager] registerUndoWithTarget:document selector:@selector(setText:) object:@"first"];
        document.text = @"second";
        [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.1]];
        expect([document hasUnsavedChanges], "an undoable change marks the document changed");
        [document autosaveWithCompletionHandler:completion];
        expect(wait_for(&done) && result && ![document hasUnsavedChanges], "autosave writes the change");
        [document updateChangeCount:UIDocumentChangeDone];
        document.text = @"third";
        [document closeWithCompletionHandler:completion];
        expect(wait_for(&done) && result, "closing succeeds");
        expect(([document documentState] & UIDocumentStateClosed) != 0, "the document is closed");

        TextDocument *again = [[TextDocument alloc] initWithFileURL:url];
        [again openWithCompletionHandler:completion];
        expect(wait_for(&done) && result && [again.text isEqualToString:@"third"], "closing saved the last change");
        [@"outside" writeToFile:path atomically:YES encoding:NSUTF8StringEncoding error:NULL];
        [again revertToContentsOfURL:url completionHandler:completion];
        expect(wait_for(&done) && result && [again.text isEqualToString:@"outside"], "revert reads the file again");
        [again disableEditing];
        expect(([again documentState] & UIDocumentStateEditingDisabled) != 0, "editing can be disabled");
        [again enableEditing];
        [again closeWithCompletionHandler:completion];
        wait_for(&done);
        [[NSFileManager defaultManager] removeItemAtPath:path error:NULL];
    }
    return failures != 0;
}
