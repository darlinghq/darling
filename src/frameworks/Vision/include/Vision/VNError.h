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

// Apple documents the names without values. The domain and the numbers from 3 on, except 8, come from error
// messages that developers quote in public issue trackers, matched to the names by their text. The other documented codes are left out until
// their numbers are known.
typedef NS_ENUM(NSInteger, VNErrorCode) {
    VNErrorOK = 0, // GUESS
    VNErrorRequestCancelled = 1, // GUESS
    VNErrorOperationFailed = 3,
    VNErrorNotImplemented = 8, // GUESS
    VNErrorInternalError = 9,
    VNErrorUnknownError = 11,
    VNErrorInvalidImage = 13,
    VNErrorInvalidModel = 15,
};

@interface VNError : NSObject

@end
