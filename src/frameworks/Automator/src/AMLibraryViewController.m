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

#import <Automator/AMLibraryViewController.h>
#import <AppKit/NSView.h>
#import <darling-stub-forwarding.h>

@implementation AMLibraryViewController

// SPI. GUESS: Darling's Automator.framework does not ship Apple's AMLibraryView.nib,
// so loadView falls back to an empty container NSView only when AMLibraryView is absent.
- (void)loadView
{
    NSString *nibName = [self nibName];
    NSBundle *bundle = [self nibBundle] ?: [NSBundle mainBundle];
    if ([self storyboard] == nil &&
        [nibName isEqualToString: @"AMLibraryView"] &&
        [bundle pathForResource: nibName ofType: @"nib"] == nil) {
        NSView *view = [[NSView alloc] initWithFrame: NSMakeRect(0, 0, 260, 400)];
        [view setAutoresizingMask: NSViewWidthSizable | NSViewHeightSizable];
        [self setView: view];
        [view release];
        return;
    }
    [super loadView];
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
