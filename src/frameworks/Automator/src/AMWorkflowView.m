/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import <Automator/AMWorkflowView.h>
#import <AppKit/NSLayoutConstraint.h>
#import <AppKit/NSScreen.h>
#import <AppKit/NSWindow.h>
#import <darling-stub-forwarding.h>

@implementation NSView (AMNSViewAdditions)

// SPI. GUESS: pins the receiver's four edges to its superview via Auto Layout.
- (NSArray *)am_constrainToSuperview
{
    NSView *superview = [self superview];
    if (superview == nil)
        return nil;

    [self setTranslatesAutoresizingMaskIntoConstraints: NO];
    NSArray *constraints = [NSArray arrayWithObjects:
        [NSLayoutConstraint constraintWithItem: self
                                     attribute: NSLayoutAttributeLeading
                                     relatedBy: NSLayoutRelationEqual
                                        toItem: superview
                                     attribute: NSLayoutAttributeLeading
                                    multiplier: 1.0
                                      constant: 0.0],
        [NSLayoutConstraint constraintWithItem: self
                                     attribute: NSLayoutAttributeTrailing
                                     relatedBy: NSLayoutRelationEqual
                                        toItem: superview
                                     attribute: NSLayoutAttributeTrailing
                                    multiplier: 1.0
                                      constant: 0.0],
        [NSLayoutConstraint constraintWithItem: self
                                     attribute: NSLayoutAttributeTop
                                     relatedBy: NSLayoutRelationEqual
                                        toItem: superview
                                     attribute: NSLayoutAttributeTop
                                    multiplier: 1.0
                                      constant: 0.0],
        [NSLayoutConstraint constraintWithItem: self
                                     attribute: NSLayoutAttributeBottom
                                     relatedBy: NSLayoutRelationEqual
                                        toItem: superview
                                     attribute: NSLayoutAttributeBottom
                                    multiplier: 1.0
                                      constant: 0.0],
        nil];
    [NSLayoutConstraint activateConstraints: constraints];
    return constraints;
}

@end

@implementation NSWindow (AMNSWindowAdditions)

// SPI. GUESS: constrains the receiver's frame to the given screen's visibleFrame,
// shrinking width/height only when adjustWidth/adjustHeight are YES.
- (void)am_constrainToScreen:(NSScreen *)screen
                 adjustWidth:(BOOL)adjustWidth
                adjustHeight:(BOOL)adjustHeight
{
    if (screen == nil)
        screen = [self screen];
    if (screen == nil)
        screen = [NSScreen mainScreen];
    if (screen == nil) {
        NSArray *screens = [NSScreen screens];
        if ([screens count] > 0)
            screen = [screens objectAtIndex: 0];
    }
    if (screen == nil)
        return;

    NSRect visible = [screen visibleFrame];
    if (NSIsEmptyRect(visible))
        return;

    NSRect original = [self frame];
    NSRect frame = original;
    if (adjustWidth && frame.size.width > visible.size.width)
        frame.size.width = visible.size.width;
    if (adjustHeight && frame.size.height > visible.size.height)
        frame.size.height = visible.size.height;

    if (NSMaxX(frame) > NSMaxX(visible))
        frame.origin.x = NSMaxX(visible) - frame.size.width;
    if (NSMinX(frame) < NSMinX(visible))
        frame.origin.x = NSMinX(visible);

    if (NSMinY(frame) < NSMinY(visible))
        frame.origin.y = NSMinY(visible);
    if (NSMaxY(frame) > NSMaxY(visible))
        frame.origin.y = NSMaxY(visible) - frame.size.height;

    if (!NSEqualRects(frame, original))
        [self setFrame: frame display: [self isVisible]];
}

@end

@implementation AMWorkflowView

@synthesize workflowController = _workflowController;
@synthesize editable = _editable;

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
