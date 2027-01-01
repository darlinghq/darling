// SPDX-License-Identifier: GPL-3.0-only
// CVPixelBuffer.c and CMAttachment.c ask the OpenGL texture types for their type IDs. Darling's texture caches are
// not built on the host, so there is no such type; 0 is never a live type ID.
#include <CoreFoundation/CoreFoundation.h>

CFTypeID CVOpenGLTextureGetTypeID(void) { return 0; }
CFTypeID CVOpenGLESTextureGetTypeID(void) { return 0; }
