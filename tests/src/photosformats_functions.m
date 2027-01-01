// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Results of PhotosFormats functions, as on macOS 26.7.3.
// Build on a Mac: clang photosformats_functions.m -framework Foundation -framework UniformTypeIdentifiers

#import <Foundation/Foundation.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include <dlfcn.h>
#include <stdio.h>
#include <unistd.h>

static void *handle;
static int failures;

static void expect(const char *what, BOOL actual, BOOL expected)
{
	if (!actual != !expected) {
		printf("FAIL: %s: %d\n", what, actual);
		failures++;
	}
}

static BOOL call(const char *name, id argument)
{
	BOOL (*function)(id) = (BOOL (*)(id))dlsym(handle, name);
	if (!function) {
		printf("FAIL: %s is missing\n", name);
		failures++;
		return NO;
	}
	return function(argument);
}

int main(void)
{
	@autoreleasepool {
		handle = dlopen("/System/Library/PrivateFrameworks/PhotosFormats.framework/PhotosFormats", RTLD_NOW);
		if (!handle) {
			printf("FAIL: %s\n", dlerror());
			return 1;
		}

		UTType *(*current)(void) = (UTType *(*)(void))dlsym(handle, "PFCurrentPlatformLivePhotoBundleType");
		UTType *bundle = current ? current() : nil;
		expect("the live photo bundle type", [bundle.identifier isEqual:@"com.apple.private.live-photo-bundle"], YES);
		const char *isLive = "PFIsLivePhotoBundleType";
		expect("the live photo bundle type is one", call(isLive, bundle), YES);
		UTType *publicBundle = [UTType typeWithIdentifier:@"com.apple.live-photo-bundle"];
		if (publicBundle) expect("the public live photo bundle type is one", call(isLive, publicBundle), YES);
		UTType *photo = [UTType typeWithIdentifier:@"com.apple.live-photo"];
		if (photo) expect("a live photo that is not a bundle", call(isLive, photo), NO);
		expect("a bundle is not one", call(isLive, UTTypeBundle), NO);
		expect("JPEG is not one", call(isLive, UTTypeJPEG), NO);
		expect("no type is not one", call(isLive, nil), NO);

		NSFileManager *files = NSFileManager.defaultManager;
		NSString *directory = [NSTemporaryDirectory() stringByAppendingPathComponent:[NSString stringWithFormat:@"photosformats-%d", getpid()]];
		NSString *empty = [directory stringByAppendingPathComponent:@"empty.photoslibrary"];
		NSString *library = [directory stringByAppendingPathComponent:@"full.photoslibrary"];
		NSString *plain = [directory stringByAppendingPathComponent:@"plain"];
		NSString *old = [directory stringByAppendingPathComponent:@"old.photolibrary"];
		NSString *aperture = [directory stringByAppendingPathComponent:@"Capitals.ApLibrary"];
		NSString *migrated = [directory stringByAppendingPathComponent:@"migrated.migratedphotolibrary"];
		NSString *noDirectory = [directory stringByAppendingPathComponent:@"file.photoslibrary"];
		NSString *database = [library stringByAppendingPathComponent:@"database"];
		[files createDirectoryAtPath:empty withIntermediateDirectories:YES attributes:nil error:NULL];
		[files createDirectoryAtPath:database withIntermediateDirectories:YES attributes:nil error:NULL];
		[files createDirectoryAtPath:[plain stringByAppendingPathComponent:@"database"] withIntermediateDirectories:YES attributes:nil error:NULL];
		[files createDirectoryAtPath:[old stringByAppendingPathComponent:@"database"] withIntermediateDirectories:YES attributes:nil error:NULL];
		[[NSData data] writeToFile:[old stringByAppendingPathComponent:@"database/other"] atomically:NO];
		for (NSString *path in @[aperture, migrated])
			[files createDirectoryAtPath:[path stringByAppendingPathComponent:@"database"] withIntermediateDirectories:YES attributes:nil error:NULL];
		[files createDirectoryAtPath:noDirectory withIntermediateDirectories:YES attributes:nil error:NULL];
		[[NSData data] writeToFile:[noDirectory stringByAppendingPathComponent:@"database"] atomically:NO];
		expect("the database was written", [[NSData data] writeToFile:[database stringByAppendingPathComponent:@"Photos.sqlite"] atomically:NO], YES);
		const char *isLibrary = "PFIsPotentialPhotoLibraryAtURL";
		expect("a library with a database", call(isLibrary, [NSURL fileURLWithPath:library]), YES);
		expect("a directory with another extension", call(isLibrary, [NSURL fileURLWithPath:plain]), NO);
		expect("a web address is no library", call(isLibrary, [NSURL URLWithString:@"https://example.com/a"]), NO);
		expect("a library with the old extension and another file", call(isLibrary, [NSURL fileURLWithPath:old]), YES);
		expect("an Aperture library with an empty database directory", call(isLibrary, [NSURL fileURLWithPath:aperture]), YES);
		expect("a migrated library", call(isLibrary, [NSURL fileURLWithPath:migrated]), NO);
		expect("a library whose database is a file", call(isLibrary, [NSURL fileURLWithPath:noDirectory]), NO);
		expect("an empty library", call(isLibrary, [NSURL fileURLWithPath:empty]), NO);
		expect("a missing library", call(isLibrary, [NSURL fileURLWithPath:[directory stringByAppendingPathComponent:@"no.photoslibrary"]]), NO);
		expect("no library", call(isLibrary, nil), NO);

		const char *inTrash = "PFIsLibraryURLInTrash";
		NSString *trash = [NSHomeDirectory() stringByAppendingPathComponent:@".Trash"];
		expect("the trash", call(inTrash, [NSURL fileURLWithPath:trash]), YES);
		expect("a name that begins like the trash", call(inTrash, [NSURL fileURLWithPath:[trash stringByAppendingString:@"2/a"]]), NO);
		expect("the trash of another disk", call(inTrash, [NSURL fileURLWithPath:@"/Volumes/Example/.Trashes/501/a"]), NO);
		expect("a path in the trash", call(inTrash, [NSURL fileURLWithPath:[trash stringByAppendingPathComponent:@"no.photoslibrary"]]), YES);
		expect("a library outside the trash", call(inTrash, [NSURL fileURLWithPath:library]), NO);
		expect("another directory of that name", call(inTrash, [NSURL fileURLWithPath:[NSHomeDirectory() stringByAppendingPathComponent:@"x/.Trash/a"]]), NO);
		expect("a web address is not in the trash", call(inTrash, [NSURL URLWithString:@"https://example.com/a"]), NO);
		expect("no path", call(inTrash, nil), NO);
		[files removeItemAtPath:directory error:NULL];

		puts(failures ? "FAILED" : "PASS");
		return failures != 0;
	}
}
