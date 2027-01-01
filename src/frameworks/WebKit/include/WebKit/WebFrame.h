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

@class WebView;
@class WebArchive;
@class WebFrameView;
@class WebDataSource;
@class WebFramePrivate;

@interface WebFrame : NSObject {
@private
    WebFramePrivate *_private;
}
- (WebView *)webView;
- (WebFrameView *)frameView;
- (NSString *)name;
- (WebFrame *)parentFrame;
- (NSArray *)childFrames;
- (WebFrame *)findFrameNamed:(NSString *)name;
- (WebDataSource *)dataSource;
- (WebDataSource *)provisionalDataSource;
- (void)loadRequest:(NSURLRequest *)request;
- (void)loadData:(NSData *)data MIMEType:(NSString *)MIMEType textEncodingName:(NSString *)encodingName baseURL:(NSURL *)URL;
- (void)loadHTMLString:(NSString *)string baseURL:(NSURL *)URL;
- (void)loadArchive:(WebArchive *)archive;
- (void)stopLoading;
- (void)reload;
- (void)reloadFromOrigin;
@end
