// CFLAGS: -framework Cocoa
// File > Revert on an NSDocument that implements only one of the modern reading methods reads the file again, and an
// override of the old revert method still works, also when it calls super. The question is answered by stand-ins for
// the alert panel and NSApp, so no window server is needed.
// https://developer.apple.com/documentation/appkit/nsdocument/reverttosaved(_:)
#import <Cocoa/Cocoa.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static int failures;
static NSInteger answer;

static void expect(BOOL ok, NSString *what)
{
    if (!ok) {
        printf("FAIL: %s\n", [what UTF8String]);
        failures++;
    }
}

@interface RVPanel : NSObject
@end

@implementation RVPanel
- (id)initWithTitle:(NSString *)title message:(NSString *)message defaultButton:(NSString *)defaultButton
    alternateButton:(NSString *)alternateButton otherButton:(NSString *)otherButton sheet:(BOOL)sheet
{
    return self;
}
- (id)mainWindow { return nil; }
- (NSInteger)runModalForWindow:(id)window { return answer; }
@end

static id standInAlloc(id self, SEL _cmd)
{
    return [RVPanel alloc];
}

@interface RVDocument : NSDocument {
@public
    NSString *text;
    BOOL fails;
    int told;
    int oldCalls;
}
@end

@implementation RVDocument
- (NSData *)dataOfType:(NSString *)type error:(NSError **)error
{
    return [text dataUsingEncoding: NSUTF8StringEncoding];
}
- (BOOL)presentError:(NSError *)error
{
    told++;
    return NO;
}
@end

@interface RVDataReader : RVDocument
@end

@implementation RVDataReader
- (BOOL)readFromData:(NSData *)data ofType:(NSString *)type error:(NSError **)error
{
    if (fails)
        return NO;
    text = [[NSString alloc] initWithData: data encoding: NSUTF8StringEncoding];
    return YES;
}
@end

@interface RVURLReader : RVDocument
@end

@implementation RVURLReader
- (BOOL)readFromURL:(NSURL *)url ofType:(NSString *)type error:(NSError **)error
{
    text = [[NSString alloc] initWithContentsOfURL: url encoding: NSUTF8StringEncoding error: error];
    return text != nil;
}
@end

// An override of the old method that goes on to the default one.
@interface RVOldReverter : RVDataReader
@end

@implementation RVOldReverter
- (BOOL)revertToSavedFromFile:(NSString *)path ofType:(NSString *)type
{
    oldCalls++;
    return [super revertToSavedFromFile: path ofType: type];
}
@end

static void revert(RVDocument *document, NSString *name)
{
    @try {
        [document performSelector: @selector(revertDocumentToSaved:) withObject: nil];
    } @catch (NSException *exception) {
        expect(NO, [name stringByAppendingString: @": no exception"]);
    }
}

// A document saved at path, then changed here and on disk.
static RVDocument *changed(Class kind, NSString *path)
{
    RVDocument *document = [[[kind alloc] init] autorelease];
    document->text = @"first";
    expect([document saveToURL: [NSURL fileURLWithPath: path] ofType: @"public.plain-text"
        forSaveOperation: NSSaveOperation error: NULL], @"first save");
    [@"saved" writeToFile: path atomically: NO encoding: NSUTF8StringEncoding error: NULL];
    document->text = @"typed";
    [document updateChangeCount: NSChangeDone];
    return document;
}

int main(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    setvbuf(stdout, NULL, _IONBF, 0);
    Class panel = NSClassFromString(@"NSAlertPanel");
    SEL make = NSSelectorFromString(@"initWithTitle:message:defaultButton:alternateButton:otherButton:sheet:");
    if (![panel instancesRespondToSelector: make]
        || !class_addMethod(object_getClass(panel), @selector(alloc), (IMP) standInAlloc, "@@:")) {
        printf("FAIL: no stand-in for the alert panel\n");
        return 1;
    }
    NSApp = (id) [[RVPanel alloc] init];

    char name[1024];
    // NSTemporaryDirectory() ends in a slash.
    snprintf(name, sizeof(name), "%s",
        [[NSTemporaryDirectory() stringByAppendingPathComponent: @"revert.XXXXXX"] fileSystemRepresentation]);
    if (mkdtemp(name) == NULL) {
        perror("mkdtemp");
        return 1;
    }
    NSString *folder = [NSString stringWithUTF8String: name];
    NSString *path = [folder stringByAppendingPathComponent: @"doc.txt"];

    struct { NSString *name; Class kind; int oldCalls; } cases[] = {
        { @"data reader", [RVDataReader class], 0 }, { @"URL reader", [RVURLReader class], 0 },
        { @"old override", [RVOldReverter class], 1 },
    };
    answer = NSAlertDefaultReturn;
    for (int i = 0; i < 3; i++) {
        printf("step: %s\n", [cases[i].name UTF8String]);
        RVDocument *document = changed(cases[i].kind, path);
        revert(document, cases[i].name);
        expect([document->text isEqualToString: @"saved"] && ![document isDocumentEdited] && document->told == 0,
            [cases[i].name stringByAppendingString: @": reverted"]);
        expect(document->oldCalls == cases[i].oldCalls, [cases[i].name stringByAppendingString: @": the old method"]);
    }

    printf("step: %s\n", "a read that fails");
    RVDocument *document = changed([RVDataReader class], path);
    document->fails = YES;
    revert(document, @"failing read");
    expect(document->told == 1 && [document isDocumentEdited] && [document->text isEqualToString: @"typed"],
        @"failing read: presented, document kept");

    printf("step: %s\n", "Cancel");
    answer = NSAlertAlternateReturn;
    document = changed([RVDataReader class], path);
    revert(document, @"cancel");
    expect(document->told == 0 && [document isDocumentEdited] && [document->text isEqualToString: @"typed"],
        @"cancel: nothing read");

    [[NSFileManager defaultManager] removeItemAtPath: folder error: NULL];
    printf("%s\n", failures ? "FAILED" : "PASSED");
    [pool drain];
    return failures ? 1 : 0;
}
