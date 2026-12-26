/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#import <Foundation/Foundation.h>

// Private runtime class hierarchy matching black-box runtime metadata.
// Properties, methods, and NSSecureCoding payload serialization are not implemented.
@interface LPSpecializationMetadata : NSObject <NSSecureCoding, NSCopying>
@end

@interface LPAppStoreStoryMetadata : LPSpecializationMetadata
@end

@interface LPFileMetadata : LPSpecializationMetadata
@end

@interface LPMapCollectionMetadata : LPSpecializationMetadata
@end

@interface LPMapCollectionPublisherMetadata : LPSpecializationMetadata
@end

@interface LPiTunesMediaAudioBookMetadata : LPSpecializationMetadata
@end

@interface LPiTunesMediaBookMetadata : LPSpecializationMetadata
@end

@interface LPiTunesMediaPodcastEpisodeMetadata : LPSpecializationMetadata
@end

@interface LPiTunesMediaPodcastMetadata : LPSpecializationMetadata
@end

@interface LPImage : NSObject <NSSecureCoding>
@end

@interface LPImageProperties : NSObject <NSCopying>
@end

@interface LPLinkMetadataPresentationTransformer : NSObject
@end

@interface LPLinkRendererSizeClassParameters : NSObject <NSSecureCoding>
@end

@interface LPLinkSnapshotConfiguration : NSObject <NSSecureCoding>
@end

@interface LPLinkSnapshotGenerator : NSObject
@end

@implementation LPSpecializationMetadata

+ (BOOL)supportsSecureCoding
{
	return YES;
}

// Secure coding payloads are unimplemented; fail decode instead of returning a blank object.
- (void)encodeWithCoder:(NSCoder *)coder
{
	(void)coder;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	(void)coder;
	[self release];
	return nil;
}

- (id)copyWithZone:(NSZone *)zone
{
	return [[[self class] allocWithZone:zone] init];
}

@end

@implementation LPAppStoreStoryMetadata
@end

@implementation LPFileMetadata
@end

@implementation LPMapCollectionMetadata
@end

@implementation LPMapCollectionPublisherMetadata
@end

@implementation LPiTunesMediaAudioBookMetadata
@end

@implementation LPiTunesMediaBookMetadata
@end

@implementation LPiTunesMediaPodcastEpisodeMetadata
@end

@implementation LPiTunesMediaPodcastMetadata
@end

@implementation LPImage

+ (BOOL)supportsSecureCoding
{
	return YES;
}

// Secure coding payloads are unimplemented; fail decode instead of returning a blank object.
- (void)encodeWithCoder:(NSCoder *)coder
{
	(void)coder;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	(void)coder;
	[self release];
	return nil;
}

@end

@implementation LPImageProperties

- (id)copyWithZone:(NSZone *)zone
{
	return [[[self class] allocWithZone:zone] init];
}

@end

@implementation LPLinkMetadataPresentationTransformer
@end

@implementation LPLinkRendererSizeClassParameters

+ (BOOL)supportsSecureCoding
{
	return YES;
}

// Secure coding payloads are unimplemented; fail decode instead of returning a blank object.
- (void)encodeWithCoder:(NSCoder *)coder
{
	(void)coder;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	(void)coder;
	[self release];
	return nil;
}

@end

@implementation LPLinkSnapshotConfiguration

+ (BOOL)supportsSecureCoding
{
	return YES;
}

// Secure coding payloads are unimplemented; fail decode instead of returning a blank object.
- (void)encodeWithCoder:(NSCoder *)coder
{
	(void)coder;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	(void)coder;
	[self release];
	return nil;
}

@end

@implementation LPLinkSnapshotGenerator
@end
