/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef JETPACK_H
#define JETPACK_H

#import <Foundation/Foundation.h>

#ifndef JETPACK_EXPORT
#define JETPACK_EXPORT __attribute__((visibility("default")))
#endif

/*
 * Clean-room forwarding stub interface for JetPack.framework.
 *
 * Only Objective-C class hierarchy (Rung 4 probe G-batch6-consts 05l) and
 * exported symbol names (Rung 5) are known. Ivar layouts,
 * Objective-C selectors, C signatures, version values, and C++ ABI layouts
 * are unknown; all C/C++ callable stubs return NULL/0 (GUESS) after logging
 * to stderr and preserving errno. The 122 C++ symbols are emitted as stub-only
 * placeholders from JetPackStubs.c and are not declared here.
 */

/* GUESS: unprobed version symbols; placeholders matching this stub's version 1.0.0. */
extern JETPACK_EXPORT const double JetPackVersionNumber;
extern JETPACK_EXPORT const unsigned char JetPackVersionString[];

#ifdef __cplusplus
extern "C" {
#endif
/* GUESS: exact C signatures and return types are unknown. */
extern JETPACK_EXPORT void *JetPackCreateDataStream(void);
extern JETPACK_EXPORT void *JetPackCreateFileStream(void);
extern JETPACK_EXPORT void *JetPackFileEntryGetPathname(void);
extern JETPACK_EXPORT void *JetPackFileEntryWriteToDirectory(void);
extern JETPACK_EXPORT void *JetPackReaderCreate(void);
extern JETPACK_EXPORT void *JetPackReaderDestroy(void);
extern JETPACK_EXPORT void *JetPackReaderGetErrorMessage(void);
extern JETPACK_EXPORT void *JetPackReaderGetProperty(void);
extern JETPACK_EXPORT void *JetPackReaderProcess(void);
extern JETPACK_EXPORT void *JetPackReaderSetDataSegmentFoundCallback(void);
extern JETPACK_EXPORT void *JetPackReaderSetFileEntryFoundCallback(void);
extern JETPACK_EXPORT void *JetPackReaderSetKeyForIdentifierCallback(void);
extern JETPACK_EXPORT void *JetPackReaderSetProperty(void);
extern JETPACK_EXPORT void *JetPackSignatureVerifierCreateDefault(void);
extern JETPACK_EXPORT void *JetPackSignatureVerifierCreateUnsafeIgnoreSignatureVerifier(void);
extern JETPACK_EXPORT void *JetPackSignatureVerifierCreateWithCertificateData(void);
extern JETPACK_EXPORT void *JetPackSignatureVerifierDestroy(void);
extern JETPACK_EXPORT void *JetPackStreamCreate(void);
extern JETPACK_EXPORT void *JetPackStreamDestroy(void);
extern JETPACK_EXPORT void *JetPackStreamIsFinished(void);
extern JETPACK_EXPORT void *JetPackStreamPosition(void);
extern JETPACK_EXPORT void *JetPackStreamRead(void);
extern JETPACK_EXPORT void *readStreamCallback(void);
#ifdef __cplusplus
}
#endif

/* Direct superclasses match Rung 4 probe; 0 ivars (no _OBJC_IVAR_$_* exports). */
JETPACK_EXPORT
@interface JPStream : NSObject
@end

JETPACK_EXPORT
@interface JPCallbackStream : JPStream
@end

JETPACK_EXPORT
@interface JPDataStream : JPStream
@end

JETPACK_EXPORT
@interface JPFileStream : JPStream
@end

JETPACK_EXPORT
@interface JPFileEntry : NSObject
@end

JETPACK_EXPORT
@interface JPReader : NSObject
@end

JETPACK_EXPORT
@interface JPSignatureVerifier : NSObject
@end

#endif
