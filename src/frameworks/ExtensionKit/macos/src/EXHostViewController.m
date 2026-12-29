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

#import <ExtensionKit/ExtensionKit.h>

static void EXInstallPlaceholder(NSViewController *controller, NSView *placeholder)
{
    if (!placeholder || !controller.isViewLoaded)
        return;
    placeholder.frame = controller.view.bounds;
    placeholder.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    [controller.view addSubview:placeholder];
}

// GUESS: Darling runs no app extensions, so report NSFeatureUnsupportedError in NSCocoaErrorDomain.
static NSXPCConnection *EXUnsupportedXPCConnection(NSError **error)
{
    if (error)
        *error = [NSError errorWithDomain:NSCocoaErrorDomain code:NSFeatureUnsupportedError userInfo:nil];
    return nil;
}

@implementation EXHostViewController

@synthesize delegate = _delegate, placeholderView = _placeholderView;

- (void)loadView
{
    self.view = [[NSView alloc] initWithFrame:NSZeroRect];
}

- (void)viewDidLoad
{
    [super viewDidLoad];
    EXInstallPlaceholder(self, _placeholderView);
}

- (void)setPlaceholderView:(NSView *)view
{
    if (view == _placeholderView)
        return;
    if (self.isViewLoaded && _placeholderView.superview == self.view)
        [_placeholderView removeFromSuperview];
    _placeholderView = view;
    EXInstallPlaceholder(self, _placeholderView);
}

- (NSXPCConnection *)makeXPCConnectionWithError:(NSError **)error
{
    return EXUnsupportedXPCConnection(error);
}

@end

@implementation _EXHostViewController

@synthesize delegate = _delegate, placeholderView = _placeholderView;

- (void)loadView
{
    self.view = [[NSView alloc] initWithFrame:NSZeroRect];
}

- (void)viewDidLoad
{
    [super viewDidLoad];
    EXInstallPlaceholder(self, _placeholderView);
}

- (void)setPlaceholderView:(NSView *)view
{
    if (view == _placeholderView)
        return;
    if (self.isViewLoaded && _placeholderView.superview == self.view)
        [_placeholderView removeFromSuperview];
    _placeholderView = view;
    EXInstallPlaceholder(self, _placeholderView);
}

- (NSXPCConnection *)makeXPCConnectionWithError:(NSError **)error
{
    return EXUnsupportedXPCConnection(error);
}

@end
