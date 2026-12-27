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
/* The Info.plist interface of an application (UIApplicationStoryboard.m). */
#ifndef UIKITCORE_UIAPPLICATIONSTORYBOARD_H
#define UIKITCORE_UIAPPLICATIONSTORYBOARD_H

#import <UIKit/UIKit.h>

NS_ASSUME_NONNULL_BEGIN

/* NSMainNibFile and UIMainStoryboardFile, before willFinishLaunching. */
void UIApplicationLoadMainInterface(UIApplication *application);
/* Shows the main storyboard's window, after didFinishLaunching. */
void UIApplicationShowMainInterface(UIApplication *application);
/* The storyboard of a scene manifest entry (UISceneStoryboardFile). */
UIStoryboard *_Nullable UISceneStoryboardForManifestEntry(NSDictionary *entry);
/* Creates the window of a scene whose configuration has a storyboard, with
 * the initial controller as root, and gives it to the scene delegate. */
UIWindow *_Nullable UISceneInstallStoryboard(UIScene *scene, UISceneConfiguration *configuration);

NS_ASSUME_NONNULL_END

#endif
