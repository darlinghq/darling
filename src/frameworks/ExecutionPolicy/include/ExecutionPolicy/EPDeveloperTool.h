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

#ifndef _EXECUTIONPOLICY_EPDEVELOPERTOOL_H_
#define _EXECUTIONPOLICY_EPDEVELOPERTOOL_H_

#import <Foundation/Foundation.h>

#ifndef EP_EXPORT
    #define EP_EXPORT __attribute__((visibility("default")))
#endif

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, EPDeveloperToolStatus) {
    EPDeveloperToolStatusNotDetermined = 0,
    EPDeveloperToolStatusRestricted,
    EPDeveloperToolStatusDenied,
    EPDeveloperToolStatusAuthorized,
};

EP_EXPORT
@interface EPDeveloperTool : NSObject {
@private
}

- (instancetype)init;
@property (readonly) EPDeveloperToolStatus authorizationStatus;
- (void)requestDeveloperToolAccessWithCompletionHandler:(void (^)(BOOL granted))handler;

@end

NS_ASSUME_NONNULL_END

#endif /* _EXECUTIONPOLICY_EPDEVELOPERTOOL_H_ */
