// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// The classes of the Mac Catalyst OnBoardingKit, for the screens that introduce an application. What they inherit works;
// the methods of their own are not known, so there are none. PROVENANCE.md has the sources.

#import <UIKit/UIKit.h>

// The buttons below the text of a page.
//
// QUIRK: +buttonWithType: returns them ready for constraints, unlike other buttons; -initWithFrame: does not. The bold one asks
// for the same height with every title and font, but -sizeThatFits: does not know about that. Evidence: black-box observation
// with the public API on macOS 26.7.3 (tier 2). Test: tests/src/onboardingkit_catalyst.m.

@interface OBBoldTrayButton : UIButton
@end

@implementation OBBoldTrayButton
+ (instancetype)buttonWithType:(UIButtonType)type
{
	OBBoldTrayButton *button = [super buttonWithType:type];
	button.translatesAutoresizingMaskIntoConstraints = NO;
	return button;
}

- (CGSize)intrinsicContentSize
{
	return CGSizeMake([super intrinsicContentSize].width, 46.44);
}
@end

@interface OBLinkTrayButton : UIButton
@end

@implementation OBLinkTrayButton
+ (instancetype)buttonWithType:(UIButtonType)type
{
	OBLinkTrayButton *button = [super buttonWithType:type];
	button.translatesAutoresizingMaskIntoConstraints = NO;
	return button;
}
@end

@interface OBBulletedListItemLinkButton : UIButton
@end

@implementation OBBulletedListItemLinkButton
@end

@interface OBNavigationController : UINavigationController
@end

@implementation OBNavigationController
@end

@interface OBWelcomeController : UIViewController
@end

@implementation OBWelcomeController
@end

@interface OBTableWelcomeController : OBWelcomeController
@end

@implementation OBTableWelcomeController
@end

@interface OBPrivacySplashController : OBWelcomeController
@end

@implementation OBPrivacySplashController
@end

@interface OBPrivacyLinkController : UIViewController
@end

@implementation OBPrivacyLinkController
@end

@interface OBPrivacyPresenter : NSObject
@end

@implementation OBPrivacyPresenter
@end

@interface OBPrivacyFlow : NSObject
@end

@implementation OBPrivacyFlow
@end

@interface OBBundle : NSObject
@end

@implementation OBBundle
@end
