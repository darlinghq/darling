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

#import "SPPaneCatalog.h"

@class SPGridView, SPNavigation, NSPreferencePane, SPRemotePane;
@class SPWindowController;

@protocol SPWindowControllerDelegate <NSObject>
- (void)preferencesWindow:(SPWindowController *)controller helpItemsChanged:(NSArray *)items;
- (void)preferencesWindowDidAddPane:(SPWindowController *)controller;
@end

// The application's window: a bar with Back, Forward, Show All and a search
// field above either the grid of panes or one hosted preference pane.
//
// A pane is hosted through the NSPreferencePane lifecycle: loadMainView, then
// willSelect, the view in the window (which is resized to it), didSelect; and
// on the way out shouldUnselect (possibly answered later through
// replyToShouldUnselect:), willUnselect, didUnselect.
@interface SPWindowController : NSObject <NSWindowDelegate> {
    NSWindow *_window;
    SPPaneCatalog *_catalog;
    SPGridView *_grid;
    NSView *_container, *_bar;
    NSButton *_backButton, *_forwardButton;
    NSSearchField *_search;

    SPPane *_currentPane;
    NSPreferencePane *_currentController;
    NSView *_observedView;
    NSScrollView *_paneScroll;
    BOOL _fitting;
    NSMutableDictionary *_controllers;  // loaded panes by identifier

    NSMutableArray *_history;          // pane identifiers, NSNull for the grid
    NSInteger _historyIndex;
    BOOL _navigating;
    SPNavigation *_pendingNavigation, *_remoteNavigation;
    SPRemotePane *_remote;
    NSPreferencePane *_leaveController;
    SEL _leaveAction;
    id<SPWindowControllerDelegate> _delegate;
}

- (instancetype)initWithCatalog:(SPPaneCatalog *)catalog;

@property (readonly, retain) NSWindow *window;
@property (readonly, retain) SPPaneCatalog *catalog;
// The pane on show, nil for the grid.
@property (readonly, retain) SPPane *currentPane;

- (void)showWindow;
- (void)showAll;
- (void)showPane:(SPPane *)pane;
// Shows the pane, then hands it the anchor of an x-apple.systempreferences URL (the text after
// the question mark). The public NSPreferencePane has no method for an anchor, so the host has a
// convention of its own: a pane that implements
//     - (void)handleSystemPreferencesAnchor:(NSString *)anchor;
// is sent the percent-decoded anchor after didSelect, or while it is on show when the URL is
// opened again. A pane without the method ignores the anchor. What an anchor names (a tab, a
// list item) is up to the pane.
//
// The window never grows beyond the screen. A pane that implements
//     - (void)setSystemPreferencesMaximumViewHeight:(CGFloat)height;
// is told how tall its main view can be and may scroll its own content; a main view that is
// still taller is put in a scroll view.
- (void)showPane:(SPPane *)pane anchor:(NSString *)anchor;

// Opening at startup never asks to restart. A relaunch that still cannot
// open its pane presents the error and stays in this process.
- (void)restorePane:(SPPane *)pane;
- (void)showRelaunchedPane:(SPPane *)pane anchor:(NSString *)anchor;

- (NSApplicationTerminateReply)requestApplicationTermination;
// Ends selection after the pane has agreed to leave.
- (void)leaveCurrentPane;

@property (assign) id<SPWindowControllerDelegate> delegate;

@end
