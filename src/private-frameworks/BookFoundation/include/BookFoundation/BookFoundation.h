/*
 * SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Darling Developers
 */

#ifndef BOOKFOUNDATION_H
#define BOOKFOUNDATION_H

#import <Accounts/ACAccount.h>
#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

typedef NSString *BFMCatalogRequestRelationship NS_TYPED_EXTENSIBLE_ENUM;
typedef NSString *BFMCatalogRequestView NS_TYPED_EXTENSIBLE_ENUM;

// C enum imported into Swift as a RawRepresentable struct (__C.BFMResourceType).
typedef enum BFMResourceType : NSInteger {
	BFMResourceTypeBooks = 0,
	BFMResourceTypeAudiobooks = 1,
	BFMResourceTypeBookSeries = 2,
	BFMResourceTypeAudiobookSeries = 3,
	BFMResourceTypeAuthors = 4,
	BFMResourceTypeGenres = 5,
	BFMResourceTypeUnknown = -1,
} BFMResourceType;

FOUNDATION_EXPORT BFMCatalogRequestRelationship const BFMCatalogRequestRelationshipAudiobookSeries;
FOUNDATION_EXPORT BFMCatalogRequestRelationship const BFMCatalogRequestRelationshipAudiobooks;
FOUNDATION_EXPORT BFMCatalogRequestRelationship const BFMCatalogRequestRelationshipAuthors;
FOUNDATION_EXPORT BFMCatalogRequestRelationship const BFMCatalogRequestRelationshipBookSeries;
FOUNDATION_EXPORT BFMCatalogRequestRelationship const BFMCatalogRequestRelationshipBooks;
FOUNDATION_EXPORT BFMCatalogRequestRelationship const BFMCatalogRequestRelationshipGenres;
FOUNDATION_EXPORT BFMCatalogRequestRelationship const BFMCatalogRequestRelationshipMappedAudiobooks;
FOUNDATION_EXPORT BFMCatalogRequestRelationship const BFMCatalogRequestRelationshipMappedBooks;
FOUNDATION_EXPORT BFMCatalogRequestRelationship const BFMCatalogRequestRelationshipMappedSeries;

// GUESS: Objective-C carrier bridged to Swift MRequestMetadata.
@interface BFMRequestMetadata : NSObject <NSCopying> {
@private
	NSString *_fileID;
	int32_t _line;
}

@property (nonatomic, copy, readonly) NSString *fileID;
@property (nonatomic, assign, readonly) int32_t line;

- (instancetype)initWithFileID:(NSString *)fileID line:(int32_t)line NS_DESIGNATED_INITIALIZER;
- (instancetype)init;

@end

NS_ASSUME_NONNULL_END

#endif /* BOOKFOUNDATION_H */
