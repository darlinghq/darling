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
/* Document pickers, shown as NSOpenPanel and NSSavePanel as Mac Catalyst does. */
#import "UIKitPanelPrivate.h"
#import <UIKitMacHelper/UIMHPanels.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

@interface UIDocumentPickerViewController () <_UIPanelController>
@end

@implementation UIDocumentPickerViewController {
	__weak id<UIDocumentPickerDelegate> _delegate;
	UIDocumentPickerMode _mode;
	NSArray<UTType *> *_contentTypes;
	NSArray<NSURL *> *_exportURLs;
	NSURL *_directoryURL;
	BOOL _multiple;
	BOOL _showExtensions;
	BOOL _cancelled;
}

- (instancetype)_initWithMode:(UIDocumentPickerMode)mode types:(NSArray<UTType *> *)types
                         URLs:(NSArray<NSURL *> *)urls
{
	if ((self = [super initWithNibName:nil bundle:nil])) {
		_mode = mode;
		_contentTypes = [types copy];
		_exportURLs = [urls copy];
	}
	return self;
}

- (instancetype)initForOpeningContentTypes:(NSArray<UTType *> *)contentTypes asCopy:(BOOL)asCopy
{
	return [self _initWithMode:asCopy ? UIDocumentPickerModeImport : UIDocumentPickerModeOpen
	                     types:contentTypes URLs:nil];
}

- (instancetype)initForOpeningContentTypes:(NSArray<UTType *> *)contentTypes
{
	return [self initForOpeningContentTypes:contentTypes asCopy:NO];
}

- (instancetype)initForExportingURLs:(NSArray<NSURL *> *)urls asCopy:(BOOL)asCopy
{
	return [self _initWithMode:asCopy ? UIDocumentPickerModeExportToService : UIDocumentPickerModeMoveToService
	                     types:nil URLs:urls];
}

- (instancetype)initForExportingURLs:(NSArray<NSURL *> *)urls
{
	return [self initForExportingURLs:urls asCopy:NO];
}

- (instancetype)initWithDocumentTypes:(NSArray<NSString *> *)allowedUTIs inMode:(UIDocumentPickerMode)mode
{
	NSMutableArray *types = [NSMutableArray array];
	for (NSString *identifier in allowedUTIs) {
		UTType *type = [UTType typeWithIdentifier:identifier];
		if (type != nil)
			[types addObject:type];
	}
	return [self _initWithMode:mode types:types URLs:nil];
}

- (instancetype)initWithURL:(NSURL *)url inMode:(UIDocumentPickerMode)mode
{
	return [self initWithURLs:[NSArray arrayWithObject:url] inMode:mode];
}

- (instancetype)initWithURLs:(NSArray<NSURL *> *)urls inMode:(UIDocumentPickerMode)mode
{
	return [self _initWithMode:mode types:nil URLs:urls];
}

- (id<UIDocumentPickerDelegate>)delegate { return _delegate; }
- (void)setDelegate:(id<UIDocumentPickerDelegate>)delegate { _delegate = delegate; }
- (UIDocumentPickerMode)documentPickerMode { return _mode; }
- (BOOL)allowsMultipleSelection { return _multiple; }
- (void)setAllowsMultipleSelection:(BOOL)allows { _multiple = allows; }
- (BOOL)shouldShowFileExtensions { return _showExtensions; }
- (void)setShouldShowFileExtensions:(BOOL)shows { _showExtensions = shows; }
- (NSURL *)directoryURL { return _directoryURL; }
- (void)setDirectoryURL:(NSURL *)url { _directoryURL = [url copy]; }

- (UIPresentationController *)_builtInPresentationController
{
	return [[_UIPanelPresentationController alloc] _initWithPanelController:self];
}

/* The open panel filters by extension.  A type without one (an abstract type
 * such as public.data) lifts the filter. */
- (NSArray<NSString *> *)_extensions:(BOOL *)directories
{
	NSMutableArray *extensions = [NSMutableArray array];
	BOOL onlyFolders = [_contentTypes count] > 0;
	BOOL any = NO;
	for (UTType *type in _contentTypes) {
		if ([[type identifier] isEqualToString:@"public.folder"]
		    || [[type identifier] isEqualToString:@"public.directory"])
			continue;
		onlyFolders = NO;
		NSArray *all = [[type tags] objectForKey:@"public.filename-extension"];
		if ([all count] > 0)
			[extensions addObjectsFromArray:all];
		else
			any = YES;
	}
	*directories = onlyFolders;
	return any ? nil : extensions;
}

