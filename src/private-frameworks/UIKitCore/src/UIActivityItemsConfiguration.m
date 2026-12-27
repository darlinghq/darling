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
/* The items an application offers for sharing from a responder. */
#import "UIKitPrivate.h"

UIActivityItemsConfigurationMetadataKey const UIActivityItemsConfigurationMetadataKeyTitle = @"title";
UIActivityItemsConfigurationMetadataKey const UIActivityItemsConfigurationMetadataKeyMessageBody = @"messageBody";
UIActivityItemsConfigurationMetadataKey const UIActivityItemsConfigurationMetadataKeyLinkPresentationMetadata =
	@"linkPresentationMetadata";
UIActivityItemsConfigurationPreviewIntent const UIActivityItemsConfigurationPreviewIntentFullSize = @"fullSize";
UIActivityItemsConfigurationPreviewIntent const UIActivityItemsConfigurationPreviewIntentThumbnail = @"thumbnail";
UIActivityItemsConfigurationInteraction const UIActivityItemsConfigurationInteractionShare = @"share";
UIActivityItemsConfigurationInteraction const UIActivityItemsConfigurationInteractionCopy = @"copy";

@implementation UIActivityItemsConfiguration {
	NSArray *_itemProviders;
}

+ (instancetype)activityItemsConfigurationWithObjects:(NSArray *)objects
{
	return [[self alloc] initWithObjects:objects];
}

+ (instancetype)activityItemsConfigurationWithItemProviders:(NSArray *)itemProviders
{
	return [[self alloc] initWithItemProviders:itemProviders];
}

- (instancetype)initWithObjects:(NSArray *)objects
{
	NSMutableArray *providers = [NSMutableArray array];
	for (id object in objects)
		[providers addObject:[[NSItemProvider alloc] initWithObject:object]];
	return [self initWithItemProviders:providers];
}

- (instancetype)initWithItemProviders:(NSArray *)itemProviders
{
	if ((self = [super init]))
		_itemProviders = [itemProviders copy];
	return self;
}

- (NSArray *)itemProvidersForActivityItemsConfiguration { return _itemProviders; }

/* The optional parts of UIActivityItemsConfigurationReading, answered by the
 * provider blocks. */
- (id)activityItemsConfigurationMetadataForKey:(NSString *)key
{
	return _metadataProvider != nil ? _metadataProvider(key) : nil;
}

- (id)activityItemsConfigurationMetadataForItemAtIndex:(NSInteger)index key:(NSString *)key
{
	return _perItemMetadataProvider != nil ? _perItemMetadataProvider(index, key) : nil;
}

- (NSItemProvider *)activityItemsConfigurationPreviewForItemAtIndex:(NSInteger)index intent:(NSString *)intent
                                                      suggestedSize:(CGSize)suggestedSize
{
	return _previewProvider != nil ? _previewProvider(index, intent, suggestedSize) : nil;
}

- (NSArray<UIActivity *> *)applicationActivitiesForActivityItemsConfiguration
{
	return _applicationActivitiesProvider != nil ? _applicationActivitiesProvider() : nil;
}

- (BOOL)activityItemsConfigurationSupportsInteraction:(NSString *)interaction
{
	return _supportedInteractions == nil || [_supportedInteractions containsObject:interaction];
}

@end
