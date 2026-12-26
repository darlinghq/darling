// CFLAGS: -framework Foundation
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
/* Constants that applications bind in UIKit without a public declaration, as on macOS 26.7.3.  Looked up at run time:
 * UIKit is an iOSSupport framework. */
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <objc/message.h>
#include <dlfcn.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures;

static const void *find(const char *name)
{
	const void *address = dlsym(RTLD_DEFAULT, name);
	if (address == NULL) {
		printf("FAIL: no %s\n", name);
		failures++;
	}
	return address;
}

static void checkString(const char *name, const char *expected)
{
	NSString *const __unsafe_unretained *value = (NSString *const __unsafe_unretained *)find(name);
	if (value != NULL && strcmp([*value UTF8String] ?: "(nil)", expected) != 0) {
		printf("FAIL: %s is %s\n", name, [*value UTF8String]);
		failures++;
	}
}

static void checkBytes(const char *name, const void *expected, size_t size)
{
	const void *value = find(name);
	if (value != NULL && memcmp(value, expected, size) != 0) {
		printf("FAIL: %s has another value\n", name);
		failures++;
	}
}

#define CHECK_VALUE(name, type, ...) \
	do { const type expected[] = {__VA_ARGS__}; checkBytes(name, expected, sizeof(expected)); } while (0)

/* Constants whose value is their name. */
static const char *const names[] = {
	"_UIApplicationDeactivationReasonUserInfoKey",
	"_UIApplicationDidRemoveDeactivationReasonNotification",
	"UIApplicationSuspendedNotification",
	"_UIApplicationWillAddDeactivationReasonNotification",
	"_UIApplicationWillReopenNotification",
	"UIKeyboardPrivateWillHideNotification",
	"UIKeyboardPrivateWillShowNotification",
	"UIKeyboardRenderDidFinishNotification",
	"UIPresentationControllerDismissalTransitionDidEndCompletedKey",
	"UIPresentationControllerDismissalTransitionDidEndNotification",
	"UIPresentationControllerDismissalTransitionWillBeginNotification",
	"UIPresentationControllerPresentationTransitionDidEndCompletedKey",
	"UIPresentationControllerPresentationTransitionDidEndNotification",
	"UIPresentationControllerPresentationTransitionWillBeginNotification",
	"_UISBHSMainHostWindowDidEndLiveResizeNotification",
	"_UISBHSMainHostWindowDidStartLiveResizeNotification",
	"_UISceneConnectionOptionsSourceApplicationKey",
	"_UIScrollViewDidEndDeceleratingNotification",
	"_UIUHASMainHostWindowDidBecomeFrontmostNotification",
	"_UIUHASMainHostWindowDidBecomeOccludedNotification",
	"_UIUHASMainHostWindowDidBecomeVisibleNotification",
	"_UIUHASMainHostWindowDidLoseFrontmostNotification",
	"UIWindowDidRotateNotification",
	"_UIWindowSceneDidBecomeVisibleNotification",
};

