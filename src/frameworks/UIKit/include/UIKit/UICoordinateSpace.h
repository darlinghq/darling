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
#ifndef UIKIT_UICOORDINATESPACE_H
#define UIKIT_UICOORDINATESPACE_H

#import <UIKit/UIView.h>

NS_ASSUME_NONNULL_BEGIN

/* A coordinate system that points and rectangles can be converted between.
 * UIView and UIScreen's coordinate spaces conform. */
@protocol UICoordinateSpace <NSObject>
@property (nonatomic, readonly) CGRect bounds;
- (CGPoint)convertPoint:(CGPoint)point toCoordinateSpace:(id<UICoordinateSpace>)coordinateSpace;
- (CGPoint)convertPoint:(CGPoint)point fromCoordinateSpace:(id<UICoordinateSpace>)coordinateSpace;
- (CGRect)convertRect:(CGRect)rect toCoordinateSpace:(id<UICoordinateSpace>)coordinateSpace;
- (CGRect)convertRect:(CGRect)rect fromCoordinateSpace:(id<UICoordinateSpace>)coordinateSpace;
@end

@interface UIView (UICoordinateSpace) <UICoordinateSpace>
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UICOORDINATESPACE_H */
