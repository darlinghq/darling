/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// Minimal TextKit 2 (NSTextRange, NSTextContentManager, NSTextContentStorage,
// NSTextLayoutManager), written from the public AppKit documentation. The
// content lives in an NSTextStorage and layout is done by a TextKit 1
// NSLayoutManager, so apps that create TextKit 2 objects can bind and use the
// basics; there are no text elements, text layout fragments or viewport layout.

#import <AppKit/NSAttributedString.h>
#import <AppKit/NSLayoutManager.h>
#import <AppKit/NSTextContainer.h>
#import <AppKit/NSTextContentManager.h>
#import <AppKit/NSTextLayoutManager.h>
#import <AppKit/NSTextRange.h>
#import <AppKit/NSTextStorage.h>
#import "NSLayoutManager-Private.h"
#import "NSTextKit2-Private.h"
#import <objc/runtime.h>

NSString *const NSTextContentStorageUnsupportedAttributeAddedNotification =
        @"NSTextContentStorageUnsupportedAttributeAddedNotification";
NSAttributedStringDocumentReadingOptionKey const
        NSTextKit1ListMarkerFormatDocumentOption =
                @"NSTextKit1ListMarkerFormatDocumentOption";

#pragma mark - Locations

@implementation _NSTextOffsetLocation

+ (instancetype) locationWithOffset: (NSUInteger) offset {
    _NSTextOffsetLocation *location = [[[self alloc] init] autorelease];
    location->_offset = offset;
    return location;
}

- (NSUInteger) offset {
    return _offset;
}

- (NSComparisonResult) compare: (id<NSTextLocation>) location {
    if (![(id) location isKindOfClass: [_NSTextOffsetLocation class]])
        return (NSComparisonResult) (-[location compare: self]);

    NSUInteger other = ((_NSTextOffsetLocation *) location)->_offset;
    if (_offset < other)
        return NSOrderedAscending;
    if (_offset > other)
        return NSOrderedDescending;
    return NSOrderedSame;
}

- (BOOL) isEqual: (id) object {
    return [object isKindOfClass: [_NSTextOffsetLocation class]] &&
           ((_NSTextOffsetLocation *) object)->_offset == _offset;
}

- (NSUInteger) hash {
    return _offset;
}

- (id) copyWithZone: (NSZone *) zone {
    return [self retain];
}

- (NSString *) description {
    return [NSString stringWithFormat: @"%lu", (unsigned long) _offset];
}

@end

NSTextRange *_NSTextRangeForCharacterRange(NSRange range) {
    return [[[NSTextRange alloc]
            initWithLocation: [_NSTextOffsetLocation locationWithOffset: range.location]
                 endLocation: [_NSTextOffsetLocation locationWithOffset: NSMaxRange(range)]]
            autorelease];
}

NSUInteger _NSTextOffsetOfLocation(id<NSTextLocation> location) {
    return [(id) location isKindOfClass: [_NSTextOffsetLocation class]]
                   ? ((_NSTextOffsetLocation *) location).offset
                   : NSNotFound;
}

@implementation _NSTextLayoutManagerLayout
@end

static const char textLayoutManagerLayoutKey;

