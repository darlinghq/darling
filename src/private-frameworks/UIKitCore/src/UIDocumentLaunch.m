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
 * The launch screen of a document view controller: with launch options and no
 * document, the title, the two actions and the document browser.  The browser
 * is DocumentManager's, above UIKitCore, so it is looked up at run time.
 */
#import "UIKitPrivate.h"
#import <objc/runtime.h>

@interface NSObject (UIKitDocumentCreation)
- (void)_createDocumentWithIntent:(NSString *)intent;
@end

@interface UIDocumentViewController (UIDocumentLaunchPrivate)
- (void)_updateLaunchView;
@end

@implementation UIDocumentViewControllerLaunchOptions {
	UIViewController *_browser;
	NSString *_title;
}

- (instancetype)init
{
	if ((self = [super init])) {
		_background = [UIBackgroundConfiguration clearConfiguration];
		_primaryAction = [[self class] createDocumentActionWithIntent:UIDocumentCreationIntentDefault];
		[_primaryAction setTitle:@"Create Document"];
	}
	return self;
}

- (UIDocumentBrowserViewController *)browserViewController
{
	if (_browser == nil)
		_browser = [[NSClassFromString(@"UIDocumentBrowserViewController") alloc] initForOpeningContentTypes:nil];
	return (id)_browser;
}

- (void)setBrowserViewController:(UIDocumentBrowserViewController *)browser { _browser = (id)browser; }

- (NSString *)title
{
	return _title ?: [[NSBundle mainBundle] objectForInfoDictionaryKey:@"CFBundleName"] ?: @"";
}

- (void)setTitle:(NSString *)title { _title = [title copy]; }

/* The action asks the launch screen it is shown in for its browser. */
+ (UIAction *)createDocumentActionWithIntent:(UIDocumentCreationIntent)intent
{
	return [UIAction actionWithTitle:@"Create Document" image:nil identifier:nil handler:^(UIAction *action) {
		UIResponder *responder = [[action sender] isKindOfClass:[UIResponder class]] ? [action sender] : nil;
		while (responder != nil && ![responder isKindOfClass:[UIDocumentViewController class]])
			responder = [responder nextResponder];
		id browser = [[(UIDocumentViewController *)responder launchOptions] browserViewController];
		if ([browser respondsToSelector:@selector(_createDocumentWithIntent:)])
			[browser _createDocumentWithIntent:intent];
	}];
}

@end

static const void *launchOptionsKey = &launchOptionsKey;
static const void *launchViewKey = &launchViewKey;

@implementation UIDocumentViewController (UIDocumentLaunch)

- (UIDocumentViewControllerLaunchOptions *)launchOptions
{
	UIDocumentViewControllerLaunchOptions *options = objc_getAssociatedObject(self, launchOptionsKey);
	if (options == nil) {
		options = [[UIDocumentViewControllerLaunchOptions alloc] init];
		objc_setAssociatedObject(self, launchOptionsKey, options, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return options;
}

- (void)setLaunchOptions:(UIDocumentViewControllerLaunchOptions *)options
{
	objc_setAssociatedObject(self, launchOptionsKey, options, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	[self _updateLaunchView];
}

/* Only an application that set launch options gets the launch screen. */
- (void)_updateLaunchView
{
	UIView *old = objc_getAssociatedObject(self, launchViewKey);
	[old removeFromSuperview];
	objc_setAssociatedObject(self, launchViewKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	UIDocumentViewControllerLaunchOptions *options = objc_getAssociatedObject(self, launchOptionsKey);
	if (options == nil || [self document] != nil || [self viewIfLoaded] == nil)
		return;
	CGRect bounds = [[self view] bounds];
	UIView *screen = [[UIView alloc] initWithFrame:bounds];
	[screen setAutoresizingMask:UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight];
	[screen setBackgroundColor:[[options background] backgroundColor] ?: [UIColor whiteColor]];
	for (UIView *accessory in [NSArray arrayWithObjects:[options backgroundAccessoryView], nil]) {
		[accessory setFrame:[screen bounds]];
		[screen addSubview:accessory];
	}
	UILabel *title = [[UILabel alloc] initWithFrame:CGRectMake(0, 40, bounds.size.width, 40)];
	[title setText:[options title]];
	[title setTextAlignment:NSTextAlignmentCenter];
	[title setFont:[UIFont boldSystemFontOfSize:28]];
	[title setAutoresizingMask:UIViewAutoresizingFlexibleWidth];
	[screen addSubview:title];
	CGFloat y = 100;
	UIAction *primary = [options primaryAction], *secondary = [options secondaryAction];
	for (UIAction *action in [NSArray arrayWithObjects:primary ?: secondary, primary != nil ? secondary : nil, nil]) {
		UIButton *button = [UIButton buttonWithType:UIButtonTypeSystem];
		[button setTitle:[action title] forState:UIControlStateNormal];
		[button setFrame:CGRectMake(floor((bounds.size.width - 240) / 2), y, 240, 36)];
		[button setAutoresizingMask:UIViewAutoresizingFlexibleLeftMargin | UIViewAutoresizingFlexibleRightMargin];
		[button addAction:action forControlEvents:UIControlEventTouchUpInside];
		[screen addSubview:button];
		y += 44;
	}
	UIViewController *browser = (id)[options browserViewController];
	if (browser != nil) {
		if ([browser parentViewController] != self)
			[self addChildViewController:browser];
		[[browser view] setFrame:CGRectMake(0, y, bounds.size.width, MAX(bounds.size.height - y, 0))];
		[[browser view] setAutoresizingMask:UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight];
		[screen addSubview:[browser view]];
		[browser didMoveToParentViewController:self];
	}
	UIView *front = [options foregroundAccessoryView];
	if (front != nil)
		[screen addSubview:front];
	[[self view] addSubview:screen];
	objc_setAssociatedObject(self, launchViewKey, screen, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

- (UIBarButtonItemGroup *)undoRedoItemGroup
{
	UIBarButtonItem *undo = [[UIBarButtonItem alloc] initWithBarButtonSystemItem:UIBarButtonSystemItemUndo
	                                                                      target:self action:@selector(_undoDocument)];
	UIBarButtonItem *redo = [[UIBarButtonItem alloc] initWithBarButtonSystemItem:UIBarButtonSystemItemRedo
	                                                                      target:self action:@selector(_redoDocument)];
	return [[UIBarButtonItemGroup alloc] initWithBarButtonItems:[NSArray arrayWithObjects:undo, redo, nil]
	                                         representativeItem:nil];
}

- (void)_undoDocument { [[[self document] undoManager] undo]; }
- (void)_redoDocument { [[[self document] undoManager] redo]; }

@end
