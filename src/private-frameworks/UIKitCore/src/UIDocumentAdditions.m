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
/* The document and sharing additions to other classes (UIDocumentAdditions.h). */
#import "UIKitPrivate.h"
#import <AppKit/AppKit.h>
#import <objc/runtime.h>

static const void *configurationKey = &configurationKey;
static const void *windowUndoKey = &windowUndoKey;

@implementation UIResponder (UIKitUndo)

/* A responder without an undo manager of its own asks the next one. */
- (NSUndoManager *)undoManager
{
	return [[self nextResponder] undoManager];
}

@end

@implementation UIWindow (UIKitUndo)

/* Darling's choice, as NSWindow does: the window supplies the manager at the
 * end of the chain, so that every view in it can undo. */
- (NSUndoManager *)undoManager
{
	NSUndoManager *manager = objc_getAssociatedObject(self, windowUndoKey);
	if (manager == nil) {
		manager = [[NSUndoManager alloc] init];
		objc_setAssociatedObject(self, windowUndoKey, manager, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return manager;
}

@end

@implementation UIResponder (UIActivityItemsConfiguration)

- (id<UIActivityItemsConfigurationReading>)activityItemsConfiguration
{
	return objc_getAssociatedObject(self, configurationKey);
}

- (void)setActivityItemsConfiguration:(id<UIActivityItemsConfigurationReading>)configuration
{
	objc_setAssociatedObject(self, configurationKey, configuration, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

@end

@implementation NSAttributedString (UIKitDocumentsFileURL)

- (instancetype)initWithFileURL:(NSURL *)url options:(NSDictionary *)options
             documentAttributes:(NSDictionary **)dict error:(NSError **)error
{
	return [self initWithURL:url options:options documentAttributes:dict error:error];
}

@end

/* A string of text at the trailing edge of a list cell. */
@implementation UICellAccessoryLabel {
	NSString *_text;
}

- (instancetype)initWithText:(NSString *)text
{
	if ((self = [super init]))
		_text = [text copy];
	return self;
}

- (UIView *)_view
{
	UILabel *label = [[UILabel alloc] initWithFrame:CGRectZero];
	[label setText:_text];
	[label setTextColor:[self tintColor] ?: [UIColor grayColor]];
	[label sizeToFit];
	return label;
}

@end

/* The share item of the Touch Bar takes its items from a configuration.  The
 * class is AppKit's. */
@interface NSSharingServicePickerTouchBarItem : NSTouchBarItem
@end

@implementation NSSharingServicePickerTouchBarItem (UIKitAdditions)

- (id<UIActivityItemsConfigurationReading>)activityItemsConfiguration
{
	return objc_getAssociatedObject(self, configurationKey);
}

- (void)setActivityItemsConfiguration:(id<UIActivityItemsConfigurationReading>)configuration
{
	objc_setAssociatedObject(self, configurationKey, configuration, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

@end
