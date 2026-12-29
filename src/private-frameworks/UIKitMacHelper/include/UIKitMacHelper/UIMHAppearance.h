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
/* The native appearance and symbol artwork, for UIKitCore.  Darling's own
 * names; not Apple's UIKitMacHelper interface. */
#ifndef UIKITMACHELPER_UIMHAPPEARANCE_H
#define UIKITMACHELPER_UIMHAPPEARANCE_H

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>

NS_ASSUME_NONNULL_BEGIN

@interface UIMHAppearance : NSObject
/* Whether the application's effective appearance is a dark one. */
+ (BOOL)isDark;
/* Calls handler on the main thread when that may have changed. */
+ (void)observeChangesWithHandler:(void (^)(void))handler;
/* A system symbol drawn in black on transparency at the given point size and
 * pixel scale; NULL when there is no symbol of that name.  weight and
 * symbolScale are NSFontWeight and NSImageSymbolScale values.  pointDimensions
 * receives the size in points. */
+ (nullable CGImageRef)newImageForSymbolNamed:(NSString *)name pointSize:(CGFloat)pointSize weight:(CGFloat)weight
                                symbolScale:(NSInteger)symbolScale pixelScale:(CGFloat)pixelScale
                            pointDimensions:(CGSize *)pointDimensions CF_RETURNS_RETAINED;
@end

NS_ASSUME_NONNULL_END

#endif
