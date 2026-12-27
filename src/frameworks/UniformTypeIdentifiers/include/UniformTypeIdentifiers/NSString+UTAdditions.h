/*
 This file is part of Darling.

 Copyright (C) 2023 Darling Team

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

#include <Foundation/Foundation.h>

@class UTType;

NS_ASSUME_NONNULL_BEGIN

// Refined for Swift: the overlay declares these names with its own UTType.
@interface NSString (UTAdditions)

- (NSString *)stringByAppendingPathComponent:(NSString *)partialName conformingToType:(UTType *)contentType NS_REFINED_FOR_SWIFT;
- (NSString *)stringByAppendingPathExtensionForType:(UTType *)contentType NS_REFINED_FOR_SWIFT;

@end

NS_ASSUME_NONNULL_END
