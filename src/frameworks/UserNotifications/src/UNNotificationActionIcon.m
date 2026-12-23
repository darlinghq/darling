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

#import <UserNotifications/UNNotificationActionIcon.h>

@implementation UNNotificationActionIcon

+ (BOOL)supportsSecureCoding
{
    return YES;
}

+ (instancetype)iconWithImageName:(NSString *)imageName system:(BOOL)systemImage
{
    UNNotificationActionIcon *icon = [[self alloc] init];
    icon->_imageName = [imageName copy];
    icon->_systemImage = systemImage;
    return [icon autorelease];
}

+ (instancetype)iconWithSystemImageName:(NSString *)systemImageName
{
    return [self iconWithImageName:systemImageName system:YES];
}

+ (instancetype)iconWithTemplateImageName:(NSString *)templateImageName
{
    return [self iconWithImageName:templateImageName system:NO];
}

- (void)dealloc
{
    [_imageName release];
    [super dealloc];
}

- (id)copyWithZone:(NSZone *)zone
{
    return [self retain];
}

// GUESS: the archive keys; archives are not exchanged with macOS.
- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeObject:_imageName forKey:@"imageName"];
    [coder encodeBool:_systemImage forKey:@"systemImage"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    self = [super init];
    if (self) {
        _imageName = [[coder decodeObjectOfClass:[NSString class] forKey:@"imageName"] copy];
        _systemImage = [coder decodeBoolForKey:@"systemImage"];
    }
    return self;
}

@end
