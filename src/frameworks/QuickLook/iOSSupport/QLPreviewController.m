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

#import <UIKit/UIKit.h>

// The Mac Catalyst preview controller. It has no previewers of its own yet: it keeps its data source's items and
// the current index, and shows an empty view.

NS_ASSUME_NONNULL_BEGIN

@class QLPreviewController;
@protocol QLPreviewItem;

@protocol QLPreviewControllerDataSource <NSObject>
- (NSInteger)numberOfPreviewItemsInPreviewController:(QLPreviewController *)controller;
- (id<QLPreviewItem>)previewController:(QLPreviewController *)controller previewItemAtIndex:(NSInteger)index;
@end

@protocol QLPreviewControllerDelegate <NSObject>
@optional
- (void)previewControllerWillDismiss:(QLPreviewController *)controller;
- (void)previewControllerDidDismiss:(QLPreviewController *)controller;
@end

@interface QLPreviewController : UIViewController
+ (BOOL)canPreviewItem:(id<QLPreviewItem>)item;
@property (nonatomic, weak, nullable) id<QLPreviewControllerDataSource> dataSource;
@property (nonatomic, weak, nullable) id<QLPreviewControllerDelegate> delegate;
@property (nonatomic) NSInteger currentPreviewItemIndex;
@property (nonatomic, readonly, nullable) id<QLPreviewItem> currentPreviewItem;
- (void)reloadData;
- (void)refreshCurrentPreviewItem;
@end

NS_ASSUME_NONNULL_END

@implementation QLPreviewController

// Nothing can be previewed until there are previewers.
+ (BOOL)canPreviewItem:(id<QLPreviewItem>)item
{
	return NO;
}

- (NSInteger)itemCount
{
	return self.dataSource ? [self.dataSource numberOfPreviewItemsInPreviewController: self] : 0;
}

- (id<QLPreviewItem>)currentPreviewItem
{
	NSInteger count = [self itemCount];
	if (_currentPreviewItemIndex < 0 || _currentPreviewItemIndex >= count)
		return nil;
	return [self.dataSource previewController: self previewItemAtIndex: _currentPreviewItemIndex];
}

- (void)reloadData
{
	NSInteger count = [self itemCount];
	if (_currentPreviewItemIndex >= count)
		_currentPreviewItemIndex = count > 0 ? count - 1 : 0;
}

- (void)refreshCurrentPreviewItem
{
}

@end
