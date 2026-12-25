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

#import <WebKit/WKNavigation.h>
#import "WKWebViewBackend.h"
#import "WKStubForwarding.h"

// The new implementation is 64-bit only, like WebKit2 on macOS; the 32-bit slice keeps the stub.
#if __LP64__

@implementation WKNavigation {
    NSURLRequest *_request;
    NSData *_contentData;
    NSString *_contentMIMEType;
    NSString *_contentEncodingName;
}

@synthesize request = _request;
@synthesize contentData = _contentData;
@synthesize contentMIMEType = _contentMIMEType;
@synthesize contentEncodingName = _contentEncodingName;

- (instancetype)initWithRequest:(NSURLRequest *)request {
    return [self initWithRequest:request contentData:nil MIMEType:nil encodingName:nil];
}

- (instancetype)initWithRequest:(NSURLRequest *)request contentData:(NSData *)data MIMEType:(NSString *)MIMEType encodingName:(NSString *)encodingName {
    if ((self = [super init])) {
        _request = [request copy];
        _contentData = [data copy];
        _contentMIMEType = [MIMEType copy];
        _contentEncodingName = [encodingName copy];
    }
    return self;
}

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end

#else

// The 32-bit slice has the fragile Objective-C runtime (no instance variables beyond the public
// header's, which has none) and manual reference counting: the values are associated objects.
#pragma clang diagnostic ignored "-Wobjc-property-implementation"
#pragma clang diagnostic ignored "-Wincomplete-implementation"
#import <objc/runtime.h>

static char kRequest, kContentData, kMIMEType, kEncodingName, kSteps, kReload, kReadAccess;

@implementation WKNavigation

- (instancetype)initWithRequest:(NSURLRequest *)request {
    return [self initWithRequest:request contentData:nil MIMEType:nil encodingName:nil];
}

- (instancetype)initWithRequest:(NSURLRequest *)request contentData:(NSData *)data MIMEType:(NSString *)MIMEType encodingName:(NSString *)encodingName {
    if ((self = [super init])) {
        objc_setAssociatedObject(self, &kRequest, request, OBJC_ASSOCIATION_COPY_NONATOMIC);
        objc_setAssociatedObject(self, &kContentData, data, OBJC_ASSOCIATION_COPY_NONATOMIC);
        objc_setAssociatedObject(self, &kMIMEType, MIMEType, OBJC_ASSOCIATION_COPY_NONATOMIC);
        objc_setAssociatedObject(self, &kEncodingName, encodingName, OBJC_ASSOCIATION_COPY_NONATOMIC);
    }
    return self;
}

- (NSURLRequest *)request { return objc_getAssociatedObject(self, &kRequest); }
- (NSData *)contentData { return objc_getAssociatedObject(self, &kContentData); }
- (NSString *)contentMIMEType { return objc_getAssociatedObject(self, &kMIMEType); }
- (NSString *)contentEncodingName { return objc_getAssociatedObject(self, &kEncodingName); }

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end

@implementation WKNavigation (WKRNavigationKind)

- (int)wkr_steps { return [objc_getAssociatedObject(self, &kSteps) intValue]; }
- (void)setWkr_steps:(int)steps {
    objc_setAssociatedObject(self, &kSteps, [NSNumber numberWithInt:steps], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}
- (int)wkr_reload { return [objc_getAssociatedObject(self, &kReload) intValue]; }
- (void)setWkr_reload:(int)reload {
    objc_setAssociatedObject(self, &kReload, [NSNumber numberWithInt:reload], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}
- (NSURL *)wkr_readAccessURL { return objc_getAssociatedObject(self, &kReadAccess); }
- (void)setWkr_readAccessURL:(NSURL *)URL {
    objc_setAssociatedObject(self, &kReadAccess, URL, OBJC_ASSOCIATION_COPY_NONATOMIC);
}

@end

#endif
