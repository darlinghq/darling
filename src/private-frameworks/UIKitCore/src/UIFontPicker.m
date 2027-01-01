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
/* UIFontPickerViewController, over the shared font panel. */
#import "UIKitPanelPrivate.h"
#import <UIKitMacHelper/UIMHPanels.h>

@implementation UIFontPickerViewControllerConfiguration

- (id)copyWithZone:(NSZone *)zone
{
	UIFontPickerViewControllerConfiguration *copy = [[[self class] allocWithZone:zone] init];
	copy.includeFaces = _includeFaces;
	copy.displayUsingSystemFont = _displayUsingSystemFont;
	copy.filteredTraits = _filteredTraits;
	copy.filteredLanguagesPredicate = _filteredLanguagesPredicate;
	return copy;
}

+ (NSPredicate *)filterPredicateForFilteredLanguages:(NSArray<NSString *> *)filteredLanguages
{
	return [NSPredicate predicateWithFormat:@"ANY SELF IN %@", filteredLanguages];
}

@end

@interface UIFontPickerViewController () <_UIPanelController>
@end

@implementation UIFontPickerViewController {
	__weak id<UIFontPickerViewControllerDelegate> _delegate;
	UIFontPickerViewControllerConfiguration *_configuration;
	UIFontDescriptor *_selectedFontDescriptor;
}

- (instancetype)initWithConfiguration:(UIFontPickerViewControllerConfiguration *)configuration
{
	if ((self = [super initWithNibName:nil bundle:nil]))
		_configuration = [configuration copy] ?: [[UIFontPickerViewControllerConfiguration alloc] init];
	return self;
}

- (instancetype)initWithNibName:(NSString *)nibName bundle:(NSBundle *)bundle
{
	if ((self = [super initWithNibName:nibName bundle:bundle]))
		_configuration = [[UIFontPickerViewControllerConfiguration alloc] init];
	return self;
}

- (UIFontPickerViewControllerConfiguration *)configuration { return _configuration; }
- (id<UIFontPickerViewControllerDelegate>)delegate { return _delegate; }
- (void)setDelegate:(id<UIFontPickerViewControllerDelegate>)delegate { _delegate = delegate; }
- (UIFontDescriptor *)selectedFontDescriptor { return _selectedFontDescriptor; }
- (void)setSelectedFontDescriptor:(UIFontDescriptor *)descriptor { _selectedFontDescriptor = descriptor; }

- (UIPresentationController *)_builtInPresentationController
{
	return [[_UIPanelPresentationController alloc] _initWithPanelController:self];
}

- (void)_runPanel
{
	NSDictionary *attributes = [_selectedFontDescriptor fontAttributes];
	__block BOOL picked = NO;
	[UIMHPanels showFontPanelWithName:[attributes objectForKey:@"NSFontNameAttribute"]
	                             size:[_selectedFontDescriptor pointSize]
	                          changed:^(NSString *name, CGFloat size) {
		picked = YES;
		self->_selectedFontDescriptor = [UIFontDescriptor fontDescriptorWithName:name size:size];
		id<UIFontPickerViewControllerDelegate> delegate = self->_delegate;
		if ([delegate respondsToSelector:@selector(fontPickerViewControllerDidPickFont:)])
			[delegate fontPickerViewControllerDidPickFont:self];
	} closed:^{
		id<UIFontPickerViewControllerDelegate> delegate = self->_delegate;
		_UIKitDismissPanelController(self, ^{
			if (!picked && [delegate respondsToSelector:@selector(fontPickerViewControllerDidCancel:)])
				[delegate fontPickerViewControllerDidCancel:self];
		});
	}];
}

- (void)_cancelPanel
{
	[UIMHPanels closeFontPanel];
}

@end
