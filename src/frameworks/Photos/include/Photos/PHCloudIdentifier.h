/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

NS_ASSUME_NONNULL_BEGIN

API_AVAILABLE(macos(10.13))
@interface PHCloudIdentifier : NSObject <NSCopying, NSSecureCoding> {
    NSString *_stringValue;
}
@property (class, nonatomic, retain, readonly) PHCloudIdentifier *notFoundIdentifier
    API_DEPRECATED("No longer supported", macos(10.13, 12.0));
@property (nonatomic, retain, readonly) NSString *stringValue;
- (instancetype)initWithStringValue:(NSString *)stringValue;
@end

NS_ASSUME_NONNULL_END
