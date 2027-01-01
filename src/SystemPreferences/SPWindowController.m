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

#import "SPWindowController.h"
#import "SPGridView.h"
#import "SPRelaunch.h"
#import "SPRemotePane.h"
#include <darling-ustring.h>
#include <string.h>
#import <PreferencePanes/PreferencePanes.h>

// What a pane may implement to get the anchor of an x-apple.systempreferences URL
// (see -showPane:anchor: in the header)
@protocol SPAnchorPane <NSObject>
- (void)handleSystemPreferencesAnchor:(NSString *)anchor;
@end

// A pane whose main view can be taller than the screen may scroll its own content: it is told the
// greatest height its main view can have here, before it is shown and whenever that changes, and
// makes the view no taller if it can. A pane without the method, or one that stays taller, is put
// in a scroll view of the host's.
@protocol SPFittingPane <NSObject>
- (void)setSystemPreferencesMaximumViewHeight:(CGFloat)height;
@end

typedef enum {
    SPOpenPane,
    SPRestorePane,
    SPOpenRelaunchedPane
} SPOpenMode;

@interface SPNavigation : NSObject {
@public
    SPPane *pane;
    NSString *anchor, *searchText;
    NSInteger historyIndex;  // -1 records a new entry
    SPArchitecture restart, helper;
}
@end

@implementation SPNavigation
- (void)dealloc
{
    [pane release];
    [anchor release];
    [searchText release];
    [super dealloc];
}
@end

@interface SPWindowController () <SPRemotePaneDelegate>
- (NSButton *)barButton:(NSString *)title frame:(NSRect)frame action:(SEL)action;
- (void)updateNavigationButtons;
- (void)goToHistoryIndex:(NSInteger)index;
- (void)navigateToPane:(SPPane *)pane anchor:(NSString *)anchor historyIndex:(NSInteger)index
           searchText:(NSString *)text mode:(SPOpenMode)mode;
- (void)completeNavigation:(SPNavigation *)navigation;
- (NSApplicationTerminateReply)requestLeavingCurrentPane:(SEL)action;
- (void)stopFollowingMainView;
- (void)cancelOpeningRemotePane;
- (NSScreen *)screen;
- (void)showMainView:(NSView *)view ofPane:(NSPreferencePane *)controller;
- (void)enterGrid;
- (BOOL)enterPane:(SPPane *)pane;
- (BOOL)showLoadedPane:(SPPane *)pane controller:(NSPreferencePane *)controller view:(NSView *)view;
- (void)publishStaticHelpItems:(SPPane *)pane;
@end

static const CGFloat kBarHeight = 44;
static const CGFloat kMinimumWidth = 460;
// Kept free on the screen above the window and below it, for the title bar and the border that
// the window system draws: the X11 and Wayland backends do not count them as part of the window's
// frame.
static const CGFloat kTitleBarAllowance = 32;
static const CGFloat kBorderAllowance = 8;

@interface SPFlippedView : NSView
@end
@implementation SPFlippedView
- (BOOL)isFlipped { return YES; }
@end

@implementation SPWindowController

@synthesize window = _window, catalog = _catalog, currentPane = _currentPane, delegate = _delegate;

- (void)dealloc
{
    [[NSNotificationCenter defaultCenter] removeObserver:self];
    [_window setDelegate:nil];
    [_search setDelegate:nil];
    [_grid setTarget:nil];
    for (NSView *view in [_bar subviews])
        if ([view isKindOfClass:[NSButton class]])
            [(NSButton *)view setTarget:nil];
    [_window release];
    [_catalog release];
    [_grid release];
    [_container release];
    [_bar release];
    [_backButton release];
    [_forwardButton release];
    [_search release];
    [_currentPane release];
    [_currentController release];
    [_remote stop];
    [_remote release];
    [_remoteNavigation release];
    [_observedView release];
    [_paneScroll release];
    [_controllers release];
    [_history release];
    [_pendingNavigation release];
    [_leaveController release];
    [super dealloc];
}

