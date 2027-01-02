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
 * UIActivityViewController: a menu of the activities that apply to the items,
 * the application's own first, then copying, saving and printing.  Mac
 * services (Mail, Messages, AirDrop) are not available.
 */
#import "UIKitPanelPrivate.h"
#import "ShareSheetPrivate.h"
#import <UIKitMacHelper/UIMHPanels.h>

@interface UIActivityViewController () <_UIPanelController>
@end

@interface NSObject (UIKitActivityItemsSource)
- (NSArray *)applicationActivitiesForActivityItemsConfiguration;
@end

@implementation UIActivityViewController {
	NSArray *_items;
	NSArray<UIActivity *> *_activities;
	NSArray<UIActivityType> *_excluded;
	UIPopoverPresentationController *_popover;
	NSUInteger _generation;
}

- (instancetype)initWithActivityItems:(NSArray *)activityItems
                applicationActivities:(NSArray<__kindof UIActivity *> *)applicationActivities
{
	if ((self = [super initWithNibName:nil bundle:nil])) {
		_items = [activityItems copy];
		_activities = [applicationActivities copy];
		/* The default observed under Mac Catalyst (macOS 27.3). */
		[self setModalPresentationStyle:UIModalPresentationPopover];
	}
	return self;
}

- (instancetype)initWithActivityItemsConfiguration:(id<UIActivityItemsConfigurationReading>)configuration
{
	NSArray *activities = nil;
	if ([(id)configuration respondsToSelector:@selector(applicationActivitiesForActivityItemsConfiguration)])
		activities = [(id)configuration applicationActivitiesForActivityItemsConfiguration];
	return [self initWithActivityItems:[configuration itemProvidersForActivityItemsConfiguration]
	             applicationActivities:activities];
}

- (NSArray<UIActivityType> *)excludedActivityTypes { return _excluded; }
- (void)setExcludedActivityTypes:(NSArray<UIActivityType> *)types { _excluded = [types copy]; }

- (UIPresentationController *)_builtInPresentationController
{
	return [[_UIPanelPresentationController alloc] _initWithPanelController:self];
}

/* An application places the menu through the popover controller. */
- (UIPopoverPresentationController *)popoverPresentationController
{
	if (_popover == nil)
		_popover = [[UIPopoverPresentationController alloc] initWithPresentedViewController:self
		                                                          presentingViewController:nil];
	return _popover;
}

/* The items for one activity; placeholders when type is nil. */
- (NSArray *)_itemsForType:(UIActivityType)type
{
	NSMutableArray *result = [NSMutableArray array];
	for (id item in _items) {
		id value = item;
		if (type == nil && [item respondsToSelector:@selector(activityViewControllerPlaceholderItem:)])
			value = [item activityViewControllerPlaceholderItem:self];
		else if (type != nil && [item respondsToSelector:@selector(activityViewController:itemForActivityType:)])
			value = [item activityViewController:self itemForActivityType:type];
		if (value != nil)
			[result addObject:value];
	}
	return result;
}

static BOOL copyable(id item)
{
	return [item isKindOfClass:[NSString class]] || [item isKindOfClass:[NSURL class]]
	       || [item isKindOfClass:[UIImage class]];
}

- (void)_copyItems:(NSArray *)items
{
	NSMutableArray *strings = [NSMutableArray array];
	NSMutableArray *images = [NSMutableArray array];
	for (id item in items) {
		if ([item isKindOfClass:[NSString class]])
			[strings addObject:item];
		else if ([item isKindOfClass:[NSURL class]])
			[strings addObject:[item absoluteString]];
		else if ([item isKindOfClass:[UIImage class]])
			[images addObject:item];
	}
	if ([images count] > 0) {
		NSMutableArray *entries = [NSMutableArray array];
		for (UIImage *image in images) {
			NSData *data = UIImagePNGRepresentation(image);
			if (data != nil)
				[entries addObject:[NSDictionary dictionaryWithObject:data forKey:@"public.png"]];
		}
		[[UIPasteboard generalPasteboard] setItems:entries];
	} else {
		[[UIPasteboard generalPasteboard] setStrings:strings];
	}
}

