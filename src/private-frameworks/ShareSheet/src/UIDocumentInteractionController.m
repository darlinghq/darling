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
 * UIDocumentInteractionController: menus of what can be done with a document.
 * Without Quick Look a preview opens the document in its application.
 */
#import "UIKitPanelPrivate.h"
#import <UIKitMacHelper/UIMHPanels.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

@implementation UIDocumentInteractionController {
	NSString *_UTI;
	NSString *_name;
	NSUInteger _generation;
}

+ (UIDocumentInteractionController *)interactionControllerWithURL:(NSURL *)url
{
	UIDocumentInteractionController *controller = [[self alloc] init];
	[controller setURL:url];
	return controller;
}

- (NSString *)UTI
{
	if (_UTI != nil)
		return _UTI;
	return [[UTType typeWithFilenameExtension:[[self URL] pathExtension]] identifier];
}

- (void)setUTI:(NSString *)UTI { _UTI = [UTI copy]; }
- (NSString *)name { return _name ?: [[self URL] lastPathComponent]; }
- (void)setName:(NSString *)name { _name = [name copy]; }
- (NSArray<UIImage *> *)icons { return [NSArray array]; }
- (NSArray *)gestureRecognizers { return [NSArray array]; }

- (BOOL)_openDocument
{
	id<UIDocumentInteractionControllerDelegate> delegate = [self delegate];
	if ([delegate respondsToSelector:@selector(documentInteractionController:willBeginSendingToApplication:)])
		[delegate documentInteractionController:self willBeginSendingToApplication:nil];
	BOOL opened = [UIMHPanels openURL:[self URL]];
	if (opened && [delegate respondsToSelector:@selector(documentInteractionController:didEndSendingToApplication:)])
		[delegate documentInteractionController:self didEndSendingToApplication:nil];
	return opened;
}

- (BOOL)presentPreviewAnimated:(BOOL)animated
{
	id<UIDocumentInteractionControllerDelegate> delegate = [self delegate];
	if (![[self URL] isFileURL] || ![[NSFileManager defaultManager] fileExistsAtPath:[[self URL] path]])
		return NO;
	if ([delegate respondsToSelector:@selector(documentInteractionControllerWillBeginPreview:)])
		[delegate documentInteractionControllerWillBeginPreview:self];
	BOOL opened = [UIMHPanels openURL:[self URL]];
	/* The other application owns the window, so the preview is over here. */
	if ([delegate respondsToSelector:@selector(documentInteractionControllerDidEndPreview:)])
		[delegate documentInteractionControllerDidEndPreview:self];
	return opened;
}

- (void)dismissPreviewAnimated:(BOOL)animated {}

- (BOOL)_showMenuAt:(CGRect)anchor openInOnly:(BOOL)openInOnly
{
	if ([self URL] == nil)
		return NO;
	NSArray *titles = openInOnly ? [NSArray arrayWithObject:@"Open"]
		: [NSArray arrayWithObjects:@"Open", @"Copy", @"Show in File Manager", @"Save a Copy\u2026", nil];
	id<UIDocumentInteractionControllerDelegate> delegate = [self delegate];
	if (openInOnly && [delegate respondsToSelector:@selector(documentInteractionControllerWillPresentOpenInMenu:)])
		[delegate documentInteractionControllerWillPresentOpenInMenu:self];
	if (!openInOnly && [delegate respondsToSelector:@selector(documentInteractionControllerWillPresentOptionsMenu:)])
		[delegate documentInteractionControllerWillPresentOptionsMenu:self];
	NSUInteger generation = ++_generation;
	/* The controller lives as long as its menu. */
	[UIMHPanels showMenuWithTitles:titles atRect:anchor completion:^(NSUInteger index) {
		if (generation != self->_generation)
			return;
		if (index == 0) {
			[self _openDocument];
		} else if (index == 1) {
			[[UIPasteboard generalPasteboard] setURL:[self URL]];
		} else if (index == 2) {
			[UIMHPanels revealURL:[self URL]];
		} else if (index == 3) {
			[UIMHPanels chooseDestinationForName:[self name] directory:nil completion:^(NSURL *target) {
				if (target == nil)
					return;
				NSError *error = nil;
				[[NSFileManager defaultManager] removeItemAtURL:target error:NULL];
				if (![[NSFileManager defaultManager] copyItemAtURL:[self URL] toURL:target error:&error])
					NSLog(@"UIDocumentInteractionController: %@", error);
			}];
		}
		if (openInOnly && [delegate respondsToSelector:@selector(documentInteractionControllerDidDismissOpenInMenu:)])
			[delegate documentInteractionControllerDidDismissOpenInMenu:self];
		if (!openInOnly && [delegate respondsToSelector:@selector(documentInteractionControllerDidDismissOptionsMenu:)])
			[delegate documentInteractionControllerDidDismissOptionsMenu:self];
	}];
	return YES;
}

- (BOOL)presentOptionsMenuFromRect:(CGRect)rect inView:(UIView *)view animated:(BOOL)animated
{
	return [self _showMenuAt:_UIKitAnchorRect(view, rect, nil) openInOnly:NO];
}

- (BOOL)presentOptionsMenuFromBarButtonItem:(UIBarButtonItem *)item animated:(BOOL)animated
{
	return [self _showMenuAt:_UIKitAnchorRect(nil, CGRectNull, item) openInOnly:NO];
}

- (BOOL)presentOpenInMenuFromRect:(CGRect)rect inView:(UIView *)view animated:(BOOL)animated
{
	return [self _showMenuAt:_UIKitAnchorRect(view, rect, nil) openInOnly:YES];
}

- (BOOL)presentOpenInMenuFromBarButtonItem:(UIBarButtonItem *)item animated:(BOOL)animated
{
	return [self _showMenuAt:_UIKitAnchorRect(nil, CGRectNull, item) openInOnly:YES];
}

/* A menu cannot be withdrawn; its choice is ignored. */
- (void)dismissMenuAnimated:(BOOL)animated
{
	_generation++;
}

@end
