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

#import <Photos/PHCloudIdentifier.h>
#import <PhotosUI/PHProjectInfo.h>

static NSSet *ArrayOf(Class itemClass)
{
    return [NSSet setWithObjects:NSArray.class, itemClass, nil];
}

@implementation PHProjectSectionContent

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    if ((self = [super init])) {
        _elements = [coder decodeObjectOfClasses:ArrayOf(PHProjectElement.class) forKey:@"elements"];
        _numberOfColumns = [coder decodeIntegerForKey:@"numberOfColumns"];
        _aspectRatio = [coder decodeDoubleForKey:@"aspectRatio"];
        _cloudAssetIdentifiers = [coder decodeObjectOfClasses:ArrayOf(PHCloudIdentifier.class) forKey:@"cloudAssetIdentifiers"];
        _backgroundColor = [coder decodeObjectOfClass:NSColor.class forKey:@"backgroundColor"];
    }
    return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeObject:_elements forKey:@"elements"];
    [coder encodeInteger:_numberOfColumns forKey:@"numberOfColumns"];
    [coder encodeDouble:_aspectRatio forKey:@"aspectRatio"];
    [coder encodeObject:_cloudAssetIdentifiers forKey:@"cloudAssetIdentifiers"];
    [coder encodeObject:_backgroundColor forKey:@"backgroundColor"];
}

@end

@implementation PHProjectSection

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    if ((self = [super init])) {
        _sectionContents = [coder decodeObjectOfClasses:ArrayOf(PHProjectSectionContent.class) forKey:@"sectionContents"];
        _sectionType = [coder decodeIntegerForKey:@"sectionType"];
        _title = [coder decodeObjectOfClass:NSString.class forKey:@"title"];
        // QUIRK: does not decode without this value. Black-box observation (tier 2), macOS 26.7.3,
        // tests/src/photosui_project.m.
        if (_sectionContents == nil)
            return nil;
    }
    return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeObject:_sectionContents forKey:@"sectionContents"];
    [coder encodeInteger:_sectionType forKey:@"sectionType"];
    [coder encodeObject:_title forKey:@"title"];
}

@end

@implementation PHProjectInfo

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    if ((self = [super init])) {
        _creationSource = [coder decodeIntegerForKey:@"creationSource"];
        _projectType = [coder decodeObjectOfClass:NSString.class forKey:@"projectType"];
        _sections = [coder decodeObjectOfClasses:ArrayOf(PHProjectSection.class) forKey:@"sections"];
        _brandingEnabled = [coder decodeBoolForKey:@"brandingEnabled"];
        _pageNumbersEnabled = [coder decodeBoolForKey:@"pageNumbersEnabled"];
        _productIdentifier = [coder decodeObjectOfClass:NSString.class forKey:@"productIdentifier"];
        _themeIdentifier = [coder decodeObjectOfClass:NSString.class forKey:@"themeIdentifier"];
    }
    return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeInteger:_creationSource forKey:@"creationSource"];
    [coder encodeObject:_projectType forKey:@"projectType"];
    [coder encodeObject:_sections forKey:@"sections"];
    [coder encodeBool:_brandingEnabled forKey:@"brandingEnabled"];
    [coder encodeBool:_pageNumbersEnabled forKey:@"pageNumbersEnabled"];
    [coder encodeObject:_productIdentifier forKey:@"productIdentifier"];
    [coder encodeObject:_themeIdentifier forKey:@"themeIdentifier"];
}

@end
