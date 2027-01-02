// Copyright (C) 2027 Lubos Dolezel

// A replacement in an OSATextStorage can be undone and done again with the undo manager it was given, and the undo manager
// does not keep itself alive through it.
#import <Cocoa/Cocoa.h>
#import <OSAKit/OSAKit.h>
#include <stdio.h>

static BOOL gone;

@interface WatchedUndoManager : NSUndoManager
@end

@implementation WatchedUndoManager
- (void)dealloc
{
    gone = YES;
    [super dealloc];
}
@end

static int failures;

static void expect(OSATextStorage *storage, NSString *text, const char *what)
{
    if (![[storage string] isEqualToString:text]) {
        printf("FAIL: %s: \"%s\" instead of \"%s\"\n", what, [[storage string] UTF8String], [text UTF8String]);
        failures++;
    }
}

int main(void)
{
    NSAutoreleasePool *pool = [NSAutoreleasePool new];
    OSATextStorage *storage = [[OSATextStorage alloc] initWithString:@"tell me"];
    NSUndoManager *undoManager = [WatchedUndoManager new];

    [undoManager setGroupsByEvent:NO];
    [undoManager beginUndoGrouping];
    [storage replaceCharactersInRange:NSMakeRange(5, 2) withString:@"the user" withUndoManager:undoManager];
    [undoManager endUndoGrouping];
    expect(storage, @"tell the user", "replaced");
    [undoManager undo];
    expect(storage, @"tell me", "undone");
    [undoManager redo];
    expect(storage, @"tell the user", "redone");

    [undoManager release];
    [pool drain];
    if (!gone) {
        puts("FAIL: the undo manager is still there");
        failures++;
    }
    if (!failures)
        puts("PASS");
    return failures != 0;
}