- (void)_runPanel
{
	NSArray *placeholders = [self _itemsForType:nil];
	NSMutableArray<NSString *> *titles = [NSMutableArray array];
	NSMutableArray *choices = [NSMutableArray array];
	for (UIActivity *activity in _activities) {
		if ([_excluded containsObject:[activity activityType]]
		    || ![activity canPerformWithActivityItems:placeholders])
			continue;
		[titles addObject:[activity activityTitle] ?: @""];
		[choices addObject:activity];
	}
	BOOL canCopy = NO, images = NO, printable = [placeholders count] > 0;
	for (id item in placeholders) {
		canCopy = canCopy || copyable(item);
		images = images || [item isKindOfClass:[UIImage class]];
		printable = printable && ([item isKindOfClass:[UIImage class]]
		                          || ([item isKindOfClass:[NSURL class]] && [UIPrintInteractionController canPrintURL:item]));
	}
	void (^builtIn)(BOOL, UIActivityType, NSString *) = ^(BOOL applies, UIActivityType type, NSString *title) {
		if (!applies || [self->_excluded containsObject:type])
			return;
		[titles addObject:title];
		[choices addObject:type];
	};
	builtIn(canCopy, UIActivityTypeCopyToPasteboard, @"Copy");
	builtIn(images, UIActivityTypeSaveToCameraRoll, @"Save Image");
	builtIn(printable, UIActivityTypePrint, @"Print");
	if ([titles count] == 0) {
		[self _finishType:nil completed:NO items:nil];
		return;
	}
	CGRect anchor = _popover != nil
		? _UIKitAnchorRect([_popover sourceView], [_popover sourceRect], [_popover barButtonItem]) : CGRectNull;
	NSUInteger generation = ++_generation;
	[UIMHPanels showMenuWithTitles:titles atRect:anchor completion:^(NSUInteger index) {
		if (generation != self->_generation)
			return;
		if (index >= [choices count]) {
			[self _finishType:nil completed:NO items:nil];
			return;
		}
		id choice = [choices objectAtIndex:index];
		if ([choice isKindOfClass:[UIActivity class]])
			[self _performActivity:choice];
		else
			[self _performBuiltIn:choice];
	}];
}

- (void)_performBuiltIn:(UIActivityType)type
{
	NSArray *items = [self _itemsForType:type];
	if ([type isEqualToString:UIActivityTypeCopyToPasteboard]) {
		[self _copyItems:items];
	} else if ([type isEqualToString:UIActivityTypeSaveToCameraRoll]) {
		for (id item in items)
			if ([item isKindOfClass:[UIImage class]])
				UIImageWriteToSavedPhotosAlbum(item, nil, NULL, NULL);
	} else {
		UIPrintInteractionController *printer = [UIPrintInteractionController sharedPrintController];
		[printer setPrintingItems:items];
		[printer presentAnimated:YES completionHandler:^(UIPrintInteractionController *controller,
		                                                 BOOL completed, NSError *error) {
			[self _finishType:type completed:completed items:nil];
		}];
		return;
	}
	[self _finishType:type completed:YES items:nil];
}

- (void)_performActivity:(UIActivity *)activity
{
	NSArray *items = [self _itemsForType:[activity activityType]];
	[activity prepareWithActivityItems:items];
	UIViewController *interface = [activity activityViewController];
	UIViewController *presenting = [self presentingViewController];
	if (interface != nil) {
		/* The activity's interface replaces the menu and stays until
		 * it reports that it finished. */
		[activity _setFinishedHandler:^(BOOL completed) {
			[presenting dismissViewControllerAnimated:YES completion:^{
				[self _reportType:[activity activityType] completed:completed items:nil];
			}];
		}];
		_UIKitDismissPanelController(self, ^{
			[presenting presentViewController:interface animated:YES completion:nil];
		});
		return;
	}
	[activity _setFinishedHandler:^(BOOL completed) {
		[self _finishType:[activity activityType] completed:completed items:nil];
	}];
	[activity performActivity];
}

- (void)_finishType:(UIActivityType)type completed:(BOOL)completed items:(NSArray *)returned
{
	_UIKitDismissPanelController(self, ^{
		[self _reportType:type completed:completed items:returned];
	});
}

/* The deprecated handler is used only without the newer one. */
- (void)_reportType:(UIActivityType)type completed:(BOOL)completed items:(NSArray *)returned
{
	UIActivityViewControllerCompletionWithItemsHandler handler = self.completionWithItemsHandler;
	UIActivityViewControllerCompletionHandler old = self.completionHandler;
	if (handler != nil)
		handler(type, completed, returned, nil);
	else if (old != nil)
		old(type, completed);
	self.completionHandler = nil;
}

- (void)_cancelPanel
{
	_generation++;
}

@end
