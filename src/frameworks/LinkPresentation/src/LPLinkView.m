/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#import <LinkPresentation/LPLinkView.h>
#include <dispatch/dispatch.h>
#include <stdlib.h>

// The documentation gives no layout, so this is not how macOS draws a link: the
// image (or else the icon) above the title above the host of the URL.

// GUESS: none of these sizes or fonts is documented.
static const CGFloat defaultWidth = 300;
static const CGFloat padding = 12;
static const CGFloat spacing = 4;
static const CGFloat maximumImageHeight = 200;
static const CGFloat titleFontSize = 13;
static const NSInteger maximumTitleLines = 2;

@class LPImageRequest;

struct LPLinkViewContent {
    NSImageView *imageView;
    NSTextField *titleField;
    NSTextField *hostField;
    LPImageRequest *request;
};

@interface LPLinkView ()
- (void)LP_showImage:(NSImage *)image;
@end

// One per metadata. The blocks given to the providers keep this and never a
// view, so no view gets its last release on a provider's thread. view is not
// retained; it is cleared when the answer is no longer wanted. Main thread only.
@interface LPImageRequest : NSObject {
@public
    LPLinkView *view;
}
@end

@implementation LPImageRequest
@end

// The type to load an image from, or nil. Type identifiers are matched exactly,
// so it has to be one that the provider names.
static NSString *imageTypeOfProvider(NSItemProvider *provider)
{
    // not every version of Foundation's NSItemProvider implements these
    if (![provider respondsToSelector: @selector(registeredTypeIdentifiers)]
        || ![provider respondsToSelector: @selector(loadItemForTypeIdentifier:options:completionHandler:)])
        return nil;
    NSArray *registered = provider.registeredTypeIdentifiers;
    if ([registered containsObject: @"public.image"])
        return @"public.image";
    for (NSString *type in registered) {
        if ([[NSImage imageTypes] containsObject: type])
            return type;
    }
    // what a provider made from a file URL may offer
    return [registered containsObject: @"public.file-url"] ? @"public.file-url" : nil;
}

// The image or the image data of an item. Only a local file is read: the view
// does not use the network.
static id imageSourceFromItem(id item)
{
    if ([item isKindOfClass: [NSURL class]])
        return [item isFileURL] ? [NSData dataWithContentsOfURL: item] : nil;
    if ([item isKindOfClass: [NSImage class]] || [item isKindOfClass: [NSData class]])
        return item;
    return nil;
}

// Shows the image of the first provider that has one.
static void loadImage(NSArray *providers, LPImageRequest *request)
{
    if (!request->view || providers.count == 0)
        return;
    NSItemProvider *provider = [providers objectAtIndex: 0];
    NSArray *others = [providers subarrayWithRange: NSMakeRange(1, providers.count - 1)];
    NSString *type = imageTypeOfProvider(provider);

    if (!type) {
        loadImage(others, request);
        return;
    }
    [provider loadItemForTypeIdentifier: type options: nil completionHandler: ^(id<NSSecureCoding> item, NSError *error) {
        // any thread
        id source = imageSourceFromItem(item);
        dispatch_async(dispatch_get_main_queue(), ^{
            NSImage *image = source;
            if ([source isKindOfClass: [NSData class]])
                image = [[[NSImage alloc] initWithData: source] autorelease];
            if (image)
                [request->view LP_showImage: image];
            else
                loadImage(others, request);
        });
    }];
}

static NSTextField *newLabel(NSFont *font, NSLineBreakMode lineBreakMode)
{
    NSTextField *label = [[NSTextField labelWithString: @""] retain];
    label.font = font;
    label.lineBreakMode = lineBreakMode;
    return label;
}

static CGFloat textHeight(NSTextField *field, CGFloat width)
{
    return ceil([field.cell cellSizeForBounds: NSMakeRect(0, 0, width, 10000)].height);
}

@implementation LPLinkView

- (void)LP_setUp
{
    _content = calloc(1, sizeof(*_content));
    _content->titleField = newLabel([NSFont boldSystemFontOfSize: titleFontSize], NSLineBreakByWordWrapping);
    _content->titleField.maximumNumberOfLines = maximumTitleLines;
    [_content->titleField.cell setTruncatesLastVisibleLine: YES];
    _content->hostField = newLabel([NSFont systemFontOfSize: [NSFont smallSystemFontSize]], NSLineBreakByTruncatingMiddle);
    _content->hostField.textColor = [NSColor secondaryLabelColor];
    _content->imageView = [[NSImageView alloc] initWithFrame: NSZeroRect];
    [self addSubview: _content->imageView];
    [self addSubview: _content->titleField];
    [self addSubview: _content->hostField];
    [self LP_update];
}

