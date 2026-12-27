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

#ifndef CONTACTS_CNCONTAINER_H
#define CONTACTS_CNCONTAINER_H

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

extern NSString * const CNContainerIdentifierKey API_AVAILABLE(macos(10.11));
extern NSString * const CNContainerNameKey API_AVAILABLE(macos(10.11));
extern NSString * const CNContainerTypeKey API_AVAILABLE(macos(10.11));

typedef NS_ENUM(NSInteger, CNContainerType) {
	CNContainerTypeUnassigned = 0,
	CNContainerTypeLocal,
	CNContainerTypeExchange,
	CNContainerTypeCardDAV,
} API_AVAILABLE(macos(10.11));

API_AVAILABLE(macos(10.11))
@interface CNContainer : NSObject <NSCopying, NSSecureCoding>

@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSString *identifier;
@property (readonly, copy, NS_NONATOMIC_IOSONLY) NSString *name;
@property (readonly, NS_NONATOMIC_IOSONLY) CNContainerType type;

+ (NSPredicate *)predicateForContainersWithIdentifiers:(NSArray<NSString *> *)identifiers;
+ (NSPredicate *)predicateForContainerOfContactWithIdentifier:(NSString *)contactIdentifier;
+ (NSPredicate *)predicateForContainerOfGroupWithIdentifier:(NSString *)groupIdentifier;

@end

NS_ASSUME_NONNULL_END

#endif
