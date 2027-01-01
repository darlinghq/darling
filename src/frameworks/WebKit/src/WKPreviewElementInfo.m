/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

#ifdef DARLING_WEBKIT_UIKIT
#import <WebKit/WKContextMenuElementInfo.h>
#import <WebKit/WKPreviewElementInfo.h>

@implementation WKContextMenuElementInfo
- (instancetype)_initWithLinkURL:(NSURL *)URL {
    if ((self = [super init])) {
        _linkURL = [URL copy];
    }
    return self;
}
@end

@implementation WKPreviewElementInfo
- (instancetype)_initWithLinkURL:(NSURL *)URL {
    if ((self = [super init])) {
        _linkURL = [URL copy];
    }
    return self;
}
@end
#endif
