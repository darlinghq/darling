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

#import <UIKit/UIKit.h>

// The SafariServices classes of Mac Catalyst built on UIKit. The Safari view controller has no browser to embed:
// it keeps its URL and configuration and shows an empty view. There is no Safari reading list to add to.

NS_ASSUME_NONNULL_BEGIN

@class SFSafariViewController;

@interface SFSafariViewControllerConfiguration : NSObject <NSCopying>
@property (nonatomic) BOOL entersReaderIfAvailable;
@property (nonatomic) BOOL barCollapsingEnabled;
@end

@protocol SFSafariViewControllerDelegate <NSObject>
@optional
- (void)safariViewControllerDidFinish:(SFSafariViewController *)controller;
- (void)safariViewController:(SFSafariViewController *)controller didCompleteInitialLoad:(BOOL)didLoadSuccessfully;
@end

@interface SFSafariViewController : UIViewController
- (instancetype)initWithURL:(NSURL *)URL configuration:(SFSafariViewControllerConfiguration *)configuration NS_DESIGNATED_INITIALIZER;
- (instancetype)initWithURL:(NSURL *)URL;
@property (nonatomic, weak, nullable) id<SFSafariViewControllerDelegate> delegate;
@property (nonatomic, readonly, copy) SFSafariViewControllerConfiguration *configuration;
@property (nonatomic, readonly, copy) NSURL *URL;
@property (nonatomic, nullable) UIColor *preferredBarTintColor;
@property (nonatomic, nullable) UIColor *preferredControlTintColor;
@property (nonatomic) NSInteger dismissButtonStyle;
@end

FOUNDATION_EXPORT NSString * const SSReadingListErrorDomain;

typedef NS_ENUM(NSInteger, SSReadingListErrorCode) {
	SSReadingListErrorURLSchemeNotAllowed = 1,
};

@interface SSReadingList : NSObject
+ (nullable SSReadingList *)defaultReadingList;
+ (BOOL)supportsURL:(NSURL *)URL;
- (BOOL)addReadingListItemWithURL:(NSURL *)URL title:(nullable NSString *)title previewText:(nullable NSString *)previewText error:(NSError **)error;
@end

NS_ASSUME_NONNULL_END

NSString * const SSReadingListErrorDomain = @"SSReadingListErrorDomain";

@implementation SFSafariViewControllerConfiguration

- (instancetype)init
{
	if (!(self = [super init]))
		return nil;
	_barCollapsingEnabled = YES;
	return self;
}

- (id)copyWithZone:(NSZone *)zone
{
	SFSafariViewControllerConfiguration *copy = [[SFSafariViewControllerConfiguration allocWithZone: zone] init];
	copy.entersReaderIfAvailable = _entersReaderIfAvailable;
	copy.barCollapsingEnabled = _barCollapsingEnabled;
	return copy;
}

@end

@implementation SFSafariViewController

- (instancetype)initWithURL:(NSURL *)URL configuration:(SFSafariViewControllerConfiguration *)configuration
{
	if (!(self = [super initWithNibName: nil bundle: nil]))
		return nil;
	_URL = [URL copy];
	_configuration = [configuration copy];
	return self;
}

- (instancetype)initWithURL:(NSURL *)URL
{
	return [self initWithURL: URL configuration: [SFSafariViewControllerConfiguration new]];
}

@end

@implementation SSReadingList

// The documentation gives nil when the reading list is not available.
+ (SSReadingList *)defaultReadingList
{
	return nil;
}

// The documented rule: only http and https URLs can be added.
+ (BOOL)supportsURL:(NSURL *)URL
{
	NSString *scheme = URL.scheme.lowercaseString;
	return [scheme isEqualToString: @"http"] || [scheme isEqualToString: @"https"];
}

- (BOOL)addReadingListItemWithURL:(NSURL *)URL title:(NSString *)title previewText:(NSString *)previewText error:(NSError **)error
{
	if (error)
		*error = [NSError errorWithDomain: SSReadingListErrorDomain code: SSReadingListErrorURLSchemeNotAllowed userInfo: nil];
	return NO;
}

@end

@interface SFAuthenticationSession : NSObject
- (instancetype)initWithURL:(NSURL *)URL callbackURLScheme:(NSString *)callbackURLScheme completionHandler:(void (^)(NSURL *, NSError *))completionHandler;
- (BOOL)start;
- (void)cancel;
@end

@implementation SFAuthenticationSession
- (instancetype)initWithURL:(NSURL *)URL callbackURLScheme:(NSString *)callbackURLScheme completionHandler:(void (^)(NSURL *, NSError *))completionHandler {
	return [super init];
}
- (BOOL)start { return NO; }
- (void)cancel {}
@end
