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

#import "SPRemoteMenu.h"
#include <string.h>

@interface NSMenu (SPRemoteAppKit)
- (NSFont *)_explicitFont;
@end

static void WakeMenu(void)
{
    NSEvent *event = [NSEvent otherEventWithType:NSAppKitDefined location:NSZeroPoint modifierFlags:0
        timestamp:[[NSProcessInfo processInfo] systemUptime] windowNumber:0 context:nil subtype:0 data1:0 data2:0];
    [NSApp postEvent:event atStart:YES];
}

static void Highlight(NSMenuItem *item, NSMenu *menu)
{
    id<NSMenuDelegate> delegate = [menu delegate];
    if ([delegate respondsToSelector:@selector(menu:willHighlightItem:)])
        [delegate menu:menu willHighlightItem:item];
}

typedef struct {
    SPRWriter writer;
    uint8_t *countField;
    uint32_t count, position;
    NSMenuItem *positionedItem;
    NSMutableDictionary *items;
    BOOL withoutImages;
} MenuEncoding;

// A submenu's delegate fills it now: the whole tree is sent at once.
static BOOL EncodeItems(MenuEncoding *encoding, NSMenu *menu, NSArray *parent, BOOL skipFirst)
{
    if ([parent count] >= SPRMaxMenuDepth)
        return NO;
    if ([parent count] != 0)
        [menu _updateWithoutSubmenus];

    NSArray *items = [[menu itemArray] copy];
    uint32_t sibling = 0;
    for (NSMenuItem *item in items) {
        if (skipFirst) {
            skipFirst = NO;
            continue;
        }
        if ([item isHidden])
            continue;
        if (++encoding->count > SPRMaxMenuItems || !encoding->writer.ok) {
            [items release];
            return NO;
        }
        NSArray *path = [parent arrayByAddingObject:[NSNumber numberWithUnsignedInt:sibling++]];
        [encoding->items setObject:item forKey:path];
        if ([parent count] == 0 && encoding->positionedItem == item)
            encoding->position = sibling;
        uint32_t flags = 0;
        if ([item isSeparatorItem])
            flags = SPRMenuSeparator;
        else if ([item view] != nil)
            flags = SPRMenuCustomView;
        else if ([item isEnabled])
            flags = SPRMenuEnabled;

        SPRWriter *w = &encoding->writer;
        SPRWriteWord(w, (uint32_t)[parent count]);
        SPRWriteWord(w, flags);
        SPRWriteWord(w, [item state] == NSMixedState ? 2 : [item state] == NSOnState ? 1 : 0);
        SPRWriteWord(w, (uint32_t)MAX(0, MIN(15, [item indentationLevel])));
        SPRWriteWord(w, [item keyEquivalentModifierMask] & 0x00ff0000);
        NSString *attributed = [[item attributedTitle] string];
        SPRWriteString(w, attributed != nil ? attributed : [item title]);
        SPRWriteString(w, [item keyEquivalent]);
        SPRWriteString(w, [item toolTip]);
        if (flags == SPRMenuCustomView)
            SPRWriteViewImage(w, [item view]);
        else
            SPRWriteImage(w, encoding->withoutImages ? nil : [item image]);
        NSMenu *submenu = [item submenu];
        if (submenu != nil && !(flags & (SPRMenuSeparator | SPRMenuCustomView)) &&
            !EncodeItems(encoding, submenu, path, NO)) {
            [items release];
            return NO;
        }
    }
    [items release];
    return encoding->writer.ok;
}

@implementation SPRemoteMenuPresenter

- (id)initWithConnection:(SPRemoteConnection *)connection surfaces:(SPRemoteSurface **)surfaces
{
    self = [super init];
    if (self != nil) {
        _connection = [connection retain];
        _surfaces = surfaces;
    }
    return self;
}

- (void)dealloc
{
    [_connection release];
    [_items release];
    [_choice release];
    [_highlight release];
    [super dealloc];
}

- (BOOL)isTracking { return _sequence != 0; }

- (void)cancel
{
    if (_sequence != 0 && !_finished && _cancelledSequence != _sequence) {
        _cancelledSequence = _sequence;
        // Let the host's AppKit tracking unwind before another menu can
        // open. MenuChoice acknowledges dismissal and wakes this loop.
        if ([_connection send:SPRCancelMenu words:&_sequence count:1] == 0) {
            _finished = YES;
            WakeMenu();
        }
    }
}

