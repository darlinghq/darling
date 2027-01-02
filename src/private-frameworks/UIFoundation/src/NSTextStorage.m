/* Copyright (c) 2006-2007 Christopher J. W. Lloyd <cjwl@objc.net>

Permission is hereby granted, free of charge, to any person obtaining a copy of
this software and associated documentation files (the "Software"), to deal in
the Software without restriction, including without limitation the rights to
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of
the Software, and to permit persons to whom the Software is furnished to do so,
subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS
FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER
IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE. */

#import "NSLayoutManager-Private.h"
#import "NSTextStorage_concrete.h"
#import <AppKit/NSAttributedString.h>
#import <AppKit/NSColor.h>
#import <AppKit/NSLayoutManager.h>
#import <AppKit/NSTextStorage.h>
#import <Foundation/NSCharacterSet.h>
#import <Foundation/NSKeyedArchiver.h>
#import <Foundation/NSValue.h>

NSString *const NSTextStorageWillProcessEditingNotification =
        @"NSTextStorageWillProcessEditingNotification";
NSString *const NSTextStorageDidProcessEditingNotification =
        @"NSTextStorageDidProcessEditingNotification";

// One attribute run (or word, paragraph or character) of a text storage: a text storage of its own whose text and attributes are those of a stretch of the
// storage it came from. Reading and editing go through to that storage, so changing the run changes the storage; the run
// follows its own edits (its range grows and shrinks with them). Edits of the storage made by others do not move it.
@interface UIFTextStorageAttributeRun : NSTextStorage {
    NSTextStorage *_parent;
    NSRange _range;
}
- initWithTextStorage: (NSTextStorage *) parent range: (NSRange) range;
@end

@implementation UIFTextStorageAttributeRun

- initWithTextStorage: (NSTextStorage *) parent range: (NSRange) range {
    if ((self = [super init]) != nil) {
        _parent = [parent retain];
        _range = range;
    }
    return self;
}

- (void) dealloc {
    [_parent release];
    [super dealloc];
}

- (NSString *) string {
    NSUInteger parentLength = [_parent length];
    NSRange range = NSIntersectionRange(_range, NSMakeRange(0, parentLength));
    return [[_parent string] substringWithRange: range];
}

- (NSDictionary *) attributesAtIndex: (NSUInteger) index effectiveRange: (NSRangePointer) effectiveRange {
    if (index >= _range.length)
        [NSException raise: NSRangeException format: @"-[%@ attributesAtIndex:effectiveRange:]: index %lu beyond the run of length %lu", [self class], (unsigned long)index, (unsigned long)_range.length];

    NSRange parentRange;
    NSDictionary *attributes = [_parent attributesAtIndex: _range.location + index effectiveRange: &parentRange];
    if (effectiveRange != NULL) {
        NSRange inRun = NSIntersectionRange(parentRange, _range);
        *effectiveRange = NSMakeRange(inRun.location - _range.location, inRun.length);
    }
    return attributes;
}

- (void) replaceCharactersInRange: (NSRange) range withString: (NSString *) string {
    if (NSMaxRange(range) > _range.length)
        [NSException raise: NSRangeException format: @"-[%@ replaceCharactersInRange:withString:]: range {%lu, %lu} beyond the run of length %lu", [self class], (unsigned long)range.location, (unsigned long)range.length, (unsigned long)_range.length];

    [_parent replaceCharactersInRange: NSMakeRange(_range.location + range.location, range.length) withString: string];
    _range.length = _range.length - range.length + [string length];
}

- (void) setAttributes: (NSDictionary *) attributes range: (NSRange) range {
    if (NSMaxRange(range) > _range.length)
        [NSException raise: NSRangeException format: @"-[%@ setAttributes:range:]: range {%lu, %lu} beyond the run of length %lu", [self class], (unsigned long)range.location, (unsigned long)range.length, (unsigned long)_range.length];

    [_parent setAttributes: attributes range: NSMakeRange(_range.location + range.location, range.length)];
}

@end

