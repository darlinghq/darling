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
#ifndef UIKIT_UIPASTEBOARD_H
#define UIKIT_UIPASTEBOARD_H

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

typedef NSString *UIPasteboardOption NS_TYPED_ENUM;
extern UIPasteboardOption const UIPasteboardOptionExpirationDate;
extern UIPasteboardOption const UIPasteboardOptionLocalOnly;
extern NSString *const UIPasteboardTypeAutomatic;
extern NSArray<NSString *> *UIPasteboardTypeListString;

// The system pasteboards of an iOS application, on the AppKit pasteboards. Items are dictionaries from a type
// identifier to the data (or string) of that type, as documented for UIPasteboard.
typedef NSString *UIPasteboardName NS_TYPED_EXTENSIBLE_ENUM;
extern UIPasteboardName const UIPasteboardNameGeneral;
extern NSString *const UIPasteboardNameFind;
extern UIPasteboardOption const UIPasteboardOptionConcealed;
extern NSNotificationName const UIPasteboardChangedNotification;
extern NSNotificationName const UIPasteboardRemovedNotification;
extern NSString *const UIPasteboardChangedTypesAddedKey;
extern NSString *const UIPasteboardChangedTypesRemovedKey;
extern NSArray<NSString *> *UIPasteboardTypeListURL;
extern NSArray<NSString *> *UIPasteboardTypeListImage;
extern NSArray<NSString *> *UIPasteboardTypeListColor;

typedef NSString *UIPasteboardDetectionPattern NS_TYPED_ENUM;
extern UIPasteboardDetectionPattern const UIPasteboardDetectionPatternProbableWebURL;
extern UIPasteboardDetectionPattern const UIPasteboardDetectionPatternProbableWebSearch;
extern UIPasteboardDetectionPattern const UIPasteboardDetectionPatternNumber;
extern UIPasteboardDetectionPattern const UIPasteboardDetectionPatternLink;
extern UIPasteboardDetectionPattern const UIPasteboardDetectionPatternPhoneNumber;
extern UIPasteboardDetectionPattern const UIPasteboardDetectionPatternEmailAddress;
extern UIPasteboardDetectionPattern const UIPasteboardDetectionPatternPostalAddress;
extern UIPasteboardDetectionPattern const UIPasteboardDetectionPatternCalendarEvent;
extern UIPasteboardDetectionPattern const UIPasteboardDetectionPatternShipmentTrackingNumber;
extern UIPasteboardDetectionPattern const UIPasteboardDetectionPatternFlightNumber;
extern UIPasteboardDetectionPattern const UIPasteboardDetectionPatternMoneyAmount;

@class UIImage, UIColor;

@interface UIPasteboard : NSObject

@property (class, nonatomic, readonly) UIPasteboard *generalPasteboard;
+ (nullable UIPasteboard *)pasteboardWithName:(NSString *)pasteboardName create:(BOOL)create;
+ (UIPasteboard *)pasteboardWithUniqueName;
+ (void)removePasteboardWithName:(NSString *)pasteboardName;

@property (nonatomic, readonly) NSString *name;
@property (nonatomic, readonly) NSInteger changeCount;
@property (nonatomic, readonly) NSInteger numberOfItems;
@property (nonatomic, copy, nullable) NSArray<NSDictionary<NSString *, id> *> *items;
@property (nonatomic, copy, nullable) NSString *string;
@property (nonatomic, copy, nullable) NSArray<NSString *> *strings;
@property (nonatomic, copy, nullable) NSURL *URL;
@property (nonatomic, copy, nullable) NSArray<NSURL *> *URLs;
@property (nonatomic, readonly) BOOL hasStrings;
@property (nonatomic, readonly) BOOL hasURLs;

@property (nonatomic, copy, nullable) UIImage *image;
@property (nonatomic, copy, nullable) NSArray<UIImage *> *images;
@property (nonatomic, copy, nullable) UIColor *color;
@property (nonatomic, copy, nullable) NSArray<UIColor *> *colors;
@property (nonatomic, readonly) BOOL hasImages;
@property (nonatomic, readonly) BOOL hasColors;
@property (nonatomic, readonly, getter=isPersistent) BOOL persistent;
- (void)setPersistent:(BOOL)persistent;

- (void)setItems:(NSArray<NSDictionary<NSString *, id> *> *)items options:(NSDictionary<UIPasteboardOption, id> *)options;
- (nullable NSArray<NSArray<NSString *> *> *)pasteboardTypesForItemSet:(nullable NSIndexSet *)itemSet;
- (BOOL)containsPasteboardTypes:(NSArray<NSString *> *)pasteboardTypes inItemSet:(nullable NSIndexSet *)itemSet;
- (nullable NSIndexSet *)itemSetWithPasteboardTypes:(NSArray<NSString *> *)pasteboardTypes;
- (nullable NSArray *)valuesForPasteboardType:(NSString *)pasteboardType inItemSet:(nullable NSIndexSet *)itemSet;
- (nullable NSArray<NSData *> *)dataForPasteboardType:(NSString *)pasteboardType inItemSet:(nullable NSIndexSet *)itemSet;

- (void)detectPatternsForPatterns:(NSSet<UIPasteboardDetectionPattern> *)patterns inItemSet:(nullable NSIndexSet *)itemSet
                completionHandler:(void (^)(NSArray<NSSet<UIPasteboardDetectionPattern> *> * _Nullable patterns, NSError * _Nullable error))completionHandler;
- (void)detectValuesForPatterns:(NSSet<UIPasteboardDetectionPattern> *)patterns inItemSet:(nullable NSIndexSet *)itemSet
              completionHandler:(void (^)(NSArray<NSDictionary<UIPasteboardDetectionPattern, id> *> * _Nullable values, NSError * _Nullable error))completionHandler;

- (void)detectPatternsForPatterns:(NSSet<UIPasteboardDetectionPattern> *)patterns
                completionHandler:(void (^)(NSSet<UIPasteboardDetectionPattern> * _Nullable patterns, NSError * _Nullable error))completionHandler;
- (void)detectValuesForPatterns:(NSSet<UIPasteboardDetectionPattern> *)patterns
              completionHandler:(void (^)(NSDictionary<UIPasteboardDetectionPattern, id> * _Nullable values, NSError * _Nullable error))completionHandler;

- (NSArray<NSString *> *)pasteboardTypes;
- (BOOL)containsPasteboardTypes:(NSArray<NSString *> *)pasteboardTypes;
- (nullable NSData *)dataForPasteboardType:(NSString *)pasteboardType;
- (nullable id)valueForPasteboardType:(NSString *)pasteboardType;
- (void)setData:(NSData *)data forPasteboardType:(NSString *)pasteboardType;
- (void)setValue:(id)value forPasteboardType:(NSString *)pasteboardType;
- (void)addItems:(NSArray<NSDictionary<NSString *, id> *> *)items;

@end

@interface UIPasteboard (UIItemProviders)
@property (nonatomic, copy) NSArray<NSItemProvider *> *itemProviders;
- (void)setItemProviders:(NSArray<NSItemProvider *> *)itemProviders localOnly:(BOOL)localOnly
          expirationDate:(nullable NSDate *)expirationDate;
- (void)setObjects:(NSArray<id<NSItemProviderWriting>> *)objects;
- (void)setObjects:(NSArray<id<NSItemProviderWriting>> *)objects localOnly:(BOOL)localOnly
    expirationDate:(nullable NSDate *)expirationDate;
@end

NS_ASSUME_NONNULL_END

#endif
