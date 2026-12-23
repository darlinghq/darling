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

#ifndef _USERNOTIFICATIONS_UNNOTIFICATIONACTIONICON_H_
#define _USERNOTIFICATIONS_UNNOTIFICATIONACTIONICON_H_

#import <Foundation/Foundation.h>

// Holds the image name an action was given. Nothing on Darling draws it yet.
@interface UNNotificationActionIcon : NSObject <NSCopying, NSSecureCoding> {
    NSString *_imageName;
    BOOL _systemImage;
}

+ (instancetype)iconWithSystemImageName:(NSString *)systemImageName;
+ (instancetype)iconWithTemplateImageName:(NSString *)templateImageName;

@end

#endif
