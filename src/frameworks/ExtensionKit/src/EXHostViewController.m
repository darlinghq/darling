/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

@implementation EXHostViewController

@synthesize delegate = _delegate, placeholderView = _placeholderView;

- (void)viewDidLoad {
    [super viewDidLoad];
    [self showPlaceholder];
}

- (void)setPlaceholderView:(UIView *)view {
    if (view == _placeholderView)
        return;
    [_placeholderView removeFromSuperview];
    _placeholderView = view;
    if (self.isViewLoaded)
        [self showPlaceholder];
}

- (void)showPlaceholder {
    if (!_placeholderView)
        return;
    _placeholderView.frame = self.view.bounds;
    _placeholderView.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    [self.view addSubview:_placeholderView];
}

@end
