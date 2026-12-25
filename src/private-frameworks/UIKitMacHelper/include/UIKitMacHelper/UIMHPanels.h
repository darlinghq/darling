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
/*
 * The native panels of a Mac Catalyst process: open and save panels, the colour
 * and font panels, menus and opening a file in another
 * application.  Like UIKitMacHelper.h this carries only Foundation and
 * CoreGraphics types, and the names are Darling's own.
 */
#ifndef UIKITMACHELPER_UIMHPANELS_H
#define UIKITMACHELPER_UIMHPANELS_H

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>

NS_ASSUME_NONNULL_BEGIN

/* Every method is called on the main thread, and calls its block there once. */
@interface UIMHPanels : NSObject

/* A nil or empty types list allows any file.  Types are filename extensions.
 * The block receives nil when the user cancels. */
+ (void)chooseFilesWithExtensions:(nullable NSArray<NSString *> *)extensions
                      directories:(BOOL)directories
                         multiple:(BOOL)multiple
                        directory:(nullable NSURL *)directory
                       showHidden:(BOOL)showHidden
                       completion:(void (^)(NSArray<NSURL *> * _Nullable urls))completion;

/* A save panel proposing name. */
+ (void)chooseDestinationForName:(NSString *)name
                       directory:(nullable NSURL *)directory
                      completion:(void (^)(NSURL * _Nullable url))completion;

/* The shared colour panel.  changed is called for every new colour while the
 * panel is up, closed when the user closes it. */
+ (void)showColorPanelWithColor:(nullable CGColorRef)color
                     showsAlpha:(BOOL)showsAlpha
                        changed:(void (^)(CGColorRef color))changed
                         closed:(void (^)(void))closed;
+ (void)closeColorPanel;

/* The shared font panel. */
+ (void)showFontPanelWithName:(nullable NSString *)name
                         size:(CGFloat)size
                      changed:(void (^)(NSString *name, CGFloat size))changed
                       closed:(void (^)(void))closed;
+ (void)closeFontPanel;

/* A menu at rect (points from the top-left of the key window's content), or at
 * the pointer when rect is null.  A title of @"-" is a separator.  The block
 * receives the chosen index, or NSNotFound when the menu is dismissed. */
+ (void)showMenuWithTitles:(NSArray<NSString *> *)titles
                    atRect:(CGRect)rect
                completion:(void (^)(NSUInteger index))completion;

/* Opens url in the user's default application. */
+ (BOOL)openURL:(NSURL *)url;
/* Selects url in the file manager. */
+ (void)revealURL:(NSURL *)url;

@end

NS_ASSUME_NONNULL_END

#endif
