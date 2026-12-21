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

#ifndef _EXECUTIONPOLICY_EPERRORS_H_
#define _EXECUTIONPOLICY_EPERRORS_H_

#import <Foundation/Foundation.h>

#ifndef EP_EXPORT
    #define EP_EXPORT __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

NS_ASSUME_NONNULL_BEGIN

EP_EXPORT extern NSErrorDomain const EPErrorDomain;

typedef NS_ERROR_ENUM(EPErrorDomain, EPError) {
    EPErrorGeneric = 1,
    EPErrorNotADeveloperTool = 2,
};

NS_ASSUME_NONNULL_END

#ifdef __cplusplus
}
#endif

#endif /* _EXECUTIONPOLICY_EPERRORS_H_ */
