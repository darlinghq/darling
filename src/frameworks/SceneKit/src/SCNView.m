/*
 This file is part of Darling.

 Copyright (C) 2023 Darling Team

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

#import <SceneKit/SCNView.h>
#import <darling-stub-forwarding.h>

@implementation SCNView

@synthesize scene = _scene;
@synthesize backgroundColor = _backgroundColor;
@synthesize delegate = _delegate;
@synthesize rendersContinuously = _rendersContinuously;

- (void)prepareObjects:(NSArray *)objects withCompletionHandler:(void (^)(BOOL))completionHandler
{
    // SceneKit has no rendering backend yet, so report that preparation failed.
    if (completionHandler)
        completionHandler(NO);
}

- (void)play:(id)sender
{
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    // NSView restores the frame, subviews, autoresizing mask, and constraints
    // recorded by Interface Builder. SceneKit rendering state is not decoded yet.
    return [super initWithCoder:coder];
}

- (void)dealloc
{
    [_scene release];
    [_backgroundColor release];
    [super dealloc];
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
