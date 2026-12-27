// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#define EXPORT __attribute__((visibility("default")))

EXPORT UTType *PFCurrentPlatformLivePhotoBundleType(void)
{
	return [UTType typeWithIdentifier:@"com.apple.private.live-photo-bundle"];
}

// QUIRK: macOS 26.7.3 accepts the private and the public bundle type, but not com.apple.live-photo
// (runs 52015790157 and 52017909311 in PROVENANCE.md, tests/src/photosformats_functions.m).
EXPORT BOOL PFIsLivePhotoBundleType(UTType *type)
{
	for (NSString *identifier in @[@"com.apple.private.live-photo-bundle", @"com.apple.live-photo-bundle"]) {
		UTType *bundle = [UTType typeWithIdentifier:identifier];
		if (bundle && [type conformsToType:bundle]) return YES;
	}
	return NO;
}

// QUIRK: on macOS 26.7.3 a library is a directory with one of three extensions, in either case of the letters, that has a
// directory for its database, which may be empty (run 52020602847 in PROVENANCE.md, tests/src/photosformats_functions.m).
EXPORT BOOL PFIsPotentialPhotoLibraryAtURL(NSURL *url)
{
	NSString *path = url.isFileURL ? url.path : nil;
	BOOL isDirectory = NO;

	if (![@[@"photoslibrary", @"photolibrary", @"aplibrary"] containsObject:path.pathExtension.lowercaseString ?: @""]) return NO;
	return [[NSFileManager defaultManager] fileExistsAtPath:[path stringByAppendingPathComponent:@"database"] isDirectory:&isDirectory]
		&& isDirectory;
}

// The trash of the user and everything in it.
// QUIRK: macOS 26.7.3 looks at the path only and also says yes when nothing is there, but not for the trash of another disk
// (runs 52015790157 and 52017909311 in PROVENANCE.md, tests/src/photosformats_functions.m).
EXPORT BOOL PFIsLibraryURLInTrash(NSURL *url)
{
	NSString *trash = [NSHomeDirectory() stringByAppendingPathComponent:@".Trash"].stringByStandardizingPath;
	NSString *path = url.isFileURL ? url.path.stringByStandardizingPath : nil;
	return [path isEqualToString:trash] || [path hasPrefix:[trash stringByAppendingString:@"/"]];
}

// Stubs: neither the arguments nor the results of these functions are known. NULL assumes that the result is an object.
#define STUB_FUNCTION(name) \
	EXPORT void *name(void) \
	{ \
		NSLog(@"%s is not implemented", #name); \
		return NULL; \
	}

STUB_FUNCTION(PFVideoAVCFObjectBuilderCreateWithVideoAsset)
STUB_FUNCTION(PFVideoAVCFObjectBuilderCopyAVCFAsset)
STUB_FUNCTION(PFVideoAVCFObjectBuilderCreatePlayerItem)
STUB_FUNCTION(PFVideoAVCFObjectBuilderCreateExportSessionWithExportPreset)
