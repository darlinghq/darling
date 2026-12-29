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

#ifndef _CORESPOTLIGHT_CSSEARCHABLEITEMATTRIBUTESET_H_
#define _CORESPOTLIGHT_CSSEARCHABLEITEMATTRIBUTESET_H_

#import <Foundation/Foundation.h>
#import <CoreSpotlight/CSBase.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

NS_ASSUME_NONNULL_BEGIN

CS_CLASS_AVAILABLE(10_13, 9_0)
CS_TVOS_UNAVAILABLE
@interface CSSearchableItemAttributeSet : NSObject <NSCopying, NSSecureCoding>
{
@private
    NSMutableDictionary<NSString *, id> *_attributes;
    NSMutableDictionary<NSString *, id> *_customAttributes;
}

- (instancetype)initWithItemContentType:(nonnull NSString *)itemContentType API_DEPRECATED("Use initWithContentType instead", macos(10.13, API_TO_BE_DEPRECATED), ios(9.0, API_TO_BE_DEPRECATED)) CS_TVOS_UNAVAILABLE;
- (instancetype)initWithContentType:(nonnull UTType *)contentType NS_AVAILABLE(11_0, 14_0) CS_TVOS_UNAVAILABLE;

@end

CS_CLASS_AVAILABLE(10_13, 9_0)
CS_TVOS_UNAVAILABLE
@interface CSLocalizedString : NSString <NSCopying, NSSecureCoding>
{
@private
    NSDictionary<NSString *, NSString *> *_localizedStrings;
}

- (instancetype)initWithLocalizedStrings:(NSDictionary *)localizedStrings;
- (NSString *)localizedString;

@end

CS_CLASS_AVAILABLE(10_13, 9_0)
CS_TVOS_UNAVAILABLE
@interface CSCustomAttributeKey : NSObject <NSCopying, NSSecureCoding>
{
@private
    NSString *_keyName;
    BOOL _searchable;
    BOOL _searchableByDefault;
    BOOL _unique;
    BOOL _multiValued;
}

- (instancetype)init NS_UNAVAILABLE;
- (nullable instancetype)initWithKeyName:(NSString *)keyName;
- (nullable instancetype)initWithKeyName:(NSString *)keyName
                              searchable:(BOOL)searchable
                     searchableByDefault:(BOOL)searchableByDefault
                                  unique:(BOOL)unique
                             multiValued:(BOOL)multiValued NS_DESIGNATED_INITIALIZER;

@property (readonly) NSString *keyName;
@property (readonly, getter=isSearchable) BOOL searchable;
@property (readonly, getter=isSearchableByDefault) BOOL searchableByDefault;
@property (readonly, getter=isUnique) BOOL unique;
@property (readonly, getter=isMultiValued) BOOL multiValued;

@end

CS_AVAILABLE(10_13, 9_0) CS_TVOS_UNAVAILABLE
@interface CSSearchableItemAttributeSet (CSCustomAttributes)

- (void)setValue:(nullable id<NSSecureCoding>)value forCustomKey:(CSCustomAttributeKey *)key;
- (nullable id<NSSecureCoding>)valueForCustomKey:(CSCustomAttributeKey *)key;

@end

@interface CSSearchableItemAttributeSet (CSMedia)
@property (nullable, strong) NSDate *addedDate;
@property (nullable, strong) NSNumber *duration;
@property (nullable, strong, getter=isStreamable) NSNumber *streamable;
@property (nullable, strong) NSNumber *deliveryType;
@property (nullable, strong, getter=isLocal) NSNumber *local;
@property (nullable, strong) NSNumber *playCount;
@property (nullable, copy) NSArray<NSString *> *codecs;
@property (nullable, copy) NSArray<NSString *> *languages;
@property (nullable, strong) NSNumber *audioBitRate;
@property (nullable, strong) NSNumber *audioChannelCount;
@property (nullable, strong) NSNumber *audioSampleRate;
@property (nullable, copy) NSString *genre;
@property (nullable, strong) NSNumber *audioTrackNumber;
@property (nullable, copy) NSString *artist;
@property (nullable, copy) NSString *album;
@end

#if __OBJC2__
CS_AVAILABLE(10_13, 9_0) CS_TVOS_UNAVAILABLE
@interface NSUserActivity (CSSearchableItemAttributeSet)

@property (nullable, copy) CSSearchableItemAttributeSet *contentAttributeSet;

@end
#endif

NS_ASSUME_NONNULL_END

#import <CoreSpotlight/CSSearchableItemAttributeSet_General.h>
#import <CoreSpotlight/CSSearchableItemAttributeSet_Documents.h>

#endif /* _CORESPOTLIGHT_CSSEARCHABLEITEMATTRIBUTESET_H_ */
