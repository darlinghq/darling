// SPDX-License-Identifier: GPL-3.0-only
// .app bundles for dmac run: Contents/Info.plist (XML or bplist00) names the executable in Contents/MacOS.
#ifndef DMAC_BUNDLE_H
#define DMAC_BUNDLE_H
#include <stddef.h>

// The CFBundleExecutable string of the plist's top-level dict, entities decoded, into out (NUL-terminated).
// 0 on success; -1 with *why set when the text is not an XML plist this reader accepts or the key is
// missing, duplicated, not a <string>, or does not fit (outsz 0 included).
int dmac_plist_exec(const char *xml, size_t n, char *out, size_t outsz, const char **why);

// The same for a binary plist (bplist00, n bytes at b), the name converted to UTF-8 from an ASCII (0x5) or UTF-16BE
// (0x6) string. Every trailer field, offset, count and reference is checked against n; -1 with *why set for a
// malformed file, a non-dict root, a missing or repeated key, a value that is not a string, a lone surrogate, a
// NUL, or a name that does not fit.
int dmac_bplist_exec(const unsigned char *b, size_t n, char *out, size_t outsz, const char **why);

// BUNDLE/Contents/MacOS/<CFBundleExecutable> (BUNDLE as given, trailing '/' dropped) into out. 0 on success; -1
// with a message in msg. Refuses a name that is empty, ".", ".." or has a '/', a binary plist other than bplist00, a plist or
// executable that is not a regular file, and any whose real path is outside the bundle's real path (symlinked
// Contents, Contents/MacOS or Info.plist included).
int dmac_bundle_resolve(const char *bundle, char *out, size_t outsz, char *msg, size_t msgsz);

// 1 when path names a directory whose last component (trailing '/' ignored) ends in ".app".
int dmac_is_bundle(const char *path);
#endif
