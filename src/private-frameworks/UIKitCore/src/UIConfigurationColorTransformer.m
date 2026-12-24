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


#import <UIKit/UIColor.h>
#import <UIKit/UIColorSystem.h>
#import <UIKit/UIConfigurationColorTransformer.h>

static UIColor *grayscaleColor(UIColor *color)
{
	CGFloat r, g, b, a;
	if (![color getRed:&r green:&g blue:&b alpha:&a])
		return color;
	return [UIColor colorWithWhite:0.2126 * r + 0.7152 * g + 0.0722 * b alpha:a];
}

const UIConfigurationColorTransformer UIConfigurationColorTransformerGrayscale = ^UIColor *(UIColor *color) {
	return grayscaleColor(color);
};

/* The system's preferred tint takes the place of the input colour. */
const UIConfigurationColorTransformer UIConfigurationColorTransformerPreferredTint = ^UIColor *(UIColor *color) {
	return [UIColor tintColor];
};

const UIConfigurationColorTransformer UIConfigurationColorTransformerMonochromeTint = ^UIColor *(UIColor *color) {
	return grayscaleColor([UIColor tintColor]);
};