// UIFoundation's NSLayoutManagerAdditions.m implements these; its header uses Blocks, which the PowerPC slice cannot.
@interface NSObject (NSTextStorageObservingCalls)
- (id) textStorageObserver;
- (void) processEditingForTextStorage: (NSTextStorage *) textStorage edited: (NSTextStorageEditActions) editMask
                                range: (NSRange) newCharRange changeInLength: (NSInteger) delta
                     invalidatedRange: (NSRange) invalidatedCharRange;
@end

@implementation NSTextStorage

+ (BOOL) supportsSecureCoding {
    return YES;
}

+ allocWithZone: (NSZone *) zone {
    if (self == [NSTextStorage class])
        return NSAllocateObject([NSTextStorage_concrete class], 0, NULL);

    return NSAllocateObject(self, 0, zone);
}

- initWithCoder: (NSCoder *) coder {
    _layoutManagers = [NSMutableArray new];
    return self;
}

// NSAttributedString's classForCoder names the immutable class, which would lose that this is a text storage.
- (Class) classForCoder {
    Class class = [self class];
    return class == [NSTextStorage_concrete class] ? [NSTextStorage class] : class;
}

// Foundation writes the string and the attributes, to keyed and to typedstream archives. A keyed one keeps the delegate
// too, when something else archives it.
- (void) encodeWithCoder: (NSCoder *) coder {
    [super encodeWithCoder: coder];
    if ([coder allowsKeyedCoding])
        [coder encodeConditionalObject: _delegate forKey: @"NSDelegate"];
}

// The initializers a subclass reaches through super. The storage is the subclass's own: these only set up what
// NSTextStorage keeps, and the subclass puts the text and attributes it was given into its storage. None of them calls
// another initializer of the receiver, so a subclass that overrides several of them sees exactly the one that was
// called.
- init {
    if ((self = [super init]) != nil)
        _layoutManagers = [NSMutableArray new];
    return self;
}

- initWithString: (NSString *) string {
    _layoutManagers = [NSMutableArray new];
    return self;
}

- initWithString: (NSString *) string attributes: (NSDictionary *) attributes {
    _layoutManagers = [NSMutableArray new];
    return self;
}

- initWithAttributedString: (NSAttributedString *) attributedString {
    _layoutManagers = [NSMutableArray new];
    return self;
}

static void updateDelegateObservation(NSTextStorage *self, id delegate, BOOL add);

- (void) dealloc {
    updateDelegateObservation(self, _delegate, NO);
    // A layout manager can outlive its text.
    for (NSLayoutManager *manager in _layoutManagers)
        [manager _textStorageIsGone: self];
    [_layoutManagers release];
    NS_EXTRA_FREE(NSTextStorage, self);
    [super dealloc];
}

- delegate {
    return _delegate;
}

- (NSArray *) layoutManagers {
    return _layoutManagers;
}

- (NSInteger) changeInLength {
    return _changeInLength;
}

- (NSTextStorageEditActions) editedMask {
    return _editedMask;
}

- (NSRange) editedRange {
    return NS_EXTRA(NSTextStorage, self)->_editedRange;
}

// The delegate observes the two notifications posted by -processEditing, for the methods it implements.
static void updateDelegateObservation(NSTextStorage *self, id delegate, BOOL add) {
    NSNotificationCenter *center = [NSNotificationCenter defaultCenter];

    if (delegate == nil)
        return;
    if (!add) {
        [center removeObserver: delegate name: NSTextStorageWillProcessEditingNotification object: self];
        [center removeObserver: delegate name: NSTextStorageDidProcessEditingNotification object: self];
        return;
    }
    if ([delegate respondsToSelector: @selector(textStorageWillProcessEditing:)])
        [center addObserver: delegate
                   selector: @selector(textStorageWillProcessEditing:)
                       name: NSTextStorageWillProcessEditingNotification
                     object: self];
    if ([delegate respondsToSelector: @selector(textStorageDidProcessEditing:)])
        [center addObserver: delegate
                   selector: @selector(textStorageDidProcessEditing:)
                       name: NSTextStorageDidProcessEditingNotification
                     object: self];
}

- (void) setDelegate: delegate {
    updateDelegateObservation(self, _delegate, NO);
    _delegate = delegate;
    updateDelegateObservation(self, _delegate, YES);
}