- (instancetype)initWithCatalog:(SPPaneCatalog *)catalog
{
    self = [super init];
    if (self == nil)
        return nil;
    _catalog = [catalog retain];
    _controllers = [[NSMutableDictionary alloc] init];
    _history = [[NSMutableArray alloc] init];
    _historyIndex = -1;

    _grid = [[SPGridView alloc] initWithCatalog:catalog];
    _grid.target = self;
    _grid.action = @selector(gridIconClicked:);

    CGFloat width = [SPGridView gridWidth];
    NSRect content = NSMakeRect(0, 0, width, kBarHeight + _grid.preferredHeight);
    _window = [[NSWindow alloc] initWithContentRect:content
                                          styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable
                                            backing:NSBackingStoreBuffered
                                              defer:NO];
    [_window setReleasedWhenClosed:NO];
    [_window setDelegate:self];
    [_window setTitle:NSLocalizedString(@"System Preferences", nil)];
    [_window center];

    NSView *root = [_window contentView];
    _container = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, width, _grid.preferredHeight)];
    [_container setAutoresizingMask:NSViewWidthSizable | NSViewHeightSizable];
    [root addSubview:_container];

    _bar = [[NSView alloc] initWithFrame:NSMakeRect(0, _grid.preferredHeight, width, kBarHeight)];
    [_bar setAutoresizingMask:NSViewWidthSizable | NSViewMinYMargin];
    [root addSubview:_bar];

    _backButton = [[self barButton:DARLING_USTR("\u25c0") frame:NSMakeRect(10, 10, 30, 24) action:@selector(goBack:)] retain];
    _forwardButton = [[self barButton:DARLING_USTR("\u25b6") frame:NSMakeRect(40, 10, 30, 24) action:@selector(goForward:)] retain];
    NSButton *showAll = [self barButton:NSLocalizedString(@"Show All", nil) frame:NSMakeRect(80, 10, 80, 24) action:@selector(showAllClicked:)];
    [showAll setToolTip:NSLocalizedString(@"Show All Preferences", nil)];
    [_bar addSubview:_backButton];
    [_bar addSubview:_forwardButton];
    [_bar addSubview:showAll];

    _search = [[NSSearchField alloc] initWithFrame:NSMakeRect(width - 190, 11, 180, 22)];
    [_search setAutoresizingMask:NSViewMinXMargin];
    [_search setDelegate:(id)self];
    [_bar addSubview:_search];

    [_container addSubview:_grid];
    [_grid setFrame:NSMakeRect(0, 0, width, _grid.preferredHeight)];

    NSNotificationCenter *center = [NSNotificationCenter defaultCenter];
    [center addObserver:self selector:@selector(switchToPane:) name:NSPreferencePaneSwitchToPaneNotification object:nil];
    [center addObserver:self selector:@selector(updateHelpMenu:) name:NSPreferencePaneUpdateHelpMenuNotification object:nil];
    [self updateNavigationButtons];
    return self;
}

- (NSButton *)barButton:(NSString *)title frame:(NSRect)frame action:(SEL)action
{
    NSButton *button = [[NSButton alloc] initWithFrame:frame];
    [button setTitle:title];
    [button setBezelStyle:NSBezelStyleRounded];
    [button setTarget:self];
    [button setAction:action];
    [button setAutoresizingMask:NSViewMinYMargin];
    return [button autorelease];
}

- (void)showWindow
{
    [_window makeKeyAndOrderFront:nil];
}

#pragma mark Navigation

- (void)updateNavigationButtons
{
    [_backButton setEnabled:_historyIndex > 0];
    [_forwardButton setEnabled:_historyIndex >= 0 && _historyIndex + 1 < (NSInteger)[_history count]];
}

- (void)recordHistory:(SPPane *)pane
{
    id entry = pane != nil ? (id)pane.identifier : (id)[NSNull null];
    if (_historyIndex >= 0 && [[_history objectAtIndex:_historyIndex] isEqual:entry])
        return;
    [_history removeObjectsInRange:NSMakeRange(_historyIndex + 1, [_history count] - _historyIndex - 1)];
    [_history addObject:entry];
    _historyIndex = [_history count] - 1;
}

- (void)goBack:(id)sender
{
    [self goToHistoryIndex:_historyIndex - 1];
}

- (void)goForward:(id)sender
{
    [self goToHistoryIndex:_historyIndex + 1];
}

