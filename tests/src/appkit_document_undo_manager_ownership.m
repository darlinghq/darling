// CFLAGS: -framework Cocoa
// An NSDocument holds one reference to its undo manager: setting the manager it already has keeps it alive, and the
// manager that -undoManager makes goes with the document. An undo action that removes it does not free it at once.
#import <Cocoa/Cocoa.h>
#include <objc/runtime.h>
#include <stdio.h>

static int failures;
static int freed;

static void expect(BOOL ok, NSString *what)
{
    if (!ok) {
        printf("FAIL: %s\n", [what UTF8String]);
        failures++;
    }
}

// Counts when what it is attached to goes.
@interface UMWitness : NSObject
@end

@implementation UMWitness
- (void)dealloc
{
    freed++;
    [super dealloc];
}
@end

static void watch(id object)
{
    static char key;
    UMWitness *witness = [[UMWitness alloc] init];
    objc_setAssociatedObject(object, &key, witness, OBJC_ASSOCIATION_RETAIN);
    [witness release];
}

// A new manager can be held by the run loop until it has turned.
static void spin(void)
{
    NSDate *limit = [NSDate dateWithTimeIntervalSinceNow: 0.2];
    while ([limit timeIntervalSinceNow] > 0) {
        NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
        [NSTimer scheduledTimerWithTimeInterval: 0.01 target: [NSDate class] selector: @selector(date) userInfo: nil
            repeats: NO];
        [[NSRunLoop currentRunLoop] runMode: NSDefaultRunLoopMode beforeDate: limit];
        [pool drain];
    }
}

// An undo action that takes the document's manager away while the manager runs it.
@interface UMDropper : NSObject {
@public
    NSDocument *document;
    BOOL ran;
}
- (void)drop:(id)ignored;
@end

@implementation UMDropper
- (void)drop:(id)ignored
{
    ran = YES;
    [document setHasUndoManager: NO];
    expect(freed == 0, @"removed in its undo: the manager is still there");
}
@end

int main(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    setvbuf(stdout, NULL, _IONBF, 0);

    printf("step: %s\n", "the same manager set again");
    NSAutoreleasePool *inner = [[NSAutoreleasePool alloc] init];
    NSDocument *document = [[NSDocument alloc] init];
    NSUndoManager *own = [[NSUndoManager alloc] init];
    watch(own);
    [document setUndoManager: own];
    [inner drain];
    spin();
    [own release];
    // Only the document holds it now.
    inner = [[NSAutoreleasePool alloc] init];
    [document setUndoManager: [document undoManager]];
    expect(freed == 0, @"set again: the manager is still there");
    if (freed != 0) {
        printf("FAILED\n");
        return 1;
    }
    [[document undoManager] removeAllActions];
    [document release];
    [inner drain];
    spin();
    expect(freed == 1, @"set again: the manager goes with the document");

    printf("step: %s\n", "the manager the document made");
    freed = 0;
    inner = [[NSAutoreleasePool alloc] init];
    document = [[NSDocument alloc] init];
    watch([document undoManager]);
    [inner drain];
    spin();
    expect(freed == 0, @"default manager: there while the document is");
    inner = [[NSAutoreleasePool alloc] init];
    [document release];
    [inner drain];
    spin();
    expect(freed == 1, @"default manager: freed with the document");

    printf("step: %s\n", "removed by an action of its own undo");
    freed = 0;
    inner = [[NSAutoreleasePool alloc] init];
    document = [[NSDocument alloc] init];
    UMDropper *dropper = [[UMDropper alloc] init];
    dropper->document = document;
    NSUndoManager *manager = [document undoManager];
    watch(manager);
    [manager setGroupsByEvent: NO];
    while ([manager groupingLevel] > 0)
        [manager endUndoGrouping];
    [manager removeAllActions];
    [manager beginUndoGrouping];
    [manager registerUndoWithTarget: dropper selector: @selector(drop:) object: nil];
    [manager endUndoGrouping];
    [inner drain];
    spin();
    // Only the document holds it now.
    inner = [[NSAutoreleasePool alloc] init];
    [manager undo];
    expect(dropper->ran, @"removed in its undo: the action ran");
    [inner drain];
    spin();
    expect(freed == 1, @"removed in its undo: the manager goes afterwards");
    [document release];
    [dropper release];

    printf("%s\n", failures ? "FAILED" : "PASSED");
    [pool drain];
    return failures ? 1 : 0;
}