- (void) addLayoutManager: (NSLayoutManager *) layoutManager {
    if (layoutManager == nil)
        return;
    // A subclass may have been initialized through -[NSAttributedString init],
    // which does not reach the initializers above.
    if (_layoutManagers == nil)
        _layoutManagers = [NSMutableArray new];
    if ([_layoutManagers indexOfObjectIdenticalTo: layoutManager] != NSNotFound)
        return;
    [_layoutManagers addObject: layoutManager];
    [layoutManager setTextStorage: self];
}

- (void) removeLayoutManager: (NSLayoutManager *) layoutManager {
    [_layoutManagers removeObjectIdenticalTo: layoutManager];
}

- (void) beginEditing {

    if (_beginEditing == 0) {
        _editedMask = 0;
        NS_EXTRA(NSTextStorage, self)->_editedRange = NSMakeRange(-1, -1);
        _changeInLength = 0;
    }

    _beginEditing++;
}

- (void) endEditing {
    _beginEditing--;
    if (_beginEditing == 0 && _editedMask != 0) {
        // Prevent any change to trigger more notification
        _beginEditing++;
        [self processEditing];
        _beginEditing--;
    }
}

// QUIRK: private -_isEditing reports whether an editing session or
// -processEditing is in progress (YES after beginEditing and during
// NSTextStorageWillProcessEditingNotification and
// NSTextStorageDidProcessEditingNotification, NO before beginEditing and
// after the final endEditing). Not documented. Evidence: black-box
// observation on macOS 26.1 (tier 2).
// Test: tests/uifoundation-textstorage-private-is-editing.m
- (BOOL) _isEditing {
    return _beginEditing > 0;
}

- (NSRange) invalidatedRange {
    return NS_EXTRA(NSTextStorage, self)->_editedRange;
}

// Characters may not change after the will phase; when an edit has changed the length since, the range from before is out of date.
static NSRange rangeForLayout(NSTextStorage *self, NSRange edited, NSInteger delta) {
    return [self changeInLength] == delta ? edited : [self editedRange];
}

- (void) processEditing {
    NSUInteger i, count;

    [[NSNotificationCenter defaultCenter]
            postNotificationName: NSTextStorageWillProcessEditingNotification
                          object: self];
    // macOS posts each phase's notification before calling the corresponding delegate method. The delegate is read
    // for each call: one that replaces or removes itself in the will method is not sent the did method.
    if ([_delegate respondsToSelector: @selector(textStorage:willProcessEditing:range:changeInLength:)])
        [_delegate textStorage: self willProcessEditing: [self editedMask] range: [self editedRange]
                changeInLength: [self changeInLength]];

    // The layout managers get the range as it is here. What fixing the attributes and the delegate add to it only counts as
    // invalidated.
    NSRange edited = [self editedRange];
    NSInteger delta = [self changeInLength];

    // Attribute fixing (font substitution, paragraph styles) is implemented
    // by AppKit; without AppKit loaded the attributes are left as they are.
    if ([self respondsToSelector: @selector(fixAttributesInRange:)])
        [self fixAttributesInRange: NS_EXTRA(NSTextStorage, self)->_editedRange];

    [[NSNotificationCenter defaultCenter]
            postNotificationName: NSTextStorageDidProcessEditingNotification
                          object: self];
    if ([_delegate respondsToSelector: @selector(textStorage:didProcessEditing:range:changeInLength:)])
        [_delegate textStorage: self didProcessEditing: [self editedMask] range: [self editedRange]
                changeInLength: [self changeInLength]];

    count = [_layoutManagers count];
    for (i = 0; i < count; i++) {
        NSLayoutManager *layout = [_layoutManagers objectAtIndex: i];

        // The method that applications override (macOS 10.11). The category that holds it may be left out (PowerPC).
        if ([layout respondsToSelector: @selector(processEditingForTextStorage:edited:range:changeInLength:invalidatedRange:)])
            [layout processEditingForTextStorage: self edited: [self editedMask] range: rangeForLayout(self, edited, delta)
                                  changeInLength: [self changeInLength] invalidatedRange: [self invalidatedRange]];
        else
            [layout textStorage: self edited: [self editedMask] range: rangeForLayout(self, edited, delta)
                  changeInLength: [self changeInLength] invalidatedRange: [self invalidatedRange]];
    }

    // The TextKit 2 observer (macOS 12), which the same category may leave out.
    if ([self respondsToSelector: @selector(textStorageObserver)])
        [[self textStorageObserver] processEditingForTextStorage: self
                                                          edited: [self editedMask]
                                                           range: rangeForLayout(self, edited, delta)
                                                  changeInLength: [self changeInLength]
                                                invalidatedRange: [self invalidatedRange]];
}