- (void)goToHistoryIndex:(NSInteger)index
{
    if (index < 0 || index >= (NSInteger)[_history count])
        return;
    id entry = [_history objectAtIndex:index];
    SPPane *pane = [entry isKindOfClass:[NSString class]] ? [_catalog paneWithIdentifier:entry] : nil;
    [self navigateToPane:pane anchor:nil historyIndex:index searchText:nil mode:SPOpenPane];
}

- (void)showAllClicked:(id)sender
{
    [self showAll];
}

- (void)showAll
{
    [self showPane:nil];
}

- (void)showPane:(SPPane *)pane
{
    [self showPane:pane anchor:nil];
}

- (void)showPane:(SPPane *)pane anchor:(NSString *)anchor
{
    [self navigateToPane:pane anchor:anchor historyIndex:-1 searchText:nil mode:SPOpenPane];
}

- (void)restorePane:(SPPane *)pane
{
    [self navigateToPane:pane anchor:nil historyIndex:-1 searchText:nil mode:SPRestorePane];
}

- (void)showRelaunchedPane:(SPPane *)pane anchor:(NSString *)anchor
{
    [self navigateToPane:pane anchor:anchor historyIndex:-1 searchText:nil mode:SPOpenRelaunchedPane];
}

// The anchor of an x-apple.systempreferences URL (the text after the question mark) goes to
// the pane on show if it implements -handleSystemPreferencesAnchor:, see the header.
- (void)deliverAnchor:(NSString *)anchor toPane:(SPPane *)pane
{
    if ([anchor length] == 0 || pane == nil || pane != _currentPane)
        return;
    if ([_currentController respondsToSelector:@selector(handleSystemPreferencesAnchor:)])
        [(id<SPAnchorPane>)_currentController handleSystemPreferencesAnchor:anchor];
}

- (void)gridIconClicked:(SPGridView *)grid
{
    [self showPane:grid.clickedPane];
}

- (void)showPaneError:(SPPane *)pane detail:(NSString *)detail
{
    NSString *message = pane == nil
        ? NSLocalizedString(DARLING_USTR("The requested preferences can\u2019t be opened."), nil)
        : [NSString stringWithFormat:NSLocalizedString(DARLING_USTR("The \u201c%@\u201d preferences can\u2019t be opened."), nil), pane.label];
    NSAlert *alert = [[NSAlert alloc] init];
    [alert setAlertStyle:NSAlertStyleWarning];
    [alert setMessageText:message];
    [alert setInformativeText:detail];
    // A document or URL that started the application arrives before the window is on screen.
    [self showWindow];
    [alert runModal];
    [alert release];
}

- (void)showLoadError:(SPPane *)pane
{
    [self showPaneError:pane detail:NSLocalizedString(@"The preference pane could not be loaded.", nil)];
}

- (BOOL)confirmRelaunchForPane:(SPPane *)pane architecture:(SPArchitecture)architecture
{
    NSAlert *alert = [[NSAlert alloc] init];
    [alert setMessageText:NSLocalizedString(@"Quit and reopen System Preferences?", nil)];
    [alert setInformativeText:[NSString stringWithFormat:
        NSLocalizedString(@"To open the preferences for %@, System Preferences needs to reopen using %@.", nil),
        pane.label, SPProcessorName(architecture)]];
    [[alert addButtonWithTitle:NSLocalizedString(@"OK", nil)] setKeyEquivalent:@"\r"];
    [[alert addButtonWithTitle:NSLocalizedString(@"Cancel", nil)] setKeyEquivalent:@"\e"];
    [self showWindow];
    NSInteger answer = [alert runModal];
    [alert release];
    return answer == NSAlertFirstButtonReturn;
}

