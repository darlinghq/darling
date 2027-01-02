/*
 This file is part of Darling.

 Copyright (C) 2027 Lubos Dolezel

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

#import <AppKit/AppKit.h>
#import <PreferencePanes/PreferencePanes.h>
#import "SPRemoteSurface.h"
#import "SPRemoteView.h"
#import "SPRemoteMenu.h"
#import <AppKit/DarlingWindowPresenter.h>
#include <math.h>
#include <signal.h>
#include <stdlib.h>
#include <unistd.h>

@protocol SPHelperPane <NSObject>
- (void)handleSystemPreferencesAnchor:(NSString *)anchor;
- (void)setSystemPreferencesMaximumViewHeight:(CGFloat)height;
@end

@interface NSWindow (SPRemotePaneHelper)
- (NSView *)_firstKeyViewInReadingOrder;
- (void)_establishFirstResponderOnce;
- (BOOL)platformWindowSetCursorEvent:(id)window;
- (void)platformWindowPointerLeft:(id)window;
- (NSString *)toolTip;
@end

@interface SPPaneHelper : NSObject <SPRemoteConnectionDelegate, DarlingWindowPresenter> {
    SPRemoteConnection *_connection;
    NSPreferencePane *_pane;
    SPRemoteMenuPresenter *_menus;
    uint32_t _deferredLeave;
    SPRemoteSurface *_surfaces[SPRMaxSurface];
    uint32_t _closing[SPRMaxSurface];
    uint32_t _loadSequence, _leaveSequence, _savedAnswer;
    BOOL _selected, _asking, _canLeave;
    SPRemoteSurface *_pointerSurface; // the one the pointer is over, not retained
    NSPoint _pointerLocation;         // on this process' screen
    NSUInteger _pressedButtons;
    NSEventModifierFlags _modifiers;
    NSCursor *_lastCursor;
    uint32_t _lastCursorSurface;
    uint32_t _parents[SPRMaxSurface];
    NSData *_windowState[SPRMaxSurface]; // as last described to the host
    BOOL _applicationActive;
    NSMutableArray *_queuedInput; // Edit and Text payloads, one for each such event in the queue of NSApplication
    uint32_t _editState[SPRMaxSurface];
    NSRange _selectedRange[SPRMaxSurface], _markedRange[SPRMaxSurface];
    NSRect _candidate[SPRMaxSurface];
}
- (id)initWithSocket:(int)socket;
- (BOOL)dispatchPaneEvent:(NSEvent *)event;
- (void)shouldLeave:(uint32_t)sequence;
- (BOOL)isApplicationActive;
- (void)performQueuedInput:(NSEvent *)event;
- (void)describeWindow:(SPRemoteSurface *)surface known:(BOOL)known;
- (void)sendCursor;
- (void)updateInputStateForWindow:(NSWindow *)window;
@end

enum { SPHelperInputEvent = 0x5350 };

@interface SPHelperApplication : NSApplication {
    SPPaneHelper *_helper;
}
- (void)setPaneHelper:(SPPaneHelper *)helper;
@end

@implementation SPHelperApplication
- (void)setPaneHelper:(SPPaneHelper *)helper { _helper = helper; }
- (BOOL)isActive { return [_helper isApplicationActive]; }

- (void)sendEvent:(NSEvent *)event
{
    if ([event type] == NSApplicationDefined && [event subtype] == SPHelperInputEvent) {
        [_helper performQueuedInput:event];
        return;
    }
    if (![_helper dispatchPaneEvent:event])
        [super sendEvent:event];
    [_helper updateInputStateForWindow:[event window]];
}
@end

static NSSize ReadSize(SPRReader *r)
{
    CGFloat width = SPRReadPoint(r), height = SPRReadPoint(r);
    return NSMakeSize(width, height);
}

static id<NSTextInputClient> TextClient(NSWindow *window)
{
    id first = [window firstResponder];
    return [first conformsToProtocol:@protocol(NSTextInputClient)] ? first : nil;
}

@implementation SPPaneHelper

- (id)initWithSocket:(int)socket
{
    self = [super init];
    if (self != nil) {
        _connection = [[SPRemoteConnection alloc] initWithSocket:socket direction:SPRFromHelper delegate:self];
        if (_connection == nil) {
            [self release];
            return nil;
        }
        _queuedInput = [[NSMutableArray alloc] init];
        _menus = [[SPRemoteMenuPresenter alloc] initWithConnection:_connection surfaces:_surfaces];
        DarlingSetMenuPresenter(_menus);
        DarlingSetWindowPresenter(self);
    }
    return self;
}

- (SPRemoteSurface *)surfaceForWindow:(NSWindow *)window
{
    if (window != nil)
        for (unsigned i = 0; i < SPRMaxSurface; ++i)
            if (_closing[i] == 0 && [_surfaces[i] window] == window)
                return _surfaces[i];
    return nil;
}

- (BOOL)presentsWindow:(NSWindow *)window
{
    // AppKit-owned popups which are not listed in -windows have their
    // own presentation paths. All of the pane's ordinary windows use
    // the same presenter, including windows created while loading a nib.
    return [[NSApp windows] indexOfObjectIdenticalTo:window] != NSNotFound ||
        [window isKindOfClass:NSClassFromString(@"NSToolTipWindow")];
}

- (NSPoint)mouseLocation { return _pointerLocation; }
- (NSUInteger)pressedMouseButtons { return _pressedButtons; }
- (NSEventModifierFlags)modifierFlags { return _modifiers; }
- (BOOL)isApplicationActive { return _applicationActive; }

- (void)displayWindowIfNeeded:(NSWindow *)window
{
    SPRemoteSurface *surface = [self surfaceForWindow:window];
    if (surface == nil)
        return;
    [surface displayIfNeeded];
    if (surface == _pointerSurface)
        [self sendCursor];
    [self describeWindow:surface known:NO];
}

- (void)window:(NSWindow *)window wasDrawnInRect:(NSRect)rect
{
    [[self surfaceForWindow:window] addDamage:rect];
}

// Tells the host about a window that is new or has changed since, unless the change came from the host.
- (void)describeWindow:(SPRemoteSurface *)surface known:(BOOL)known
{
    uint32_t number = [surface number];
    if (number == 1)
        return;
    uint32_t parent = _parents[number - 1];
    NSWindow *window = [surface window];
    unsigned kind = parent != 0 ? SPRWindowSheet : [NSApp modalWindow] == window ? SPRWindowModal :
        [window isKindOfClass:[NSPanel class]] ? SPRWindowPanel : SPRWindowOrdinary;
    NSRect content = [window contentRectForFrameRect:[window frame]];
    NSSize size = content.size, minimum = [window contentMinSize], maximum = [window contentMaxSize];
    uint8_t bytes[SPRMaxText + 56];
    SPRWriter w = SPRWrite(bytes, sizeof(bytes));
    SPRWriteWord(&w, number);
    SPRWriteWord(&w, parent);
    SPRWriteWord(&w, kind);
    SPRWriteWord(&w, [window styleMask] & 0x0000f1df);
    SPRWritePoint(&w, MAX(1, MIN(SPRMaxDimension, size.width)));
    SPRWritePoint(&w, MAX(1, MIN(SPRMaxDimension, size.height)));
    SPRWritePoint(&w, MAX(0, MIN(SPRMaxDimension, minimum.width)));
    SPRWritePoint(&w, MAX(0, MIN(SPRMaxDimension, minimum.height)));
    SPRWritePoint(&w, MAX(1, MIN(SPRMaxDimension, maximum.width)));
    SPRWritePoint(&w, MAX(1, MIN(SPRMaxDimension, maximum.height)));
    SPRWritePoint(&w, parent != 0 ? 0 : NSMinX(content));
    SPRWritePoint(&w, parent != 0 ? 0 : NSMinY(content));
    SPRWriteWord(&w, ([window isOpaque] ? SPRWindowOpaque : 0) | ([window canBecomeKeyWindow] ? SPRWindowTakesKeys : 0));
    SPRWriteString(&w, [window title]);
    NSData *state = [NSData dataWithBytes:bytes length:w.bytes - bytes];
    NSData **last = &_windowState[number - 1];
    if ([state isEqualToData:*last])
        return;
    [*last release];
    *last = [state retain];
    if (!known)
        [_connection send:SPRWindow writer:w buffer:bytes];
}

- (void)sendCursor
{
    NSCursor *cursor = [NSCursor currentCursor];
    uint32_t number = [_pointerSurface number];
    if (cursor == nil)
        cursor = [NSCursor arrowCursor];
    if (number == 0 || (cursor == _lastCursor && number == _lastCursorSurface))
        return;
    uint32_t kind = SPRCursorKind(cursor);
    NSMutableData *buffer = [NSMutableData dataWithLength:SPRMaxImageDimension * SPRMaxImageDimension * 4 + 24];
    void *bytes = [buffer mutableBytes];
    SPRWriter w = SPRWrite(bytes, [buffer length]);
    SPRWriteWord(&w, number);
    SPRWriteWord(&w, kind);
    SPRWritePoint(&w, [cursor hotSpot].x);
    SPRWritePoint(&w, [cursor hotSpot].y);
    SPRWriteImage(&w, kind == SPRCursorImage ? [cursor image] : nil);
    [_connection send:SPRCursor writer:w buffer:bytes];
    [cursor retain];
    [_lastCursor release];
    _lastCursor = cursor;
    _lastCursorSurface = number;
}

- (void)sendToolTip:(NSString *)text
{
    uint32_t number = [_pointerSurface number];
    if (number == 0)
        return;
    uint8_t buffer[SPRMaxText + 8];
    SPRWriter w = SPRWrite(buffer, sizeof(buffer));
    SPRWriteWord(&w, number);
    SPRWriteString(&w, text);
    [_connection send:SPRTooltip writer:w buffer:buffer];
}

// Where the pointer is now, for +[NSEvent mouseLocation] and the tracking areas, which also choose the cursor and the
// tool tip. The event itself goes through the queue of NSApplication.
- (void)pointer:(SPRReader)r surface:(SPRemoteSurface *)surface
{
    NSWindow *window = [surface window];
    uint32_t kind = SPRReadWord(&r);
    CGFloat x = SPRReadPoint(&r), y = SPRReadPoint(&r);
    _pointerLocation = [window convertBaseToScreen:SPRWindowPoint(window, NSMakePoint(x, y))];
    _modifiers = SPRReadWord(&r);
    SPRReadWord(&r);
    NSUInteger button = (NSUInteger)1 << SPRReadWord(&r);
    if (kind == SPRMouseDown || kind == SPRRightDown || kind == SPROtherDown)
        _pressedButtons |= button;
    else if (kind == SPRMouseUp || kind == SPRRightUp || kind == SPROtherUp)
        _pressedButtons &= ~button;
    else if (kind == SPRMouseMove || kind == SPRMouseEnter)
        _pressedButtons = 0; // a release that another view of the host got

    if (_pointerSurface != nil && _pointerSurface != surface)
        [[_pointerSurface window] platformWindowPointerLeft:nil];
    _pointerSurface = surface;
    if (kind == SPRMouseExit) {
        [window platformWindowPointerLeft:nil];
        _pointerSurface = nil;
    } else {
        [window platformWindowSetCursorEvent:nil];
        [self sendCursor];
    }
}

- (void)raiseSurface:(SPRemoteSurface *)surface key:(BOOL)key
{
    uint32_t words[] = { [surface number], key != NO };
    if (words[0] > 1)
        [_connection send:SPRRaiseWindow words:words count:2];
}

- (void)makeWindowKey:(NSWindow *)window
{
    if ([window canBecomeKeyWindow] && [window isVisible])
        [self raiseSurface:[self surfaceForWindow:window] key:YES];
}

- (void)orderWindow:(NSWindow *)window mode:(NSWindowOrderingMode)mode sheetParent:(NSWindow *)parent
{
    if (!_selected || window == [_surfaces[0] window])
        return;
    if ([window isKindOfClass:NSClassFromString(@"NSToolTipWindow")]) {
        [self sendToolTip:mode == NSWindowOut ? nil : [window toolTip]];
        return;
    }
    SPRemoteSurface *existing = [self surfaceForWindow:window];
    if (mode == NSWindowOut) {
        uint32_t number = [existing number];
        if (number != 0) {
            NSWindow *sheet = [window attachedSheet];
            if (sheet != nil)
                [NSApp endSheet:sheet];
            SPRSetWindowFocus(window, NO);
            if (_pointerSurface == existing)
                _pointerSurface = nil;
            [_windowState[number - 1] release];
            _windowState[number - 1] = nil;
            _closing[number - 1] = [_connection send:SPRWindowGone words:&number count:1];
        }
        return;
    }

    if (existing != nil) {
        [self describeWindow:existing known:NO];
        if (mode == NSWindowAbove)
            [self raiseSurface:existing key:NO];
        return;
    }
    uint32_t index = 1;
    while (index < SPRMaxSurface && _surfaces[index] != nil)
        ++index;
    uint32_t parentNumber = [[self surfaceForWindow:parent] number];
    if (index >= SPRMaxSurface || (parent != nil && parentNumber == 0)) {
        [_connection invalidate];
        return;
    }
    _surfaces[index] = [[SPRemoteSurface alloc] initWithWindow:window connection:_connection number:index + 1];
    _editState[index] = 0;
    _selectedRange[index] = _markedRange[index] = NSMakeRange(NSNotFound, 0);
    _candidate[index] = NSZeroRect;
    _parents[index] = parentNumber;
    [self describeWindow:_surfaces[index] known:NO];
    [window _establishFirstResponderOnce];
    [_surfaces[index] refresh];
}

- (void)remoteConnectionClosed:(SPRemoteConnection *)connection { _exit(0); }

- (void)sizeWords:(SPRType)type request:(uint32_t)sequence
{
    NSSize size = [[_pane mainView] frame].size;
    uint8_t bytes[12];
    SPRWriter w = SPRWrite(bytes, sizeof(bytes));
    if (sequence != 0)
        SPRWriteWord(&w, sequence);
    SPRWritePoint(&w, size.width);
    SPRWritePoint(&w, size.height);
    [_connection send:type writer:w buffer:bytes];
}

- (void)mainViewChanged:(NSNotification *)note
{
    if (!_selected)
        return;
    NSWindow *window = [_surfaces[0] window];
    NSSize size = [[_pane mainView] frame].size;
    if (!NSEqualSizes(size, [window contentRectForFrameRect:[window frame]].size))
        [window setContentSize:size];
    [self sizeWords:SPRPaneSize request:0];
    [_surfaces[0] refresh];
}

- (void)open:(NSString *)path request:(uint32_t)sequence
{
    NSView *view = nil;
    @try {
        NSBundle *bundle = [NSBundle bundleWithPath:path];
        Class principal = [bundle load] ? [bundle principalClass] : Nil;
        if (principal != Nil && [principal isSubclassOfClass:[NSPreferencePane class]])
            _pane = [[principal alloc] initWithBundle:bundle];
        view = [_pane mainView];
        if (view == nil)
            view = [_pane loadMainView];
    } @catch (NSException *exception) {
        [_connection send:SPRLoadFailed words:&sequence count:1];
        return;
    }
    if (view == nil) {
        [_connection send:SPRLoadFailed words:&sequence count:1];
        return;
    }

    NSNotificationCenter *center = [NSNotificationCenter defaultCenter];
    [center addObserver:self selector:@selector(leaveAnswered:) name:NSPreferencePaneDoUnselectNotification object:_pane];
    [center addObserver:self selector:@selector(leaveAnswered:) name:NSPreferencePaneCancelUnselectNotification object:_pane];
    [center addObserver:self selector:@selector(switchPane:) name:NSPreferencePaneSwitchToPaneNotification object:nil];
    [center addObserver:self selector:@selector(helpChanged:) name:NSPreferencePaneUpdateHelpMenuNotification object:nil];
    [center addObserver:self selector:@selector(mainViewChanged:) name:NSViewFrameDidChangeNotification object:view];
    [view setPostsFrameChangedNotifications:YES];

    NSRect frame = [view frame];
    frame.origin = NSZeroPoint;
    NSWindow *window = [[NSWindow alloc] initWithContentRect:frame
        styleMask:NSBorderlessWindowMask backing:NSBackingStoreBuffered defer:NO];
    [window setReleasedWhenClosed:NO];
    _surfaces[0] = [[SPRemoteSurface alloc] initWithWindow:window connection:_connection number:1];
    [window release];
    [self sizeWords:SPRLoaded request:sequence];
}

- (void)deliverAnchor:(NSString *)anchor
{
    if ([anchor length] != 0 && [_pane respondsToSelector:@selector(handleSystemPreferencesAnchor:)])
        [(id<SPHelperPane>)_pane handleSystemPreferencesAnchor:anchor];
}

- (void)select:(NSString *)anchor
{
    [_pane willSelect];
    NSWindow *window = [_surfaces[0] window];
    [window setContentView:[_pane mainView]];
    [window setIsVisible:YES];
    [window setInitialFirstResponder:[_pane firstKeyView]];
    if ([window initialFirstResponder] == nil)
        [window recalculateKeyViewLoop];
    _selected = YES;
    [_pane didSelect];
    [self deliverAnchor:anchor];
    NSView *initial = [_pane initialKeyView];
    if (initial != nil)
        [window makeFirstResponder:initial];
    [_surfaces[0] refresh];
    // Windows that the pane ordered in while it was loading or being selected.
    for (NSWindow *other in [[[NSApp windows] copy] autorelease])
        if ([other isVisible] && [self surfaceForWindow:other] == nil)
            [self orderWindow:other mode:NSWindowAbove sheetParent:nil];
}

- (void)answerShouldLeave:(BOOL)allow
{
    uint32_t words[] = { _leaveSequence, allow != NO };
    _leaveSequence = 0;
    _canLeave = allow;
    [_connection send:SPRLeaveAnswer words:words count:2];
}

- (void)askDeferredLeave:(id)unused
{
    uint32_t sequence = _deferredLeave;
    _deferredLeave = 0;
    if (sequence != 0)
        [self shouldLeave:sequence];
}

- (void)shouldLeave:(uint32_t)sequence
{
    _leaveSequence = sequence;
    _savedAnswer = 0;
    NSWindow *window = [_surfaces[0] window];
    if ([_pane autoSaveTextFields] && ![window makeFirstResponder:window]) {
        [self answerShouldLeave:NO];
        return;
    }
    _asking = YES;
    NSPreferencePaneUnselectReply reply = [_pane shouldUnselect];
    _asking = NO;
    if (reply != NSUnselectLater)
        [self answerShouldLeave:reply == NSUnselectNow];
    else if (_savedAnswer != 0)
        [self answerShouldLeave:_savedAnswer == 1];
    else {
        const uint32_t words[] = { sequence, 2 };
        [_connection send:SPRLeaveAnswer words:words count:2];
    }
}

- (void)leaveAnswered:(NSNotification *)note
{
    if (![NSThread isMainThread]) {
        [self performSelectorOnMainThread:_cmd withObject:note waitUntilDone:NO];
        return;
    }
    if (_leaveSequence == 0)
        return;
    BOOL allow = [[note name] isEqualToString:NSPreferencePaneDoUnselectNotification];
    if (_asking)
        _savedAnswer = allow ? 1 : 2;
    else
        [self answerShouldLeave:allow];
}

- (void)switchPane:(NSNotification *)note
{
    if (![NSThread isMainThread]) {
        [self performSelectorOnMainThread:_cmd withObject:note waitUntilDone:NO];
        return;
    }
    if (!_selected)
        return;
    uint8_t buffer[SPRMaxText + 4];
    SPRWriter w = SPRWrite(buffer, sizeof(buffer));
    id value = [note object];
    SPRWriteString(&w, [value isKindOfClass:[NSString class]] ? value : nil);
    [_connection send:SPRSwitchPane writer:w buffer:buffer];
}

- (void)helpChanged:(NSNotification *)note
{
    if (![NSThread isMainThread]) {
        [self performSelectorOnMainThread:_cmd withObject:note waitUntilDone:NO];
        return;
    }
    id supplied = [note object];
    if (!_selected || (supplied != nil && ![supplied isKindOfClass:[NSArray class]]))
        return;
    NSMutableArray *items = [NSMutableArray array];
    for (id item in supplied) {
        if ([items count] >= SPRMaxHelpItems)
            break;
        if ([item isKindOfClass:[NSDictionary class]] &&
            [[item objectForKey:NSPrefPaneHelpMenuTitleKey] isKindOfClass:[NSString class]] &&
            [[item objectForKey:NSPrefPaneHelpMenuAnchorKey] isKindOfClass:[NSString class]])
            [items addObject:item];
    }
    NSMutableData *buffer = [NSMutableData dataWithLength:SPRMaxPayload];
    void *bytes = [buffer mutableBytes];
    SPRWriter w = SPRWrite(bytes, SPRMaxPayload);
    SPRWriteWord(&w, (uint32_t)[items count]);
    for (NSDictionary *item in items) {
        SPRWriteString(&w, [item objectForKey:NSPrefPaneHelpMenuTitleKey]);
        SPRWriteString(&w, [item objectForKey:NSPrefPaneHelpMenuAnchorKey]);
    }
    [_connection send:SPRHelpItems writer:w buffer:bytes];
}

// The view at which the Tab key enters or leaves. Some controls only count with full keyboard access.
- (NSView *)edgeKeyViewOfWindow:(NSWindow *)window last:(BOOL)wantsLast
{
    NSView *first = [window initialFirstResponder];
    if (first == nil)
        first = [window _firstKeyViewInReadingOrder];
    if (first != nil && ![first canBecomeKeyView])
        first = [first nextValidKeyView];
    if (!wantsLast)
        return first;
    NSView *last = window == [_surfaces[0] window] ? [_pane lastKeyView] : nil;
    if (last == nil)
        return [first previousValidKeyView] != nil ? [first previousValidKeyView] : first;
    return [last canBecomeKeyView] ? last : [last previousValidKeyView];
}

- (void)focus:(SPRReader)r window:(NSWindow *)window
{
    BOOL focused = SPRReadWord(&r) != 0;
    _applicationActive = SPRReadWord(&r) != 0;
    uint32_t entry = SPRReadWord(&r);
    if (entry != 0) {
        NSView *view = [self edgeKeyViewOfWindow:window last:entry == 2];
        if (view != nil)
            [window makeFirstResponder:view];
    }
    SPRSetWindowFocus(window, focused);
    [self updateInputStateForWindow:window];
}

- (BOOL)dispatchPaneEvent:(NSEvent *)event
{
    NSWindow *window = [event window];
    SPRemoteSurface *surface = [self surfaceForWindow:window];
    if (surface == nil)
        return NO;
    if ([event type] == NSKeyDown) {
        NSString *characters = [event charactersIgnoringModifiers];
        if (([characters isEqualToString:@"\t"] || [characters isEqualToString:@"\x19"]) &&
            !([event modifierFlags] & (NSCommandKeyMask | NSControlKeyMask | NSAlternateKeyMask))) {
            BOOL backwards = ([event modifierFlags] & NSShiftKeyMask) != 0 || [characters isEqualToString:@"\x19"];
            id current = [window firstResponder];
            if ([current isKindOfClass:[NSText class]]) {
                if (![current isFieldEditor])
                    return NO; // the tab is text
                current = [current delegate];
            }
            NSView *edge = [self edgeKeyViewOfWindow:window last:!backwards];
            if (edge == nil || current == edge || current == window) {
                if ([window makeFirstResponder:window]) {
                    uint32_t words[] = { [surface number], backwards != NO };
                    [_connection send:SPRTabOut words:words count:2];
                    return YES;
                }
            }
        }
    }
    return NO;
}

- (void)modifiers:(SPRReader)r
{
    SPRReadWord(&r);
    _modifiers = SPRReadWord(&r);
}

- (void)updateInputStateForWindow:(NSWindow *)window
{
    SPRemoteSurface *surface = [self surfaceForWindow:window];
    if (surface == nil || !_selected)
        return;
    uint32_t number = [surface number], edit = 0;
    for (unsigned i = 0; i < SPREditCount; ++i) {
        SEL action = SPREditSelector(i);
        id target = [NSApp targetForAction:action to:nil from:nil];
        NSMenuItem *item = [[[NSMenuItem alloc] initWithTitle:@"" action:action keyEquivalent:@""] autorelease];
        if (target != nil && (![target respondsToSelector:@selector(validateMenuItem:)] || [target validateMenuItem:item]))
            edit |= 1U << i;
    }
    if (edit != _editState[number - 1]) {
        _editState[number - 1] = edit;
        const uint32_t words[] = { number, edit };
        [_connection send:SPREditState words:words count:2];
    }

    id<NSTextInputClient> client = TextClient(window);
    NSRange selected = NSMakeRange(NSNotFound, 0), marked = selected;
    NSRect candidate = NSZeroRect;
    if (client != nil) {
        selected = [client selectedRange];
        marked = [client markedRange];
        candidate = [[window contentView] convertRect:[window convertRectFromScreen:
            [client firstRectForCharacterRange:selected actualRange:NULL]] fromView:nil];
        NSView *view = [window contentView];
        NSRect bounds = [view bounds];
        candidate.origin.x -= NSMinX(bounds);
        candidate.origin.y = [view isFlipped] ? NSMaxY(bounds) - NSMaxY(candidate) : NSMinY(candidate) - NSMinY(bounds);
    }
    unsigned index = number - 1;
    if (NSEqualRanges(selected, _selectedRange[index]) && NSEqualRanges(marked, _markedRange[index]) &&
        NSEqualRects(candidate, _candidate[index]))
        return;
    _selectedRange[index] = selected;
    _markedRange[index] = marked;
    _candidate[index] = candidate;
    uint8_t buffer[36];
    SPRWriter w = SPRWrite(buffer, sizeof(buffer));
    SPRWriteWord(&w, number);
    SPRWriteRange(&w, selected);
    SPRWriteRange(&w, marked);
    SPRWriteRect(&w, candidate);
    [_connection send:SPRTextState writer:w buffer:buffer];
}

- (void)text:(SPRReader)r window:(NSWindow *)window
{
    id<NSTextInputClient> client = TextClient(window);
    uint32_t operation = SPRReadWord(&r);
    NSRange replacement = SPRReadRange(&r), selection = SPRReadRange(&r);
    NSString *string = SPRReadString(&r);
    if (operation == SPRInsertText)
        [client insertText:string replacementRange:replacement];
    else if (operation == SPRMarkText)
        [client setMarkedText:string selectedRange:selection replacementRange:replacement];
    else
        [client unmarkText];
}

// Inserted text and edit commands wait behind the key and mouse events that the user made before them.
- (void)queueInput:(SPRType)type payload:(SPRReader)r window:(NSWindow *)window
{
    [_queuedInput addObject:[NSData dataWithBytes:r.bytes length:r.left]];
    [NSApp postEvent:[NSEvent otherEventWithType:NSApplicationDefined location:NSZeroPoint modifierFlags:0
        timestamp:[[NSProcessInfo processInfo] systemUptime] windowNumber:[window windowNumber] context:nil
        subtype:SPHelperInputEvent data1:type data2:0] atStart:NO];
}

- (void)performQueuedInput:(NSEvent *)event
{
    if ([_queuedInput count] == 0)
        return;
    NSData *payload = [[[_queuedInput objectAtIndex:0] retain] autorelease];
    [_queuedInput removeObjectAtIndex:0];
    SPRReader r = SPRRead([payload bytes], [payload length]);
    NSWindow *window = [event window];
    if ([event data1] == SPRText)
        [self text:r window:window];
    else
        [NSApp sendAction:SPREditSelector(SPRReadWord(&r)) to:nil from:nil];
    [self updateInputStateForWindow:window];
}

- (void)remoteConnection:(SPRemoteConnection *)connection received:(SPRHeader)header
                 payload:(SPRReader)r pixels:(const void *)pixels
{
    uint32_t sequence = header.sequence;
    switch (header.type) {
    case SPROpen:
        if (_loadSequence != 0)
            break;
        _loadSequence = sequence;
        [self open:SPRReadString(&r) request:sequence];
        return;
    case SPRSelect:
        if (!_selected && _surfaces[0] != nil) {
            [self select:SPRReadString(&r)];
            return;
        }
        break;
    case SPRAnchor:
        if (_selected) {
            [self deliverAnchor:SPRReadString(&r)];
            return;
        }
        break;
    case SPRFitHeight:
        if ([_pane respondsToSelector:@selector(setSystemPreferencesMaximumViewHeight:)])
            [(id<SPHelperPane>)_pane setSystemPreferencesMaximumViewHeight:SPRReadPoint(&r)];
        return;
    case SPRShouldLeave:
        if (_selected && _leaveSequence == 0 && _deferredLeave == 0 && !_canLeave) {
            if ([_menus isTracking]) {
                _deferredLeave = sequence;
                [_menus cancel];
                [[NSRunLoop mainRunLoop] performSelector:@selector(askDeferredLeave:) target:self
                    argument:nil order:0 modes:[NSArray arrayWithObject:NSDefaultRunLoopMode]];
            } else {
                [self shouldLeave:sequence];
            }
            return;
        }
        break;
    case SPRLeave:
        if (_selected && _canLeave) {
            _selected = NO;
            [_pane willUnselect];
            [[_pane mainView] removeFromSuperview];
            [_pane didUnselect];
            // The host ends this process once it has the answer.
            [[NSUserDefaults standardUserDefaults] synchronize];
            [_connection send:SPRLeft words:&sequence count:1];
            return;
        }
        break;
    case SPRMenuChoice: case SPRMenuHighlight:
        if ([_menus receive:header.type payload:r])
            return;
        break;
    case SPRWindowTaken: {
        uint32_t request = SPRReadWord(&r);
        uint32_t index = SPRReadWord(&r) - 1;
        if (_closing[index] != request)
            break;
        _closing[index] = 0;
        [_surfaces[index] release];
        _surfaces[index] = nil;
        return;
    }
    case SPRCloseWindow: {
        uint32_t index = SPRReadWord(&r) - 1;
        if (_closing[index] == 0 && _surfaces[index] != nil)
            [[_surfaces[index] window] _askToCloseByUser];
        return;
    }
    case SPRFrameTaken: {
        uint32_t frame = SPRReadWord(&r);
        SPRemoteSurface *surface = _surfaces[SPRReadWord(&r) - 1];
        if ([surface frameTaken:frame])
            return;
        break;
    }
    case SPRViewport: case SPRFocus: case SPRPointer: case SPRScroll: case SPRKey: case SPREdit: case SPRText: {
        uint32_t number = SPRReadWord(&r);
        if (_closing[number - 1] != 0)
            return;
        SPRemoteSurface *surface = _surfaces[number - 1];
        NSWindow *window = [surface window];
        if (window == nil)
            break;
        switch (header.type) {
        case SPRViewport: {
            NSRect content;
            content.size = ReadSize(&r);
            [surface setScale:SPRReadPoint(&r)];
            content.origin.x = SPRReadPoint(&r);
            content.origin.y = SPRReadPoint(&r);
            // The size of the pane's view is the pane's choice.
            if (number == 1)
                content.size = [window contentRectForFrameRect:[window frame]].size;
            [window setFrame:[window frameRectForContentRect:content] display:NO];
            [self describeWindow:surface known:YES];
            break;
        }
        case SPRFocus:
            [self focus:r window:window];
            break;
        case SPREdit: case SPRText:
            [self queueInput:header.type payload:r window:window];
            break;
        default: {
            if (header.type == SPRPointer)
                [self pointer:r surface:surface];
            else if (header.type == SPRKey)
                [self modifiers:r];
            if ([_menus isTracking])
                return;
            NSEvent *event = SPREventFromPacket(header.type, r, window);
            if (event != nil)
                [NSApp postEvent:event atStart:NO];
            break;
        }
        }
        return;
    }
    default:
        break;
    }
    [_connection invalidate];
}

@end

int main(int argc, char **argv)
{
    // The host duplicates only the socket to fd 3.
    if (argc != 1)
        return 2;
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    SPPaneHelper *helper = [[SPPaneHelper alloc] initWithSocket:3];
    if (helper != nil) {
        SPHelperApplication *app = (SPHelperApplication *)[SPHelperApplication sharedApplication];
        [app setActivationPolicy:NSApplicationActivationPolicyProhibited];
        [app setPaneHelper:helper];
        // Alerts of the pane carry the icon of the application that shows them.
        NSString *contents = [[[[NSBundle mainBundle] executablePath] stringByDeletingLastPathComponent]
            stringByDeletingLastPathComponent];
        NSImage *icon = [[NSImage alloc] initWithContentsOfFile:
            [contents stringByAppendingPathComponent:@"Resources/PrefApp.icns"]];
        if (icon != nil)
            [app setApplicationIconImage:icon];
        [icon release];
        [app run];
        [app setPaneHelper:nil];
        DarlingSetWindowPresenter(nil);
        DarlingSetMenuPresenter(nil);
        [helper release];
    }
    [pool drain];
    return helper == nil ? 1 : 0;
}
