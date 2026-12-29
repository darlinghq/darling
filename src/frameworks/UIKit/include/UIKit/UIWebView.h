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

#pragma once

#import <UIKit/UIKitDefines.h>
#import <UIKit/UIView.h>
#import <Foundation/Foundation.h>
#import <CoreGraphics/CGGeometry.h>

@class UIWebView, UIScrollView;
@protocol UIWebViewDelegate;

typedef NS_ENUM(NSInteger, UIWebPaginationBreakingMode) {
	UIWebPaginationBreakingModePage = 0,
	UIWebPaginationBreakingModeColumn = 1,
};

typedef NS_ENUM(NSInteger, UIWebPaginationMode) {
	UIWebPaginationModeUnpaginated = 0,
	UIWebPaginationModeLeftToRight = 1,
	UIWebPaginationModeTopToBottom = 2,
	UIWebPaginationModeBottomToTop = 3,
	UIWebPaginationModeRightToLeft = 4,
};

typedef NS_ENUM(NSInteger, UIWebViewNavigationType) {
	UIWebViewNavigationTypeLinkClicked = 0,
	UIWebViewNavigationTypeFormSubmitted = 1,
	UIWebViewNavigationTypeBackForward = 2,
	UIWebViewNavigationTypeReload = 3,
	UIWebViewNavigationTypeFormResubmitted = 4,
	UIWebViewNavigationTypeOther = 5,
};

@protocol UIWebViewDelegate <NSObject>
@optional
- (BOOL)webView:(UIWebView *)webView shouldStartLoadWithRequest:(NSURLRequest *)request navigationType:(UIWebViewNavigationType)navigationType;
- (void)webViewDidStartLoad:(UIWebView *)webView;
- (void)webViewDidFinishLoad:(UIWebView *)webView;
- (void)webView:(UIWebView *)webView didFailLoadWithError:(NSError *)error;
@end

@interface UIWebView : UIView
@property (nonatomic, assign) id<UIWebViewDelegate> delegate;
@property (nonatomic, readonly, strong) UIScrollView *scrollView;
@property (nonatomic, readonly, strong) NSURLRequest *request;
@property (nonatomic, readonly, getter=isLoading) BOOL loading;
@property (nonatomic, readonly, getter=canGoBack) BOOL canGoBack;
@property (nonatomic, readonly, getter=canGoForward) BOOL canGoForward;
@property (nonatomic) BOOL scalesPageToFit;
@property (nonatomic) BOOL allowsInlineMediaPlayback;
@property (nonatomic) BOOL mediaPlaybackRequiresUserAction;
@property (nonatomic) BOOL suppressesIncrementalRendering;
@property (nonatomic) BOOL keyboardDisplayRequiresUserAction;
@property (nonatomic) UIWebPaginationMode paginationMode;
@property (nonatomic) UIWebPaginationBreakingMode paginationBreakingMode;
@property (nonatomic) CGFloat pageLength;
@property (nonatomic) CGFloat gapBetweenPages;
@property (nonatomic, readonly) NSUInteger pageCount;
- (void)loadRequest:(NSURLRequest *)request;
- (void)loadHTMLString:(NSString *)string baseURL:(NSURL *)baseURL;
- (void)loadData:(NSData *)data MIMEType:(NSString *)MIMEType textEncodingName:(NSString *)textEncodingName baseURL:(NSURL *)baseURL;
- (void)reload;
- (void)stopLoading;
- (void)goBack;
- (void)goForward;
- (NSString *)stringByEvaluatingJavaScriptFromString:(NSString *)script;
@end