- (void) edited: (NSTextStorageEditActions) editedMask
                 range: (NSRange) range
        changeInLength: (NSInteger) delta
{

    if (_beginEditing == 0) {
        _editedMask = editedMask;
        _changeInLength = delta;
        range.length += delta;
        NS_EXTRA(NSTextStorage, self)->_editedRange = range;

        // Prevent any change to trigger more notification
        _beginEditing++;
        [self processEditing];
        _beginEditing--;
    } else {
        _editedMask |= editedMask;
        _changeInLength += delta;

        // The edited range so far and the range of this edit are both in the
        // string as it was before this edit. Their union contains every
        // character this edit replaced, so the change in length applies to
        // it as a whole and the result is a range in the edited string.
        NSRange edited = NS_EXTRA(NSTextStorage, self)->_editedRange;
        if (edited.location != -1 || edited.length != -1)
            range = NSUnionRange(edited, range);
        range.length += delta;
        NS_EXTRA(NSTextStorage, self)->_editedRange = range;
    }
}

// QUIRK: reading font or foregroundColor gives the attribute's documented
// default (Helvetica 12, black) when the first character has none, and nil
// only when there are no characters. Not documented. Evidence: black-box
// observation on macOS 26.7.3 (tier 2).
// Test: tests/nstextstorage-font-foreground-color.m
- (id) _firstCharacterAttribute: (NSString *) name default: (id) value {
    if ([self length] == 0)
        return nil;
    id attribute = [self attribute: name atIndex: 0 effectiveRange: NULL];
    return attribute != nil ? attribute : value;
}

// NSFont and NSColor are AppKit's, which sits above UIFoundation, so they are
// looked up by name rather than linked to.
- (NSFont *) font {
    return [self _firstCharacterAttribute: NSFontAttributeName
                                  default: [NSClassFromString(@"NSFont") fontWithName: @"Helvetica" size: 12]];
}

- (void) setFont: (NSFont *) font {
    [self addAttribute: NSFontAttributeName
                 value: font
                 range: NSMakeRange(0, [self length])];
}

- (NSColor *) foregroundColor {
    return [self _firstCharacterAttribute: NSForegroundColorAttributeName
                                  default: [NSClassFromString(@"NSColor") blackColor]];
}

- (void) setForegroundColor: (NSColor *) color {
    [self addAttribute: NSForegroundColorAttributeName
                 value: color
                 range: NSMakeRange(0, [self length])];
}

// The scripting property: the attribute runs, in order, each a text storage that is a window onto its stretch of this
// storage (changing a run changes this storage). A run ends where -attributesAtIndex:effectiveRange: says the attributes
// stop, so a storage that reports its attributes in pieces gives pieces. An empty storage has no runs.
- (NSArray *) attributeRuns {
    NSMutableArray *runs = [NSMutableArray array];
    NSUInteger length = [self length], location = 0;

    while (location < length) {
        NSRange run;
        [self attributesAtIndex: location effectiveRange: &run];
        run = NSIntersectionRange(run, NSMakeRange(location, length - location));
        if (run.length == 0)
            run = NSMakeRange(location, 1);
        UIFTextStorageAttributeRun *piece = [[UIFTextStorageAttributeRun alloc] initWithTextStorage: self range: run];
        [runs addObject: piece];
        [piece release];
        location = NSMaxRange(run);
    }
    return runs;
}