- (void)_runPanel
{
	_cancelled = NO;
	if (_mode == UIDocumentPickerModeExportToService || _mode == UIDocumentPickerModeMoveToService) {
		[self _runExportPanel];
		return;
	}
	BOOL directories = NO;
	NSArray *extensions = [self _extensions:&directories];
	[UIMHPanels chooseFilesWithExtensions:extensions directories:directories multiple:_multiple
	                            directory:_directoryURL showHidden:NO completion:^(NSArray<NSURL *> *urls) {
		if (urls != nil && self->_mode == UIDocumentPickerModeImport)
			urls = [self _copiesOfURLs:urls];
		[self _finishWithURLs:urls];
	}];
}

- (void)_runExportPanel
{
	if ([_exportURLs count] == 0) {
		[self _finishWithURLs:nil];
	} else if ([_exportURLs count] == 1) {
		[UIMHPanels chooseDestinationForName:[[_exportURLs firstObject] lastPathComponent] directory:_directoryURL
		                          completion:^(NSURL *url) {
			[self _finishWithURLs:url != nil ? [self _exportTo:[NSArray arrayWithObject:url]] : nil];
		}];
	} else {
		[UIMHPanels chooseFilesWithExtensions:nil directories:YES multiple:NO directory:_directoryURL
		                           showHidden:NO completion:^(NSArray<NSURL *> *folders) {
			if (folders == nil) {
				[self _finishWithURLs:nil];
				return;
			}
			NSMutableArray *targets = [NSMutableArray array];
			for (NSURL *source in self->_exportURLs)
				[targets addObject:[[folders firstObject] URLByAppendingPathComponent:[source lastPathComponent]]];
			[self _finishWithURLs:[self _exportTo:targets]];
		}];
	}
}

/* The destinations that were written. */
- (NSArray<NSURL *> *)_exportTo:(NSArray<NSURL *> *)targets
{
	NSFileManager *manager = [NSFileManager defaultManager];
	NSMutableArray *written = [NSMutableArray array];
	for (NSUInteger i = 0; i < [targets count]; i++) {
		NSURL *source = [_exportURLs objectAtIndex:i];
		NSURL *target = [targets objectAtIndex:i];
		NSError *error = nil;
		if ([[[source URLByStandardizingPath] path] isEqualToString:[[target URLByStandardizingPath] path]]) {
			[written addObject:target];
			continue;
		}
		/* The panel has asked about replacing a single file; several
		 * files chosen into a folder do not overwrite. */
		if ([targets count] == 1)
			[manager removeItemAtURL:target error:NULL];
		BOOL done = _mode == UIDocumentPickerModeMoveToService
			? [manager moveItemAtURL:source toURL:target error:&error]
			: [manager copyItemAtURL:source toURL:target error:&error];
		if (done)
			[written addObject:target];
		else
			NSLog(@"UIDocumentPickerViewController: %@", error);
	}
	return [written count] > 0 ? written : nil;
}

- (NSArray<NSURL *> *)_copiesOfURLs:(NSArray<NSURL *> *)urls
{
	NSFileManager *manager = [NSFileManager defaultManager];
	NSString *inbox = [NSTemporaryDirectory() stringByAppendingPathComponent:
		[NSString stringWithFormat:@"%@-Inbox", [[NSBundle mainBundle] bundleIdentifier] ?: @"Document"]];
	NSMutableArray *copies = [NSMutableArray array];
	for (NSURL *url in urls) {
		NSString *directory = [inbox stringByAppendingPathComponent:[[NSUUID UUID] UUIDString]];
		NSString *target = [directory stringByAppendingPathComponent:[url lastPathComponent]];
		NSError *error = nil;
		if ([manager createDirectoryAtPath:directory withIntermediateDirectories:YES attributes:nil error:&error]
		    && [manager copyItemAtPath:[url path] toPath:target error:&error])
			[copies addObject:[NSURL fileURLWithPath:target]];
		else
			NSLog(@"UIDocumentPickerViewController: %@", error);
	}
	return [copies count] > 0 ? copies : nil;
}

/* The picker dismisses itself and then tells its delegate. */
- (void)_finishWithURLs:(NSArray<NSURL *> *)urls
{
	if (_cancelled)
		return;
	id<UIDocumentPickerDelegate> delegate = _delegate;
	_UIKitDismissPanelController(self, ^{
		if (urls == nil) {
			if ([delegate respondsToSelector:@selector(documentPickerWasCancelled:)])
				[delegate documentPickerWasCancelled:self];
		} else if ([delegate respondsToSelector:@selector(documentPicker:didPickDocumentsAtURLs:)]) {
			[delegate documentPicker:self didPickDocumentsAtURLs:urls];
		} else if ([delegate respondsToSelector:@selector(documentPicker:didPickDocumentAtURL:)]) {
			[delegate documentPicker:self didPickDocumentAtURL:[urls firstObject]];
		}
	});
}

/* The native panel cannot be withdrawn; its answer is ignored. */
- (void)_cancelPanel
{
	_cancelled = YES;
}

@end