- (void)navigateToPane:(SPPane *)pane anchor:(NSString *)anchor historyIndex:(NSInteger)index
           searchText:(NSString *)text mode:(SPOpenMode)mode
{
    [self cancelOpeningRemotePane];
    if (_navigating || _leaveController != nil)
        return;
    // The sheet belongs to the pane: the user finishes with it before the pane is left.
    if ([_window attachedSheet] != nil) {
        NSBeep();
        return;
    }

    SPNavigation *navigation = [[SPNavigation alloc] init];
    navigation->pane = [pane retain];
    navigation->anchor = [anchor copy];
    navigation->searchText = [text copy];
    navigation->historyIndex = index;

    _navigating = YES;
    if (pane != nil || mode == SPOpenRelaunchedPane) {
        NSArray *architectures = [pane.bundle executableArchitectures];
        SPArchitecture running = SPRunningArchitecture();
        SPArchitecture helper = SPChooseExecutableArchitecture(architectures, [SPRemotePane helperPath]);
        if ((running == SPArchX86_64 || running == SPArchARM64) &&
            (helper == SPArchI386 || helper == SPArchPowerPC)) {
            navigation->helper = helper;
        } else {
            SPArchitecture chosen = SPChooseBundleArchitecture(architectures, [NSBundle mainBundle]);
            if (chosen != running) {
                if (mode == SPRestorePane)
                    goto done;
                if ([architectures count] == 0) {
                    [self showLoadError:pane];
                    goto done;
                }
                if (chosen == SPArchNone) {
                    [self showPaneError:pane detail:[NSString stringWithFormat:
                        NSLocalizedString(@"This preference pane requires %@. This installation cannot run it.", nil),
                        SPProcessorNames(architectures)]];
                    goto done;
                }
                if (mode == SPOpenRelaunchedPane) {
                    [self showPaneError:pane detail:NSLocalizedString(@"The preference pane could not be loaded after reopening System Preferences.", nil)];
                    goto done;
                }
                if (![self confirmRelaunchForPane:pane architecture:chosen])
                    goto done;
                navigation->restart = chosen;
            }
        }
    }

    if (pane == _currentPane) {
        _navigating = NO;
        [self showWindow];
        if (pane != nil)
            [self completeNavigation:navigation];
        [navigation release];
        return;
    }

    _pendingNavigation = [navigation retain];
    NSApplicationTerminateReply reply = [self requestLeavingCurrentPane:@selector(finishNavigation:)];
    if (reply != NSTerminateLater)
        [self finishNavigation:[NSNumber numberWithBool:reply == NSTerminateNow]];
    [navigation release];
    return;

done:
    _navigating = NO;
    [navigation release];
}

- (void)completeNavigation:(SPNavigation *)navigation
{
    if (navigation->historyIndex >= 0)
        _historyIndex = navigation->historyIndex;
    [self updateNavigationButtons];
    [self deliverAnchor:navigation->anchor toPane:navigation->pane];
    if (navigation->searchText != nil) {
        [_search setStringValue:navigation->searchText];
        [_grid setSearchText:navigation->searchText];
    }
}

- (void)finishNavigation:(NSNumber *)answer
{
    SPNavigation *navigation = _pendingNavigation;
    _pendingNavigation = nil;

    if ([answer boolValue] && navigation->restart != SPArchNone) {
        [[NSUserDefaults standardUserDefaults] synchronize];
        NSRect frame = [_window frame];
        int error = SPRelaunchForPane(navigation->restart, navigation->pane.path, navigation->anchor,
            NSMakePoint(NSMinX(frame), NSMaxY(frame)));
        if (error == 0) {
            [self leaveCurrentPane];
            _navigating = NO;
            [navigation release];
            [NSApp terminate:nil];
            return;
        }
        [self showPaneError:navigation->pane detail:[NSString stringWithFormat:
            NSLocalizedString(@"System Preferences could not reopen (%s).", nil), strerror(error)]];
    } else if ([answer boolValue]) {
        BOOL fromPane = _currentController != nil;
        [self leaveCurrentPane];
        BOOL shown;
        if (navigation->helper != SPArchNone) {
            // The grid is shown until the helper has loaded the pane.
            if (fromPane)
                [self enterGrid];
            int error;
            _remote = [[SPRemotePane alloc] initWithBundle:navigation->pane.bundle
                architecture:navigation->helper delegate:self error:&error];
            if (_remote != nil) {
                _remoteNavigation = navigation;
                [self showWindow];
                return;
            }
            // The restart path remains available if the helper cannot start.
            SPArchitecture fallback = SPChooseBundleArchitecture([navigation->pane.bundle executableArchitectures],
                [NSBundle mainBundle]);
            if (fallback == navigation->helper &&
                [self confirmRelaunchForPane:navigation->pane architecture:fallback]) {
                NSRect frame = [_window frame];
                error = SPRelaunchForPane(fallback, navigation->pane.path, navigation->anchor,
                    NSMakePoint(NSMinX(frame), NSMaxY(frame)));
                if (error == 0) {
                    _navigating = NO;
                    [navigation release];
                    [NSApp terminate:nil];
                    return;
                }
            }
            [self enterGrid];
            [self showPaneError:navigation->pane detail:[NSString stringWithFormat:
                NSLocalizedString(@"The preference pane helper could not start (%s).", nil), strerror(error)]];
            shown = NO;
            _navigating = NO;
        } else if (navigation->pane != nil) {
            shown = [self enterPane:navigation->pane];
        } else {
            [self enterGrid];
            _navigating = NO;
            shown = YES;
        }

        if (shown) {
            if (navigation->historyIndex < 0)
                [self recordHistory:navigation->pane];
            [self completeNavigation:navigation];
        } else {
            [self updateNavigationButtons];
        }
        [self showWindow];
        [navigation release];
        return;
    }
    _navigating = NO;
    [navigation release];
}