- (instancetype)initWithFrame:(NSRect)frame
{
    self = [super initWithFrame: frame];
    if (self)
        [self LP_setUp];
    return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    self = [super initWithCoder: coder];
    if (self) {
        // the subviews are made again; the metadata is not archived
        self.subviews = [NSArray array];
        [self LP_setUp];
    }
    return self;
}

- (instancetype)initWithMetadata:(LPLinkMetadata *)metadata
{
    self = [self initWithFrame: NSZeroRect];
    if (self)
        self.metadata = metadata;
    return self;
}

- (instancetype)initWithURL:(NSURL *)URL
{
    // GUESS: the placeholder's metadata is not nil (the property is not
    // nullable) but holds the URL and nothing else.
    LPLinkMetadata *metadata = [[[LPLinkMetadata alloc] init] autorelease];
    metadata.originalURL = URL;
    metadata.URL = URL;
    return [self initWithMetadata: metadata];
}

- (void)dealloc
{
    [_metadata release];
    if (_content) {
        if (_content->request)
            _content->request->view = nil;
        [_content->request release];
        [_content->imageView release];
        [_content->titleField release];
        [_content->hostField release];
        free(_content);
        _content = NULL;
    }
    [super dealloc];
}

- (LPLinkMetadata *)metadata
{
    return _metadata;
}

- (void)setMetadata:(LPLinkMetadata *)metadata
{
    LPLinkMetadata *copy = [metadata copy];
    [_metadata release];
    _metadata = copy;
    [self LP_update];
}

- (void)LP_update
{
    NSString *title = _metadata.title;
    NSURL *URL = _metadata.URL ? _metadata.URL : _metadata.originalURL;
    NSString *host = URL.host.length ? URL.host : URL.absoluteString;

    _content->titleField.stringValue = title ? title : @"";
    _content->titleField.hidden = title.length == 0;
    _content->hostField.stringValue = host ? host : @"";
    _content->hostField.hidden = host.length == 0;

    // a new request, so that a late answer for the old metadata is not shown
    if (_content->request)
        _content->request->view = nil;
    [_content->request release];
    _content->request = [[LPImageRequest alloc] init];
    _content->request->view = self;
    _content->imageView.image = nil;
    [self LP_contentDidChange];

    NSMutableArray *providers = [NSMutableArray array];
    if (_metadata.imageProvider)
        [providers addObject: _metadata.imageProvider];
    if (_metadata.iconProvider)
        [providers addObject: _metadata.iconProvider];
    loadImage(providers, _content->request);
}

// Returns the height the content needs at a width. With apply, places it from
// the top of the bounds, where the image gets only what the text leaves: none
// if it arrives after -sizeToFit, until the view is sized again.
- (CGFloat)LP_layOutForWidth:(CGFloat)width apply:(BOOL)apply
{
    if (!_content)
        return 0;
    CGFloat inner = MAX(width - 2 * padding, 0);
    NSView *views[] = { _content->imageView, _content->titleField, _content->hostField };
    CGFloat heights[] = { 0, 0, 0 };
    CGFloat left = NSHeight(self.bounds) - 2 * padding;

    for (size_t i = 1; i < 3; i++) {
        if (!views[i].hidden)
            heights[i] = textHeight((NSTextField *) views[i], inner);
        if (heights[i] > 0)
            left -= heights[i] + spacing;
    }
    NSSize size = _content->imageView.image.size;
    if (size.width > 0)
        heights[0] = ceil(MIN(size.height * MIN(inner / size.width, 1), maximumImageHeight));
    if (apply)
        heights[0] = MAX(MIN(heights[0], left), 0);

    CGFloat used = padding;
    for (size_t i = 0; i < 3; i++) {
        if (apply)
            views[i].frame = NSMakeRect(padding, NSHeight(self.bounds) - used - heights[i], inner, heights[i]);
        if (heights[i] > 0)
            used += heights[i] + spacing;
    }
    return used + (used > padding ? padding - spacing : padding);
}

- (void)LP_showImage:(NSImage *)image
{
    _content->imageView.image = image;
    [self LP_contentDidChange];
}

- (void)LP_contentDidChange
{
    [self LP_layOutForWidth: NSWidth(self.bounds) apply: YES];
    [self invalidateIntrinsicContentSize];
    self.needsDisplay = YES;
}

- (void)resizeSubviewsWithOldSize:(NSSize)oldSize
{
    [super resizeSubviewsWithOldSize: oldSize];
    if (_content)
        [self LP_layOutForWidth: NSWidth(self.bounds) apply: YES];
}

- (NSSize)intrinsicContentSize
{
    return NSMakeSize(defaultWidth, [self LP_layOutForWidth: defaultWidth apply: NO]);
}

- (void)sizeToFit
{
    CGFloat width = NSWidth(self.frame) > 0 ? NSWidth(self.frame) : defaultWidth;
    [self setFrameSize: NSMakeSize(width, [self LP_layOutForWidth: width apply: NO])];
}

@end
