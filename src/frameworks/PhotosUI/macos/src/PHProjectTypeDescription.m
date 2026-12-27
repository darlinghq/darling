/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

#import <PhotosUI/PHProjectTypeDescription.h>

PHProjectType const PHProjectTypeUndefined = @"PHProjectTypeUndefined";

PHProjectCategory const PHProjectCategoryBook = @"book";
PHProjectCategory const PHProjectCategoryCalendar = @"calendar";
PHProjectCategory const PHProjectCategoryCard = @"card";
PHProjectCategory const PHProjectCategoryPrints = @"prints";
PHProjectCategory const PHProjectCategorySlideshow = @"slideshow";
PHProjectCategory const PHProjectCategoryWallDecor = @"walldecor";
PHProjectCategory const PHProjectCategoryOther = @"other";
PHProjectCategory const PHProjectCategoryUndefined = @"undefined";

@implementation PHProjectTypeDescription

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (instancetype)initWithProjectType:(PHProjectType)projectType title:(NSString *)title description:(NSString *)description
    image:(NSImage *)image subtypeDescriptions:(NSArray<PHProjectTypeDescription *> *)subtypes
{
    if ((self = [super init])) {
        _projectType = [projectType copy];
        _localizedTitle = [title copy];
        _localizedDescription = [description copy];
        _image = [image copy];
        _subtypeDescriptions = [subtypes copy] ?: @[];
        _canProvideSubtypes = _subtypeDescriptions.count > 0;
    }
    return self;
}

- (instancetype)initWithProjectType:(PHProjectType)projectType title:(NSString *)title
    attributedDescription:(NSAttributedString *)description image:(NSImage *)image
    subtypeDescriptions:(NSArray<PHProjectTypeDescription *> *)subtypes
{
    if ((self = [super init])) {
        _projectType = [projectType copy];
        _localizedTitle = [title copy];
        _localizedAttributedDescription = [description copy];
        _image = [image copy];
        _subtypeDescriptions = [subtypes copy] ?: @[];
        _canProvideSubtypes = _subtypeDescriptions.count > 0;
    }
    return self;
}

- (instancetype)initWithProjectType:(PHProjectType)projectType title:(NSString *)title description:(NSString *)description
    image:(NSImage *)image canProvideSubtypes:(BOOL)canProvideSubtypes
{
    if ((self = [super init])) {
        _projectType = [projectType copy];
        _localizedTitle = [title copy];
        _localizedDescription = [description copy];
        _image = [image copy];
        _subtypeDescriptions = @[];
        _canProvideSubtypes = canProvideSubtypes;
    }
    return self;
}

- (instancetype)initWithProjectType:(PHProjectType)projectType title:(NSString *)title
    attributedDescription:(NSAttributedString *)description image:(NSImage *)image
    canProvideSubtypes:(BOOL)canProvideSubtypes
{
    if ((self = [super init])) {
        _projectType = [projectType copy];
        _localizedTitle = [title copy];
        _localizedAttributedDescription = [description copy];
        _image = [image copy];
        _subtypeDescriptions = @[];
        _canProvideSubtypes = canProvideSubtypes;
    }
    return self;
}

- (instancetype)initWithProjectType:(PHProjectType)projectType title:(NSString *)title description:(NSString *)description
    image:(NSImage *)image
{
    return [self initWithProjectType:projectType title:title description:description image:image subtypeDescriptions:@[]];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    if ((self = [super init])) {
        _projectType = [coder decodeObjectOfClass:NSString.class forKey:@"projectType"];
        _localizedTitle = [coder decodeObjectOfClass:NSString.class forKey:@"localizedTitle"];
        _localizedDescription = [coder decodeObjectOfClass:NSString.class forKey:@"localizedDescription"];
        _localizedAttributedDescription = [coder decodeObjectOfClass:NSAttributedString.class
                                                              forKey:@"localizedAttributedDescription"];
        _image = [coder decodeObjectOfClass:NSImage.class forKey:@"image"];
        _subtypeDescriptions = [coder decodeObjectOfClasses:[NSSet setWithObjects:NSArray.class, PHProjectTypeDescription.class, nil]
                                                     forKey:@"subtypeDescriptions"] ?: @[];
        _canProvideSubtypes = [coder decodeBoolForKey:@"canProvideSubtypes"];
    }
    return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeObject:_projectType forKey:@"projectType"];
    [coder encodeObject:_localizedTitle forKey:@"localizedTitle"];
    [coder encodeObject:_localizedDescription forKey:@"localizedDescription"];
    [coder encodeObject:_localizedAttributedDescription forKey:@"localizedAttributedDescription"];
    [coder encodeObject:_image forKey:@"image"];
    [coder encodeObject:_subtypeDescriptions forKey:@"subtypeDescriptions"];
    [coder encodeBool:_canProvideSubtypes forKey:@"canProvideSubtypes"];
}

@end
