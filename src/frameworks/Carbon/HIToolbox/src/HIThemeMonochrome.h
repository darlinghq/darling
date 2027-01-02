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

#ifndef HITHEMEMONOCHROME_H
#define HITHEMEMONOCHROME_H

// The monochrome form of the theme: what the standard controls look like where IsThemeInColor() is false (a port of
// one bit, which has black and white only). The Control Manager uses it for the controls of a window whose port is such
// a port; HITheme's colors would turn to white there (a light gray has white as its nearest of the two).

#include <HIToolbox/HITheme.h>

// A scroll bar kind of HIThemeTrackDrawInfo that only the Control Manager passes: the scroll bar of the monochrome form.
// Its arrows are at both ends and as long as the bar is thick, its thumb is a square as thick as the bar, or as long a part of the track as
// the view is of all when the bar has a view size, the track
// between the arrows is a 50% gray pattern while the bar is active; an inactive bar is its outline only. Every HITheme
// track call (drawing, parts, hit testing, thumb positions) takes it, so that what is drawn is what is hit.
#define kHIThemeMonochromeScrollBar ((ThemeTrackKind) 0x7F00)

// An attribute of HIThemeTrackDrawInfo that only the Control Manager passes, for a port with a colour table (8 bits or less): the
// body of the scroll bar is the lightest gray of the standard colour table, EEEEEE. Its gradient would become bands of the
// nearest colours of the table, among them colours that the program animates.
#define kHIThemeTrackIndexedColors ((ThemeTrackAttributes) 0x8000)

// Draws a push button, check box, radio button or pop-up button of the monochrome form in its bounds and gives the
// rectangle of its title. paramErr for the other kinds.
OSStatus _HIThemeDrawMonochromeButton(const HIRect *inBounds, const HIThemeButtonDrawInfo *inDrawInfo, CGContextRef inContext, HIRect *outLabelRect);

// Dims what is drawn in a rectangle the way a dimmed control of the monochrome form looks: every other pixel (the
// white ones of the 50% gray pattern) is made white.
void _HIThemeDimMonochrome(CGContextRef inContext, const HIRect *inRect);

#endif
