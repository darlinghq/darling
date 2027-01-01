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
 * The interface an application declares in its Info.plist: a main nib
 * (NSMainNibFile, owned by the application object), a main storyboard
 * (UIMainStoryboardFile) for applications without scenes, and a storyboard
 * per scene configuration (UISceneStoryboardFile).  As documented for the
 * launch sequence, the main interface is loaded before
 * application:willFinishLaunchingWithOptions:, and a storyboard's window is
 * shown after application:didFinishLaunchingWithOptions:; a scene's window
 * is created before scene:willConnectToSession:options: and shown after it.
 */
#import "UIKitPrivate.h"
#import "UINibLoadingPrivate.h"
#import "UIApplicationStoryboard.h"
#import <objc/runtime.h>

static char kStoryboardWindowKey;

static NSString *infoString(NSString *key)
{
	id value = [[NSBundle mainBundle] objectForInfoDictionaryKey:key];
	return [value isKindOfClass:[NSString class]] && [value length] > 0 ? value : nil;
}

/* A storyboard or nib the Info.plist names but the bundle lacks raises, as
 * UIStoryboard and UINib do for any caller. */
static UIStoryboard *storyboardNamed(NSString *name)
{
	return name != nil ? [UIStoryboard storyboardWithName:name bundle:[NSBundle mainBundle]] : nil;
}

/* The delegate's window when it has one, else a new window it is given. */
static UIWindow *windowForDelegate(id delegate, UIWindow *(^make)(void))
{
	UIWindow *window = nil;
	if ([delegate respondsToSelector:@selector(window)])
		window = [delegate window];
	if (window == nil) {
		window = make();
		if ([delegate respondsToSelector:@selector(setWindow:)])
			[delegate setWindow:window];
	}
	return window;
}

void UIApplicationLoadMainInterface(UIApplication *application)
{
	NSString *nibName = infoString(@"NSMainNibFile");
	if (nibName != nil)
		[[NSBundle mainBundle] loadNibNamed:nibName owner:application options:nil];

	UIStoryboard *storyboard = storyboardNamed(infoString(@"UIMainStoryboardFile"));
	UIViewController *root = [storyboard instantiateInitialViewController];
	if (root == nil)
		return;
	UIWindow *window = windowForDelegate([application delegate], ^UIWindow *{
		return [[UIWindow alloc] initWithFrame:[[UIScreen mainScreen] bounds]];
	});
	[window setRootViewController:root];
	objc_setAssociatedObject(application, &kStoryboardWindowKey, window, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

void UIApplicationShowMainInterface(UIApplication *application)
{
	UIWindow *window = objc_getAssociatedObject(application, &kStoryboardWindowKey);
	objc_setAssociatedObject(application, &kStoryboardWindowKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	if (window != nil && ![window isKeyWindow])
		[window makeKeyAndVisible];
}

UIStoryboard *UISceneStoryboardForManifestEntry(NSDictionary *entry)
{
	NSString *name = [entry objectForKey:@"UISceneStoryboardFile"];
	return [name isKindOfClass:[NSString class]] ? storyboardNamed(name) : nil;
}

UIWindow *UISceneInstallStoryboard(UIScene *scene, UISceneConfiguration *configuration)
{
	UIStoryboard *storyboard = [configuration storyboard];
	if (storyboard == nil || ![scene isKindOfClass:[UIWindowScene class]])
		return nil;
	UIViewController *root = [storyboard instantiateInitialViewController];
	if (root == nil)
		return nil;
	UIWindow *window = windowForDelegate([scene delegate], ^UIWindow *{
		return [[UIWindow alloc] initWithWindowScene:(UIWindowScene *)scene];
	});
	[window setRootViewController:root];
	return window;
}
