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

#import "PHPickerInternal.h"
#import "PHPickerItem.h"

// There is no photo library in Darling. The picker lists the image and video files of the Pictures folder, or of a
// folder the user chooses, newest first. Its results have no asset identifier, as with a configuration without a library.

static const CGFloat PickerMargin = 12, PickerMinimumRow = 32, PickerMaximumRow = 256;

@interface PHPickerViewController () <NSTableViewDataSource, NSTableViewDelegate>
@end

@implementation PHPickerViewController {
    NSInteger _selectionLimit;
    NSArray<_PHPickerItem *> *_items;
    NSMutableArray<_PHPickerItem *> *_selectedItems;
    NSURL *_folder;
    NSProgress *_listing; // cancelled when nobody waits for it any more
    BOOL _finished;
    NSTableView *_table;
    NSTextField *_status;
    NSArray<NSButton *> *_buttons;
    NSButton *_addButton;
}

- (instancetype)initWithConfiguration:(PHPickerConfiguration *)configuration
{
    NSParameterAssert(configuration != nil);
    // QUIRK: these two end the program. Undocumented; black-box observation on macOS 26.7.3 (tier 2), test photosui_picker.m.
    NSParameterAssert(configuration.selectionLimit >= 0);
    NSAssert(configuration.preselectedAssetIdentifiers.count == 0 || [configuration _hasPhotoLibrary],
        @"Preselected assets need a configuration with a photo library");
    if ((self = [super initWithNibName:nil bundle:nil])) {
        _configuration = [configuration copy];
        _selectionLimit = configuration.selectionLimit;
        _items = @[];
        _selectedItems = [NSMutableArray new];
        // QUIRK: undocumented; black-box observation on macOS 26.7.3 (tier 2), test photosui_picker.m.
        self.preferredContentSize = NSMakeSize(780, 620);
    }
    return self;
}

// The view can outlive the picker, and its controls do not retain their targets.
- (void)dealloc
{
    [_listing cancel];
    _table.delegate = nil;
    _table.dataSource = nil;
    _table.target = nil;
    for (NSButton *button in _buttons)
        button.target = nil;
}

- (BOOL)_isContinuous
{
    return _configuration.selection == PHPickerConfigurationSelectionContinuous
        || _configuration.selection == PHPickerConfigurationSelectionContinuousAndOrdered;
}

- (NSButton *)_buttonWithTitle:(NSString *)title action:(SEL)action right:(CGFloat)right in:(NSView *)view
{
    NSButton *button = [NSButton buttonWithTitle:title target:self action:action];
    [button sizeToFit];
    CGFloat width = MAX(NSWidth(button.frame), 80);
    button.frame = NSMakeRect(right - width, PickerMargin, width, NSHeight(button.frame));
    button.autoresizingMask = NSViewMinXMargin;
    [view addSubview:button];
    _buttons = [_buttons ?: @[] arrayByAddingObject:button];
    return button;
}

- (void)loadView
{
    NSSize size = self.preferredContentSize;
    NSView *view = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, size.width, size.height)];
    CGFloat right = size.width - PickerMargin, bottom = PickerMargin;

    // The program shows its own buttons around a picker with continuous selection.
    if (![self _isContinuous]) {
        _addButton = [self _buttonWithTitle:@"Add" action:@selector(_add:) right:right in:view];
        _addButton.keyEquivalent = @"\r";
        _addButton.enabled = NO;
        NSButton *cancel = [self _buttonWithTitle:@"Cancel" action:@selector(_cancel:) right:NSMinX(_addButton.frame) - 8 in:view];
        cancel.keyEquivalent = @"\033";
        right = NSMinX(cancel.frame) - 8;
    }
    if (!(_configuration.disabledCapabilities & PHPickerCapabilitiesCollectionNavigation)) {
        NSButton *folder = [self _buttonWithTitle:@"Folder…" action:@selector(_chooseFolder:) right:right in:view];
        right = NSMinX(folder.frame) - 8;
    }
    _status = [NSTextField labelWithString:@""];
    _status.frame = NSMakeRect(PickerMargin, PickerMargin + 4, right - PickerMargin, 18);
    _status.autoresizingMask = NSViewWidthSizable;
    [view addSubview:_status];
    bottom += 40;

    NSScrollView *scroll = [[NSScrollView alloc] initWithFrame:NSMakeRect(0, bottom, size.width, size.height - bottom)];
    scroll.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    scroll.hasVerticalScroller = YES;
    _table = [[NSTableView alloc] initWithFrame:scroll.bounds];
    NSTableColumn *column = [[NSTableColumn alloc] initWithIdentifier:@"item"];
    column.width = size.width - 20;
    column.resizingMask = NSTableColumnAutoresizingMask;
    [_table addTableColumn:column];
    _table.headerView = nil;
    _table.rowHeight = _configuration.mode == PHPickerModeCompact ? 40 : 64;
    _table.allowsMultipleSelection = _selectionLimit != 1;
    _table.dataSource = self;
    _table.delegate = self;
    _table.target = self;
    _table.doubleAction = @selector(_add:);
    scroll.documentView = _table;
    [view addSubview:scroll];
    self.view = view;
    [self _listFolder:[NSFileManager.defaultManager URLsForDirectory:NSPicturesDirectory inDomains:NSUserDomainMask].firstObject];
}