- (NSMenuItem *)trackMenu:(NSMenu *)menu positioningItem:(NSMenuItem *)item
        atScreenPoint:(NSPoint)point cellSize:(NSSize)cellSize inView:(NSView *)view
        event:(NSEvent *)event skipFirstItem:(BOOL)skipFirst trackingSession:(id)session
{
    if (_items != nil)
        return nil;
    NSWindow *window = [view window];
    if (window == nil)
        window = [NSApp keyWindow];
    SPRemoteSurface *surface = nil;
    for (unsigned i = 0; window != nil && i < SPRMaxSurface; ++i)
        if ([_surfaces[i] window] == window)
            surface = _surfaces[i];
    if (surface == nil)
        return nil;

    NSView *content = [window contentView];
    NSRect bounds = [content bounds];
    NSPoint location = [content convertPoint:[window convertScreenToBase:point] fromView:nil];
    NSRect anchor = NSMakeRect(location.x - NSMinX(bounds),
        [content isFlipped] ? NSMaxY(bounds) - location.y : location.y - NSMinY(bounds),
        cellSize.width, cellSize.height);
    _items = [[NSMutableDictionary alloc] init];
    NSMutableData *data = [NSMutableData dataWithLength:SPRMaxPayload];
    void *buffer = [data mutableBytes];
    MenuEncoding encoding;
    memset(&encoding, 0, sizeof(encoding));
    encoding.positionedItem = item;
    encoding.items = _items;
    uint8_t *pos;
    BOOL encoded;
    // A menu whose pictures do not fit into a message is shown without them.
    do {
        encoding.writer = SPRWrite(buffer, SPRMaxPayload);
        encoding.count = encoding.position = 0;
        [_items removeAllObjects];
        SPRWriteWord(&encoding.writer, [surface number]);
        SPRWriteRect(&encoding.writer, anchor);
        pos = encoding.writer.bytes;
        SPRWriteWord(&encoding.writer, 0);
        NSFont *font = [menu _explicitFont]; // 0: as the host likes
        SPRWritePoint(&encoding.writer, font != nil ? MIN(256, [font pointSize]) : 0);
        encoding.countField = encoding.writer.bytes;
        SPRWriteWord(&encoding.writer, 0);
        encoded = EncodeItems(&encoding, menu, [NSArray array], skipFirst);
    } while (!encoded && !encoding.withoutImages && (encoding.withoutImages = YES));

    if (encoded && encoding.count != 0 &&
        !DarlingMenuPresentationCancelled(session)) {
        SPRWriter position = SPRWrite(pos, 4), count = SPRWrite(encoding.countField, 4);
        SPRWriteWord(&position, encoding.position);
        SPRWriteWord(&count, encoding.count);
        _finished = NO;
        _sequence = [_connection send:SPRMenu writer:encoding.writer buffer:buffer];
        while (_sequence != 0 && !_finished) {
            if (DarlingMenuPresentationCancelled(session))
                [self cancel];
            if (_finished)
                break;
            [NSApp nextEventMatchingMask:NSAnyEventMask untilDate:[NSDate distantFuture]
                inMode:NSEventTrackingRunLoopMode dequeue:YES];
        }
    }

    _sequence = 0;
    if (_highlight != nil) {
        Highlight(nil, [_highlight menu]);
        [_highlight release];
        _highlight = nil;
    }
    [_items release];
    _items = nil;
    NSMenuItem *chosen = [_choice autorelease];
    _choice = nil;
    return chosen;
}

- (BOOL)receive:(SPRType)type payload:(SPRReader)r
{
    uint32_t request = SPRReadWord(&r);
    if (request != 0 && request == _cancelledSequence) {
        // A selection can cross a cancellation on the wire.
        if (request == _sequence && type == SPRMenuChoice) {
            _finished = YES;
            WakeMenu();
        }
        return YES;
    }
    if (request == 0 || request != _sequence || _finished)
        return NO;
    uint32_t depth = SPRReadWord(&r);
    NSMutableArray *path = [NSMutableArray arrayWithCapacity:depth];
    for (uint32_t i = 0; i < depth; ++i)
        [path addObject:[NSNumber numberWithUnsignedInt:SPRReadWord(&r)]];
    NSMenuItem *item = [_items objectForKey:path];
    if (depth != 0 && item == nil)
        return NO;
    if (type == SPRMenuChoice) {
        if (item != nil && (![item isEnabled] || [item isSeparatorItem] || [item view] != nil ||
            [item hasSubmenu] || [item menu] == nil))
            return NO;
        _choice = [item retain];
        _finished = YES;
        WakeMenu();
    } else {
        NSMenu *old = [_highlight menu], *menu = [item menu];
        if (old != menu)
            Highlight(nil, old);
        [item retain];
        [_highlight release];
        _highlight = item;
        Highlight(item, menu);
    }
    return YES;
}
@end

