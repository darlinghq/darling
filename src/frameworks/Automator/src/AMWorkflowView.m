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
