// CFLAGS: -framework AppKit
// Guest test: QUIRK for private -[NSTextStorage _isEditing], observed on macOS 26.1 (tier 2).
// Verifies selector placement and BOOL signature on NSTextStorage (absent on NSObject,
// NSAttributedString, and NSMutableAttributedString), nested beginEditing/endEditing state,
// and YES during NSTextStorageWillProcessEditingNotification and
// NSTextStorageDidProcessEditingNotification on final endEditing.
// Unbatched edits and minimal NSTextStorage subclass inheritance are Darling's choice (unprobed).
//
// Built without ARC (-fno-objc-arc). Prints PASS or FAIL lines, then ALL PASSED or FAILED n.
#import <AppKit/AppKit.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

@interface NSTextStorage (TestPrivateIsEditing)
- (BOOL) _isEditing;
@end

@interface EditingObserver : NSObject {
@public
    int willCount;
    int didCount;
    BOOL willSawEditing;
    BOOL didSawEditing;
}
- (void) reset;
- (void) willProcess: (NSNotification *) note;
- (void) didProcess: (NSNotification *) note;
@end

@implementation EditingObserver

- (void) reset {
    willCount = 0;
    didCount = 0;
    willSawEditing = NO;
    didSawEditing = NO;
}

- (void) willProcess: (NSNotification *) note {
    NSTextStorage *ts = [note object];
    willCount++;
    willSawEditing = [ts _isEditing];
}

- (void) didProcess: (NSNotification *) note {
    NSTextStorage *ts = [note object];
    didCount++;
    didSawEditing = [ts _isEditing];
}

@end

@interface MinimalTextStorage : NSTextStorage {
    NSMutableAttributedString *_backing;
}
@end

@implementation MinimalTextStorage

- (id) init {
    if ((self = [super init]) != nil)
        _backing = [[NSMutableAttributedString alloc] init];
    return self;
}

- (void) dealloc {
    [_backing release];
    [super dealloc];
}

- (NSString *) string {
    return [_backing string];
}

- (NSDictionary *) attributesAtIndex: (NSUInteger) location effectiveRange: (NSRangePointer) range {
    return [_backing attributesAtIndex: location effectiveRange: range];
}

- (void) replaceCharactersInRange: (NSRange) range withString: (NSString *) str {
    NSInteger delta = (NSInteger) [str length] - (NSInteger) range.length;
    [_backing replaceCharactersInRange: range withString: str];
    [self edited: NSTextStorageEditedCharacters range: range changeInLength: delta];
}

- (void) setAttributes: (NSDictionary *) attrs range: (NSRange) range {
    [_backing setAttributes: attrs range: range];
    [self edited: NSTextStorageEditedAttributes range: range changeInLength: 0];
}

@end

static int failures;

