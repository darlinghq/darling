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
// macOS only: these headers use AppKit types.
#import <AppKit/NSImage.h>
#import <AppKit/NSView.h>
#import <MapKit/MKAnnotation.h>

NS_ASSUME_NONNULL_BEGIN

// Only part of the class. Members that are missing are forwarded to the stub:
// they return 0, or garbage for floating-point and struct results. Nothing is
// drawn, the image included.
@interface MKAnnotationView : NSView
{
@private
    id<MKAnnotation> _annotation;
    NSString *_reuseIdentifier;
    NSImage *_image;
    CGPoint _centerOffset;
    CGPoint _calloutOffset;
    BOOL _enabled;
}

- (instancetype)initWithAnnotation:(nullable id<MKAnnotation>)annotation reuseIdentifier:(nullable NSString *)reuseIdentifier;

@property (nonatomic, strong, nullable) id<MKAnnotation> annotation;
@property (nonatomic, readonly, nullable) NSString *reuseIdentifier;
@property (nonatomic, getter=isEnabled) BOOL enabled;
// Setting an image gives the view's frame its size.
@property (nonatomic, strong, nullable) NSImage *image;
@property (nonatomic) CGPoint centerOffset;
@property (nonatomic) CGPoint calloutOffset;

@end

NS_ASSUME_NONNULL_END

#endif
