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
/* The deprecated document menu and picker extension controllers. */
#import "UIKitPrivate.h"

@implementation UIDocumentMenuViewController {
	NSArray<NSString *> *_types;
	NSURL *_url;
	UIDocumentPickerMode _mode;
	NSMutableArray<NSDictionary *> *_first;
	NSMutableArray<NSDictionary *> *_last;
}

- (instancetype)initWithDocumentTypes:(NSArray<NSString *> *)allowedUTIs inMode:(UIDocumentPickerMode)mode
{
	if ((self = [super initWithNibName:nil bundle:nil])) {
		_types = [allowedUTIs copy];
		_mode = mode;
		_first = [NSMutableArray array];
		_last = [NSMutableArray array];
	}
	return self;
}

- (instancetype)initWithURL:(NSURL *)url inMode:(UIDocumentPickerMode)mode
{
	if ((self = [self initWithDocumentTypes:[NSArray array] inMode:mode]))
		_url = [url copy];
	return self;
}

- (void)addOptionWithTitle:(NSString *)title image:(UIImage *)image order:(UIDocumentMenuOrder)order
                   handler:(void (^)(void))handler
{
	[order == UIDocumentMenuOrderFirst ? _first : _last addObject:
		[NSDictionary dictionaryWithObjectsAndKeys:title, @"title", [handler copy], @"handler", nil]];
}

- (void)_addButton:(NSString *)title tag:(NSInteger)tag y:(CGFloat)y
{
	UIButton *button = [UIButton buttonWithType:UIButtonTypeSystem];
	[button setTitle:title forState:UIControlStateNormal];
	[button setTag:tag];
	[button setFrame:CGRectMake(20, y, [[self view] bounds].size.width - 40, 36)];
	[button setAutoresizingMask:UIViewAutoresizingFlexibleWidth];
	[button addTarget:self action:@selector(_choose:) forControlEvents:UIControlEventTouchUpInside];
	[[self view] addSubview:button];
}

- (void)loadView
{
	UIView *view = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 320, 80 + 44 * (2 + [_first count] + [_last count]))];
	[view setBackgroundColor:[UIColor whiteColor]];
	[self setView:view];
}

- (NSArray<NSDictionary *> *)_options { return [_first arrayByAddingObjectsFromArray:_last]; }

- (void)viewDidLoad
{
	[super viewDidLoad];
	NSArray *options = [self _options];
	CGFloat y = 20;
	for (NSUInteger i = 0; i < [_first count]; i++, y += 44)
		[self _addButton:[[options objectAtIndex:i] objectForKey:@"title"] tag:i y:y];
	[self _addButton:@"Browse\u2026" tag:-1 y:y];
	y += 44;
	for (NSUInteger i = [_first count]; i < [options count]; i++, y += 44)
		[self _addButton:[[options objectAtIndex:i] objectForKey:@"title"] tag:i y:y];
	[self _addButton:@"Cancel" tag:-2 y:y];
}

- (void)_choose:(UIButton *)sender
{
	NSInteger tag = [sender tag];
	UIViewController *presenting = [self presentingViewController];
	void (^act)(void) = ^{
		id<UIDocumentMenuDelegate> delegate = self->_delegate;
		if (tag >= 0) {
			void (^handler)(void) = [[[self _options] objectAtIndex:tag] objectForKey:@"handler"];
			handler();
		} else if (tag == -1) {
			UIDocumentPickerViewController *picker = self->_url != nil
				? [[UIDocumentPickerViewController alloc] initWithURL:self->_url inMode:self->_mode]
				: [[UIDocumentPickerViewController alloc] initWithDocumentTypes:self->_types inMode:self->_mode];
			[delegate documentMenu:self didPickDocumentPicker:picker];
		} else if ([delegate respondsToSelector:@selector(documentMenuWasCancelled:)]) {
			[delegate documentMenuWasCancelled:self];
		}
	};
	if (presenting != nil)
		[presenting dismissViewControllerAnimated:YES completion:act];
	else
		act();
}

@end

@implementation UIDocumentPickerExtensionViewController {
	UIDocumentPickerMode _mode;
}

- (UIDocumentPickerMode)documentPickerMode { return _mode; }
- (void)prepareForPresentationInMode:(UIDocumentPickerMode)mode { _mode = mode; }
- (NSURL *)originalURL { return nil; }
- (NSArray<NSString *> *)validTypes { return nil; }
- (NSString *)providerIdentifier { return [[NSBundle mainBundle] bundleIdentifier] ?: @""; }
- (NSURL *)documentStorageURL { return nil; }

- (void)dismissGrantingAccessToURL:(NSURL *)url
{
	[self dismissViewControllerAnimated:YES completion:nil];
}

@end