_NSTextLayoutManagerLayout *_NSTextLayoutManagerLayoutOf(NSTextLayoutManager *manager) {
    _NSTextLayoutManagerLayout *layout = objc_getAssociatedObject(manager, &textLayoutManagerLayoutKey);
    if (layout == nil) {
        layout = [[_NSTextLayoutManagerLayout alloc] init];
        objc_setAssociatedObject(manager, &textLayoutManagerLayoutKey, layout, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        [layout release];
    }
    return layout;
}

#pragma mark - NSTextRange

@implementation NSTextRange

- (instancetype) initWithLocation: (id<NSTextLocation>) location
                      endLocation: (id<NSTextLocation>) endLocation
{
    self = [super init];
    if (self == nil)
        return nil;

    if (location == nil) {
        [self release];
        return nil;
    }
    if (endLocation == nil)
        endLocation = location;
    if ([location compare: endLocation] == NSOrderedDescending) {
        [self release];
        return nil;
    }

    _location = [(id) location retain];
    _endLocation = [(id) endLocation retain];
    return self;
}

- (instancetype) initWithLocation: (id<NSTextLocation>) location {
    return [self initWithLocation: location endLocation: nil];
}

- (void) dealloc {
    [(id) _location release];
    [(id) _endLocation release];
    [super dealloc];
}

- (id<NSTextLocation>) location {
    return _location;
}

- (id<NSTextLocation>) endLocation {
    return _endLocation;
}

- (BOOL) isEmpty {
    return [_location compare: _endLocation] == NSOrderedSame;
}

- (BOOL) isEqualToTextRange: (NSTextRange *) textRange {
    return textRange != nil &&
           [_location compare: textRange.location] == NSOrderedSame &&
           [_endLocation compare: textRange.endLocation] == NSOrderedSame;
}

- (BOOL) isEqual: (id) object {
    return [object isKindOfClass: [NSTextRange class]] &&
           [self isEqualToTextRange: object];
}

- (NSUInteger) hash {
    return [(id) _location hash] ^ ([(id) _endLocation hash] << 1);
}

- (BOOL) containsLocation: (id<NSTextLocation>) location {
    return [location compare: _location] != NSOrderedAscending &&
           [location compare: _endLocation] == NSOrderedAscending;
}

- (BOOL) containsRange: (NSTextRange *) textRange {
    return [textRange.location compare: _location] != NSOrderedAscending &&
           [textRange.endLocation compare: _endLocation] !=
                   NSOrderedDescending;
}

- (BOOL) intersectsWithTextRange: (NSTextRange *) textRange {
    return [_location compare: textRange.endLocation] == NSOrderedAscending &&
           [textRange.location compare: _endLocation] == NSOrderedAscending;
}

- (NSTextRange *) textRangeByIntersectingWithTextRange:
        (NSTextRange *) textRange
{
    id<NSTextLocation> start =
            [_location compare: textRange.location] == NSOrderedAscending
                    ? textRange.location
                    : _location;
    id<NSTextLocation> end =
            [_endLocation compare: textRange.endLocation] == NSOrderedDescending
                    ? textRange.endLocation
                    : _endLocation;

    if ([start compare: end] == NSOrderedDescending)
        return nil;
    return [[[NSTextRange alloc] initWithLocation: start endLocation: end]
            autorelease];
}

- (NSTextRange *) textRangeByFormingUnionWithTextRange:
        (NSTextRange *) textRange
{
    id<NSTextLocation> start =
            [_location compare: textRange.location] == NSOrderedDescending
                    ? textRange.location
                    : _location;
    id<NSTextLocation> end =
            [_endLocation compare: textRange.endLocation] == NSOrderedAscending
                    ? textRange.endLocation
                    : _endLocation;

    return [[[NSTextRange alloc] initWithLocation: start endLocation: end]
            autorelease];
}

- (id) copyWithZone: (NSZone *) zone {
    return [self retain];
}

- (NSString *) description {
    return [NSString stringWithFormat: @"<%@ %p> %@-%@", [self class], self,
                                       _location, _endLocation];
}

@end

#pragma mark - NSTextLayoutManager (private)

@interface NSTextLayoutManager (NSTextContentManagerPrivate)
- (void) _setTextContentManager: (NSTextContentManager *) manager;
@end

// A factory view's own manager stays on its old storage (see _adoptLayoutManager:), and a manager whose container another
// manager took no longer works for its views.
static void updateClientTextViews(NSTextLayoutManager *manager, NSTextStorage *storage) {
    if (!TLM_LAYOUT(manager)->_adoptedLayoutManager && [[manager textContainer] textLayoutManager] == manager)
        [[manager _textKit1LayoutManager] _updateTextViewsForTextStorage: storage];
}

#pragma mark - NSTextContentManager

@implementation _NSTextContentManagerDelegateBox

- (void) dealloc {
    objc_storeWeak(&_delegate, nil);
    [super dealloc];
}

@end

static const char contentManagerDelegateKey;

@implementation NSTextContentManager

- (id<NSTextContentManagerDelegate>) delegate {
    _NSTextContentManagerDelegateBox *box = objc_getAssociatedObject(self, &contentManagerDelegateKey);
    return box ? objc_loadWeak(&box->_delegate) : nil;
}

- (void) setDelegate: (id<NSTextContentManagerDelegate>) delegate {
    _NSTextContentManagerDelegateBox *box = objc_getAssociatedObject(self, &contentManagerDelegateKey);
    if (box == nil) {
        if (delegate == nil)
            return;
        box = [[_NSTextContentManagerDelegateBox alloc] init];
        objc_setAssociatedObject(self, &contentManagerDelegateKey, box, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        [box release];
    }
    objc_storeWeak(&box->_delegate, delegate);
}

- (instancetype) init {
    self = [super init];
    if (self != nil) {
        _textLayoutManagers = [[NSMutableArray alloc] init];
        _automaticallySynchronizesTextLayoutManagers = YES;
        _automaticallySynchronizesToBackingStore = YES;
    }
    return self;
}

- (void) dealloc {
    for (NSTextLayoutManager *manager in _textLayoutManagers)
        [manager _setTextContentManager: nil];
    [_textLayoutManagers release];
    [super dealloc];
}

- (NSArray *) textLayoutManagers {
    return [[_textLayoutManagers copy] autorelease];
}

- (NSTextLayoutManager *) primaryTextLayoutManager {
    return _primaryTextLayoutManager;
}

- (void) setPrimaryTextLayoutManager: (NSTextLayoutManager *) manager {
    if (manager == nil ||
        [_textLayoutManagers indexOfObjectIdenticalTo: manager] != NSNotFound)
        _primaryTextLayoutManager = manager;
}

- (BOOL) automaticallySynchronizesTextLayoutManagers {
    return _automaticallySynchronizesTextLayoutManagers;
}

- (void) setAutomaticallySynchronizesTextLayoutManagers: (BOOL) value {
    _automaticallySynchronizesTextLayoutManagers = value;
}

- (BOOL) automaticallySynchronizesToBackingStore {
    return _automaticallySynchronizesToBackingStore;
}

- (void) setAutomaticallySynchronizesToBackingStore: (BOOL) value {
    _automaticallySynchronizesToBackingStore = value;
}

- (BOOL) includesTextListMarkers {
    return _includesTextListMarkers;
}

- (void) setIncludesTextListMarkers: (BOOL) value {
    _includesTextListMarkers = value;
}

- (void) addTextLayoutManager: (NSTextLayoutManager *) manager {
    if (manager == nil ||
        [_textLayoutManagers indexOfObjectIdenticalTo: manager] != NSNotFound)
        return;

    // Detachment notifies client text views synchronously, which can re-enter;
    // keep both self and manager alive across it and re-check membership afterwards.
    [self retain];
    [manager retain];
    for (int attempts = 0; attempts < 8 && manager.textContentManager != nil && manager.textContentManager != self; attempts++) {
        NSTextContentManager *old = manager.textContentManager;
        [old removeTextLayoutManager: manager];
        if (manager.textContentManager == old)
            break;
    }
    if (manager.textContentManager == nil &&
        [_textLayoutManagers indexOfObjectIdenticalTo: manager] == NSNotFound) {
        [_textLayoutManagers addObject: manager];
        if (_primaryTextLayoutManager == nil)
            _primaryTextLayoutManager = manager;
        [manager _setTextContentManager: self];
        updateClientTextViews(manager, [self isKindOfClass: [NSTextContentStorage class]]
                                               ? [(NSTextContentStorage *) self textStorage]
                                               : nil);
    }
    [manager release];
    [self release];
}

- (void) removeTextLayoutManager: (NSTextLayoutManager *) manager {
    NSUInteger index = [_textLayoutManagers indexOfObjectIdenticalTo: manager];
    if (index == NSNotFound)
        return;

    [manager retain];
    [_textLayoutManagers removeObjectAtIndex: index];
    if (_primaryTextLayoutManager == manager)
        _primaryTextLayoutManager = [_textLayoutManagers firstObject];
    [manager _setTextContentManager: nil];
    updateClientTextViews(manager, nil);
    [manager release];
}

- (NSTextRange *) documentRange {
    return [[[NSTextRange alloc]
            initWithLocation: [_NSTextOffsetLocation locationWithOffset: 0]]
            autorelease];
}

- (id<NSTextLocation>) locationFromLocation: (id<NSTextLocation>) location
                                 withOffset: (NSInteger) offset
{
    return nil;
}

- (NSInteger) offsetFromLocation: (id<NSTextLocation>) from
                      toLocation: (id<NSTextLocation>) to
{
    return NSNotFound;
}

- (BOOL) hasEditingTransaction {
    return _editingTransactionDepth > 0;
}

- (void) performEditingTransactionUsingBlock: (void (^)(void)) transaction {
    _editingTransactionDepth++;
    @try {
        if (transaction)
            transaction();
    } @finally {
        _editingTransactionDepth--;
    }
}

@end

#pragma mark - NSTextContentStorage

@implementation NSTextContentStorage

- (instancetype) init {
    self = [super init];
    if (self != nil)
        _textStorage = [[NSTextStorage alloc] init];
    return self;
}

- (void) dealloc {
    // Detach layout managers while the text storage is still alive.
    for (NSTextLayoutManager *manager in [self textLayoutManagers])
        [self removeTextLayoutManager: manager];
    [_textStorage release];
    [super dealloc];
}

- (NSTextStorage *) textStorage {
    return _textStorage;
}

- (void) setTextStorage: (NSTextStorage *) textStorage {
    if (textStorage == _textStorage)
        return;

    [textStorage retain];
    // Move each layout manager's TextKit 1 layout manager to the new storage.
    for (NSTextLayoutManager *manager in _textLayoutManagers)
        [manager _setTextContentManager: nil];
    [_textStorage release];
    _textStorage = textStorage;
    for (NSTextLayoutManager *manager in _textLayoutManagers)
        [manager _setTextContentManager: self];
    for (NSTextLayoutManager *manager in [self textLayoutManagers])
        updateClientTextViews(manager, _textStorage);
}

- (NSAttributedString *) attributedString {
    return _textStorage;
}

- (void) setAttributedString: (NSAttributedString *) attributedString {
    if (_textStorage == nil)
        [self setTextStorage: [[[NSTextStorage alloc] init] autorelease]];

    NSAttributedString *value = attributedString
                                        ?: [[[NSAttributedString alloc]
                                                   initWithString: @""]
                                                   autorelease];
    [_textStorage beginEditing];
    @try {
        [_textStorage
                replaceCharactersInRange: NSMakeRange(0, [_textStorage length])
                    withAttributedString: value];
    } @finally {
        [_textStorage endEditing];
    }
}

- (NSTextRange *) documentRange {
    return [[[NSTextRange alloc]
            initWithLocation: [_NSTextOffsetLocation locationWithOffset: 0]
                 endLocation: [_NSTextOffsetLocation
                                      locationWithOffset: [_textStorage
                                                                  length]]]
            autorelease];
}

- (id<NSTextLocation>) locationFromLocation: (id<NSTextLocation>) location
                                 withOffset: (NSInteger) offset
{
    if (location == nil ||
        ![(id) location isKindOfClass: [_NSTextOffsetLocation class]])
        [NSException raise: NSInvalidArgumentException
                    format: @"-[%@ %@]: invalid location %@",
                            [self class], NSStringFromSelector(_cmd),
                            location];

    NSUInteger base = ((_NSTextOffsetLocation *) location).offset;
    NSUInteger length = [_textStorage length];
    NSUInteger target;

    if (offset < 0) {
        NSUInteger back = (NSUInteger) 0 - (NSUInteger) offset;
        if (back > base)
            return nil;
        target = base - back;
        if (target > length)
            return nil;
    } else {
        NSUInteger delta = (NSUInteger) offset;
        if (base > length || delta > length - base)
            return nil;
        target = base + delta;
    }
    return [_NSTextOffsetLocation locationWithOffset: target];
}

- (NSInteger) offsetFromLocation: (id<NSTextLocation>) from
                      toLocation: (id<NSTextLocation>) to
{
    if (from == nil || to == nil ||
        ![(id) from isKindOfClass: [_NSTextOffsetLocation class]] ||
        ![(id) to isKindOfClass: [_NSTextOffsetLocation class]])
        [NSException raise: NSInvalidArgumentException
                    format: @"-[%@ %@]: invalid location (%@, %@)",
                            [self class], NSStringFromSelector(_cmd),
                            from, to];

    NSUInteger fromOffset = ((_NSTextOffsetLocation *) from).offset;
    NSUInteger toOffset = ((_NSTextOffsetLocation *) to).offset;
    if (toOffset >= fromOffset) {
        NSUInteger diff = toOffset - fromOffset;
        if (diff > (NSUInteger) NSIntegerMax)
            [NSException raise: NSRangeException
                        format: @"-[%@ %@]: offset overflow",
                                [self class], NSStringFromSelector(_cmd)];
        return (NSInteger) diff;
    }
    NSUInteger diff = fromOffset - toOffset;
    if (diff > (NSUInteger) NSIntegerMax + 1)
        [NSException raise: NSRangeException
                    format: @"-[%@ %@]: offset overflow",
                            [self class], NSStringFromSelector(_cmd)];
    if (diff == (NSUInteger) NSIntegerMax + 1)
        return NSIntegerMin;
    return -(NSInteger) diff;
}

@end

#pragma mark - NSTextLayoutManager

@implementation NSTextLayoutManager

- (instancetype) init {
    self = [super init];
    if (self != nil)
        _layoutManager = [[NSLayoutManager alloc] init];
    return self;
}

- (void) dealloc {
    [[NSNotificationCenter defaultCenter] removeObserver: self];
    // Fragments the clients keep must not point at this manager any more.
    [self _invalidateFragmentsFromOffset: 0];
    [TLM_LAYOUT(self)->_laidOutFragments release];
    [TLM_LAYOUT(self)->_extraLineFragment release];
    [TLM_LAYOUT(self)->_renderingAttributes release];
    [TLM_LAYOUT(self)->_renderingAttributesValidator release];
    [TLM_LAYOUT(self)->_viewportLayoutController release];
    [TLM_LAYOUT(self)->_cachedAttachments release];
    [TLM_LAYOUT(self)->_cachedAttachmentProviders release];
    objc_storeWeak(&TLM_LAYOUT(self)->_delegate, nil);
    [_textContentManager removeTextLayoutManager: self];
    if (!TLM_LAYOUT(self)->_adoptedLayoutManager)
        [[_layoutManager textStorage] removeLayoutManager: _layoutManager];
    [_textContainer _darlingDetachFromTextLayoutManager: self];
    [_textContainer release];
    [_templateTextContainer release];
    [_layoutManager release];
    [super dealloc];
}

- (NSTextContentManager *) textContentManager {
    return _textContentManager;
}

// Called by NSTextContentManager when this layout manager is added or removed.
- (void) _setTextContentManager: (NSTextContentManager *) manager {
    NSTextStorage *oldStorage = [_layoutManager textStorage];
    NSTextStorage *newStorage = nil;

    if ([manager isKindOfClass: [NSTextContentStorage class]])
        newStorage = ((NSTextContentStorage *) manager).textStorage;

    // The fragments laid out so far belong to the old content, and so do the rendering attributes.
    [self _invalidateFragmentsFromOffset: 0];
    [TLM_LAYOUT(self)->_renderingAttributes release];
    TLM_LAYOUT(self)->_renderingAttributes = nil;
    [TLM_LAYOUT(self)->_cachedAttachments release];
    TLM_LAYOUT(self)->_cachedAttachments = nil;
    [TLM_LAYOUT(self)->_cachedAttachmentProviders release];
    TLM_LAYOUT(self)->_cachedAttachmentProviders = nil;
    [[NSNotificationCenter defaultCenter] removeObserver: self];
    TLM_LAYOUT(self)->_observedStorage = nil;
    if (newStorage != nil) {
        TLM_LAYOUT(self)->_observedStorage = newStorage;
        [[NSNotificationCenter defaultCenter] addObserver: self
                                                 selector: @selector(_textStorageDidProcessEditing:)
                                                     name: NSTextStorageDidProcessEditingNotification
                                                   object: newStorage];
    }
    if (oldStorage != newStorage && !TLM_LAYOUT(self)->_adoptedLayoutManager) {
        [_layoutManager retain];
        [oldStorage removeLayoutManager: _layoutManager];
        // Removal from a text storage leaves the layout manager's unretained
        // storage pointer behind, which would dangle once the storage is gone.
        if (newStorage == nil)
            [_layoutManager setTextStorage: nil];
        [newStorage addLayoutManager: _layoutManager];
        [_layoutManager release];
    }
    _textContentManager = manager;
}

// An edit of the characters or of their attributes (fonts) leaves the fragments before the edited paragraph as they were.
- (void) _textStorageDidProcessEditing: (NSNotification *) notification {
    NSTextStorage *storage = [notification object];
    if (TLM_LAYOUT(self)->_renderingAdjustedForEdit)
        TLM_LAYOUT(self)->_renderingAdjustedForEdit = NO;
    // A store made by an observer that ran before this one is already as long as the edited text: it has the edit.
    else if (([storage editedMask] & NSTextStorageEditedCharacters) &&
             !([storage changeInLength] != 0 && [TLM_LAYOUT(self)->_renderingAttributes length] == [storage length]))
        [self _adjustRenderingAttributesForEditedRange: [storage editedRange] changeInLength: [storage changeInLength]];
    [self _shiftWalksForEditAt: [storage editedRange].location editedLength: [storage editedRange].length changeInLength: [storage changeInLength]];
    if ([TLM_LAYOUT(self)->_cachedAttachments count] > 0)
        [self _pruneCachedAttachmentProvidersInStorage: storage];
    [self _invalidateFragmentsFromOffset: [storage editedRange].location];
}

- (void) replaceTextContentManager: (NSTextContentManager *) manager {
    NSTextContentManager *old = _textContentManager;
    NSArray *managers = old ? [old textLayoutManagers] : @[ self ];

    for (NSTextLayoutManager *layoutManager in managers) {
        [old removeTextLayoutManager: layoutManager];
        [manager addTextLayoutManager: layoutManager];
    }
}

- (NSTextContainer *) textContainer {
    return _textContainer;
}

- (id<NSTextLayoutManagerDelegate>) delegate {
    return objc_loadWeak(&TLM_LAYOUT(self)->_delegate);
}

- (void) setDelegate: (id<NSTextLayoutManagerDelegate>) delegate {
    objc_storeWeak(&TLM_LAYOUT(self)->_delegate, delegate);
}

- (NSLayoutManager *) _textKit1LayoutManager {
    return _layoutManager;
}

// For a text view that has TextKit 2 objects: this layout manager works for the view's own layout manager and container,
// which stay attached to the view's text storage; none of them is changed or detached by this object.
- (void) _adoptLayoutManager: (NSLayoutManager *) layoutManager textContainer: (NSTextContainer *) container {
    [layoutManager retain];
    [_layoutManager release];
    _layoutManager = layoutManager;
    TLM_LAYOUT(self)->_adoptedLayoutManager = YES;
    [self setTextContainer: container];
}

- (NSArray *) textContainers {
    return _textContainer ? [NSArray arrayWithObject: _textContainer]
                          : [NSArray array];
}

- (void) setTextContainer: (NSTextContainer *) container {
    if (container == _textContainer)
        return;
    [self _invalidateFragmentsFromOffset: 0];
    [TLM_LAYOUT(self)->_cachedAttachments release];
    TLM_LAYOUT(self)->_cachedAttachments = nil;
    [TLM_LAYOUT(self)->_cachedAttachmentProviders release];
    TLM_LAYOUT(self)->_cachedAttachmentProviders = nil;

    [container retain];
    // An adopted layout manager is the text view's own; its containers are not ours to move.
    if (TLM_LAYOUT(self)->_adoptedLayoutManager) {
        [_textContainer release];
        _textContainer = container;
        return;
    }
    if (_textContainer != nil &&
        [_layoutManager respondsToSelector: @selector
                        (removeTextContainerAtIndex:)]) {
        NSUInteger index = [[_layoutManager textContainers]
                indexOfObjectIdenticalTo: _textContainer];
        if (index != NSNotFound)
            [_layoutManager removeTextContainerAtIndex: index];
    }
    [_textContainer _darlingDetachFromTextLayoutManager: self];
    [_textContainer release];
    _textContainer = container;
    if (container != nil) {
        [_layoutManager addTextContainer: container];
        [container _darlingSetTextLayoutManager: self];
    }
}

// The text laid out so far, without laying out more: the union of the layout fragments' lines.
- (NSRect) usageBoundsForTextContainer {
    return [self _usageBoundsOfLaidOutFragments];
}

- (NSTextRange *) documentRange {
    return [_textContentManager documentRange];
}

// Lays the layout fragments out through the end of the range (the whole text for a nil range).
- (void) ensureLayoutForRange: (NSTextRange *) range {
    [self _ensureFragmentsForRange: range];
}

- (NSTextContainer *) templateTextContainer {
    return _templateTextContainer;
}

- (void) setTemplateTextContainer: (NSTextContainer *) container {
    [container retain];
    [_templateTextContainer release];
    _templateTextContainer = container;
}

- (BOOL) usesDefaultHyphenation {
    return _usesDefaultHyphenation;
}

- (void) setUsesDefaultHyphenation: (BOOL) flag {
    _usesDefaultHyphenation = flag;
}

// The one container holds the whole text: its layout does not stop at the container's height.
- (NSTextRange *) rangeForTextContainerAtIndex: (NSUInteger) index {
    return index == 0 && _textContainer != nil ? [self documentRange] : nil;
}

// The layout fragments from the one that holds the start of the range on are made again when they are next asked for.
- (void) invalidateLayoutForRange: (NSTextRange *) range {
    NSUInteger offset = _NSTextOffsetOfLocation([range location]);
    [self _invalidateFragmentsFromOffset: offset == NSNotFound ? 0 : offset];
}

@end
