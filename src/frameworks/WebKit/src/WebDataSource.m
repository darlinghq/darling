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

#import <WebKit/WebDataSource.h>
#import <WebKit/WebArchive.h>
#import <WebKit/WebFrame.h>
#import <WebKit/WebResource.h>
#import "WebViewInternal.h"
#include "WKRLegacyWire.h"
#import "WKStubForwarding.h"

@interface WebDataSourcePrivate : NSObject {
@public
    WebFrame *frame;                 // not retained: the frame owns its data sources
    NSURLRequest *initialRequest;
    NSMutableURLRequest *request;
    NSURLResponse *response;
    NSURL *unreachableURL;
    NSData *data;                    // of the committed page, fetched when first asked for
    NSString *title;
    BOOL loading;
    id representation;               // not retained
}
@end

@implementation WebDataSourcePrivate
- (void)dealloc {
    [initialRequest release];
    [request release];
    [response release];
    [unreachableURL release];
    [data release];
    [title release];
    [super dealloc];
}
@end

// The representation of the page: what of the document the proxy knows.
@interface WebProxyRepresentation : NSObject <WebDocumentRepresentation> {
@public
    WebDataSource *dataSource;       // not retained: it owns this object
}
@end

@implementation WebProxyRepresentation
- (NSString *)title {
    return [dataSource pageTitle];
}

- (NSString *)documentSource {
    NSData *data = [dataSource data];
    NSString *name = [dataSource textEncodingName];
    NSStringEncoding encoding = NSUTF8StringEncoding;
    NSString *source;
    if (data == nil) {
        return nil;
    }
    if (name != nil) {
        CFStringEncoding cfEncoding = CFStringConvertIANACharSetNameToEncoding((CFStringRef)name);
        if (cfEncoding != kCFStringEncodingInvalidId) {
            encoding = CFStringConvertEncodingToNSStringEncoding(cfEncoding);
        }
    }
    source = [[[NSString alloc] initWithData:data encoding:encoding] autorelease];
    if (source == nil) {
        source = [[[NSString alloc] initWithData:data encoding:NSISOLatin1StringEncoding] autorelease];
    }
    return source;
}

- (BOOL)canProvideDocumentSource {
    return [dataSource data] != nil;
}
@end

@implementation WebDataSource

- (instancetype)initWithRequest:(NSURLRequest *)request {
    self = [super init];
    if (self != nil) {
        _private = [[WebDataSourcePrivate alloc] init];
        _private->initialRequest = [request copy];
        _private->request = [request mutableCopy];
    }
    return self;
}

- (void)dealloc {
    if (_private != nil && _private->representation != nil) {
        [(id)_private->representation release];
    }
    [_private release];
    [super dealloc];
}

- (void)_setFrame:(WebFrame *)frame { _private->frame = frame; }

- (void)_setRequest:(NSURLRequest *)request initialRequest:(NSURLRequest *)initial
           response:(NSURLResponse *)response unreachableURL:(NSURL *)unreachableURL {
    [_private->request release];
    _private->request = [request mutableCopy];
    if (initial != nil) {
        [_private->initialRequest release];
        _private->initialRequest = [initial copy];
    }
    [response retain];
    [_private->response release];
    _private->response = response;
    [unreachableURL retain];
    [_private->unreachableURL release];
    _private->unreachableURL = unreachableURL;
}

- (void)_setLoading:(BOOL)flag { _private->loading = flag; }

- (void)_setTitle:(NSString *)title {
    NSString *copy = [title copy];
    [_private->title release];
    _private->title = copy;
}

- (WebFrame *)webFrame { return _private ? _private->frame : nil; }
- (NSURLRequest *)initialRequest { return [[_private->initialRequest retain] autorelease]; }
- (NSMutableURLRequest *)request { return [[_private->request retain] autorelease]; }
- (NSURLResponse *)response { return [[_private->response retain] autorelease]; }
- (BOOL)isLoading { return _private->loading; }
- (NSString *)pageTitle { return [[_private->title retain] autorelease]; }
- (NSURL *)unreachableURL { return [[_private->unreachableURL retain] autorelease]; }

- (NSString *)textEncodingName {
    return [_private->response textEncodingName];
}

// Fetched from the runner while this is still the frame's data source; nil before the commit.
- (NSData *)data {
    if (_private->data == nil && [_private->frame dataSource] == self) {
        _private->data = [[_private->frame _pageData] retain];
    }
    return [[_private->data retain] autorelease];
}

- (id<WebDocumentRepresentation>)representation {
    if (_private->representation == nil) {
        WebProxyRepresentation *representation = [[WebProxyRepresentation alloc] init];
        representation->dataSource = self;
        _private->representation = representation;
    }
    return _private->representation;
}

- (WebResource *)mainResource {
    NSData *data = [self data];
    NSURL *URL = [_private->response URL];
    if (URL == nil) {
        URL = [_private->request URL];
    }
    if (data == nil || URL == nil) {
        return nil;
    }
    return [[[WebResource alloc] initWithData:data URL:URL
                                     MIMEType:([_private->response MIMEType] ? [_private->response MIMEType] : @"text/html")
                             textEncodingName:[self textEncodingName]
                                    frameName:[_private->frame name]] autorelease];
}

// The page as it is now, with its subframes; nil before the commit.
- (WebArchive *)webArchive {
    if ([_private->frame dataSource] != self) {
        return nil;
    }
    return [_private->frame _archiveOfKind:WKR_ARCHIVE_PAGE];
}

// What the page has loaded so far.
- (NSArray *)subresources {
    NSArray *resources = [_private->frame dataSource] == self
        ? [[_private->frame _archiveOfKind:WKR_ARCHIVE_SUBRESOURCES] subresources] : nil;
    return resources != nil ? resources : [NSArray array];
}

- (WebResource *)subresourceForURL:(NSURL *)URL {
    NSArray *resources = [self subresources];
    NSUInteger i;
    for (i = 0; URL != nil && i < [resources count]; i++) {
        WebResource *resource = [resources objectAtIndex:i];
        if ([[[resource URL] absoluteString] isEqualToString:[URL absoluteString]]) {
            return resource;
        }
    }
    return nil;
}

- (void)addSubresource:(WebResource *)subresource {
    if (subresource == nil) {
        return;
    }
    if ([_private->frame dataSource] == self || [_private->frame provisionalDataSource] == self) {
        WebArchive *carrier = [[WebArchive alloc] initWithMainResource:subresource subresources:nil subframeArchives:nil];
        [_private->frame _sendArchive:carrier action:WKR_ARCHIVE_ADD_SUBRESOURCE];
        [carrier release];
    }
}

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end