static NSArray *ItemPath(NSMenuItem *item)
{
    NSMutableArray *path = [NSMutableArray array];
    while (item != nil && [path count] < SPRMaxMenuDepth) {
        NSMenu *menu = [item menu];
        NSInteger index = [menu indexOfItem:item];
        if (menu == nil || index < 0)
            return nil;
        [path insertObject:[NSNumber numberWithInteger:index] atIndex:0];
        NSMenu *parent = [menu supermenu];
        NSInteger parentIndex = [parent indexOfItemWithSubmenu:menu];
        item = parent != nil && parentIndex >= 0 ? [parent itemAtIndex:parentIndex] : nil;
    }
    return item == nil ? path : nil;
}

@implementation SPRemoteMenuHost

- (id)initWithConnection:(SPRemoteConnection *)connection
{
    self = [super init];
    if (self != nil)
        _connection = [connection retain];
    return self;
}

- (void)dealloc
{
    [_connection release];
    [_menu release];
    [super dealloc];
}

- (void)disconnect
{
    [_menu cancelTracking];
    [_connection release];
    _connection = nil;
}

- (void)send:(SPRType)type request:(uint32_t)sequence item:(NSMenuItem *)item
{
    NSArray *path = ItemPath(item);
    uint32_t words[SPRMaxMenuDepth + 2] = { sequence, (uint32_t)[path count] };
    for (NSUInteger i = 0; i < [path count]; ++i)
        words[i + 2] = [[path objectAtIndex:i] unsignedIntValue];
    [_connection send:type words:words count:[path count] + 2];
}

- (BOOL)cancel:(uint32_t)sequence
{
    if (_sequence != sequence)
        return NO;
    [_menu cancelTracking];
    return YES;
}

- (void)menu:(NSMenu *)menu willHighlightItem:(NSMenuItem *)item
{
    [self send:SPRMenuHighlight request:_sequence item:item];
}

- (BOOL)show:(SPRReader)r inView:(SPRemoteView *)view sequence:(uint32_t)sequence
{
    if (_menu != nil)
        return NO;
    NSRect anchor = SPRReadRect(&r);
    uint32_t position = SPRReadWord(&r);
    CGFloat fontSize = SPRReadPoint(&r);
    uint32_t count = SPRReadWord(&r);
    if ([view window] == nil || count == 0) {
        [self send:SPRMenuChoice request:sequence item:nil];
        return YES;
    }

    _sequence = sequence;
    _menu = [[NSMenu alloc] initWithTitle:@""];
    [_menu setAutoenablesItems:NO];
    [_menu setDelegate:self];
    if (fontSize > 0)
        [_menu setFont:[NSFont menuFontOfSize:fontSize]];
    NSMenu *menus[SPRMaxMenuDepth] = { _menu };
    NSMenuItem *parents[SPRMaxMenuDepth] = { nil };
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t depth = SPRReadWord(&r), flags = SPRReadWord(&r), state = SPRReadWord(&r);
        uint32_t indent = SPRReadWord(&r), modifiers = SPRReadWord(&r);
        NSString *title = SPRReadString(&r), *key = SPRReadString(&r), *tip = SPRReadString(&r);
        NSImage *image = SPRReadImage(&r);
        if (depth != 0 && menus[depth] == nil) {
            NSMenu *submenu = [[NSMenu alloc] initWithTitle:[parents[depth - 1] title]];
            [submenu setAutoenablesItems:NO];
            [submenu setDelegate:self];
            [parents[depth - 1] setSubmenu:submenu];
            menus[depth] = submenu;
            [submenu release];
        }
        NSMenuItem *item = (flags & SPRMenuSeparator) ? [NSMenuItem separatorItem] :
            [[[NSMenuItem alloc] initWithTitle:title action:NULL keyEquivalent:key] autorelease];
        [item setEnabled:(flags & SPRMenuEnabled) != 0];
        [item setState:state == 2 ? NSMixedState : state == 1 ? NSOnState : NSOffState];
        [item setIndentationLevel:indent];
        [item setKeyEquivalentModifierMask:modifiers];
        [item setToolTip:tip];
        [item setImage:image];
        [menus[depth] addItem:item];
        parents[depth] = item;
        if (depth + 1 < SPRMaxMenuDepth)
            menus[depth + 1] = nil;
    }
    NSMenuItem *positioned = position != 0 ? [_menu itemAtIndex:position - 1] : nil;
    [_menu setMinimumWidth:NSWidth(anchor)];
    // The pane can be left while its menu is open.
    [[view retain] autorelease];
    NSPoint point = [[view window] convertBaseToScreen:[view convertPoint:anchor.origin toView:nil]];
    [self retain];
    NSMenuItem *choice = [_menu _trackPositioningItem:positioned atScreenPoint:point cellHeight:NSHeight(anchor) inView:view];
    [self send:SPRMenuChoice request:sequence item:choice];
    [_menu release];
    _menu = nil;
    [self release];
    return YES;
}
@end
