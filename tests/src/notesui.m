// CFLAGS: -Isrc/private-frameworks/NotesUI/include -fno-objc-arc -Wall -Wextra -framework Foundation -F/System/Library/PrivateFrameworks -framework NotesUI -framework AppKit -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <Foundation/Foundation.h>
#import <NotesUI/NotesUI.h>
#import <QuartzCore/CALayer.h>
#include <stdio.h>
#include <unistd.h>

static int trackedDeallocated;

@interface TrackedObject : NSObject <NSCopying>
@end

@implementation TrackedObject
- (id)copyWithZone:(NSZone *)zone
{
	(void)zone;
	return [[TrackedObject alloc] init];
}

- (void)dealloc
{
	++trackedDeallocated;
	[super dealloc];
}
@end

@interface TestCollectionDataSource : NSObject <NSCollectionViewDataSource> {
@public
	NSInteger sections;
	NSInteger itemsInSection0;
	NSInteger itemsInSection1;
}
@end

@implementation TestCollectionDataSource
- (NSInteger)numberOfSectionsInCollectionView:(NSCollectionView *)collectionView
{
	(void)collectionView;
	return sections;
}

- (NSInteger)collectionView:(NSCollectionView *)collectionView numberOfItemsInSection:(NSInteger)section
{
	(void)collectionView;
	if (section == 0)
		return itemsInSection0;
	if (section == 1)
		return itemsInSection1;
	return 0;
}

- (NSCollectionViewItem *)collectionView:(NSCollectionView *)collectionView itemForRepresentedObjectAtIndexPath:(NSIndexPath *)indexPath
{
	(void)collectionView;
	(void)indexPath;
	return [[[NSCollectionViewItem alloc] init] autorelease];
}
@end

static int failures;

static void expect(BOOL ok, const char *what)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

