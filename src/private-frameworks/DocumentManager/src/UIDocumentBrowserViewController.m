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
 * UIDocumentBrowserViewController.  Under Mac Catalyst documents are browsed
 * with the open panel: the controller's view offers to open one or to create
 * one.
 */
#import "UIKitPrivate.h"
#import <UIKitMacHelper/UIMHPanels.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

NSErrorDomain const UIDocumentBrowserErrorDomain = @"UIDocumentBrowserErrorDomain";

@interface UIDocumentBrowserAction (DocumentManagerPrivate)
- (void)_performWithURLs:(NSArray<NSURL *> *)urls;
@end

@interface UIDocumentBrowserTransitionController (DocumentManagerPrivate)
- (instancetype)_init;
@end

/* The filename extensions of the types; empty when one of them has none, so
 * that the panel does not filter. */
static NSArray<NSString *> *extensionsForTypes(NSArray<UTType *> *types)
{
	NSMutableArray *extensions = [NSMutableArray array];
	for (UTType *type in types) {
		NSArray *all = [[type tags] objectForKey:@"public.filename-extension"];
		if ([all count] == 0)
			return [NSArray array];
		[extensions addObjectsFromArray:all];
	}
	return extensions;
}

@implementation UIDocumentBrowserViewController {
	NSArray<UTType *> *_contentTypes;
	BOOL _allowsCreation;
	NSMutableArray<UIButton *> *_buttons;
	NSArray<UIDocumentBrowserAction *> *_customActions;
	UIDocumentCreationIntent _intent;
	NSString *_createTitle;
	UIDocumentBrowserUserInterfaceStyle _style;
}

- (instancetype)initForOpeningContentTypes:(NSArray<UTType *> *)contentTypes
{
	if ((self = [super initWithNibName:nil bundle:nil])) {
		_contentTypes = [contentTypes copy];
		_allowsCreation = YES;
	}
	return self;
}

- (instancetype)initForOpeningFilesWithContentTypes:(NSArray<NSString *> *)allowedContentTypes
{
	NSMutableArray *types = [NSMutableArray array];
	for (NSString *identifier in allowedContentTypes) {
		UTType *type = [UTType typeWithIdentifier:identifier];
		if (type != nil)
			[types addObject:type];
	}
	return [self initForOpeningContentTypes:types];
}

- (instancetype)initWithNibName:(NSString *)nibName bundle:(NSBundle *)bundle
{
	if ((self = [super initWithNibName:nibName bundle:bundle]))
		_allowsCreation = YES;
	return self;
}

- (BOOL)allowsDocumentCreation { return _allowsCreation; }
- (void)setAllowsDocumentCreation:(BOOL)allows { _allowsCreation = allows; [self _reloadButtons]; }
- (NSArray<UIDocumentBrowserAction *> *)customActions { return _customActions ?: [NSArray array]; }
- (void)setCustomActions:(NSArray<UIDocumentBrowserAction *> *)actions { _customActions = [actions copy]; [self _reloadButtons]; }
- (UIDocumentCreationIntent)activeDocumentCreationIntent { return _intent; }
- (NSArray<UTType *> *)contentTypesForRecentDocuments { return _contentTypes ?: [NSArray array]; }
- (NSString *)localizedCreateDocumentActionTitle { return _createTitle ?: @"Create Document"; }
- (void)setLocalizedCreateDocumentActionTitle:(NSString *)title { _createTitle = [title copy]; [self _reloadButtons]; }
- (UIDocumentBrowserUserInterfaceStyle)browserUserInterfaceStyle { return _style; }

- (void)setBrowserUserInterfaceStyle:(UIDocumentBrowserUserInterfaceStyle)style
{
	_style = style;
	[[self viewIfLoaded] setBackgroundColor:[self _backgroundColor]];
}

- (UIColor *)_backgroundColor
{
	if (_style == UIDocumentBrowserUserInterfaceStyleDark)
		return [UIColor colorWithWhite:0.12 alpha:1];
	return [UIColor colorWithWhite:_style == UIDocumentBrowserUserInterfaceStyleLight ? 0.95 : 1 alpha:1];
}

- (NSArray<NSString *> *)allowedContentTypes
{
	return [_contentTypes valueForKey:@"identifier"];
}

- (NSArray<NSString *> *)recentDocumentsContentTypes { return [self allowedContentTypes]; }