- (void)switchToPane:(NSNotification *)notification
{
    // A pane asks for another pane by its identifier (nil or empty: the grid).
    id object = [notification object];
    NSString *identifier = [object isKindOfClass:[NSString class]] ? object : nil;
    SPPane *target = [identifier length] != 0 ? [_catalog paneWithIdentifier:identifier] : nil;
    if ([identifier length] != 0 && target == nil)
        return;
    [self showPane:target];
}

#pragma mark Leaving a pane

// Synchronous answers are returned to the caller. For a deferred answer the
// selector receives an NSNumber with the pane's decision on the main thread.
- (NSApplicationTerminateReply)requestLeavingCurrentPane:(SEL)action
{
    NSPreferencePane *controller = _currentController;
    if (controller == nil)
        return NSTerminateNow;

    // Ending field editing lets the current field commit or refuse its value.
    if ([controller autoSaveTextFields] && ![_window makeFirstResponder:_window])
        return NSTerminateCancel;

    switch ([controller shouldUnselect]) {
    case NSUnselectNow:
        return NSTerminateNow;
    case NSUnselectLater: {
        _leaveAction = action;
        _leaveController = [controller retain];
        NSNotificationCenter *center = [NSNotificationCenter defaultCenter];
        [center addObserver:self selector:@selector(paneAnsweredLeave:)
                       name:NSPreferencePaneDoUnselectNotification object:controller];
        [center addObserver:self selector:@selector(paneAnsweredLeave:)
                       name:NSPreferencePaneCancelUnselectNotification object:controller];
        return NSTerminateLater;
    }
    default:
        return NSTerminateCancel;
    }
}

- (void)paneAnsweredLeave:(NSNotification *)notification
{
    if (![NSThread isMainThread]) {
        [self performSelectorOnMainThread:_cmd withObject:notification waitUntilDone:NO];
        return;
    }
    if (_leaveController == nil || [notification object] != _leaveController)
        return;
    NSNotificationCenter *center = [NSNotificationCenter defaultCenter];
    [center removeObserver:self name:NSPreferencePaneDoUnselectNotification object:_leaveController];
    [center removeObserver:self name:NSPreferencePaneCancelUnselectNotification object:_leaveController];
    [_leaveController release];
    _leaveController = nil;
    SEL action = _leaveAction;
    _leaveAction = NULL;
    [self performSelector:action withObject:
        [NSNumber numberWithBool:[[notification name] isEqualToString:NSPreferencePaneDoUnselectNotification]]];
}

// Nothing of a pane is on screen while its helper starts: the user may go elsewhere or quit.
- (void)cancelOpeningRemotePane
{
    if (_remoteNavigation == nil)
        return;
    [_remoteNavigation release];
    _remoteNavigation = nil;
    [_remote stop];
    [_remote release];
    _remote = nil;
    _navigating = NO;
}

- (NSApplicationTerminateReply)requestApplicationTermination
{
    [self cancelOpeningRemotePane];
    if (_navigating || _leaveController != nil)
        return NSTerminateCancel;
    _navigating = YES;
    NSApplicationTerminateReply reply = [self requestLeavingCurrentPane:@selector(finishTermination:)];
    if (reply == NSTerminateNow)
        [self leaveCurrentPane];
    if (reply != NSTerminateLater)
        _navigating = NO;
    return reply;
}