static void checkMethods(void)
{
	expect([[ICTextStyle defaultTextStyles] isEqual:[NSArray array]], "default text styles");
	ICMentionNotificationController *mentions = [ICMentionNotificationController sharedController];
	expect(mentions != nil && mentions == [ICMentionNotificationController sharedController], "mention notification controller");
	[mentions listenForReachabilityChange];
	ICCollaborationController *collab = [ICCollaborationController sharedInstance];
	expect(collab != nil && collab == [ICCollaborationController sharedInstance], "collaboration controller");
	id collabDelegate = [[[NSObject alloc] init] autorelease];
	id analyticsDelegate = [[[NSObject alloc] init] autorelease];
	[collab setCollaborationControllerDelegate:collabDelegate];
	[collab setCollaborationAnalyticsDelegate:analyticsDelegate];
	expect([collab valueForKey:@"collaborationControllerDelegate"] == collabDelegate && [collab valueForKey:@"collaborationAnalyticsDelegate"] == analyticsDelegate, "collaboration delegates kept");
	[collab setCollaborationControllerDelegate:nil];
	[collab setCollaborationAnalyticsDelegate:nil];
	expect([collab valueForKey:@"collaborationControllerDelegate"] == nil && [collab valueForKey:@"collaborationAnalyticsDelegate"] == nil, "collaboration delegates cleared");
	ICAttachmentPreviewGenerator *generator = [ICAttachmentPreviewGenerator sharedGenerator];
	expect(generator != nil && generator == [ICAttachmentPreviewGenerator sharedGenerator], "preview generator");
	[generator generateMissingOrOutdatedAttachmentMetaDataIfNeededInContext:nil];
	[generator generatePreviewsIfNeeded];
	[ICDocCamPDFGenerator deleteAllDocCamPDFs];
	ICSystemPaperThumbnailService *paperThumbs = [ICSystemPaperThumbnailService sharedService];
	expect(paperThumbs != nil && paperThumbs == [ICSystemPaperThumbnailService sharedService] && [paperThumbs isKindOfClass:[ICSystemPaperThumbnailService class]], "shared system paper thumbnail service");
	[paperThumbs observe];
	trackedDeallocated = 0;
	TrackedObject *thumbCompletion = [[TrackedObject alloc] init];
	[paperThumbs updateIfNeededWithCompletion:thumbCompletion];
	[paperThumbs updateIfNeededWithCompletion:nil];
	[thumbCompletion release];
	expect(trackedDeallocated == 1, "updateIfNeededWithCompletion does not retain or leak argument");

	ICNoteSectionIdentifier *section = [[[ICNoteSectionIdentifier alloc] initWithNoteSectionType:3] autorelease];
	expect([[section valueForKey:@"noteSectionType"] integerValue] == 3, "section type is kept");
	id context = [[[NSObject alloc] init] autorelease];
	ICInvitationsCoreDataIndexer *indexer = [[[ICInvitationsCoreDataIndexer alloc] initWithModernManagedObjectContext:context sectionIdentifier:section] autorelease];
	expect([indexer valueForKey:@"modernManagedObjectContext"] == context && [indexer valueForKey:@"sectionIdentifier"] == section, "indexer arguments are kept");
	[indexer setShouldIncludeOutlineParentItems:YES];
	[indexer setDelegate:section];
	expect([[indexer valueForKey:@"shouldIncludeOutlineParentItems"] boolValue] && [indexer valueForKey:@"delegate"] == section, "indexer options and delegate kept");
	id controller = [[[ICManagedObjectContextChangeController alloc] initWithDelegate:section] autorelease];
	expect([controller valueForKey:@"delegate"] == section, "delegate is kept");

	NSFont *font = [NSFont systemFontOfSize:12];
	NSFontManager *fonts = [NSFontManager sharedFontManager];
	expect([fonts isKindOfClass:[ICMFontManager class]], "shared font manager class");
	expect([fonts convertFont:font toHaveTrait:NSBoldFontMask] != nil, "font trait");
	expect([font ic_fontWithSingleLineA] == font, "single line a");
	NSFont *bigger = [font ic_fontConvertedToSize:18];
	expect(bigger != nil && [bigger pointSize] == 18, "font converted to size");
	expect([font ic_fontConvertedToSize:0] == font, "zero size keeps font");
	expect([font ic_fontConvertedToSize:-4] == font, "negative size keeps font");
	[ICLongRunningTaskController setMainWindow:(NSWindow *)context];
	[ICLongRunningTaskController setMainWindow:nil];
	trackedDeallocated = 0;
	TrackedObject *trackedCtx = [[TrackedObject alloc] init];
	ICPaperSearchIndexerBackgroundTask *paperTask = [[ICPaperSearchIndexerBackgroundTask alloc] initWithNoteContext:trackedCtx];
	[trackedCtx release];
	expect(paperTask != nil && [paperTask valueForKey:@"noteContext"] == trackedCtx && trackedDeallocated == 0, "paper indexer task retains context");
	[paperTask release];
	expect(trackedDeallocated == 1, "paper indexer task releases context on dealloc");
	ICPaperSearchIndexerBackgroundTask *nilPaperTask = [[[ICPaperSearchIndexerBackgroundTask alloc] initWithNoteContext:nil] autorelease];
	expect(nilPaperTask != nil && [nilPaperTask valueForKey:@"noteContext"] == nil, "paper indexer task handles nil context");
	__block BOOL lightDark = YES;
	__block BOOL darkDark = NO;
	__block BOOL vibrantDark = NO;
	__block BOOL hcDark = NO;
	__block BOOL vibrantLight = YES;
	[[NSAppearance appearanceNamed:NSAppearanceNameAqua] performAsCurrentDrawingAppearance:^{
		lightDark = [NSAppearance ic_darkModeEnabled];
	}];
	[[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua] performAsCurrentDrawingAppearance:^{
		darkDark = [NSAppearance ic_darkModeEnabled];
	}];
	[[NSAppearance appearanceNamed:NSAppearanceNameVibrantDark] performAsCurrentDrawingAppearance:^{
		vibrantDark = [NSAppearance ic_darkModeEnabled];
	}];
	[[NSAppearance appearanceNamed:NSAppearanceNameAccessibilityHighContrastDarkAqua] performAsCurrentDrawingAppearance:^{
		hcDark = [NSAppearance ic_darkModeEnabled];
	}];
	[[NSAppearance appearanceNamed:NSAppearanceNameVibrantLight] performAsCurrentDrawingAppearance:^{
		vibrantLight = [NSAppearance ic_darkModeEnabled];
	}];
	expect(!lightDark && darkDark && vibrantDark && hcDark && !vibrantLight, "dark mode appearance check");
	expect(![[NSAppearance appearanceNamed:NSAppearanceNameAqua] ic_isDark], "aqua ic_isDark is NO");
	expect([[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua] ic_isDark], "dark aqua ic_isDark is YES");
	expect([[NSAppearance appearanceNamed:NSAppearanceNameVibrantDark] ic_isDark], "vibrant dark ic_isDark is YES");
	expect([[NSAppearance appearanceNamed:NSAppearanceNameAccessibilityHighContrastDarkAqua] ic_isDark], "high-contrast dark aqua ic_isDark is YES");
	expect(![[NSAppearance appearanceNamed:NSAppearanceNameVibrantLight] ic_isDark], "vibrant light ic_isDark is NO");
	expect(![[[[NSAppearance alloc] init] autorelease] ic_isDark], "unnamed appearance ic_isDark is NO");
	expect(![(NSAppearance *)nil ic_isDark], "nil appearance ic_isDark is NO");
	NSColor *bg = [NSColor ICBackgroundColor];
	expect(bg != nil && [bg isEqual:[NSColor textBackgroundColor]] && [bg CGColor] != NULL, "ICBackgroundColor resolves to non-NULL CGColor");
	NSColor *dynamicBg = [NSColor colorWithName:@"test.ic_shadowedBackgroundColor" dynamicProvider:^NSColor *(NSAppearance *appearance) {
		return [appearance ic_isDark] ? [NSColor ICBackgroundColor] : [NSColor ICBackgroundColor];
	}];
	__block CGColorRef lightCG = NULL;
	__block CGColorRef darkCG = NULL;
	[[NSAppearance appearanceNamed:NSAppearanceNameAqua] performAsCurrentDrawingAppearance:^{
		lightCG = [dynamicBg CGColor];
	}];
	[[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua] performAsCurrentDrawingAppearance:^{
		darkCG = [dynamicBg CGColor];
	}];
	expect(lightCG != NULL && darkCG != NULL, "ICBackgroundColor resolves inside dynamicProvider under Aqua and DarkAqua");
	[NSImage ic_cacheSystemImages];
	expect([NSImage ic_systemImageNamed:@"plus"] != nil, "system image named");
	expect([NSImage ic_systemImageNamed:@""] == nil, "empty system image name");
	expect([NSImage ic_systemImageNamed:nil] == nil, "nil system image name");

	NSView *parent = [[[NSView alloc] initWithFrame:NSMakeRect(0, 0, 20, 20)] autorelease];
	NSView *child = [[[NSView alloc] initWithFrame:NSMakeRect(0, 0, 5, 5)] autorelease];
	[child ic_addAnchorsToFillSuperview];
	expect([child translatesAutoresizingMaskIntoConstraints], "anchors no-op without superview");
	[parent addSubview:child];
	[child ic_addAnchorsToFillSuperview];
	NSArray *constraints = [parent constraints];
	unsigned int edges = 0;
	for (NSLayoutConstraint *c in constraints) {
		BOOL matched = ([c firstItem] == child && [c secondItem] == parent)
			|| ([c firstItem] == parent && [c secondItem] == child);
		if (matched && [c firstAttribute] == [c secondAttribute]) {
			if ([c firstAttribute] == NSLayoutAttributeLeading)
				edges |= 1u << 0;
			else if ([c firstAttribute] == NSLayoutAttributeTrailing)
				edges |= 1u << 1;
			else if ([c firstAttribute] == NSLayoutAttributeTop)
				edges |= 1u << 2;
			else if ([c firstAttribute] == NSLayoutAttributeBottom)
				edges |= 1u << 3;
		}
	}
	expect(![child translatesAutoresizingMaskIntoConstraints] && [constraints count] == 4 && edges == 0xFu, "anchors fill all four edges of superview");

	NSMenu *menu = [[[NSMenu alloc] initWithTitle:@""] autorelease];
	NSMenuItem *firstItem = [[[NSMenuItem alloc] initWithTitle:@"First" action:NULL keyEquivalent:@""] autorelease];
	NSMenuItem *secondItem = [[[NSMenuItem alloc] initWithTitle:@"Second" action:NULL keyEquivalent:@""] autorelease];
	[menu ic_addItems:[NSArray arrayWithObjects:firstItem, secondItem, nil]];
	[menu ic_addItems:nil];
	expect([[menu itemArray] count] == 2 && [menu itemAtIndex:0] == firstItem && [menu itemAtIndex:1] == secondItem, "menu adds items");

	[child setUserInterfaceLayoutDirection:NSUserInterfaceLayoutDirectionLeftToRight];
	expect(![child ic_isRTL], "LTR view is not RTL");
	[child setUserInterfaceLayoutDirection:NSUserInterfaceLayoutDirectionRightToLeft];
	expect([child ic_isRTL], "RTL view is RTL");
	[child setIc_backgroundColor:[NSColor ICBackgroundColor]];
	expect([child wantsLayer] && [child layer] != nil && [[child layer] backgroundColor] != NULL, "ic_backgroundColor sets layer backgroundColor from ICBackgroundColor");
	[child setIc_backgroundColor:nil];
	expect([[child layer] backgroundColor] == NULL, "nil ic_backgroundColor clears layer backgroundColor");

	NSToolbar *toolbar = [[[NSToolbar alloc] initWithIdentifier:@"test.toolbar"] autorelease];
	expect([toolbar ic_itemWithIdentifier:nil] == nil, "nil toolbar identifier returns nil");
	expect([toolbar ic_indexOfItemWithIdentifier:nil] == NSNotFound, "nil toolbar identifier index is NSNotFound");
	expect([toolbar ic_itemWithIdentifier:NSToolbarSpaceItemIdentifier] == nil, "missing toolbar item is nil");
	expect([toolbar ic_indexOfItemWithIdentifier:NSToolbarSpaceItemIdentifier] == NSNotFound, "missing toolbar item index is NSNotFound");
	[toolbar ic_removeItemWithIdentifier:nil];
	[toolbar ic_removeItemWithIdentifier:NSToolbarSpaceItemIdentifier];
	[toolbar ic_insertItemWithIdentifier:nil atIndex:0];
	[toolbar ic_insertItemWithIdentifier:NSToolbarSpaceItemIdentifier atIndex:0];
	[toolbar ic_insertItemWithIdentifier:NSToolbarFlexibleSpaceItemIdentifier atIndex:1];
	expect([toolbar ic_indexOfItemWithIdentifier:NSToolbarSpaceItemIdentifier] == 0, "first inserted toolbar item at 0");
	expect([toolbar ic_indexOfItemWithIdentifier:NSToolbarFlexibleSpaceItemIdentifier] == 1, "second inserted toolbar item at 1");
	NSToolbarItem *flexItem = [toolbar ic_itemWithIdentifier:NSToolbarFlexibleSpaceItemIdentifier];
	expect(flexItem != nil && [[flexItem itemIdentifier] isEqualToString:NSToolbarFlexibleSpaceItemIdentifier], "second inserted toolbar item found by id");
	[toolbar ic_insertItemWithIdentifier:NSToolbarFlexibleSpaceItemIdentifier atIndex:99];
	[toolbar ic_insertItemWithIdentifier:NSToolbarFlexibleSpaceItemIdentifier atIndex:NSNotFound];
	[toolbar ic_insertItemWithIdentifier:NSToolbarFlexibleSpaceItemIdentifier atIndex:(NSUInteger)-1];
	expect([[toolbar items] count] == 2, "out-of-bounds toolbar inserts ignored");
	[toolbar ic_removeItemWithIdentifier:NSToolbarSpaceItemIdentifier];
	expect([toolbar ic_indexOfItemWithIdentifier:NSToolbarSpaceItemIdentifier] == NSNotFound && [toolbar ic_indexOfItemWithIdentifier:NSToolbarFlexibleSpaceItemIdentifier] == 0, "removed first toolbar item shifts second");

	ICCollapsibleActivityView *view = [[[NSClassFromString(@"ICCollapsibleActivityView") alloc] initWithFrame:NSMakeRect(0, 0, 10, 10)] autorelease];
	expect([view isKindOfClass:[NSView class]] && !view.collapsed && !view.hidden, "collapsible view starts shown");
	view.collapsed = YES;
	expect(view.collapsed && view.hidden, "collapsed view is hidden");
	view.collapsed = NO;
	expect(!view.collapsed && !view.hidden, "expanded view is shown");

	unichar delCh = NSDeleteCharacter;
	unichar bsCh = NSBackspaceCharacter;
	unichar fwdDelCh = NSDeleteFunctionKey;
	unichar rightCh = NSRightArrowFunctionKey;
	unichar crCh = NSCarriageReturnCharacter;
	unichar enterCh = NSEnterCharacter;
	unichar nlCh = NSNewlineCharacter;
	NSEvent *delEv = [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:0 context:nil characters:[NSString stringWithCharacters:&delCh length:1] charactersIgnoringModifiers:[NSString stringWithCharacters:&delCh length:1] isARepeat:NO keyCode:51];
	NSEvent *bsEv = [NSEvent keyEventWithType:NSEventTypeKeyUp location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:0 context:nil characters:[NSString stringWithCharacters:&bsCh length:1] charactersIgnoringModifiers:[NSString stringWithCharacters:&bsCh length:1] isARepeat:NO keyCode:51];
	NSEvent *fwdDelEv = [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:0 context:nil characters:[NSString stringWithCharacters:&fwdDelCh length:1] charactersIgnoringModifiers:[NSString stringWithCharacters:&fwdDelCh length:1] isARepeat:NO keyCode:117];
	NSEvent *rightEv = [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:0 context:nil characters:[NSString stringWithCharacters:&rightCh length:1] charactersIgnoringModifiers:[NSString stringWithCharacters:&rightCh length:1] isARepeat:NO keyCode:124];
	NSEvent *crEv = [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:0 context:nil characters:[NSString stringWithCharacters:&crCh length:1] charactersIgnoringModifiers:[NSString stringWithCharacters:&crCh length:1] isARepeat:NO keyCode:36];
	NSEvent *enterEv = [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:0 context:nil characters:[NSString stringWithCharacters:&enterCh length:1] charactersIgnoringModifiers:[NSString stringWithCharacters:&enterCh length:1] isARepeat:NO keyCode:76];
	NSEvent *nlEv = [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:0 context:nil characters:[NSString stringWithCharacters:&nlCh length:1] charactersIgnoringModifiers:[NSString stringWithCharacters:&nlCh length:1] isARepeat:NO keyCode:36];
	NSEvent *letterEv = [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:0 context:nil characters:@"a" charactersIgnoringModifiers:@"a" isARepeat:NO keyCode:0];
	NSEvent *multiEv = [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:0 context:nil characters:@"\r\r" charactersIgnoringModifiers:@"\r\r" isARepeat:NO keyCode:36];
	NSEvent *emptyEv = [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:0 context:nil characters:@"" charactersIgnoringModifiers:@"" isARepeat:NO keyCode:0];
	NSString *nilStr = nil;
	NSEvent *nilCharsEv = [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:0 context:nil characters:nilStr charactersIgnoringModifiers:nilStr isARepeat:NO keyCode:0];
	NSEvent *ctrlHEv = [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:NSEventModifierFlagControl timestamp:0 windowNumber:0 context:nil characters:[NSString stringWithCharacters:&bsCh length:1] charactersIgnoringModifiers:@"h" isARepeat:NO keyCode:4];
	NSEvent *ctrlMEv = [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:NSEventModifierFlagControl timestamp:0 windowNumber:0 context:nil characters:[NSString stringWithCharacters:&crCh length:1] charactersIgnoringModifiers:@"m" isARepeat:NO keyCode:46];
	NSEvent *optCrEv = [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:NSEventModifierFlagOption timestamp:0 windowNumber:0 context:nil characters:@"" charactersIgnoringModifiers:[NSString stringWithCharacters:&crCh length:1] isARepeat:NO keyCode:36];
	NSEvent *modRightEv = [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:(NSEventModifierFlagNumericPad | NSEventModifierFlagFunction) timestamp:0 windowNumber:0 context:nil characters:@"" charactersIgnoringModifiers:[NSString stringWithCharacters:&rightCh length:1] isARepeat:NO keyCode:124];
	NSEvent *flagsChangedEv = [NSEvent keyEventWithType:NSEventTypeFlagsChanged location:NSZeroPoint modifierFlags:NSEventModifierFlagShift timestamp:0 windowNumber:0 context:nil characters:[NSString stringWithCharacters:&crCh length:1] charactersIgnoringModifiers:[NSString stringWithCharacters:&crCh length:1] isARepeat:NO keyCode:56];
	NSEvent *mouseEv = [NSEvent mouseEventWithType:NSEventTypeLeftMouseDown location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:0 context:nil eventNumber:1 clickCount:1 pressure:1.0f];
	expect([delEv ic_isDeletePressed] && ![delEv ic_isForwardDeletePressed] && ![delEv ic_isRightArrowPressed] && ![delEv ic_isReturnOrEnterPressed], "delete key event");
	expect([bsEv ic_isDeletePressed], "backspace keyUp event");
	expect([fwdDelEv ic_isForwardDeletePressed] && ![fwdDelEv ic_isDeletePressed], "forward delete key event");
	expect([rightEv ic_isRightArrowPressed] && ![rightEv ic_isDeletePressed], "right arrow key event");
	expect([crEv ic_isReturnOrEnterPressed] && [enterEv ic_isReturnOrEnterPressed] && [nlEv ic_isReturnOrEnterPressed], "return and enter key events");
	expect(![letterEv ic_isDeletePressed] && ![letterEv ic_isForwardDeletePressed] && ![letterEv ic_isRightArrowPressed] && ![letterEv ic_isReturnOrEnterPressed], "regular letter key event");
	expect(![multiEv ic_isReturnOrEnterPressed] && ![emptyEv ic_isDeletePressed] && ![nilCharsEv ic_isDeletePressed], "multi-char, empty, and nil-char key events");
	expect(![ctrlHEv ic_isDeletePressed] && ![ctrlMEv ic_isReturnOrEnterPressed], "charactersIgnoringModifiers used instead of control characters");
	expect([optCrEv ic_isReturnOrEnterPressed] && [modRightEv ic_isRightArrowPressed], "modified key events match charactersIgnoringModifiers");
	expect(![flagsChangedEv ic_isDeletePressed] && ![flagsChangedEv ic_isForwardDeletePressed] && ![flagsChangedEv ic_isRightArrowPressed] && ![flagsChangedEv ic_isReturnOrEnterPressed], "flagsChanged event rejected even with matching chars");
	expect(![mouseEv ic_isDeletePressed] && ![mouseEv ic_isForwardDeletePressed] && ![mouseEv ic_isRightArrowPressed] && ![mouseEv ic_isReturnOrEnterPressed], "non-key mouse event");

	ICAppGroupDefaultsController *defaultsCtrl = [ICAppGroupDefaultsController sharedAppGroupDefaultsController];
	expect(defaultsCtrl != nil && defaultsCtrl == [ICAppGroupDefaultsController sharedAppGroupDefaultsController], "shared app group defaults controller");
	expect([defaultsCtrl isKindOfClass:[NSUserDefaultsController class]] && [defaultsCtrl defaults] == [NSUserDefaults standardUserDefaults], "app group defaults controller inherits NSUserDefaultsController");
	expect([defaultsCtrl valueForKey:@"values"] != nil && [defaultsCtrl valueForKeyPath:@"values.__darling_notes_missing_key__"] == nil, "app group defaults controller is KVC-compliant for values");
	NSObject *kvoObs = [[[NSObject alloc] init] autorelease];
	[defaultsCtrl addObserver:kvoObs forKeyPath:@"values.__darling_notes_missing_key__" options:0 context:NULL];
	[defaultsCtrl removeObserver:kvoObs forKeyPath:@"values.__darling_notes_missing_key__"];
	ICLockedNotesModeMigrator *migrator = [ICLockedNotesModeMigrator sharedMigrator];
	expect(migrator != nil && migrator == [ICLockedNotesModeMigrator sharedMigrator], "shared locked notes mode migrator");
	expect(![migrator account:nil supportsMode:0] && ![migrator account:[NSNull null] supportsMode:1], "migrator reports mode unsupported");
	ICPasswordUtilities *pwUtils = [ICPasswordUtilities sharedInstance];
	expect(pwUtils != nil && pwUtils == [ICPasswordUtilities sharedInstance], "shared password utilities");
	expect([pwUtils displayedSheet] == nil, "no password sheet displayed");
	expect(![ICLocalizationUtilities supportsRTL], "RTL not enabled by default");
	expect(![NSAppearance ic_alwaysShowLightContent], "always show light content defaults NO");
	NSArray *zoomFactors = [ICMZoomController globalZoomFactors];
	NSInteger zoomIdx = [ICMZoomController globalZoomFactorIndex];
	expect([zoomFactors count] > 0 && zoomIdx >= 0 && (NSUInteger)zoomIdx < [zoomFactors count] && [[zoomFactors objectAtIndex:(NSUInteger)zoomIdx] doubleValue] == 1.0, "default global zoom factor 1.0 at valid index");
	expect([ICTextStyle noteDefaultNamedStyle] == 0, "default note named style");
	NSImageView *imgView = [[[NSImageView alloc] initWithFrame:NSMakeRect(0, 0, 16, 16)] autorelease];
	[imgView ic_setImageWithSystemImageName:@"plus" symbolFont:[NSFont systemFontOfSize:12] symbolScale:1];
	expect([imgView image] != nil, "system image applied to image view");
	[imgView ic_setImageWithSystemImageName:@"__darling_no_such_symbol__" symbolFont:nil symbolScale:0];
	expect([imgView image] == nil, "unknown system image clears image view");
	[imgView ic_setImageWithSystemImageName:@"plus" symbolFont:nil symbolScale:0];
	[imgView ic_setImageWithSystemImageName:nil symbolFont:nil symbolScale:0];
	expect([imgView image] == nil, "nil system image clears image view");

	NSWindow *frWin = [[[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 100, 100) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:YES] autorelease];
	NSView *outer = [[[NSView alloc] initWithFrame:NSMakeRect(0, 0, 80, 80)] autorelease];
	NSTextView *inner = [[[NSTextView alloc] initWithFrame:NSMakeRect(0, 0, 40, 20)] autorelease];
	NSTextField *field = [[[NSTextField alloc] initWithFrame:NSMakeRect(0, 24, 40, 20)] autorelease];
	NSView *sibling = [[[NSView alloc] initWithFrame:NSMakeRect(0, 0, 20, 20)] autorelease];
	expect(![outer ic_isFirstResponder] && ![outer ic_containsFirstResponder], "detached view is not first responder");
	[outer addSubview:inner];
	[outer addSubview:field];
	[[frWin contentView] addSubview:outer];
	[[frWin contentView] addSubview:sibling];
	expect([frWin makeFirstResponder:inner], "inner text view accepts first responder");
	expect([inner ic_isFirstResponder] && [inner ic_containsFirstResponder], "first responder view matches both checks");
	expect(![outer ic_isFirstResponder] && [outer ic_containsFirstResponder], "ancestor contains first responder");
	expect(![sibling ic_isFirstResponder] && ![sibling ic_containsFirstResponder], "sibling does not contain first responder");
	expect([frWin makeFirstResponder:field], "field accepts first responder via field editor");
	expect([field ic_containsFirstResponder] && [outer ic_containsFirstResponder] && ![sibling ic_containsFirstResponder], "field and ancestor contain active field editor");
	expect([frWin makeFirstResponder:frWin], "window becomes first responder");
	expect(![outer ic_containsFirstResponder] && ![inner ic_isFirstResponder], "non-view first responder returns NO");

	[ICAudioController pauseIfPlaying];
	ICFlippedView *flippedView = [[[NSClassFromString(@"ICFlippedView") alloc] initWithFrame:NSMakeRect(0, 0, 10, 10)] autorelease];
	expect(flippedView != nil && [flippedView isKindOfClass:[NSView class]] && [flippedView isFlipped], "ICFlippedView is flipped NSView");
	NSFont *baseFont = [NSFont systemFontOfSize:13];
	NSFont *boldFont = [baseFont ic_fontByAddingSymbolicTraits:NSFontDescriptorTraitBold];
	expect(boldFont != nil && [boldFont pointSize] == [baseFont pointSize], "font with added symbolic trait keeps point size");
	expect(([[boldFont fontDescriptor] symbolicTraits] & NSFontDescriptorTraitBold) != 0, "font gains bold symbolic trait");
	NSCollectionView *cv = [[[NSCollectionView alloc] initWithFrame:NSMakeRect(0, 0, 100, 100)] autorelease];
	TestCollectionDataSource *ds = [[[TestCollectionDataSource alloc] init] autorelease];
	[cv setDataSource:ds];
	ds->sections = 0;
	expect([cv ic_firstItemIndexPath] == nil, "empty collection view has nil first item index path");
	ds->sections = 2;
	ds->itemsInSection0 = 0;
	ds->itemsInSection1 = 3;
	NSIndexPath *firstPath = [cv ic_firstItemIndexPath];
	expect(firstPath != nil && [firstPath section] == 1 && [firstPath item] == 0, "first item index path skips empty section 0");
	[cv setDataSource:nil];

	ICMWindow *icmWin = [[[ICMWindow alloc] initWithContentRect:NSMakeRect(0, 0, 100, 100) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:YES] autorelease];
	[icmWin disableFirstResponderChanges];
	NSMutableString *mutQuery = [NSMutableString stringWithString:@"notes"];
	ICSearchResultRegexMatchFinder *regexFinder = [[[ICSearchResultRegexMatchFinder alloc] initWithSearchString:mutQuery] autorelease];
	[mutQuery appendString:@"!"];
	expect(regexFinder != nil && [[regexFinder valueForKey:@"searchString"] isEqualToString:@"notes"], "regex match finder copies search string");
	trackedDeallocated = 0;
	TrackedObject *trackedQuery = [[TrackedObject alloc] init];
	ICSearchResultRegexMatchFinder *ownedFinder = [[ICSearchResultRegexMatchFinder alloc] initWithSearchString:(NSString *)trackedQuery];
	[trackedQuery release];
	expect(ownedFinder != nil && trackedDeallocated == 1, "regex match finder retains its copied search string");
	[ownedFinder release];
	expect(trackedDeallocated == 2, "regex match finder releases copied search string on dealloc");
	ICSearchResultRegexMatchFinder *nilRegexFinder = [[[ICSearchResultRegexMatchFinder alloc] initWithSearchString:nil] autorelease];
	expect(nilRegexFinder != nil && [nilRegexFinder valueForKey:@"searchString"] == nil, "regex match finder handles nil search string");
	ICSectionedSearchResults *sectionedResults = [[[ICSectionedSearchResults alloc] init] autorelease];
	[sectionedResults clear];
	[ICHelp presentWithTopic:ICHelpTopicSettings];
	[ICHelp presentWithTopic:nil];
	__block int touchIDCalls = 0;
	trackedDeallocated = 0;
	TrackedObject *touchIDCapture = [[TrackedObject alloc] init];
	void (^touchIDCompletion)(void) = [^{
		(void)touchIDCapture;
		++touchIDCalls;
	} copy];
	[ICPasswordUtilities showReauthenticateTouchIDSheetInWindow:icmWin completionHandler:touchIDCompletion];
	[ICPasswordUtilities showReauthenticateTouchIDSheetInWindow:nil completionHandler:nil];
	[touchIDCompletion release];
	[touchIDCapture release];
	for (int i = 0; i < 500 && touchIDCalls == 0; i++) usleep(10000);
	usleep(100000);
	expect(touchIDCalls == 1 && trackedDeallocated == 1, "Touch ID reauth sheet calls the completion once and keeps nothing");
	expect(![NSAppearance ic_alwaysShowLightContent], "alwaysShowLightContent defaults to NO");
	[NSAppearance setIc_alwaysShowLightContent:YES];
	expect([NSAppearance ic_alwaysShowLightContent], "setIc_alwaysShowLightContent:YES updates getter");
	[NSAppearance setIc_alwaysShowLightContent:NO];
	expect(![NSAppearance ic_alwaysShowLightContent], "setIc_alwaysShowLightContent:NO restores getter");
}