- (void)_addButton:(NSString *)title action:(SEL)action y:(CGFloat)y
{
	UIButton *button = [UIButton buttonWithType:UIButtonTypeSystem];
	[button setTitle:title forState:UIControlStateNormal];
	CGRect bounds = [[self view] bounds];
	[button setFrame:CGRectMake(floor((bounds.size.width - 200) / 2), y, 200, 36)];
	[button setAutoresizingMask:UIViewAutoresizingFlexibleLeftMargin | UIViewAutoresizingFlexibleRightMargin];
	[button addTarget:self action:action forControlEvents:UIControlEventTouchUpInside];
	[[self view] addSubview:button];
	[_buttons addObject:button];
}

- (void)_reloadButtons
{
	if ([self viewIfLoaded] == nil)
		return;
	for (UIButton *button in _buttons)
		[button removeFromSuperview];
	_buttons = [NSMutableArray array];
	CGFloat y = 40;
	[self _addButton:@"Open\u2026" action:@selector(_openDocuments) y:y];
	if (_allowsCreation)
		[self _addButton:[self localizedCreateDocumentActionTitle] action:@selector(_createDocument) y:y += 48];
	NSInteger index = 0;
	for (UIDocumentBrowserAction *action in _customActions) {
		[self _addButton:[[action localizedTitle] stringByAppendingString:@"\u2026"]
		          action:@selector(_runCustomAction:) y:y += 48];
		[[_buttons lastObject] setTag:index++];
	}
}

/* A custom action applies to documents the user picks first. */
- (void)_runCustomAction:(UIButton *)sender
{
	if ([sender tag] >= (NSInteger)[_customActions count])
		return;
	UIDocumentBrowserAction *action = [_customActions objectAtIndex:[sender tag]];
	NSMutableArray<UTType *> *types = [NSMutableArray array];
	for (NSString *identifier in [action supportedContentTypes]) {
		UTType *type = [UTType typeWithIdentifier:identifier];
		if (type != nil)
			[types addObject:type];
	}
	[UIMHPanels chooseFilesWithExtensions:extensionsForTypes(types) directories:NO
	                             multiple:[action supportsMultipleItems] directory:nil showHidden:NO
	                           completion:^(NSArray<NSURL *> *urls) {
		if (urls != nil)
			[action _performWithURLs:urls];
	}];
}

- (void)loadView
{
	UIView *view = [[UIView alloc] initWithFrame:[[UIScreen mainScreen] bounds]];
	[view setBackgroundColor:[self _backgroundColor]];
	[view setAutoresizingMask:UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight];
	[self setView:view];
}

- (void)viewDidLoad
{
	[super viewDidLoad];
	[self _reloadButtons];
}

- (void)_openDocuments
{
	NSArray *extensions = extensionsForTypes(_contentTypes);
	[UIMHPanels chooseFilesWithExtensions:extensions directories:NO multiple:_allowsPickingMultipleItems
	                            directory:nil showHidden:NO completion:^(NSArray<NSURL *> *urls) {
		if (urls == nil)
			return;
		id<UIDocumentBrowserViewControllerDelegate> delegate = self->_delegate;
		if ([delegate respondsToSelector:@selector(documentBrowser:didPickDocumentsAtURLs:)])
			[delegate documentBrowser:self didPickDocumentsAtURLs:urls];
		else if ([delegate respondsToSelector:@selector(documentBrowser:didPickDocumentURLs:)])
			[delegate documentBrowser:self didPickDocumentURLs:urls];
	}];
}

/* Sent by the launch options' create actions (UIKitCore). */
- (void)_createDocumentWithIntent:(UIDocumentCreationIntent)intent
{
	_intent = [intent copy];
	[self _createDocument];
}

/* The application supplies a template; the user chooses where it goes. */
- (void)_createDocument
{
	id<UIDocumentBrowserViewControllerDelegate> delegate = _delegate;
	if (![delegate respondsToSelector:@selector(documentBrowser:didRequestDocumentCreationWithHandler:)])
		return;
	[delegate documentBrowser:self didRequestDocumentCreationWithHandler:
		^(NSURL *url, UIDocumentBrowserImportMode mode) {
		if (url == nil || mode == UIDocumentBrowserImportModeNone)
			return;
		[UIMHPanels chooseDestinationForName:[url lastPathComponent] directory:nil completion:^(NSURL *target) {
			if (target == nil)
				return;
			NSError *error = nil;
			[[NSFileManager defaultManager] removeItemAtURL:target error:NULL];
			BOOL done = [self _transfer:url to:target mode:mode error:&error];
			id<UIDocumentBrowserViewControllerDelegate> receiver = self->_delegate;
			if (done && [receiver respondsToSelector:@selector(documentBrowser:didImportDocumentAtURL:toDestinationURL:)])
				[receiver documentBrowser:self didImportDocumentAtURL:url toDestinationURL:target];
			else if (!done && [receiver respondsToSelector:@selector(documentBrowser:failedToImportDocumentAtURL:error:)])
				[receiver documentBrowser:self failedToImportDocumentAtURL:url error:error];
		}];
	}];
}

