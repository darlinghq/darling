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

#import <Foundation/Foundation.h>

FOUNDATION_EXPORT NSString * const VNErrorDomain;

// Numbers and availability: macOS SDK, Vision/VNError.h.
typedef NS_ENUM(NSInteger, VNErrorCode) {
    VNErrorTuriCoreErrorCode = -1,
    VNErrorOK = 0,
    VNErrorRequestCancelled = 1,
    VNErrorInvalidFormat = 2,
    VNErrorOperationFailed = 3,
    VNErrorOutOfBoundsError = 4,
    VNErrorInvalidOption = 5,
    VNErrorIOError = 6,
    VNErrorMissingOption = 7,
    VNErrorNotImplemented = 8,
    VNErrorInternalError = 9,
    VNErrorOutOfMemory = 10,
    VNErrorUnknownError = 11,
    VNErrorInvalidOperation = 12,
    VNErrorInvalidImage = 13,
    VNErrorInvalidArgument = 14,
    VNErrorInvalidModel = 15,
    VNErrorUnsupportedRevision API_AVAILABLE(macos(10.14), ios(12.0), tvos(12.0)) = 16,
    VNErrorDataUnavailable API_AVAILABLE(macos(10.15), ios(13.0), tvos(13.0)) = 17,
    VNErrorTimeStampNotFound API_AVAILABLE(macos(11.0), ios(14.0), tvos(14.0)) = 18,
    VNErrorUnsupportedRequest API_AVAILABLE(macos(12.0), ios(15.0), tvos(15.0)) = 19,
    VNErrorTimeout API_AVAILABLE(macos(13.0), ios(16.0), tvos(16.0)) = 20,
    VNErrorUnsupportedComputeStage API_AVAILABLE(macos(14.0), ios(17.0), tvos(17.0)) = 21,
    VNErrorUnsupportedComputeDevice API_AVAILABLE(macos(14.0), ios(17.0), tvos(17.0)) = 22,
};

@interface VNError : NSObject

@end