- (void)finishTermination:(NSNumber *)answer
{
    if ([answer boolValue])
        [self leaveCurrentPane];
    _navigating = NO;
    [NSApp replyToApplicationShouldTerminate:[answer boolValue]];
}

- (void)leaveCurrentPane
{
    NSPreferencePane *controller = _currentController;
    [self stopFollowingMainView];
    if (controller != nil) {
        [controller willUnselect];
        [[controller mainView] removeFromSuperview];
        [_paneScroll removeFromSuperview];
        [_paneScroll release];
        _paneScroll = nil;
        [controller didUnselect];
    }
    [_currentController release];
    _currentController = nil;
    [_remote stop];
    [_remote release];
    _remote = nil;
    [_currentPane release];
    _currentPane = nil;
    [_delegate preferencesWindow:self helpItemsChanged:nil];
}

#pragma mark Showing

- (void)resizeContentTo:(NSSize)size
{
    NSRect old = [_window frame];
    NSRect frame = [_window frameRectForContentRect:NSMakeRect(0, 0, size.width, size.height + kBarHeight)];
    frame.origin.x = old.origin.x;
    frame.origin.y = NSMaxY(old) - frame.size.height;
    // a window that grows is moved so that it is wholly on the screen
    NSScreen *screen = [self screen];
    if (screen != nil && (frame.size.width > old.size.width || frame.size.height > old.size.height)) {
        NSRect visible = [screen visibleFrame];
        CGFloat top = MIN(NSMaxY(old), NSMaxY(visible) - kTitleBarAllowance);
        frame.origin.y = MAX(top - frame.size.height, NSMinY(visible) + kBorderAllowance);
        frame.origin.x = MAX(MIN(old.origin.x, NSMaxX(visible) - frame.size.width), NSMinX(visible));
    }
    [_window setFrame:frame display:YES animate:NO];
    [_container setFrame:NSMakeRect(0, 0, size.width, size.height)];
    [_bar setFrame:NSMakeRect(0, size.height, size.width, kBarHeight)];
}

// The window follows the main view of the shown pane when the pane changes its size, as it
// does when the pane is selected.
- (void)followMainView:(NSView *)view
{
    [self stopFollowingMainView];
    [view setPostsFrameChangedNotifications:YES];
    _observedView = [view retain];
    [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(mainViewFrameChanged:)
        name:NSViewFrameDidChangeNotification object:view];
}

- (void)stopFollowingMainView
{
    if (_observedView != nil)
        [[NSNotificationCenter defaultCenter] removeObserver:self name:NSViewFrameDidChangeNotification object:_observedView];
    [_observedView release];
    _observedView = nil;
}

- (void)mainViewFrameChanged:(NSNotification *)notification
{
    NSView *view = [notification object];
    if (_fitting || _currentController == nil || [_currentController mainView] != view)
        return;
    [self showMainView:view ofPane:_currentController];
}

- (NSScreen *)screen
{
    return [_window screen] ?: [NSScreen mainScreen];
}

// The greatest height of a pane's main view with which the window still fits on its screen.
- (CGFloat)maximumViewHeight
{
    NSScreen *screen = [self screen];
    if (screen == nil)
        return CGFLOAT_MAX;
    // what the window adds around its content, such as a menu strip inside it
    CGFloat decoration = [_window frameRectForContentRect:NSMakeRect(0, 0, 100, 100)].size.height - 100;
    return [screen visibleFrame].size.height - kTitleBarAllowance - kBorderAllowance - decoration - kBarHeight;
}

