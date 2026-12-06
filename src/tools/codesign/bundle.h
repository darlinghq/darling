/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef DARLING_TOOLS_CODESIGN_BUNDLE_H
#define DARLING_TOOLS_CODESIGN_BUNDLE_H

/*
 * Bundles for codesign: finding the main executable and Info.plist, and sealing the other files of the
 * bundle in <Contents>/_CodeSignature/CodeResources. Two layouts are understood: a macOS bundle
 * (Contents/Info.plist, Contents/MacOS/<executable>) and a flat one (Info.plist and the executable
 * next to each other). A framework with versions is not.
 */

#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "../../buildtools/adhoc-sign.h"

#define BUNDLE_ERROR_SIZE 320

struct bundle {
	char root[PATH_MAX];
	char contents[PATH_MAX];        /* the directory that holds Info.plist */
	char info_plist[PATH_MAX];
	char executable[PATH_MAX];
	char resources_file[PATH_MAX];  /* <contents>/_CodeSignature/CodeResources */
	char identifier[256];           /* CFBundleIdentifier, or the bundle's file name if there is none */
	bool macos_layout;
};

/*
 * Returns 0 and fills @p bundle if @p path is a directory with an Info.plist in a layout above, 1 if
 * it is not a bundle, and -1 with a message in @p error if it is one that cannot be signed.
 */
int bundle_open(const char* path, struct bundle* bundle, char error[BUNDLE_ERROR_SIZE]);

/*
 * Seals the files of the bundle: gives the content of the CodeResources file (to be released with free) and its SHA-256.
 * Nothing is written, so that signing can fail before the bundle is touched; bundle_write_resources writes it. The main
 * executable is not part of it. Code inside the bundle (other executables, nested bundles) has to be signed already.
 */
int bundle_seal(const struct bundle* bundle, struct adhoc_buffer* resources, uint8_t resources_hash[32], char error[BUNDLE_ERROR_SIZE]);

/* writes @p resources as the CodeResources file of @p bundle, replacing the old one atomically */
int bundle_write_resources(const struct bundle* bundle, const struct adhoc_buffer* resources, char error[BUNDLE_ERROR_SIZE]);

/* Checks the files of the bundle against its CodeResources file, whose SHA-256 has to be @p resources_hash. */
int bundle_verify(const struct bundle* bundle, const uint8_t resources_hash[32], char error[BUNDLE_ERROR_SIZE]);

/* the CDHash of every slice of some code */
struct code_hashes {
	uint8_t cdhash[16][20];   /* up to CS_MAX_SLICES slices */
	size_t count;
};

/*
 * Checks the code at @p path, a Mach-O file or a bundle, in full: every slice has an intact signature, and for a
 * bundle the Info.plist and the sealed resources (nested code too) are those the signature seals. Returns 0 and
 * the CDHash of every slice, or -1 with a message in @p error.
 */
int code_verify(const char* path, struct code_hashes* hashes, char error[BUNDLE_ERROR_SIZE]);

/* the SHA-256 of the Info.plist of @p bundle */
int bundle_info_plist_hash(const struct bundle* bundle, uint8_t hash[32], char error[BUNDLE_ERROR_SIZE]);

#endif
