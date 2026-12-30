/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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

#import "WKBackForwardListInternal.h"
#import <objc/runtime.h>

static char URLKey, initialURLKey, titleKey;

@implementation WKBackForwardListItem

- (instancetype)_initWithURL:(NSURL *)URL initialURL:(NSURL *)initialURL {
    if ((self = [super init])) {
        [self _setURL:URL];
        objc_setAssociatedObject(self, &initialURLKey, initialURL, OBJC_ASSOCIATION_COPY_NONATOMIC);
    }
    return self;
}

- (NSURL *)URL { return objc_getAssociatedObject(self, &URLKey); }
- (NSURL *)initialURL { return objc_getAssociatedObject(self, &initialURLKey); }
- (NSString *)title { return objc_getAssociatedObject(self, &titleKey); }

- (void)_setURL:(NSURL *)URL {
    objc_setAssociatedObject(self, &URLKey, URL, OBJC_ASSOCIATION_COPY_NONATOMIC);
}

- (void)_setTitle:(NSString *)title {
    objc_setAssociatedObject(self, &titleKey, title, OBJC_ASSOCIATION_COPY_NONATOMIC);
}

@end
