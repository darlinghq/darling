/*
 * This file is part of Darling.
 *
 * Copyright (C) 2027 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

#import "FinderPathBar.h"
#import "FinderContextMenu.h"
#import "FinderDirectory.h"
#import "FinderPathname.h"
#import <math.h>

const CGFloat FinderPathBarHeight = 24;
static const CGFloat FinderPathBarInset = 6;
static const CGFloat FinderPathPartMinimum = 52;
static const CGFloat FinderPathSeparatorWidth = 14; // the arrow, with the same room on both sides
static const CGFloat FinderPathEllipsisWidth = 30;

@interface FinderPathPart : NSView {
    NSURL *_url;
    NSImage *_icon;
    NSAttributedString *_title;
    BOOL _showsSeparator;
    __weak FinderPathBar *_bar;
}

- (instancetype)initWithURL:(NSURL *)url title:(NSString *)title inBar:(FinderPathBar *)bar
             showsSeparator:(BOOL)showsSeparator;
@property (readonly) CGFloat preferredWidth;

@end

@implementation FinderPathPart

- (instancetype)initWithURL:(NSURL *)url title:(NSString *)title inBar:(FinderPathBar *)bar
             showsSeparator:(BOOL)showsSeparator
{
    if ((self = [super initWithFrame:NSZeroRect])) {
        _bar = bar;
        _url = url;
        _showsSeparator = showsSeparator;
        NSString *name = title ?: [FinderDirectory displayNameForURL:url] ?: FinderPathname(url);
        if (url != nil) {
            _icon = [[NSWorkspace sharedWorkspace] iconForFile:FinderPathname(url)];
            name = [[name componentsSeparatedByCharactersInSet:[NSCharacterSet newlineCharacterSet]]
                componentsJoinedByString:@" "];
        }
        NSMutableParagraphStyle *style = [[NSMutableParagraphStyle alloc] init];
        style.lineBreakMode = NSLineBreakByTruncatingMiddle;
        _title = [[NSAttributedString alloc] initWithString:name attributes:@{
            NSFontAttributeName: [NSFont systemFontOfSize:[NSFont smallSystemFontSize]],
            NSForegroundColorAttributeName: [NSColor controlTextColor],
            NSParagraphStyleAttributeName: style,
        }];
    }
    return self;
}

- (CGFloat)preferredWidth
{
    return _url == nil ? FinderPathEllipsisWidth : ceil(_title.size.width) + 24 + (_showsSeparator ? FinderPathSeparatorWidth : 0);
}

- (void)setFrameSize:(NSSize)size
{
    [super setFrameSize:size];
    if (_url != nil)
        self.toolTip = FinderPathname(_url);
    [self setNeedsDisplay:YES];
}

- (void)drawRect:(NSRect)dirtyRect
{
    NSRect bounds = self.bounds;
    CGFloat textHeight = ceil(_title.size.height);
    CGFloat baseline = floor((NSHeight(bounds) - textHeight) / 2);
    CGFloat textStart = 4, textEnd = NSWidth(bounds) - (_showsSeparator ? FinderPathSeparatorWidth : 0);
    if (_url != nil) {
        [_icon drawInRect:NSMakeRect(2, 4, 16, 16) fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1];
        textStart = 21;
        textEnd -= 3;
    }
    if (textEnd > textStart)
        [_title drawInRect:NSMakeRect(textStart, baseline, textEnd - textStart, textHeight)];
    if (_showsSeparator && textEnd > textStart) {
        CGFloat x = NSMaxX(bounds) - 8, y = NSMidY(bounds);
        NSBezierPath *separator = [NSBezierPath bezierPath];
        [separator moveToPoint:NSMakePoint(x - 2, y - 3)];
        [separator lineToPoint:NSMakePoint(x + 1, y)];
        [separator lineToPoint:NSMakePoint(x - 2, y + 3)];
        [[NSColor disabledControlTextColor] setStroke];
        [separator stroke];
    }
}

- (void)mouseDown:(NSEvent *)event
{
    if (event.clickCount == 2 && _url != nil)
        [self open:nil];
}

- (void)open:(id)sender
{
    void (^openItem)(NSURL *) = _bar.openItem;
    if (openItem != nil)
        openItem(_url);
}

- (NSMenu *)menuForEvent:(NSEvent *)event
{
    if (_url == nil)
        return nil;
    NSMenu *menu = [[NSMenu alloc] initWithTitle:@""];
    [menu addItemWithTitle:@"Open" action:@selector(open:) keyEquivalent:@""].target = self;
    [FinderContextMenu addCopyPathnameToMenu:menu forItems:@[ _url ]];
    return menu;
}

@end

@implementation FinderPathBar {
    NSArray<FinderPathPart *> *_parts;
    FinderPathPart *_ellipsis;
    NSArray<NSURL *> *_urls;
}

- (void)showFolder:(NSURL *)folder selectedItem:(NSURL *)item
{
    NSURL *volume = nil;
    [folder getResourceValue:&volume forKey:NSURLVolumeURLKey error:NULL];
    NSString *root = FinderPathname(volume) ?: @"/";
    NSString *path = FinderPathname(folder);
    if (![root isEqual:@"/"] && ![path isEqual:root] && ![path hasPrefix:[root stringByAppendingString:@"/"]])
        root = @"/";

    NSMutableArray<NSURL *> *urls = [NSMutableArray array];
    for (NSURL *part = item ?: folder; part != nil; part = [part URLByDeletingLastPathComponent]) {
        [urls insertObject:part atIndex:0];
        NSString *partPath = FinderPathname(part);
        if ([partPath isEqual:root] || [partPath isEqual:@"/"])
            break;
    }
    if ([_urls isEqualToArray:urls])
        return;
    _urls = [urls copy];

    for (NSView *view in [self.subviews copy])
        [view removeFromSuperview];
    NSString *volumeName = nil;
    if ([FinderPathname(volume) isEqual:root])
        [volume getResourceValue:&volumeName forKey:NSURLVolumeLocalizedNameKey error:NULL];
    NSMutableArray<FinderPathPart *> *parts = [NSMutableArray arrayWithCapacity:urls.count];
    for (NSUInteger i = 0; i < urls.count; ++i) {
        FinderPathPart *part = [[FinderPathPart alloc] initWithURL:urls[i] title:i == 0 ? volumeName : nil inBar:self
                                                  showsSeparator:i + 1 < urls.count];
        [parts addObject:part];
        [self addSubview:part];
    }
    _parts = [parts copy];
    _ellipsis = [[FinderPathPart alloc] initWithURL:nil title:@"…" inBar:self showsSeparator:YES];
    [self addSubview:_ellipsis];
    [self layoutParts];
}

- (void)setFrameSize:(NSSize)size
{
    [super setFrameSize:size];
    [self layoutParts];
}

- (void)layoutParts
{
    NSUInteger count = _parts.count;
    if (count == 0)
        return;

    CGFloat room = MAX(0, NSWidth(self.bounds) - 2 * FinderPathBarInset);
    CGFloat total = 0;
    NSMutableArray<NSNumber *> *widths = [NSMutableArray arrayWithCapacity:count];
    for (FinderPathPart *part in _parts) {
        [widths addObject:@(part.preferredWidth)];
        total += part.preferredWidth;
    }

    // Keep the volume and leaf at their natural widths while middle components can give up space.
    for (NSUInteger i = 1; i + 1 < count && total > room; ++i) {
        CGFloat width = [widths[i] doubleValue];
        CGFloat reduction = MIN(total - room, MAX(0, width - FinderPathPartMinimum));
        widths[i] = @(width - reduction);
        total -= reduction;
    }

    NSUInteger firstHidden = count - 1;
    if (count > 2 && total > room) {
        total += FinderPathEllipsisWidth;
        while (firstHidden > 1 && total > room) {
            --firstHidden;
            total -= [widths[firstHidden] doubleValue];
        }
    }

    if (count > 1 && total > room) {
        CGFloat rootWidth = [widths[0] doubleValue];
        CGFloat reduction = MIN(total - room, MAX(0, rootWidth - FinderPathPartMinimum));
        widths[0] = @(rootWidth - reduction);
        total -= reduction;
    }

    BOOL elided = firstHidden < count - 1;
    _ellipsis.hidden = !elided;
    CGFloat x = FinderPathBarInset;
    for (NSUInteger i = 0; i < count; ++i) {
        if (elided && i == firstHidden) {
            _ellipsis.frame = NSMakeRect(x, 0, MIN(FinderPathEllipsisWidth, room), FinderPathBarHeight);
            x += NSWidth(_ellipsis.frame);
            room -= NSWidth(_ellipsis.frame);
        }
        FinderPathPart *part = _parts[i];
        CGFloat width = MIN(room, [widths[i] doubleValue]);
        part.hidden = width == 0 || (i >= firstHidden && i + 1 < count);
        if (!part.hidden) {
            part.frame = NSMakeRect(x, 0, width, FinderPathBarHeight);
            x += width;
            room -= width;
        }
    }
}

- (void)drawRect:(NSRect)dirtyRect
{
    [[NSColor windowBackgroundColor] setFill];
    NSRectFill(dirtyRect);
    [[NSColor gridColor] setFill];
    NSRectFill(NSMakeRect(0, NSHeight(self.bounds) - 1, NSWidth(self.bounds), 1));
}

@end