int main(void)
{
	@autoreleasepool {
		// Before anything makes the shared manager.
		[NSFontManager setFontManagerFactory:[ICMFontManager class]];
		expect([ICAccessibilityElementToFocusForLayoutChangeKey isEqualToString:@"ICAccessibilityElementToFocusForLayoutChangeKey"], "ICAccessibilityElementToFocusForLayoutChangeKey");
		expect(ICAccessibilityPostAnnouncementNotification() == NULL, "ICAccessibilityPostAnnouncementNotification");
		expect(ICAccessibilityPostHighPriorityAnnouncementNotification() == NULL, "ICAccessibilityPostHighPriorityAnnouncementNotification");
		expect([ICCloudSyncingObjectDidUpdateShareNotification isEqualToString:@"ICCloudSyncingObjectDidUpdateShareNotification"], "ICCloudSyncingObjectDidUpdateShareNotification");
		expect([ICHelpTopicMigration isEqualToString:@"ICHelpTopicMigration"], "ICHelpTopicMigration");
		expect([ICHelpTopicSettings isEqualToString:@"ICHelpTopicSettings"], "ICHelpTopicSettings");
		expect([ICMAppearanceAlwaysShowLightContentDefaultsKey isEqualToString:@"ICMAppearanceAlwaysShowLightContentDefaultsKey"], "ICMAppearanceAlwaysShowLightContentDefaultsKey");
		expect([ICMAppearanceAlwaysShowLightContentDidChangeNotification isEqualToString:@"ICMAppearanceAlwaysShowLightContentDidChangeNotification"], "ICMAppearanceAlwaysShowLightContentDidChangeNotification");
		expect([ICMEffectiveAppearanceViewControllerKeyPath isEqualToString:@"view.effectiveAppearance"], "ICMEffectiveAppearanceViewControllerKeyPath");
		expect([ICMEffectiveAppearanceWindowKeyPath isEqualToString:@"effectiveAppearance"], "ICMEffectiveAppearanceWindowKeyPath");
		expect([ICMGlobalZoomDidChangeNotification isEqualToString:@"ICMGlobalZoomDidChangeNotification"], "ICMGlobalZoomDidChangeNotification");
		expect([ICMGlobalZoomDidNotifyNotification isEqualToString:@"ICMGlobalZoomDidNotifyNotification"], "ICMGlobalZoomDidNotifyNotification");
		expect([ICMTouchIDLockoutDidChangeNotification isEqualToString:@"ICMTouchIDLockoutDidChangeNotification"], "ICMTouchIDLockoutDidChangeNotification");
		expect([ICMisTouchIDEnrolledDidChangeNotification isEqualToString:@"ICMisTouchIDEnrolledDidChangeNotification"], "ICMisTouchIDEnrolledDidChangeNotification");
		expect([ICNoteLockManagerDidToggleLockNotification isEqualToString:@"ICNoteLockManagerDidToggleLockNotification"], "ICNoteLockManagerDidToggleLockNotification");
		expect([ICNoteLockManagerWillToggleLockNotification isEqualToString:@"ICNoteLockManagerWillToggleLockNotification"], "ICNoteLockManagerWillToggleLockNotification");
		expect(ICNotesListContainerAccessibilityLabel() == NULL, "ICNotesListContainerAccessibilityLabel");
		expect([ICSearchResultsDidUpdateNotification isEqualToString:@"ICSearchResultsDidUpdateNotification"], "ICSearchResultsDidUpdateNotification");
		expect([ICSystemPaperTextAttachmentDidAppearNotification isEqualToString:@"ICSystemPaperTextAttachmentDidAppearNotification"], "ICSystemPaperTextAttachmentDidAppearNotification");
		expect([ICTouchIDEnabledDidChangeNotification isEqualToString:@"ICTouchIDEnabledDidChangeNotification"], "ICTouchIDEnabledDidChangeNotification");
		expect([ICVirtualSmartFolderItemIdentifierTypeCallNotes isEqualToString:@"ICVirtualSmartFolderItemIdentifierTypeCallNotes"], "ICVirtualSmartFolderItemIdentifierTypeCallNotes");
		expect([ICVirtualSmartFolderItemIdentifierTypeMathNotes isEqualToString:@"ICVirtualSmartFolderItemIdentifierTypeMathNotes"], "ICVirtualSmartFolderItemIdentifierTypeMathNotes");
		expect([ICVirtualSmartFolderItemIdentifierTypeRecentlyDeletedMathNotes isEqualToString:@"ICVirtualSmartFolderItemIdentifierTypeRecentlyDeletedMathNotes"], "ICVirtualSmartFolderItemIdentifierTypeRecentlyDeletedMathNotes");
		expect([ICVirtualSmartFolderItemIdentifierTypeSharedWithYou isEqualToString:@"ICVirtualSmartFolderItemIdentifierTypeSharedWithYou"], "ICVirtualSmartFolderItemIdentifierTypeSharedWithYou");
		expect([ICVirtualSmartFolderItemIdentifierTypeSystemPaper isEqualToString:@"ICVirtualSmartFolderItemIdentifierTypeSystemPaper"], "ICVirtualSmartFolderItemIdentifierTypeSystemPaper");
		expect([NSPasteboardTypeWebURLsWithTitles isEqualToString:@"WebURLsWithTitlesPboardType"], "NSPasteboardTypeWebURLsWithTitles");
		expect([__ICAccessibilityStringForVariablesSentinel isEqualToString:@"__ICAccessibilityStringForVariablesSentinel"], "__ICAccessibilityStringForVariablesSentinel");
		expect([kICShowEditorDebugTooltips isEqualToString:@"kICShowEditorDebugTooltips"], "kICShowEditorDebugTooltips");
		expect(ICMTouchBarPrincipalItemWidth == 0, "ICMTouchBarPrincipalItemWidth");
		expect(SingleNoteWindowTopMargin == 0, "SingleNoteWindowTopMargin");
		expect(ICStyleBIUSCount == 4, "ICStyleBIUSCount");
		expect(ICStyleBIUSECount == 5, "ICStyleBIUSECount");
		expect(ICLocalizedStringForICFilterType() == NULL, "ICLocalizedStringForICFilterType");
		expect(ICMacDeviceKeyboardLanguage() == NULL, "ICMacDeviceKeyboardLanguage");
		expect(ICNotesContainerAccessibilityIdentifierForViewMode() == NULL, "ICNotesContainerAccessibilityIdentifierForViewMode");
		expect(ICNotesContainerAccessibilityLabelForViewMode() == NULL, "ICNotesContainerAccessibilityLabelForViewMode");
		expect(ICStyleBIUSAtIndex(3) == 3, "ICStyleBIUSAtIndex");
		expect(ICSymbolImageNameForICFilterType() == NULL, "ICSymbolImageNameForICFilterType");
		expect(NSStringForSymbolImageNameFromICStyleBIUS() == NULL, "NSStringForSymbolImageNameFromICStyleBIUS");
		expect([ICAccessibility superclass] == [NSObject class], "ICAccessibility superclass");
		expect([ICActivityStreamSelection superclass] == [NSObject class], "ICActivityStreamSelection superclass");
		expect([ICAddAttachmentsManager superclass] == [NSObject class], "ICAddAttachmentsManager superclass");
		expect([ICAddAttachmentsManagerAttachmentInfo superclass] == [NSObject class], "ICAddAttachmentsManagerAttachmentInfo superclass");
		expect([ICAppGroupDefaultsController superclass] == [NSUserDefaultsController class], "ICAppGroupDefaultsController superclass");
		expect([ICAttachmentBrickView superclass] == [NSView class], "ICAttachmentBrickView superclass");
		expect([ICAttachmentInsertionController superclass] == [NSObject class], "ICAttachmentInsertionController superclass");
		expect([ICAttachmentPreviewGenerator superclass] == [NSObject class], "ICAttachmentPreviewGenerator superclass");
		expect([ICAudioController superclass] == [NSObject class], "ICAudioController superclass");
		expect([ICAudioRecordingManager superclass] == [NSObject class], "ICAudioRecordingManager superclass");
		expect([ICAuthentication superclass] == [NSObject class], "ICAuthentication superclass");
		expect([ICAuthenticationAlert superclass] == [NSAlert class], "ICAuthenticationAlert superclass");
		expect([ICAuthenticationPrompt superclass] == [NSObject class], "ICAuthenticationPrompt superclass");
		expect([ICCalculateGraphExpressionAttachmentView superclass] == [NSView class], "ICCalculateGraphExpressionAttachmentView superclass");
		expect([ICCalculateGraphExpressionTextAttachment superclass] == [NSTextAttachment class], "ICCalculateGraphExpressionTextAttachment superclass");
		expect([ICCalculatePreviewBehaviorMenu superclass] == [NSMenu class], "ICCalculatePreviewBehaviorMenu superclass");
		expect([ICCollaborationController superclass] == [NSObject class], "ICCollaborationController superclass");
		expect([ICCollaboratorAvatarsView superclass] == [NSView class], "ICCollaboratorAvatarsView superclass");
		expect([ICCopyModernNotesToLegacyAccountOperation superclass] == [NSOperation class], "ICCopyModernNotesToLegacyAccountOperation superclass");
		expect([ICCreateNoteAction superclass] == [NSObject class], "ICCreateNoteAction superclass");
		expect([ICDocCamPDFGenerator superclass] == [NSObject class], "ICDocCamPDFGenerator superclass");
		expect([ICExpansionState superclass] == [NSObject class], "ICExpansionState superclass");
		expect([ICFolderCoreDataIndexer superclass] == NSClassFromString(@"ICCoreDataIndexer"), "ICFolderCoreDataIndexer superclass");
		expect([ICFolderListSectionIdentifier superclass] == [NSObject class], "ICFolderListSectionIdentifier superclass");
		expect([ICGalleryAttachmentUtilities superclass] == [NSObject class], "ICGalleryAttachmentUtilities superclass");
		expect([ICHelp superclass] == [NSObject class], "ICHelp superclass");
		expect([ICInlineAttachmentView superclass] == [NSView class], "ICInlineAttachmentView superclass");
		expect([ICInvitationsCoreDataIndexer superclass] == NSClassFromString(@"ICCoreDataIndexer"), "ICInvitationsCoreDataIndexer superclass");
		expect([ICLabel superclass] == [NSTextField class], "ICLabel superclass");
		expect([ICLegacyNoteUtilities superclass] == [NSObject class], "ICLegacyNoteUtilities superclass");
		expect([ICLocalizationUtilities superclass] == [NSObject class], "ICLocalizationUtilities superclass");
		expect([ICLockedNotesModeMigrator superclass] == [NSObject class], "ICLockedNotesModeMigrator superclass");
		expect([ICLongRunningTaskController superclass] == [NSObject class], "ICLongRunningTaskController superclass");
		expect([ICMAlertSheetTouchBarController superclass] == [NSObject class], "ICMAlertSheetTouchBarController superclass");
		expect([ICMDatePickerDebugWindowController superclass] == [NSWindowController class], "ICMDatePickerDebugWindowController superclass");
		expect([ICMFontManager superclass] == [NSFontManager class], "ICMFontManager superclass");
		expect([ICMProgressWindowController superclass] == [NSWindowController class], "ICMProgressWindowController superclass");
		expect([ICMWindow superclass] == [NSWindow class], "ICMWindow superclass");
		expect([ICMZoomController superclass] == [NSObject class], "ICMZoomController superclass");
		expect([ICManagedObjectContextChangeController superclass] == [NSObject class], "ICManagedObjectContextChangeController superclass");
		expect([ICMarkdownRepresentation superclass] == [NSObject class], "ICMarkdownRepresentation superclass");
		expect([ICMediaTime superclass] == [NSObject class], "ICMediaTime superclass");
		expect([ICMediaTimeFormatter superclass] == [NSFormatter class], "ICMediaTimeFormatter superclass");
		expect([ICMentionNotificationController superclass] == [NSObject class], "ICMentionNotificationController superclass");
		expect([ICMoveAlertUtilities superclass] == [NSObject class], "ICMoveAlertUtilities superclass");
		expect([ICMoveDecision superclass] == [NSObject class], "ICMoveDecision superclass");
		expect([ICNoteLockManager superclass] == [NSObject class], "ICNoteLockManager superclass");
		expect([ICNoteSectionIdentifier superclass] == [NSObject class], "ICNoteSectionIdentifier superclass");
		expect([ICNoteTimelineController superclass] == [NSObject class], "ICNoteTimelineController superclass");
		expect([ICNoteTimelineSectionIdentifier superclass] == [NSObject class], "ICNoteTimelineSectionIdentifier superclass");
		expect([ICNotesImporterClient superclass] == [NSObject class], "ICNotesImporterClient superclass");
		expect([ICPaperSearchIndexer superclass] == [NSObject class], "ICPaperSearchIndexer superclass");
		expect([ICPaperSearchIndexerBackgroundTask superclass] == [NSObject class], "ICPaperSearchIndexerBackgroundTask superclass");
		expect([ICPasswordUtilities superclass] == [NSObject class], "ICPasswordUtilities superclass");
		expect([ICRecentNotesCoreDataIndexer superclass] == NSClassFromString(@"ICCoreDataIndexer"), "ICRecentNotesCoreDataIndexer superclass");
		expect([ICSearchResult superclass] == [NSObject class], "ICSearchResult superclass");
		expect([ICSearchResultConfiguration superclass] == [NSObject class], "ICSearchResultConfiguration superclass");
		expect([ICSearchResultRegexMatchFinder superclass] == [NSObject class], "ICSearchResultRegexMatchFinder superclass");
		expect([ICSearchUserInput superclass] == [NSObject class], "ICSearchUserInput superclass");
		expect([ICSectionedSearchResults superclass] == [NSObject class], "ICSectionedSearchResults superclass");
		expect([ICSystemPaperTextAttachment superclass] == [NSTextAttachment class], "ICSystemPaperTextAttachment superclass");
		expect([ICSystemPaperThumbnailService superclass] == [NSObject class], "ICSystemPaperThumbnailService superclass");
		expect([ICTTTextContentStorage superclass] == [NSTextContentStorage class], "ICTTTextContentStorage superclass");
		expect([ICTagAllTagsItemIdentifier superclass] == [NSObject class], "ICTagAllTagsItemIdentifier superclass");
		expect([ICTextAttachment superclass] == [NSTextAttachment class], "ICTextAttachment superclass");
		expect([ICTextController superclass] == [NSObject class], "ICTextController superclass");
		expect([ICTextStyle superclass] == [NSObject class], "ICTextStyle superclass");
		expect([ICThumbnailConfiguration superclass] == [NSObject class], "ICThumbnailConfiguration superclass");
		expect([ICThumbnailDescription superclass] == [NSObject class], "ICThumbnailDescription superclass");
		expect([ICThumbnailGeneratorNote superclass] == [NSObject class], "ICThumbnailGeneratorNote superclass");
		expect([ICThumbnailService superclass] == [NSObject class], "ICThumbnailService superclass");
		expect([ICTodoButton superclass] == [NSButton class], "ICTodoButton superclass");
		expect([ICUnifiedNoteContext superclass] == [NSObject class], "ICUnifiedNoteContext superclass");
		expect([ICVirtualSmartFolderItemIdentifier superclass] == [NSObject class], "ICVirtualSmartFolderItemIdentifier superclass");
		expect([NoteAttachmentPresentation superclass] == [NSObject class], "NoteAttachmentPresentation superclass");
		expect([UserStyleSheetGenerator superclass] == [NSObject class], "UserStyleSheetGenerator superclass");
		NSString *end = __ICAccessibilityStringForVariablesSentinel;
		NSString *joined = __ICAccessibilityStringForVariables(@"a", nil, @"", @"b", end);
		expect([joined isEqualToString:@"a, b"], "accessibility string");
		expect([ICTintColorForICFilterType(0) isEqual:[NSColor controlAccentColor]], "tint color");
		expect(ICAccessibilityNeedsAccessibilityElements() == NO, "accessibility elements");
		checkMethods();
	}
	return failures ? 1 : 0;
}
