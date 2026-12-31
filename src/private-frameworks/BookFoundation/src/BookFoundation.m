/*
 * SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Darling Developers
 */

#import <BookFoundation/BookFoundation.h>

BFMCatalogRequestRelationship const BFMCatalogRequestRelationshipAudiobookSeries = @"audiobook-series";
BFMCatalogRequestRelationship const BFMCatalogRequestRelationshipAudiobooks = @"audiobooks";
BFMCatalogRequestRelationship const BFMCatalogRequestRelationshipAuthors = @"authors";
BFMCatalogRequestRelationship const BFMCatalogRequestRelationshipBookSeries = @"book-series";
BFMCatalogRequestRelationship const BFMCatalogRequestRelationshipBooks = @"books";
BFMCatalogRequestRelationship const BFMCatalogRequestRelationshipGenres = @"genres";
BFMCatalogRequestRelationship const BFMCatalogRequestRelationshipMappedAudiobooks = @"mapped-audiobooks";
BFMCatalogRequestRelationship const BFMCatalogRequestRelationshipMappedBooks = @"mapped-books";
BFMCatalogRequestRelationship const BFMCatalogRequestRelationshipMappedSeries = @"mapped-series";

@implementation BFMRequestMetadata

@synthesize fileID = _fileID;
@synthesize line = _line;

- (instancetype)initWithFileID:(NSString *)fileID line:(int32_t)line {
	self = [super init];
	if (self) {
		_fileID = [fileID copy] ?: @"";
		_line = line;
	}
	return self;
}

- (instancetype)init {
	return [self initWithFileID:@"" line:0];
}

- (id)copyWithZone:(NSZone *)zone {
	return [[[self class] allocWithZone:zone] initWithFileID:_fileID line:_line];
}

@end
