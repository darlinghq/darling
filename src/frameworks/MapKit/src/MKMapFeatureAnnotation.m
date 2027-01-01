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

#import <MapKit/MKMapFeatureAnnotation.h>

@implementation MKIconStyle

@synthesize backgroundColor = _backgroundColor;
@synthesize image = _image;

- (void)dealloc
{
    [_backgroundColor release];
    [_image release];
    [super dealloc];
}

@end

@implementation MKMapFeatureAnnotation

@synthesize coordinate = _coordinate;
@synthesize title = _title;
@synthesize subtitle = _subtitle;
@synthesize featureType = _featureType;
@synthesize iconStyle = _iconStyle;
@synthesize pointOfInterestCategory = _pointOfInterestCategory;

- (void)dealloc
{
    [_title release];
    [_subtitle release];
    [_iconStyle release];
    [_pointOfInterestCategory release];
    [super dealloc];
}

@end