// Puts the pane's main view into the window and sizes the window to it, with a scroll view around
// the view if it is taller than the screen has room for.
- (void)showMainView:(NSView *)view ofPane:(NSPreferencePane *)controller
{
    _fitting = YES;
    CGFloat limit = [self maximumViewHeight];
    if ([controller respondsToSelector:@selector(setSystemPreferencesMaximumViewHeight:)])
        [(id<SPFittingPane>)controller setSystemPreferencesMaximumViewHeight:limit];

    NSSize size = [view frame].size;
    if (size.height <= limit) {
        CGFloat width = MAX(size.width, kMinimumWidth);
        [self resizeContentTo:NSMakeSize(width, size.height)];
        [view setFrameOrigin:NSMakePoint(floor((width - size.width) / 2), 0)];
        if ([view superview] != _container) {
            [view setAutoresizingMask:NSViewMinXMargin | NSViewMaxXMargin];
            [_container addSubview:view];
            [_paneScroll removeFromSuperview];
            [_paneScroll release];
            _paneScroll = nil;
        }
    } else {
        CGFloat width = MAX(size.width + [NSScroller scrollerWidth], kMinimumWidth);
        [self resizeContentTo:NSMakeSize(width, limit)];
        if (_paneScroll == nil) {
            _paneScroll = [[NSScrollView alloc] initWithFrame:NSMakeRect(0, 0, width, limit)];
            [_paneScroll setHasVerticalScroller:YES];
            [_paneScroll setAutohidesScrollers:YES];
            [_paneScroll setBorderType:NSNoBorder];
            [_paneScroll setDrawsBackground:NO];
            SPFlippedView *document = [[SPFlippedView alloc] initWithFrame:NSMakeRect(0, 0, width, size.height)];
            [_paneScroll setDocumentView:document];
            [document release];
            [view removeFromSuperview];
            [view setAutoresizingMask:NSViewNotSizable];    // it keeps its size in there
            [[_paneScroll documentView] addSubview:view];
            [_container addSubview:_paneScroll];
        }
        [_paneScroll setFrame:NSMakeRect(0, 0, width, limit)];
        CGFloat documentWidth = width - [NSScroller scrollerWidth];
        [[_paneScroll documentView] setFrameSize:NSMakeSize(documentWidth, size.height)];
        [view setFrameOrigin:NSMakePoint(floor((documentWidth - size.width) / 2), 0)];
        [_paneScroll tile];
    }
    _fitting = NO;
}

// The window can get its menu strip only when it becomes the main window.
- (void)windowDidBecomeMain:(NSNotification *)notification
{
    [self performSelector:@selector(refitMainView) withObject:nil afterDelay:0];
}

- (void)refitMainView
{
    if (_currentController != nil)
        [self showMainView:[_currentController mainView] ofPane:_currentController];
}

- (void)enterGrid
{
    [_grid reloadData];
    [_grid setFrame:NSMakeRect(0, 0, [SPGridView gridWidth], _grid.preferredHeight)];
    [self resizeContentTo:NSMakeSize([SPGridView gridWidth], _grid.preferredHeight)];
    [_container addSubview:_grid];
    [_window setTitle:NSLocalizedString(@"System Preferences", nil)];
    [_search setStringValue:@""];
    [_grid setSearchText:@""];
    [_window makeFirstResponder:_search];
    [[NSUserDefaults standardUserDefaults] removeObjectForKey:@"LastSelectedPane"];
}

- (NSPreferencePane *)controllerForPane:(SPPane *)pane
{
    NSPreferencePane *controller = [_controllers objectForKey:pane.identifier];
    if (controller != nil)
        return controller;

    NSBundle *bundle = pane.bundle;
    Class principal = [bundle load] ? [bundle principalClass] : Nil;
    if (principal == Nil || ![principal isSubclassOfClass:[NSPreferencePane class]])
        return nil;
    controller = [[[principal alloc] initWithBundle:bundle] autorelease];
    if (controller != nil)
        [_controllers setObject:controller forKey:pane.identifier];
    return controller;
}

- (BOOL)enterPane:(SPPane *)pane
{
    NSPreferencePane *controller = [self controllerForPane:pane];
    NSView *view = [controller mainView];
    if (view == nil)
        view = [controller loadMainView];
    if (view == nil) {
        [self showLoadError:pane];
        [self enterGrid];
        _navigating = NO;
        return NO;
    }

    return [self showLoadedPane:pane controller:controller view:view];
}

- (BOOL)showLoadedPane:(SPPane *)pane controller:(NSPreferencePane *)controller view:(NSView *)view
{
    if ([_catalog addPane:pane])
        [_delegate preferencesWindowDidAddPane:self];
    [controller willSelect];

    [_grid removeFromSuperview];
    [self showMainView:view ofPane:controller];
    [self followMainView:view];

    _currentPane = [pane retain];
    _currentController = [controller retain];
    [_window setTitle:pane.title];
    // Once selected, the pane can ask to show a different pane from didSelect.
    _navigating = NO;
    [controller didSelect];
    if (_currentPane != pane)
        return NO;

    NSView *first = [controller firstKeyView];
    if (first != nil)
        [_window setInitialFirstResponder:first];
    NSView *initial = [controller initialKeyView];
    if (initial != nil)
        [_window makeFirstResponder:initial];

    [[NSUserDefaults standardUserDefaults] setObject:pane.identifier forKey:@"LastSelectedPane"];
    [self publishStaticHelpItems:pane];
    return YES;
}

