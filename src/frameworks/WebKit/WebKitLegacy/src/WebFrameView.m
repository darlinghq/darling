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

#import <WebKit/WebFrameView.h>
#import "WebViewInternal.h"
#import "WKStubForwarding.h"

@implementation WebFrameView

- (id)_initWithWebFrame:(WebFrame *)frame {
    self = [super init];
    if (self != nil) {
        _webFrame = frame;
    }
    return self;
}

- (void)_detachFromWebFrame { _webFrame = nil; }

- (WebFrame *)webFrame { return _webFrame; }

- (id)documentView { return nil; }

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end