static void expect(BOOL ok, const char *name) {
    printf("%s %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok)
        failures++;
}

static void observeStorage(NSNotificationCenter *center, EditingObserver *observer, NSTextStorage *storage) {
    [center addObserver: observer
               selector: @selector(willProcess:)
                   name: NSTextStorageWillProcessEditingNotification
                 object: storage];
    [center addObserver: observer
               selector: @selector(didProcess:)
                   name: NSTextStorageDidProcessEditingNotification
                 object: storage];
}

int main(void) {
    @autoreleasepool {
        SEL sel = @selector(_isEditing);

        // Class placement and return type (probed on macOS 26.1).
        expect(![NSObject instancesRespondToSelector: sel],
               "NSObject does not respond to _isEditing");
        expect(![NSAttributedString instancesRespondToSelector: sel],
               "NSAttributedString does not respond to _isEditing");
        expect(![NSMutableAttributedString instancesRespondToSelector: sel],
               "NSMutableAttributedString does not respond to _isEditing");
        expect([NSTextStorage instancesRespondToSelector: sel],
               "NSTextStorage responds to _isEditing");

        Method m = class_getInstanceMethod([NSTextStorage class], sel);
        char *ret = m ? method_copyReturnType(m) : NULL;
        expect(m != NULL && ret != NULL && strcmp(ret, @encode(BOOL)) == 0
               && method_getNumberOfArguments(m) == 2,
               "-[NSTextStorage _isEditing] returns BOOL with no arguments");
        free(ret);

        NSNotificationCenter *center = [NSNotificationCenter defaultCenter];
        EditingObserver *obs = [[[EditingObserver alloc] init] autorelease];

        // Concrete NSTextStorage: nested beginEditing/endEditing and notifications (probed on macOS 26.1).
        NSTextStorage *storage = [[[NSTextStorage alloc] initWithString: @"hello"] autorelease];
        observeStorage(center, obs, storage);

        expect(![storage _isEditing], "concrete: initial _isEditing is NO");

        [storage beginEditing];
        expect([storage _isEditing], "concrete: _isEditing is YES after 1st beginEditing");

        [storage beginEditing];
        expect([storage _isEditing], "concrete: _isEditing is YES after 2nd beginEditing");

        [storage replaceCharactersInRange: NSMakeRange(0, 5) withString: @"world"];
        expect([storage _isEditing], "concrete: _isEditing remains YES after nested edit");
        expect(obs->willCount == 0 && obs->didCount == 0,
               "concrete: notifications deferred while nested");

        [storage endEditing];
        expect([storage _isEditing], "concrete: _isEditing remains YES after 1st nested endEditing");
        expect(obs->willCount == 0 && obs->didCount == 0,
               "concrete: notifications still deferred after 1st nested endEditing");

        [storage endEditing];
        expect(obs->willCount == 1 && obs->willSawEditing,
               "concrete: WillProcessEditing fired once with _isEditing == YES");
        expect(obs->didCount == 1 && obs->didSawEditing,
               "concrete: DidProcessEditing fired once with _isEditing == YES");
        expect(![storage _isEditing], "concrete: _isEditing is NO after final endEditing");

        // Unbatched edit (Darling's choice, unprobed on macOS).
        [obs reset];
        [storage replaceCharactersInRange: NSMakeRange(0, 5) withString: @"hello!"];
        expect(obs->willCount == 1 && obs->willSawEditing,
               "concrete unbatched (Darling's choice): WillProcessEditing fired once with _isEditing == YES");
        expect(obs->didCount == 1 && obs->didSawEditing,
               "concrete unbatched (Darling's choice): DidProcessEditing fired once with _isEditing == YES");
        expect(![storage _isEditing],
               "concrete unbatched (Darling's choice): _isEditing is NO after edit");

        [center removeObserver: obs];

        // Minimal NSTextStorage subclass inheritance (Darling's choice, unprobed on macOS).
        MinimalTextStorage *sub = [[[MinimalTextStorage alloc] init] autorelease];
        [obs reset];
        observeStorage(center, obs, sub);

        expect([sub respondsToSelector: sel],
               "subclass (Darling's choice): responds to _isEditing");
        expect(![sub _isEditing],
               "subclass (Darling's choice): initial _isEditing is NO");

        [sub beginEditing];
        expect([sub _isEditing],
               "subclass (Darling's choice): _isEditing is YES after 1st beginEditing");
        [sub beginEditing];
        expect([sub _isEditing],
               "subclass (Darling's choice): _isEditing is YES after 2nd beginEditing");
        [sub replaceCharactersInRange: NSMakeRange(0, 0) withString: @"abc"];
        [sub endEditing];
        expect([sub _isEditing] && obs->willCount == 0 && obs->didCount == 0,
               "subclass (Darling's choice): still editing after 1st nested endEditing");
        [sub endEditing];
        expect(obs->willCount == 1 && obs->willSawEditing
               && obs->didCount == 1 && obs->didSawEditing,
               "subclass (Darling's choice): notifications fired once with _isEditing == YES");
        expect(![sub _isEditing],
               "subclass (Darling's choice): _isEditing is NO after final endEditing");

        [obs reset];
        [sub replaceCharactersInRange: NSMakeRange(0, 3) withString: @"xyz"];
        expect(obs->willCount == 1 && obs->willSawEditing
               && obs->didCount == 1 && obs->didSawEditing
               && ![sub _isEditing],
               "subclass unbatched (Darling's choice): notifications saw YES and returned to NO");

        [center removeObserver: obs];
    }
    if (failures)
        printf("FAILED %d\n", failures);
    else
        printf("ALL PASSED\n");
    return failures != 0;
}