static const char *const values[][2] = {
	{"_UIActivityItemsConfigurationInteractionServicesMenu", "servicesMenu"},
	{"_UIActivityItemsConfigurationInteractionShare", "share"},
	{"_UICollectionViewListLayoutElementKindSectionFooter", "UICollectionViewListLayoutElementKindSectionFooter"},
	{"_UICollectionViewListLayoutElementKindSectionHeader", "UICollectionViewListLayoutElementKindSectionHeader"},
	{"UIFontDescriptorTextStyleCaption1", "UICTFontTextStyleCaption1"},
	{"UIFontDescriptorTextStyleSubheadline", "UICTFontTextStyleSubhead"},
	{"UIFontTextStyleFootnote1", "UICTFontTextStyleFootnote"},
	{"UIFontTextStyleFootnote2", "UICTFontTextStyleFootnote2"},
	{"UIFontTextStyleHeadline1", "UICTFontTextStyleHeadline1"},
	{"UIFontTextStyleSection1", "UICTFontTextStyleSection1"},
	{"UIFontTextStyleSection2", "UICTFontTextStyleSection2"},
	{"UIFontTextStyleSection3", "UICTFontTextStyleSection3"},
	{"UIFontTextStyleSubhead", "UICTFontTextStyleSubhead"},
	{"UIFontTextStyleSubheadline1", "UICTFontTextStyleSubhead1"},
	{"UIFontTextStyleSubheadline2", "UICTFontTextStyleSubhead2"},
	{"UIFontTextStyleSubtitle", "UICTFontTextStyleSubtitle"},
	{"UIFontTextStyleSubtitle1", "UICTFontTextStyleSubtitle1"},
	{"UIFontTextStyleSubtitle2", "UICTFontTextStyleSubtitle2"},
	{"UIFontTextStyleSubtitle3", "UICTFontTextStyleSubtitle3"},
	{"UIFontTextStyleTitle0", "UICTFontTextStyleTitle0"},
	{"UIFontTextStyleTitle4", "UICTFontTextStyleTitle4"},
	{"UIFontTextStyleTitle5", "UICTFontTextStyleTitle5"},
	{"_UIImagePickerControllerUserDidRejectItemNotification", "_UIImagePickerControllerUserDidRejectItem"},
	{"UITextFormattingViewControllerBlockquoteComponentKey", "UITextFormattingViewControllerBlockquoteComponent"},
	{"_UISceneDidCompleteSystemSnapshotSequence", "UISceneDidCompleteSystemSnapshotSequence"},
	{"_UISceneWillBeginSystemSnapshotSequence", "UISceneWillBeginSystemSnapshotSequence"},
	{"_UITextViewportLayoutControllerDidLayoutNotification", "_UITextViewportLayoutControllerDidLayout"},
	{"_UIWindowSceneDidBeginLiveResizeNotification", "UIWindowSceneDidBeginLiveResizeNotification"},
	{"_UIWindowSceneDidEndLiveResizeNotification", "UIWindowSceneDidEndLiveResizeNotification"},
	{"_UIWindowSceneSessionRoleCarPlay", "UIWindowSceneSessionRoleCarPlay"},
	{"_UIWindowSceneSessionTypeCoverSheet", "UIWindowSceneSessionTypeCoverSheet"},
	{"kUINSUserActivityInternalType", "com.apple.uikit.useractivity"},
};

int main(void)
{
	@autoreleasepool {
		if (!dlopen("/System/iOSSupport/System/Library/Frameworks/UIKit.framework/UIKit", RTLD_NOW | RTLD_GLOBAL)) {
			printf("FAIL: dlopen: %s\n", dlerror());
			return 1;
		}
		for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++)
			checkString(names[i], names[i]);
		for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); i++)
			checkString(values[i][0], values[i][1]);

		CHECK_VALUE("UICellAccessoryStandardDimensionDisclosure", CGFloat, -1000);
		CHECK_VALUE("UIHUDWindowLevel", CGFloat, 2200);
		CHECK_VALUE("UIScrollTestParametersLengthAutomatic", CGFloat, CGFLOAT_MAX);
		CHECK_VALUE("_UICollectionViewListLayoutSectionAutomaticDimension", CGFloat, CGFLOAT_MAX);
		CHECK_VALUE("UIImageSymbolSizeMedium", NSInteger, 2);
		CHECK_VALUE("UINavigationItemSearchBarPlacementInlineCenterPreferred", NSInteger, 3);
		CHECK_VALUE("UITableViewDefaultRowHeight", float, 52);
		CHECK_VALUE("UIEdgeInsetsNull", CGFloat, INFINITY, INFINITY, INFINITY, INFINITY);
		CHECK_VALUE("_UICollectionViewListSectionSeparatorInsetHidden", CGFloat, 0, -1000, 0, -1000);
		CHECK_VALUE("UIRectCornerRadiiZero", CGFloat, 0, 0, 0, 0);

		/* Nil until there is an application, then the shared one.  On macOS a program without UIApplicationMain may have
		 * no shared application, so there this can pass with nil on both sides. */
		const id __unsafe_unretained *application = (const id __unsafe_unretained *)find("UIApp");
		if (application != NULL) {
			BOOL none = *application == nil;
			id shared = ((id (*)(id, SEL))objc_msgSend)(NSClassFromString(@"UIApplication"),
				NSSelectorFromString(@"sharedApplication"));
			if (!none || *application != shared) {
				printf("FAIL: UIApp is not the shared application\n");
				failures++;
			}
		}
	}
	printf(failures == 0 ? "PASS\n" : "%d checks failed\n", failures);
	return failures != 0;
}
