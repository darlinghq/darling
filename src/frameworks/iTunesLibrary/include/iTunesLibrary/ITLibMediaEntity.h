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

extern NSString * const ITLibMediaEntityPropertyPersistentID;

API_AVAILABLE(macos(10.13))
@interface ITLibMediaEntity : NSObject

- (nullable id)valueForProperty:(nonnull NSString *)property;
- (void)enumerateValuesForProperties:(nullable NSSet<NSString *> *)properties
    usingBlock:(void (^ _Nonnull)(NSString * _Nonnull property, id _Nonnull value, BOOL * _Nonnull stop))block;
- (void)enumerateValuesExceptForProperties:(nullable NSSet<NSString *> *)properties
    usingBlock:(void (^ _Nonnull)(NSString * _Nonnull property, id _Nonnull value, BOOL * _Nonnull stop))block;

@end
