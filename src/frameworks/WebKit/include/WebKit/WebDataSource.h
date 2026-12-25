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

#import <Foundation/Foundation.h>

@class WebDataSourcePrivate;
@class WebFrame;
@class WebArchive;
@class WebResource;

@protocol WebDocumentRepresentation
- (NSString *)title;
- (NSString *)documentSource;
- (BOOL)canProvideDocumentSource;
@end

@interface WebDataSource : NSObject {
@private
    WebDataSourcePrivate *_private;
}
- (instancetype)initWithRequest:(NSURLRequest *)request;
- (NSData *)data;
- (id<WebDocumentRepresentation>)representation;
- (WebFrame *)webFrame;
- (NSURLRequest *)initialRequest;
- (NSMutableURLRequest *)request;
- (NSURLResponse *)response;
- (NSString *)textEncodingName;
- (BOOL)isLoading;
- (NSString *)pageTitle;
- (NSURL *)unreachableURL;
- (WebArchive *)webArchive;
- (WebResource *)mainResource;
- (NSArray *)subresources;
- (WebResource *)subresourceForURL:(NSURL *)URL;
- (void)addSubresource:(WebResource *)subresource;
@end