- (BOOL)_transfer:(NSURL *)source to:(NSURL *)target mode:(UIDocumentBrowserImportMode)mode error:(NSError **)error
{
	if (mode == UIDocumentBrowserImportModeMove)
		return [[NSFileManager defaultManager] moveItemAtURL:source toURL:target error:error];
	return [[NSFileManager defaultManager] copyItemAtURL:source toURL:target error:error];
}

- (void)importDocumentAtURL:(NSURL *)documentURL nextToDocumentAtURL:(NSURL *)neighbourURL
                       mode:(UIDocumentBrowserImportMode)importMode
          completionHandler:(void (^)(NSURL *, NSError *))completion
{
	NSURL *directory = [neighbourURL URLByDeletingLastPathComponent];
	NSString *name = [documentURL lastPathComponent];
	NSURL *target = [directory URLByAppendingPathComponent:name];
	for (NSInteger i = 2; [[NSFileManager defaultManager] fileExistsAtPath:[target path]]; i++) {
		NSString *numbered = [NSString stringWithFormat:@"%@ %ld", [name stringByDeletingPathExtension], (long)i];
		if ([[name pathExtension] length] > 0)
			numbered = [numbered stringByAppendingPathExtension:[name pathExtension]];
		target = [directory URLByAppendingPathComponent:numbered];
	}
	NSError *error = nil;
	BOOL done = [self _transfer:documentURL to:target mode:importMode error:&error];
	completion(done ? target : nil, done ? nil : error);
}

/* Renames in place, keeping the extension and numbering a name that is taken. */
- (void)renameDocumentAtURL:(NSURL *)documentURL proposedName:(NSString *)proposedName
          completionHandler:(void (^)(NSURL *, NSError *))completion
{
	NSString *extension = [documentURL pathExtension];
	NSString *name = [proposedName stringByReplacingOccurrencesOfString:@"/" withString:@":"
		options:NSLiteralSearch range:NSMakeRange(0, [proposedName length])];
	if ([name length] == 0) {
		completion(nil, [NSError errorWithDomain:UIDocumentBrowserErrorDomain code:UIDocumentBrowserErrorGeneric
		                                userInfo:nil]);
		return;
	}
	if ([extension length] > 0 && [[name pathExtension] isEqualToString:extension])
		name = [name stringByDeletingPathExtension];
	NSURL *directory = [documentURL URLByDeletingLastPathComponent];
	NSURL *target = nil;
	for (NSInteger i = 1; target == nil; i++) {
		NSString *candidate = i == 1 ? name : [NSString stringWithFormat:@"%@ %ld", name, (long)i];
		if ([extension length] > 0)
			candidate = [candidate stringByAppendingPathExtension:extension];
		NSURL *url = [directory URLByAppendingPathComponent:candidate];
		if ([url isEqual:documentURL] || ![[NSFileManager defaultManager] fileExistsAtPath:[url path]])
			target = url;
	}
	NSError *error = nil;
	BOOL done = [target isEqual:documentURL]
		|| [[NSFileManager defaultManager] moveItemAtURL:documentURL toURL:target error:&error];
	completion(done ? target : nil, done ? nil : error);
}

- (UIDocumentBrowserTransitionController *)transitionControllerForDocumentAtURL:(NSURL *)documentURL
{
	return [[UIDocumentBrowserTransitionController alloc] _init];
}

- (UIDocumentBrowserTransitionController *)transitionControllerForDocumentURL:(NSURL *)documentURL
{
	return [self transitionControllerForDocumentAtURL:documentURL];
}

- (void)revealDocumentAtURL:(NSURL *)url importIfNeeded:(BOOL)importIfNeeded
                 completion:(void (^)(NSURL *revealedDocumentURL, NSError *error))completion
{
	BOOL exists = [[NSFileManager defaultManager] fileExistsAtPath:[url path]];
	if (exists)
		[UIMHPanels revealURL:url];
	if (completion != nil)
		completion(exists ? url : nil, exists ? nil : [NSError errorWithDomain:NSCocoaErrorDomain
		                                                                  code:NSFileNoSuchFileError userInfo:nil]);
}

@end