// QUIRK: setting the attribute runs has no effect. Not documented. Evidence (tier 2): black-box observation on macOS 26.7.3
// and Mac OS X 10.14.4 (x86_64): after -setAttributeRuns: (and after setValue:forKey: with the key attributeRuns) with the
// runs of another storage, an attributed string, a plain string or an empty array, the storage kept its text and attributes
// and nothing was raised.
// Test: tests/src/uifoundation_text_storage_attribute_runs.m
- (void) setAttributeRuns: (NSArray *) runs {
}

// The scripting properties characters, words and paragraphs, each a list of text storages that are windows onto their
// stretches of this storage, as attributeRuns gives them.
- (NSArray *) _piecesOfRanges: (NSArray *) ranges {
    NSMutableArray *pieces = [NSMutableArray arrayWithCapacity: [ranges count]];

    for (NSValue *range in ranges) {
        UIFTextStorageAttributeRun *piece = [[UIFTextStorageAttributeRun alloc] initWithTextStorage: self
                                                                                              range: [range rangeValue]];
        [pieces addObject: piece];
        [piece release];
    }
    return pieces;
}

// QUIRK: one piece for each UTF-16 unit, so the halves of a surrogate pair and a combining mark are pieces of their own.
// Not documented. Evidence (tier 2): black-box observation on macOS 26.7.3.
// Test: tests/src/uifoundation_text_storage_scripting.m
- (NSArray *) characters {
    NSUInteger length = [self length];
    NSMutableArray *ranges = [NSMutableArray arrayWithCapacity: length];

    for (NSUInteger i = 0; i < length; i++)
        [ranges addObject: [NSValue valueWithRange: NSMakeRange(i, 1)]];
    return [self _piecesOfRanges: ranges];
}

// Paragraphs end after \n, \r, \r\n or U+2029, which belong to them (observed on macOS 26.7.3).
- (NSArray *) paragraphs {
    NSString *string = [self string];
    NSUInteger length = [string length], start = 0;
    NSMutableArray *ranges = [NSMutableArray array];

    for (NSUInteger i = 0; i < length; i++) {
        unichar c = [string characterAtIndex: i];

        if (c != '\n' && c != '\r' && c != 0x2029)
            continue;
        if (c == '\r' && i + 1 < length && [string characterAtIndex: i + 1] == '\n')
            i++;
        [ranges addObject: [NSValue valueWithRange: NSMakeRange(start, i + 1 - start)]];
        start = i + 1;
    }
    if (start < length)
        [ranges addObject: [NSValue valueWithRange: NSMakeRange(start, length - start)]];
    return [self _piecesOfRanges: ranges];
}

typedef enum {
    UIFWordNone,
    UIFWordLetters, // letters, digits and marks of the scripts not named below
    UIFWordHan,
    UIFWordHiragana,
    UIFWordKatakana,
    UIFWordPictograph,
} UIFWordKind;

static UTF32Char codePointAt(NSString *string, NSUInteger index, NSUInteger *units) {
    unichar high = [string characterAtIndex: index];

    *units = 1;
    if (high >= 0xD800 && high <= 0xDBFF && index + 1 < [string length]) {
        unichar low = [string characterAtIndex: index + 1];

        if (low >= 0xDC00 && low <= 0xDFFF) {
            *units = 2;
            return 0x10000 + ((UTF32Char)(high - 0xD800) << 10) + (low - 0xDC00);
        }
    }
    return high;
}

// GUESS: which symbols count as pictographs: the emoji blocks, the miscellaneous symbols, the trade mark sign and what is
// followed by the emoji variation selector. Observed: each is a word of its own; (c), degree, arrows and check marks are not.
static UIFWordKind wordKind(NSString *string, NSUInteger index, NSUInteger *units) {
    UTF32Char c = codePointAt(string, index, units);

    if ((c >= 0x1F000 && c <= 0x1FAFF) || (c >= 0x2600 && c <= 0x26FF) || c == 0x2122)
        return UIFWordPictograph;
    if (c >= 0x2000 && index + *units < [string length] && [string characterAtIndex: index + *units] == 0xFE0F)
        return UIFWordPictograph;
    if (![[NSCharacterSet alphanumericCharacterSet] longCharacterIsMember: c])
        return UIFWordNone;
    if ((c >= 0x3400 && c <= 0x9FFF) || (c >= 0xF900 && c <= 0xFAFF) || (c >= 0x20000 && c <= 0x3FFFF))
        return UIFWordHan;
    if (c >= 0x3040 && c <= 0x309F)
        return UIFWordHiragana;
    if (c >= 0x30A0 && c <= 0x30FF)
        return UIFWordKatakana;
    return UIFWordLetters;
}

