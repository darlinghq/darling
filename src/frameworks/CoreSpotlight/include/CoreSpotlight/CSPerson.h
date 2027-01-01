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

#ifndef _CORESPOTLIGHT_CSPERSON_H_
#define _CORESPOTLIGHT_CSPERSON_H_

#import <CoreSpotlight/CSBase.h>

NS_ASSUME_NONNULL_BEGIN

API_AVAILABLE(macos(10.13), ios(9.0)) CS_TVOS_UNAVAILABLE
@interface CSPerson : NSObject <NSSecureCoding, NSCopying>
{
@private
    NSString *_displayName;
    NSArray<NSString *> *_handles;
    NSString *_handleIdentifier;
    NSString *_contactIdentifier;
}

- (instancetype)initWithDisplayName:(nullable NSString *)displayName
                            handles:(NSArray<NSString *> *)handles
                   handleIdentifier:(NSString *)handleIdentifier;

@property (readonly, nullable) NSString *displayName;
@property (readonly) NSArray<NSString *> *handles;
@property (readonly) NSString *handleIdentifier;
@property (copy, nullable) NSString *contactIdentifier;

@end

NS_ASSUME_NONNULL_END

#endif /* _CORESPOTLIGHT_CSPERSON_H_ */
