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
/* UIDocumentViewController opens its document when it is about to appear.
 * UIDocumentProperties describes a document to the navigation bar. */
#import "UIKitPrivate.h"
#import <objc/runtime.h>

@interface UIDocumentViewController (UIDocumentLaunchPrivate)
- (void)_updateLaunchView;
@end

@implementation UIDocumentViewController {
	UIDocument *_document;
	BOOL _opened;
}

- (instancetype)initWithDocument:(UIDocument *)document
{
	if ((self = [super initWithNibName:nil bundle:nil]))
		_document = document;
	return self;
}

- (UIDocument *)document { return _document; }

- (void)setDocument:(UIDocument *)document
{
	if (_document == document)
		return;
	_document = document;
	_opened = NO;
	[self _updateLaunchView];
	if ([self viewIfLoaded] != nil && [[self viewIfLoaded] window] != nil)
		[self openDocumentWithCompletionHandler:nil];
}

- (void)openDocumentWithCompletionHandler:(void (^)(BOOL success))completionHandler
{
	UIDocument *document = _document;
	if (document == nil || ([document documentState] & UIDocumentStateClosed) == 0) {
		if (completionHandler != nil)
			completionHandler(document != nil);
		return;
	}
	_opened = YES;
	[document openWithCompletionHandler:^(BOOL success) {
		if (success && self->_document == document) {
			[self documentDidOpen];
			[self navigationItemDidUpdate];
		}
		if (completionHandler != nil)
			completionHandler(success);
	}];
}

- (void)viewWillAppear:(BOOL)animated
{
	[super viewWillAppear:animated];
	[self _updateLaunchView];
	if (!_opened)
		[self openDocumentWithCompletionHandler:nil];
}

- (void)documentDidOpen
{
}

- (void)navigationItemDidUpdate
{
}

@end

@implementation UIDocumentProperties

- (instancetype)initWithURL:(NSURL *)url
{
	if ((self = [super init]))
		_url = [url copy];
	return self;
}

- (instancetype)initWithMetadata:(id)metadata
{
	if ((self = [super init]))
		_metadata = metadata;
	return self;
}

@end

static const void *documentPropertiesKey = &documentPropertiesKey;

@implementation UINavigationItem (UIDocumentProperties)

- (UIDocumentProperties *)documentProperties
{
	return objc_getAssociatedObject(self, documentPropertiesKey);
}

- (void)setDocumentProperties:(UIDocumentProperties *)properties
{
	objc_setAssociatedObject(self, documentPropertiesKey, properties, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

@end