// The end of the pictograph that starts at index, with its variation selector, skin tone, joined pictographs or the
// second letter of a flag.
static NSUInteger pictographEnd(NSString *string, NSUInteger index) {
    NSUInteger length = [string length], units;
    UTF32Char first = codePointAt(string, index, &units);
    NSUInteger end = index + units;
    BOOL flag = first >= 0x1F1E6 && first <= 0x1F1FF;

    while (end < length) {
        UTF32Char c = codePointAt(string, end, &units);

        if (c == 0x200D && end + 1 < length) {
            end++;
            codePointAt(string, end, &units);
        } else if (flag && c >= 0x1F1E6 && c <= 0x1F1FF) {
            flag = NO;
        } else if (c != 0xFE0F && c != 0x20E3 && (c < 0x1F3FB || c > 0x1F3FF)) {
            break;
        }
        end += units;
    }
    return end;
}

// An apostrophe joins letters; a period or a comma joins digits.
static BOOL joinsWord(NSString *string, NSUInteger index) {
    if (index == 0 || index + 1 >= [string length])
        return NO;
    unichar c = [string characterAtIndex: index];
    unichar before = [string characterAtIndex: index - 1], after = [string characterAtIndex: index + 1];
    NSCharacterSet *set;

    if (c == '\'' || c == 0x2019)
        set = [NSCharacterSet letterCharacterSet];
    else if (c == '.' || c == ',')
        set = [NSCharacterSet decimalDigitCharacterSet];
    else
        return NO;
    return [set characterIsMember: before] && [set characterIsMember: after];
}

// QUIRK: words are not those of -enumerateSubstringsInRange:options:NSStringEnumerationByWords: hyphens, underscores and
// periods between letters separate, a run of Han characters is one word, and a pictograph is a word. Not documented.
// Evidence (tier 2): black-box observation on macOS 26.7.3. A comma separates two letters but joins two digits.
// Test: tests/src/uifoundation_text_storage_scripting.m
- (NSArray *) words {
    NSString *string = [self string];
    NSUInteger length = [string length], start = 0, i = 0;
    UIFWordKind current = UIFWordNone;
    NSMutableArray *ranges = [NSMutableArray array];

    while (i < length) {
        NSUInteger units;
        UIFWordKind kind = wordKind(string, i, &units);

        if (current != UIFWordNone && kind == UIFWordNone && joinsWord(string, i)) {
            i += units;
            continue;
        }
        if (current != UIFWordNone && kind != current) {
            [ranges addObject: [NSValue valueWithRange: NSMakeRange(start, i - start)]];
            current = UIFWordNone;
        }
        if (kind == UIFWordPictograph) {
            NSUInteger end = pictographEnd(string, i);

            [ranges addObject: [NSValue valueWithRange: NSMakeRange(i, end - i)]];
            i = end;
            continue;
        }
        if (current == UIFWordNone && kind != UIFWordNone) {
            current = kind;
            start = i;
        }
        i += units;
    }
    if (current != UIFWordNone)
        [ranges addObject: [NSValue valueWithRange: NSMakeRange(start, length - start)]];
    return [self _piecesOfRanges: ranges];
}

// QUIRK: setting characters, words or paragraphs has no effect, as with attributeRuns. Not documented. Evidence (tier 2):
// black-box observation on macOS 26.7.3.
// Test: tests/src/uifoundation_text_storage_scripting.m
- (void) setCharacters: (NSArray *) characters {
}

- (void) setWords: (NSArray *) words {
}

- (void) setParagraphs: (NSArray *) paragraphs {
}

@end
