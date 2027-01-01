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

#ifndef _MKAnnotationView_H_
#define _MKAnnotationView_H_

#import <Foundation/Foundation.h>
#import <MapKit/MKPlatformTypes.h>
#import <MapKit/MKAnnotation.h>

NS_ASSUME_NONNULL_BEGIN

// Only part of the class. Members that are missing are forwarded to the stub:
// they return 0, or garbage for floating-point and struct results. The view
// draws its image; there are no callouts.
@interface MKAnnotationView : MKPlatformView
{
@private
    id<MKAnnotation> _annotation;
    NSString *_reuseIdentifier;
    MKPlatformImage *_image;
    CGPoint _centerOffset;
    CGPoint _calloutOffset;
    BOOL _enabled;
    BOOL _selected;
    BOOL _canShowCallout;
}

- (instancetype)initWithAnnotation:(nullable id<MKAnnotation>)annotation reuseIdentifier:(nullable NSString *)reuseIdentifier;

@property (nonatomic, strong, nullable) id<MKAnnotation> annotation;
@property (nonatomic, readonly, nullable) NSString *reuseIdentifier;
@property (nonatomic, getter=isEnabled) BOOL enabled;
@property (nonatomic, getter=isSelected) BOOL selected;
@property (nonatomic) BOOL canShowCallout;
// Setting an image gives the view's frame its size.
@property (nonatomic, strong, nullable) MKPlatformImage *image;
@property (nonatomic) CGPoint centerOffset;
@property (nonatomic) CGPoint calloutOffset;

// The map view calls it when the selection changes.
- (void)setSelected:(BOOL)selected animated:(BOOL)animated;
// The map view calls it before it gives the view to another annotation.
- (void)prepareForReuse;

@end

NS_ASSUME_NONNULL_END

#endif
