/*
 This file is part of Darling.

 Copyright (C) 2025 Darling Developers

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

#import <UIFoundation/NSTextAttachmentViewProvider.h>
#import <darling-stub-forwarding.h>
#if __OBJC2__
#import <objc/runtime.h>
#endif

@implementation NSTextAttachmentViewProvider

- (instancetype) initWithTextAttachment: (NSTextAttachment *) textAttachment
                             parentView: (NSView *) parentView
                      textLayoutManager: (NSTextLayoutManager *) textLayoutManager
                               location: (id<NSTextLocation>) location
{
    self = [super init];
    if (self == nil)
        return nil;
    (void) parentView;
#if __OBJC2__
    objc_storeWeak(&_textAttachment, textAttachment);
    objc_storeWeak(&_textLayoutManager, textLayoutManager);
#else
    _textAttachment = textAttachment;
    _textLayoutManager = textLayoutManager;
#endif
    _location = [(id) location retain];
    _tracksTextAttachmentViewBounds = NO;
    _didLoadView = NO;
    return self;
}

- (void) dealloc {
#if __OBJC2__
    objc_storeWeak(&_textAttachment, nil);
    objc_storeWeak(&_textLayoutManager, nil);
#else
    _textAttachment = nil;
    _textLayoutManager = nil;
#endif
    [(id) _location release];
    [(id) _view release];
    [super dealloc];
}

- (NSTextAttachment *) textAttachment {
#if __OBJC2__
    return objc_loadWeak(&_textAttachment);
#else
    return _textAttachment;
#endif
}

- (NSTextLayoutManager *) textLayoutManager {
#if __OBJC2__
    return objc_loadWeak(&_textLayoutManager);
#else
    return _textLayoutManager;
#endif
}

- (id<NSTextLocation>) location {
    return _location;
}

- (void) _setLocation: (id<NSTextLocation>) location {
    if (_location == location)
        return;
    [(id) location retain];
    [(id) _location release];
    _location = location;
}

- (NSView *) view {
    if (_view == nil && !_didLoadView) {
        _didLoadView = YES;
        [self loadView];
    }
    return _view;
}

- (void) setView: (NSView *) view {
    if (view != nil)
        _didLoadView = YES;
    if (_view == view)
        return;
    [(id) view retain];
    [(id) _view release];
    _view = view;
}

- (BOOL) tracksTextAttachmentViewBounds {
    return _tracksTextAttachmentViewBounds;
}

- (void) setTracksTextAttachmentViewBounds: (BOOL) flag {
    _tracksTextAttachmentViewBounds = flag;
}

- (void) loadView {
}

- (CGRect) attachmentBoundsForAttributes: (NSDictionary *) attributes
                                location: (id<NSTextLocation>) location
                           textContainer: (NSTextContainer *) textContainer
                    proposedLineFragment: (CGRect) proposedLineFragment
                                position: (CGPoint) position
{
    (void) attributes;
    (void) location;
    (void) textContainer;
    (void) proposedLineFragment;
    (void) position;
    // macOS 26.1 black-box probe P45 A2-A3: base class returns (-1, -1) sentinel when view != nil, else zero.
    if ([self view] != nil)
        return CGRectMake(0, 0, -1, -1);
    return CGRectZero;
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
