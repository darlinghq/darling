/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef AMPLIBRARY_H
#define AMPLIBRARY_H

#import <Foundation/Foundation.h>

#ifndef AMPLIBRARY_EXPORT
#define AMPLIBRARY_EXPORT __attribute__((visibility("default")))
#endif

AMPLIBRARY_EXPORT extern NSString * const AMPLibraryPlaylistSharing_AppDomainKey;
AMPLIBRARY_EXPORT extern NSString * const AMPLibraryPlaylistSharing_IDKey;
AMPLIBRARY_EXPORT extern NSString * const AMPLibraryPlaylistSharing_IsSharedKey;
AMPLIBRARY_EXPORT extern NSString * const AMPLibraryPlaylistSharing_NameKey;

AMPLIBRARY_EXPORT @interface AMPArtworkClient : NSObject @end
AMPLIBRARY_EXPORT @interface AMPArtworkEventInfo : NSObject @end
AMPLIBRARY_EXPORT @interface AMPArtworkRequest : NSObject @end
AMPLIBRARY_EXPORT @interface AMPArtworkRequestResponse : NSObject @end
AMPLIBRARY_EXPORT @interface AMPArtworkSourceInfo : NSObject @end
AMPLIBRARY_EXPORT @interface AMPLClient : NSObject @end
AMPLIBRARY_EXPORT @interface AMPLegacyITunesPrefs : NSObject @end
AMPLIBRARY_EXPORT @interface AMPLibIdentifierSet : NSObject @end
AMPLIBRARY_EXPORT @interface AMPLibModelKind : NSObject @end
AMPLIBRARY_EXPORT @interface AMPLibPlaylistEntry : NSObject @end
AMPLIBRARY_EXPORT @interface AMPLibRequest : NSObject @end
AMPLIBRARY_EXPORT @interface AMPLibRequestContainer : NSObject @end
AMPLIBRARY_EXPORT @interface AMPLibRequestPropertyFilter : NSObject @end
AMPLIBRARY_EXPORT @interface AMPLibResponse : NSObject @end
AMPLIBRARY_EXPORT @interface AMPLibSearchRequest : NSObject @end
AMPLIBRARY_EXPORT @interface AMPLibSearchResponse : NSObject @end
AMPLIBRARY_EXPORT @interface AMPLibSearchScope : NSObject @end
AMPLIBRARY_EXPORT @interface AMPLibraryAddToCloudMusicLibraryRequest : NSObject @end
AMPLIBRARY_EXPORT @interface AMPRemoveArtworkRequest : NSObject @end
AMPLIBRARY_EXPORT @interface AMPSetArtworkResponse : NSObject @end
AMPLIBRARY_EXPORT @interface LDMContentDescriptor : NSObject @end
AMPLIBRARY_EXPORT @interface AMPLFrameworkClient : AMPLClient @end
AMPLIBRARY_EXPORT @interface AMPLMediaAppClient : AMPLClient @end
AMPLIBRARY_EXPORT @interface AMPLSharingClient : AMPLClient @end
AMPLIBRARY_EXPORT @interface AMPLibModelAlbumKind : AMPLibModelKind @end
AMPLIBRARY_EXPORT @interface AMPLibModelArtistKind : AMPLibModelKind @end
AMPLIBRARY_EXPORT @interface AMPLibModelGenreKind : AMPLibModelKind @end
AMPLIBRARY_EXPORT @interface AMPLibModelPlaylistEntryKind : AMPLibModelKind @end
AMPLIBRARY_EXPORT @interface AMPLibModelPlaylistKind : AMPLibModelKind @end
AMPLIBRARY_EXPORT @interface AMPLibModelSongKind : AMPLibModelKind @end

#endif