#pragma mark Files

- (void)_listFolder:(NSURL *)folder
{
    [_listing cancel];
    NSProgress *listing = [NSProgress discreteProgressWithTotalUnitCount:-1];
    _listing = listing;
    _folder = folder;
    PHPickerFilter *filter = _configuration.filter;
    [_table deselectAll:nil];
    _status.stringValue = @"Loading…";
    // The picker must not be kept, and so not be deallocated, by another thread.
    __weak PHPickerViewController *weakSelf = self;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        NSArray *items = folder ? PHPickerItemsInFolder(folder, filter, listing) : @[];
        dispatch_async(dispatch_get_main_queue(), ^{
            if (!listing.cancelled)
                [weakSelf _showItems:items];
        });
    });
}

- (void)_showItems:(NSArray<_PHPickerItem *> *)items
{
    // Before the rows change their meaning.
    [_table deselectAll:nil];
    _items = items;
    [_table reloadData];
    [self _selectionChanged];
}

- (void)_chooseFolder:(id)sender
{
    NSOpenPanel *panel = [NSOpenPanel openPanel];
    panel.canChooseDirectories = YES;
    panel.canChooseFiles = NO;
    if ([panel runModal] == NSModalResponseOK)
        [self _listFolder:panel.URL];
}

#pragma mark Table

- (NSInteger)numberOfRowsInTableView:(NSTableView *)table
{
    return _items.count;
}

- (void)_loadThumbnailOfItem:(_PHPickerItem *)item
{
    if (item->_thumbnailRequested || item->_video)
        return;
    item->_thumbnailRequested = YES;
    static dispatch_queue_t queue;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ queue = dispatch_queue_create("org.darlinghq.PhotosUI.thumbnails", DISPATCH_QUEUE_SERIAL); });
    __weak PHPickerViewController *weakSelf = self;
    NSProgress *listing = _listing;
    dispatch_async(queue, ^{
        if (listing.cancelled)
            return;
        NSImage *image = [[NSImage alloc] initWithContentsOfURL:item->_url];
        dispatch_async(dispatch_get_main_queue(), ^{
            NSSize size = image.size;
            if (size.width <= 0 || size.height <= 0)
                return;
            // Keeps a small copy, not the whole photo.
            CGFloat scale = MIN(1, PickerMaximumRow / MAX(size.width, size.height));
            NSImage *thumbnail = [[NSImage alloc] initWithSize:NSMakeSize(MAX(1, size.width * scale), MAX(1, size.height * scale))];
            [thumbnail lockFocus];
            [image drawInRect:NSMakeRect(0, 0, thumbnail.size.width, thumbnail.size.height)
                     fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1];
            [thumbnail unlockFocus];
            item->_thumbnail = thumbnail;
            [weakSelf _showThumbnailOfItem:item];
        });
    });
}

- (void)_showThumbnailOfItem:(_PHPickerItem *)item
{
    NSUInteger row = [_items indexOfObjectIdenticalTo:item];
    if (row != NSNotFound)
        [[_table viewAtColumn:0 row:row makeIfNecessary:NO] imageView].image = item->_thumbnail;
}

- (NSView *)tableView:(NSTableView *)table viewForTableColumn:(NSTableColumn *)column row:(NSInteger)row
{
    _PHPickerItem *item = _items[row];
    CGFloat height = table.rowHeight;
    NSTableCellView *cell = [[NSTableCellView alloc] initWithFrame:NSMakeRect(0, 0, column.width, height)];
    NSImageView *imageView = [[NSImageView alloc] initWithFrame:NSMakeRect(4, 2, height - 4, height - 4)];
    imageView.imageScaling = NSImageScaleProportionallyUpOrDown;
    imageView.image = item->_thumbnail;
    NSTextField *name = [NSTextField labelWithString:item->_url.lastPathComponent];
    name.frame = NSMakeRect(height + 8, (height - 18) / 2, MAX(0, column.width - height - 12), 18);
    name.autoresizingMask = NSViewWidthSizable;
    [cell addSubview:imageView];
    [cell addSubview:name];
    cell.imageView = imageView;
    cell.textField = name;
    [self _loadThumbnailOfItem:item];
    return cell;
}

- (NSIndexSet *)tableView:(NSTableView *)table selectionIndexesForProposedSelection:(NSIndexSet *)proposed
{
    // Fewer rows are always possible, also after the limit was lowered.
    NSIndexSet *selected = table.selectedRowIndexes;
    return [self _isOverLimit:proposed.count] && ![selected containsIndexes:proposed] ? selected : proposed;
}

- (void)tableViewSelectionDidChange:(NSNotification *)notification
{
    [self _selectionChanged];
}

#pragma mark Selection