- (void)remotePaneDidLoad:(SPRemotePane *)controller
{
    if (controller != _remote || _remoteNavigation == nil)
        return;

    SPNavigation *navigation = _remoteNavigation;
    _remoteNavigation = nil;
    if ([self showLoadedPane:navigation->pane controller:controller view:[controller mainView]]) {
        if (navigation->historyIndex < 0)
            [self recordHistory:navigation->pane];
        [self completeNavigation:navigation];
    }
    [navigation release];
}

- (void)remotePane:(SPRemotePane *)controller failed:(NSString *)message
{
    if (controller != _remote)
        return;
    SPPane *pane = [_currentPane retain];
    if (pane == nil && _remoteNavigation != nil)
        pane = [_remoteNavigation->pane retain];
    if (_leaveController == controller)
        [controller replyToShouldUnselect:NO];
    [_remoteNavigation release];
    _remoteNavigation = nil;
    [_pendingNavigation release];
    _pendingNavigation = nil;
    _navigating = YES;
    [self leaveCurrentPane];
    [self enterGrid];
    [self updateNavigationButtons];
    [self showPaneError:pane detail:message];
    _navigating = NO;
    [pane release];
}

- (BOOL)remotePaneShouldForceQuit:(SPRemotePane *)controller whileOpening:(BOOL)opening
{
    if (controller != _remote)
        return NO;
    NSAlert *alert = [[NSAlert alloc] init];
    [alert setMessageText:opening ?
        NSLocalizedString(@"The preference pane is taking a long time to open.", nil) :
        NSLocalizedString(@"The preference pane is taking a long time to close.", nil)];
    [alert addButtonWithTitle:NSLocalizedString(@"Wait", nil)];
    [alert addButtonWithTitle:NSLocalizedString(@"Force Quit Pane", nil)];
    NSInteger answer = [alert runModal];
    [alert release];
    return answer == NSAlertSecondButtonReturn;
}

#pragma mark Search

- (void)controlTextDidChange:(NSNotification *)notification
{
    if ([notification object] != _search)
        return;
    NSString *text = [_search stringValue];
    if (_currentPane != nil && [text length] != 0) {
        // searching from a pane goes back to the grid, where the matches are marked
        [self navigateToPane:nil anchor:nil historyIndex:-1 searchText:text mode:SPOpenPane];
        return;
    }
    [_grid setSearchText:text];
}

#pragma mark Help menu

- (void)publishStaticHelpItems:(SPPane *)pane
{
    id items = [pane.bundle objectForInfoDictionaryKey:NSPrefPaneHelpMenuInfoPListKey];
    [_delegate preferencesWindow:self helpItemsChanged:[items isKindOfClass:[NSArray class]] ? items : nil];
}

- (void)updateHelpMenu:(NSNotification *)notification
{
    // the notification's object is the array of items, see -[NSPreferencePane updateHelpMenuWithArray:]
    id items = [notification object];
    [_delegate preferencesWindow:self helpItemsChanged:[items isKindOfClass:[NSArray class]] ? items : nil];
}

#pragma mark NSWindowDelegate

- (BOOL)windowShouldClose:(id)sender
{
    // Closing leaves the pane like any other way out.
    if (_navigating || _leaveController != nil)
        return NO;
    if (_currentController == nil)
        return YES;
    _navigating = YES;
    NSApplicationTerminateReply reply = [self requestLeavingCurrentPane:@selector(finishClosing:)];
    if (reply != NSTerminateLater)
        [self finishClosing:[NSNumber numberWithBool:reply == NSTerminateNow]];
    return NO;
}

- (void)finishClosing:(NSNumber *)answer
{
    if ([answer boolValue]) {
        [self leaveCurrentPane];
        _navigating = NO;
        [_window close];
    } else {
        _navigating = NO;
    }
}

@end
