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
@interface UIPasteboard : NSObject

+ (UIPasteboard *)generalPasteboard;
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

- (NSArray<NSString *> *)pasteboardTypes;
- (BOOL)containsPasteboardTypes:(NSArray<NSString *> *)pasteboardTypes;
- (nullable NSData *)dataForPasteboardType:(NSString *)pasteboardType;
- (nullable id)valueForPasteboardType:(NSString *)pasteboardType;
- (void)setData:(NSData *)data forPasteboardType:(NSString *)pasteboardType;
- (void)setValue:(id)value forPasteboardType:(NSString *)pasteboardType;
- (void)addItems:(NSArray<NSDictionary<NSString *, id> *> *)items;

@end

NS_ASSUME_NONNULL_END

#endif
