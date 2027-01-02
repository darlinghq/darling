/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#ifndef _CORESPOTLIGHT_CSSEARCHQUERY_H_
#define _CORESPOTLIGHT_CSSEARCHQUERY_H_

#import <CoreSpotlight/CSBase.h>
#import <dispatch/dispatch.h>

NS_ASSUME_NONNULL_BEGIN

CORESPOTLIGHT_EXPORT NSErrorDomain const CSSearchQueryErrorDomain API_AVAILABLE(macos(10.13), ios(10.0)) CS_TVOS_UNAVAILABLE;

CORESPOTLIGHT_EXPORT NSAttributedStringKey const CSSuggestionHighlightAttributeName API_AVAILABLE(macos(13.0), ios(16.0)) CS_TVOS_UNAVAILABLE;

typedef NS_ENUM(NSInteger, CSSearchQueryErrorCode) {
    CSSearchQueryErrorCodeUnknown = -2000,
    CSSearchQueryErrorCodeIndexUnreachable = -2001,
    CSSearchQueryErrorCodeInvalidQuery = -2002,
    CSSearchQueryErrorCodeCancelled = -2003,
} API_AVAILABLE(macos(10.13), ios(10.0)) CS_TVOS_UNAVAILABLE;

typedef NS_OPTIONS(NSUInteger, CSSearchQuerySourceOptions) {
    CSSearchQuerySourceOptionDefault = 0,
    CSSearchQuerySourceOptionAllowMail = 1 << 0,
} NS_SWIFT_NAME(CSSearchQueryContext.SourceOptions) API_AVAILABLE(macos(13));

@class CSSearchableItem;

API_AVAILABLE(macos(10.13), ios(10.0)) CS_TVOS_UNAVAILABLE
@interface CSSearchQueryContext : NSObject <NSSecureCoding, NSCopying>
{
@private
    NSArray<NSString *> *_fetchAttributes;
    NSArray<NSString *> *_filterQueries;
    NSString *_keyboardLanguage;
    NSUInteger _sourceOptions;
}

@property (nonatomic, copy) NSArray<NSString *> *fetchAttributes;
@property (nonatomic, copy) NSArray<NSString *> *filterQueries;
@property (nullable, nonatomic, copy) NSString *keyboardLanguage;
@property (nonatomic, assign) CSSearchQuerySourceOptions sourceOptions API_AVAILABLE(macos(13));

@end

API_AVAILABLE(macos(10.13), ios(10.0)) CS_TVOS_UNAVAILABLE
@interface CSSearchQuery : NSObject
{
@private
    NSString *_queryString;
    CSSearchQueryContext *_queryContext;
    BOOL _cancelled;
    BOOL _started;
    NSUInteger _foundItemCount;
    void (^_foundItemsHandler)(NSArray<CSSearchableItem *> *items);
    void (^_completionHandler)(NSError * _Nullable error);
    NSArray<NSFileProtectionType> *_protectionClasses;
    NSLock *_lock;
    dispatch_queue_t _queue;
}

- (instancetype)init NS_UNAVAILABLE;
- (instancetype)initWithQueryString:(NSString * _Nonnull)queryString queryContext:(CSSearchQueryContext * _Nullable)queryContext NS_DESIGNATED_INITIALIZER API_AVAILABLE(macos(13.0), ios(16.0)) CS_TVOS_UNAVAILABLE;
- (instancetype)initWithQueryString:(NSString *)queryString attributes:(NSArray<NSString *> * _Nullable)attributes NS_DEPRECATED(10_13, 13_0, 10_0, 16_0, "Use initWithQueryString:queryContext instead");

@property (readonly, getter=isCancelled) BOOL cancelled;
@property (readonly) NSUInteger foundItemCount;
@property (nullable, copy) void (^foundItemsHandler)(NSArray<CSSearchableItem *> *items);
@property (nullable, copy) void (^completionHandler)(NSError * _Nullable error);
@property (copy) NSArray<NSFileProtectionType> *protectionClasses;

- (void)start;
- (void)cancel;

@end

NS_ASSUME_NONNULL_END

#endif /* _CORESPOTLIGHT_CSSEARCHQUERY_H_ */
