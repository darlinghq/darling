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

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <CoreUI/CUINamedLookup.h>

@interface CUINamedColor : CUINamedLookup {
@private
    CGColorRef _cgColor;
    NSString *_systemColorName;
    BOOL _substituteWithSystemColor;
    NSString *_appearance;
}

@property (readonly) CGColorRef cgColor;
@property (readonly, copy) NSString *systemColorName;
@property (readonly) BOOL substituteWithSystemColor;
@property (readonly, copy) NSString *appearance;

- (instancetype)initWithName:(NSString *)name
                     cgColor:(CGColorRef)cgColor
             systemColorName:(NSString *)systemColorName
   substituteWithSystemColor:(BOOL)substituteWithSystemColor
                  appearance:(NSString *)appearance;

@end