// As documented, the limit includes the preselected assets.
- (BOOL)_isOverLimit:(NSUInteger)count
{
    return _selectionLimit > 0 && count + _configuration.preselectedAssetIdentifiers.count > (NSUInteger)_selectionLimit;
}

- (BOOL)_canAdd
{
    return _selectedItems.count > 0 && ![self _isOverLimit:_selectedItems.count];
}

- (void)_selectionChanged
{
    NSArray *before = [_selectedItems copy];
    NSMutableOrderedSet *rows = [NSMutableOrderedSet orderedSetWithArray:[_items objectsAtIndexes:_table.selectedRowIndexes]];
    // In the order of the selection.
    [_selectedItems filterUsingPredicate:[NSPredicate predicateWithBlock:^BOOL(id item, NSDictionary *bindings) {
        return [rows containsObject:item];
    }]];
    [rows minusSet:[NSSet setWithArray:_selectedItems]];
    [_selectedItems addObjectsFromArray:rows.array];
    _addButton.enabled = [self _canAdd];
    _status.stringValue = _items.count == 0 ? @"No photos or videos"
        : [NSString stringWithFormat:@"%lu of %lu selected", (unsigned long)_selectedItems.count, (unsigned long)_items.count];
    if ([self _isContinuous] && ![before isEqual:_selectedItems])
        [self.delegate picker:self didFinishPicking:[self _results]];
}

// The preselected assets cannot be shown, so they stay selected. As documented, they come without an item provider.
- (NSMutableArray<PHPickerResult *> *)_preselectedResults
{
    NSMutableArray *results = [NSMutableArray array];
    for (NSString *identifier in _configuration.preselectedAssetIdentifiers)
        [results addObject:[[PHPickerResult alloc] _initWithItemProvider:[NSItemProvider new] assetIdentifier:identifier]];
    return results;
}

- (NSArray<PHPickerResult *> *)_results
{
    NSMutableArray *results = [self _preselectedResults];
    for (_PHPickerItem *item in _selectedItems) {
        NSURL *url = item->_url;
        NSItemProvider *provider = [[NSItemProvider alloc] init];
        provider.suggestedName = url.lastPathComponent.stringByDeletingPathExtension;
        [provider registerFileRepresentationForTypeIdentifier:item->_type
                                                  fileOptions:0
                                                   visibility:NSItemProviderRepresentationVisibilityAll
                                                  loadHandler:^NSProgress *(void (^completion)(NSURL *, BOOL, NSError *)) {
                                                      completion(url, NO, nil);
                                                      return nil;
                                                  }];
        [results addObject:[[PHPickerResult alloc] _initWithItemProvider:provider assetIdentifier:nil]];
    }
    return results;
}

// The program dismisses the picker when it gets the results.
- (void)_finishWithResults:(NSArray<PHPickerResult *> *)results
{
    if (_finished)
        return;
    _finished = YES;
    [self.delegate picker:self didFinishPicking:results];
}

- (void)viewWillAppear
{
    [super viewWillAppear];
    // Shown again after it finished: starts over, with the files that are there now. The view also appears when its
    // window is restored, which keeps the selection.
    if (_finished) {
        _finished = NO;
        [self _listFolder:_folder];
    }
}

- (void)_add:(id)sender
{
    if (![self _isContinuous] && [self _canAdd])
        [self _finishWithResults:[self _results]];
}

- (void)_cancel:(id)sender
{
    [self _finishWithResults:[self _preselectedResults]];
}

#pragma mark Control by the program

- (void)updatePickerUsingConfiguration:(PHPickerUpdateConfiguration *)configuration
{
    NSParameterAssert(configuration.selectionLimit >= 0);
    // QUIRK: `configuration` stays the one the picker was created with. Undocumented; black-box observation on macOS
    // 26.7.3 (tier 2), test photosui_picker.m.
    _selectionLimit = configuration.selectionLimit;
    _table.allowsMultipleSelection = _selectionLimit != 1;
    _addButton.enabled = [self _canAdd];
}

// No item has an asset identifier, and assets that are not selected are ignored.
- (void)deselectAssetsWithIdentifiers:(NSArray<NSString *> *)identifiers
{
}

- (void)moveAssetWithIdentifier:(NSString *)identifier afterAssetWithIdentifier:(NSString *)afterIdentifier
{
}

- (void)scrollToInitialPosition
{
    if (_items.count > 0)
        [_table scrollRowToVisible:0];
}

- (void)_scaleRowsBy:(CGFloat)factor
{
    (void)self.view;
    _table.rowHeight = MIN(MAX(_table.rowHeight * factor, PickerMinimumRow), PickerMaximumRow);
    NSIndexSet *selected = _table.selectedRowIndexes;
    [_table reloadData];
    [_table selectRowIndexes:selected byExtendingSelection:NO];
}

- (void)zoomIn
{
    [self _scaleRowsBy:1.5];
}

- (void)zoomOut
{
    [self _scaleRowsBy:1 / 1.5];
}

@end
