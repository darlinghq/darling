/*
 This file is part of Darling.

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

#ifndef _SKError_H_
#define _SKError_H_

#import <Foundation/Foundation.h>

// The domain of the errors StoreKit reports (the documented public SKErrorDomain constant).
FOUNDATION_EXPORT NSString *const SKErrorDomain;

// Only the code StoreKit returns here is declared.
// Number: macOS SDK, StoreKit/SKError.h.
typedef NS_ENUM(NSInteger, SKErrorCode) {
    SKErrorStoreProductNotAvailable = 5,
    SKErrorCloudServicePermissionDenied = 6,
};

#endif
