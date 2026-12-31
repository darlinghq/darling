/* Copyright (C) 2026 Lubos Dolezel

This file is part of Darling.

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

/* The colors that differ on iOS from UIColorSystemValues.h, light and dark; any other has the value given there.
 * The gray is from Apple's Human Interface Guidelines ("iOS, iPadOS system gray colors"):
 * https://developer.apple.com/design/human-interface-guidelines/color
 * The rest was published for iOS 13: https://noahgilmore.com/blog/dark-mode-uicolor-compatibility/
 * GUESS: later versions of iOS have the same.  The alphas are those of the article, times 255 and rounded. */
IOS_COLOR(systemGrayColor, { 142, 142, 147, 255 }, { 142, 142, 147, 255 })
IOS_COLOR(labelColor, { 0, 0, 0, 255 }, { 255, 255, 255, 255 })
IOS_COLOR(secondaryLabelColor, { 60, 60, 67, 153 }, { 235, 235, 245, 153 })
IOS_COLOR(tertiaryLabelColor, { 60, 60, 67, 77 }, { 235, 235, 245, 77 })
IOS_COLOR(quaternaryLabelColor, { 60, 60, 67, 46 }, { 235, 235, 245, 46 })
IOS_COLOR(placeholderTextColor, { 60, 60, 67, 77 }, { 235, 235, 245, 77 })
IOS_COLOR(separatorColor, { 60, 60, 67, 74 }, { 84, 84, 88, 153 })
IOS_COLOR(opaqueSeparatorColor, { 198, 198, 200, 255 }, { 56, 56, 58, 255 })
IOS_COLOR(systemBackgroundColor, { 255, 255, 255, 255 }, { 0, 0, 0, 255 })
IOS_COLOR(secondarySystemBackgroundColor, { 242, 242, 247, 255 }, { 28, 28, 30, 255 })
IOS_COLOR(tertiarySystemBackgroundColor, { 255, 255, 255, 255 }, { 44, 44, 46, 255 })
IOS_COLOR(systemGroupedBackgroundColor, { 242, 242, 247, 255 }, { 0, 0, 0, 255 })
IOS_COLOR(secondarySystemGroupedBackgroundColor, { 255, 255, 255, 255 }, { 28, 28, 30, 255 })
IOS_COLOR(tertiarySystemGroupedBackgroundColor, { 242, 242, 247, 255 }, { 44, 44, 46, 255 })
