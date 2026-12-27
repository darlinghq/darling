/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <AMPLibrary/AMPLibrary.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "AMPLibrary.m must be compiled with MRC (-fno-objc-arc)"
#endif

AMPLIBRARY_EXPORT NSString * const AMPLibraryPlaylistSharing_AppDomainKey = @"AMPLPlaylistSharing_AppDomainKey";
AMPLIBRARY_EXPORT NSString * const AMPLibraryPlaylistSharing_IDKey = @"AMPLPlaylistSharing_IDKey";
AMPLIBRARY_EXPORT NSString * const AMPLibraryPlaylistSharing_IsSharedKey = @"AMPLPlaylistSharing_IsSharedKey";
AMPLIBRARY_EXPORT NSString * const AMPLibraryPlaylistSharing_NameKey = @"AMPLPlaylistSharing_NameKey";

static inline void AMPLibraryForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define AMPLIBRARY_FWD_CLASS(Cls) \
	AMPLIBRARY_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { AMPLibraryForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { AMPLibraryForwardInvocation(self, inv); } \
	@end

AMPLIBRARY_FWD_CLASS(AMPArtworkClient)
AMPLIBRARY_FWD_CLASS(AMPArtworkEventInfo)
AMPLIBRARY_FWD_CLASS(AMPArtworkRequest)
AMPLIBRARY_FWD_CLASS(AMPArtworkRequestResponse)
AMPLIBRARY_FWD_CLASS(AMPArtworkSourceInfo)
AMPLIBRARY_FWD_CLASS(AMPLClient)
AMPLIBRARY_FWD_CLASS(AMPLegacyITunesPrefs)
AMPLIBRARY_FWD_CLASS(AMPLibIdentifierSet)
AMPLIBRARY_FWD_CLASS(AMPLibModelKind)
AMPLIBRARY_FWD_CLASS(AMPLibPlaylistEntry)
AMPLIBRARY_FWD_CLASS(AMPLibRequest)
AMPLIBRARY_FWD_CLASS(AMPLibRequestContainer)
AMPLIBRARY_FWD_CLASS(AMPLibRequestPropertyFilter)
AMPLIBRARY_FWD_CLASS(AMPLibResponse)
AMPLIBRARY_FWD_CLASS(AMPLibSearchRequest)
AMPLIBRARY_FWD_CLASS(AMPLibSearchResponse)
AMPLIBRARY_FWD_CLASS(AMPLibSearchScope)
AMPLIBRARY_FWD_CLASS(AMPLibraryAddToCloudMusicLibraryRequest)
AMPLIBRARY_FWD_CLASS(AMPRemoveArtworkRequest)
AMPLIBRARY_FWD_CLASS(AMPSetArtworkResponse)
AMPLIBRARY_FWD_CLASS(LDMContentDescriptor)
AMPLIBRARY_FWD_CLASS(AMPLFrameworkClient)
AMPLIBRARY_FWD_CLASS(AMPLMediaAppClient)
AMPLIBRARY_FWD_CLASS(AMPLSharingClient)
AMPLIBRARY_FWD_CLASS(AMPLibModelAlbumKind)
AMPLIBRARY_FWD_CLASS(AMPLibModelArtistKind)
AMPLIBRARY_FWD_CLASS(AMPLibModelGenreKind)
AMPLIBRARY_FWD_CLASS(AMPLibModelPlaylistEntryKind)
AMPLIBRARY_FWD_CLASS(AMPLibModelPlaylistKind)
AMPLIBRARY_FWD_CLASS(AMPLibModelSongKind)

#undef AMPLIBRARY_FWD_CLASS
