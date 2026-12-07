/*
 This file is part of Darling.

 Copyright (C) 2023 Darling Team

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

#include <Foundation/Foundation.h>

@class NSColor;

@interface SCNLight : NSObject
{
    NSString *_type;
    NSString *_name;
    NSColor *_color;
    CGFloat _intensity;
    CGFloat _temperature;
    BOOL _castsShadow;
}

@property (nonatomic, copy) NSString *type;
@property (nonatomic, copy) NSString *name;
@property (nonatomic, retain) NSColor *color;
@property (nonatomic) CGFloat intensity;
@property (nonatomic) CGFloat temperature;
@property (nonatomic) BOOL castsShadow;

@end
