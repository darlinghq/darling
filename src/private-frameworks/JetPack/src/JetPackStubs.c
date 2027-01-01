/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/*
 * Plain-C clean-room stubs for JetPack.framework C exports, version symbols,
 * and C++ ABI exports (Rung 5 names, Rung 6 Darling stub contract).
 *
 * WARNING: Real C++ ABI semantics are NOT implemented. Calling any
 * __ZN7JetPack* symbol performs no object construction, destruction, std::__1
 * ABI handling, sret writing, or exception throwing; it only writes a
 * diagnostic to stderr, preserves errno, and returns NULL/0 (GUESS).
 * Dereferencing __ZTIN7JetPack* or __ZTVN7JetPack* for dynamic_cast, typeid,
 * virtual dispatch, or exception matching will not work and may crash.
 * Emitting all 122 C++ symbols via C __asm__ labels avoids linking
 * libc++.1.dylib, libarchive.2.dylib, libcompression.dylib, or Security.
 */

#include <errno.h>
#include <stddef.h>
#include <string.h>
#include <unistd.h>

#define JP_EXPORT __attribute__((visibility("default")))

/* GUESS: unprobed version symbols; placeholders matching this stub's version 1.0.0. */
JP_EXPORT const double JetPackVersionNumber = 1.0;
JP_EXPORT const unsigned char JetPackVersionString[] = "1.0.0";

static int jp_write_all(const char *buf, size_t len)
{
	size_t off = 0;
	while (off < len) {
		ssize_t n = write(STDERR_FILENO, buf + off, len - off);
		if (n < 0) {
			if (errno == EINTR)
				continue;
			return -1;
		}
		if (n == 0)
			return -1;
		off += (size_t)n;
	}
	return 0;
}

static void *jp_stub_log(const char *sym)
{
	int saved_errno = errno;
	static const char prefix[] = "Stub called: ";
	static const char nl = '\n';
	char line[256];
	size_t plen = sizeof(prefix) - 1;
	size_t slen = strlen(sym);

	if (slen <= sizeof(line) - plen - 1) {
		memcpy(line, prefix, plen);
		memcpy(line + plen, sym, slen);
		line[plen + slen] = nl;
		(void)jp_write_all(line, plen + slen + 1);
	} else {
		if (jp_write_all(prefix, plen) == 0 && jp_write_all(sym, slen) == 0)
			(void)jp_write_all(&nl, 1);
	}
	errno = saved_errno;
	return NULL;
}

/* GUESS: exact C signatures and return types are unknown. */
#define JP_C_STUB(fn, sym) \
	JP_EXPORT void *fn(void) { return jp_stub_log(sym); }

JP_C_STUB(JetPackCreateDataStream, "_JetPackCreateDataStream")
JP_C_STUB(JetPackCreateFileStream, "_JetPackCreateFileStream")
JP_C_STUB(JetPackFileEntryGetPathname, "_JetPackFileEntryGetPathname")
JP_C_STUB(JetPackFileEntryWriteToDirectory, "_JetPackFileEntryWriteToDirectory")
JP_C_STUB(JetPackReaderCreate, "_JetPackReaderCreate")
JP_C_STUB(JetPackReaderDestroy, "_JetPackReaderDestroy")
JP_C_STUB(JetPackReaderGetErrorMessage, "_JetPackReaderGetErrorMessage")
JP_C_STUB(JetPackReaderGetProperty, "_JetPackReaderGetProperty")
JP_C_STUB(JetPackReaderProcess, "_JetPackReaderProcess")
JP_C_STUB(JetPackReaderSetDataSegmentFoundCallback, "_JetPackReaderSetDataSegmentFoundCallback")
JP_C_STUB(JetPackReaderSetFileEntryFoundCallback, "_JetPackReaderSetFileEntryFoundCallback")
JP_C_STUB(JetPackReaderSetKeyForIdentifierCallback, "_JetPackReaderSetKeyForIdentifierCallback")
JP_C_STUB(JetPackReaderSetProperty, "_JetPackReaderSetProperty")
JP_C_STUB(JetPackSignatureVerifierCreateDefault, "_JetPackSignatureVerifierCreateDefault")
JP_C_STUB(JetPackSignatureVerifierCreateUnsafeIgnoreSignatureVerifier, "_JetPackSignatureVerifierCreateUnsafeIgnoreSignatureVerifier")
JP_C_STUB(JetPackSignatureVerifierCreateWithCertificateData, "_JetPackSignatureVerifierCreateWithCertificateData")
JP_C_STUB(JetPackSignatureVerifierDestroy, "_JetPackSignatureVerifierDestroy")
JP_C_STUB(JetPackStreamCreate, "_JetPackStreamCreate")
JP_C_STUB(JetPackStreamDestroy, "_JetPackStreamDestroy")
JP_C_STUB(JetPackStreamIsFinished, "_JetPackStreamIsFinished")
JP_C_STUB(JetPackStreamPosition, "_JetPackStreamPosition")
JP_C_STUB(JetPackStreamRead, "_JetPackStreamRead")
JP_C_STUB(readStreamCallback, "_readStreamCallback")

/* GUESS: C++ return types and ABI details unknown; __asm__ avoids libc++. */
#define JP_CXX_STUB(id, label) \
	JP_EXPORT void *id(void) __asm__(label); \
	JP_EXPORT void *id(void) { return jp_stub_log(label); }

JP_CXX_STUB(jp_cxx_001, "__ZN7JetPack10FileStream10isFinishedEv")
JP_CXX_STUB(jp_cxx_002, "__ZN7JetPack10FileStream4readEPhm")
JP_CXX_STUB(jp_cxx_003, "__ZN7JetPack10FileStream8makeFileENSt3__112basic_stringIcNS1_11char_traitsIcEENS1_9allocatorIcEEEE")
JP_CXX_STUB(jp_cxx_004, "__ZN7JetPack10FileStream8positionEv")
JP_CXX_STUB(jp_cxx_005, "__ZN7JetPack10FileStreamD0Ev")
JP_CXX_STUB(jp_cxx_006, "__ZN7JetPack10FileStreamD1Ev")
JP_CXX_STUB(jp_cxx_007, "__ZN7JetPack10FileStreamD2Ev")
JP_CXX_STUB(jp_cxx_008, "__ZN7JetPack11readSegmentERNS_12ReaderConfigENS_10SegmentTagENSt3__110shared_ptrINS_10BaseStreamEEE")
JP_CXX_STUB(jp_cxx_009, "__ZN7JetPack12BufferStream10isFinishedEv")
JP_CXX_STUB(jp_cxx_010, "__ZN7JetPack12BufferStream4readEPhm")
JP_CXX_STUB(jp_cxx_011, "__ZN7JetPack12BufferStream8positionEv")
JP_CXX_STUB(jp_cxx_012, "__ZN7JetPack13ArchiveStream10isFinishedEv")
JP_CXX_STUB(jp_cxx_013, "__ZN7JetPack13ArchiveStream17getBackingArchiveEv")
JP_CXX_STUB(jp_cxx_014, "__ZN7JetPack13ArchiveStream4readEPhm")
JP_CXX_STUB(jp_cxx_015, "__ZN7JetPack13ArchiveStream8positionEv")
JP_CXX_STUB(jp_cxx_016, "__ZN7JetPack14BufferedStream10isFinishedEv")
JP_CXX_STUB(jp_cxx_017, "__ZN7JetPack14BufferedStream4readEPhm")
JP_CXX_STUB(jp_cxx_018, "__ZN7JetPack14BufferedStream8positionEv")
JP_CXX_STUB(jp_cxx_019, "__ZN7JetPack14CallbackStream10isFinishedEv")
JP_CXX_STUB(jp_cxx_020, "__ZN7JetPack14CallbackStream11seekForwardEm")
JP_CXX_STUB(jp_cxx_021, "__ZN7JetPack14CallbackStream4readEPhm")
JP_CXX_STUB(jp_cxx_022, "__ZN7JetPack14CallbackStream8positionEv")
JP_CXX_STUB(jp_cxx_023, "__ZN7JetPack14CallbackStream9seekToEndEv")
JP_CXX_STUB(jp_cxx_024, "__ZN7JetPack15parseRootHeaderERNS_10BaseStreamERNS_17DiagnosticContextE")
JP_CXX_STUB(jp_cxx_025, "__ZN7JetPack15readDataSegmentERNS_12ReaderConfigENSt3__110shared_ptrINS_10BaseStreamEEE")
JP_CXX_STUB(jp_cxx_026, "__ZN7JetPack15readRootSegmentERNS_12ReaderConfigENSt3__110shared_ptrINS_10BaseStreamEEEbNS3_INS_17SignatureVerifierEEE")
JP_CXX_STUB(jp_cxx_027, "__ZN7JetPack16AESDecoderStream10isFinishedEv")
JP_CXX_STUB(jp_cxx_028, "__ZN7JetPack16AESDecoderStream4readEPhm")
JP_CXX_STUB(jp_cxx_029, "__ZN7JetPack16AESDecoderStream8positionEv")
JP_CXX_STUB(jp_cxx_030, "__ZN7JetPack17readBrotliSegmentERNS_12ReaderConfigENSt3__110shared_ptrINS_10BaseStreamEEE")
JP_CXX_STUB(jp_cxx_031, "__ZN7JetPack17readJetPackStreamERNS_12ReaderConfigENSt3__110shared_ptrINS_10BaseStreamEEEbNS3_INS_17SignatureVerifierEEE")
JP_CXX_STUB(jp_cxx_032, "__ZN7JetPack19CommonCryptoBackend11keyFromDataENSt3__16vectorIhNS1_9allocatorIhEEEE")
JP_CXX_STUB(jp_cxx_033, "__ZN7JetPack19CommonCryptoBackend12subjectEntryEPK10__CFStringS3_")
JP_CXX_STUB(jp_cxx_034, "__ZN7JetPack19CommonCryptoBackend13aesGCMDecryptEPKhmS2_mS2_mS2_mPhS3_m")
JP_CXX_STUB(jp_cxx_035, "__ZN7JetPack19CommonCryptoBackend13aesGCMEncryptEPKhmS2_mS2_mPhS3_m")
JP_CXX_STUB(jp_cxx_036, "__ZN7JetPack19CommonCryptoBackend17publicKeyForTrustEP10__SecTrust")
JP_CXX_STUB(jp_cxx_037, "__ZN7JetPack19CommonCryptoBackend18certificateForDataENSt3__16vectorIhNS1_9allocatorIhEEEE")
JP_CXX_STUB(jp_cxx_038, "__ZN7JetPack19CommonCryptoBackend18generateSigningKeyEv")
JP_CXX_STUB(jp_cxx_039, "__ZN7JetPack19CommonCryptoBackend19computeSHA256DigestENSt3__16vectorIhNS1_9allocatorIhEEEE")
JP_CXX_STUB(jp_cxx_040, "__ZN7JetPack19CommonCryptoBackend19trustForCertificateEP16__SecCertificate")
JP_CXX_STUB(jp_cxx_041, "__ZN7JetPack19CommonCryptoBackend21exportPrivateKeyAsDERENSt3__16vectorIhNS1_9allocatorIhEEEE")
JP_CXX_STUB(jp_cxx_042, "__ZN7JetPack19CommonCryptoBackend22exportCertificateAsDERENSt3__16vectorIhNS1_9allocatorIhEEEE")
JP_CXX_STUB(jp_cxx_043, "__ZN7JetPack19CommonCryptoBackend25generateSecureRandomBytesEPhm")
JP_CXX_STUB(jp_cxx_044, "__ZN7JetPack19CommonCryptoBackend29convertCCStatusToCryptoStatusEi")
JP_CXX_STUB(jp_cxx_045, "__ZN7JetPack19CommonCryptoBackend29generateSelfSignedCertificateENSt3__16vectorIhNS1_9allocatorIhEEEE")
JP_CXX_STUB(jp_cxx_046, "__ZN7JetPack19CommonCryptoBackend9deriveKeyEPKhmS2_mPhm")
JP_CXX_STUB(jp_cxx_047, "__ZN7JetPack19SignedStreamDecoder15inputIsFinishedEv")
JP_CXX_STUB(jp_cxx_048, "__ZN7JetPack19SignedStreamDecoder4fillEm")
JP_CXX_STUB(jp_cxx_049, "__ZN7JetPack19SignedStreamDecoder9readBlockEv")
JP_CXX_STUB(jp_cxx_050, "__ZN7JetPack20FileEntryGetPathnameERNS_17DiagnosticContextEPv")
JP_CXX_STUB(jp_cxx_051, "__ZN7JetPack20UnownedPartialStream10isFinishedEv")
JP_CXX_STUB(jp_cxx_052, "__ZN7JetPack20UnownedPartialStream11seekForwardEm")
JP_CXX_STUB(jp_cxx_053, "__ZN7JetPack20UnownedPartialStream4readEPhm")
JP_CXX_STUB(jp_cxx_054, "__ZN7JetPack20UnownedPartialStream8positionEv")
JP_CXX_STUB(jp_cxx_055, "__ZN7JetPack20UnownedPartialStream9seekToEndEv")
JP_CXX_STUB(jp_cxx_056, "__ZN7JetPack20UnownedPartialStreamC1ERNS_10BaseStreamEm")
JP_CXX_STUB(jp_cxx_057, "__ZN7JetPack20UnownedPartialStreamC2ERNS_10BaseStreamEm")
JP_CXX_STUB(jp_cxx_058, "__ZN7JetPack20archiveErrorToStringEPKc")
JP_CXX_STUB(jp_cxx_059, "__ZN7JetPack20readEncryptedSegmentERNS_12ReaderConfigENSt3__110shared_ptrINS_10BaseStreamEEE")
JP_CXX_STUB(jp_cxx_060, "__ZN7JetPack20readSegmentContainerERNS_12ReaderConfigENSt3__110shared_ptrINS_10BaseStreamEEE")
JP_CXX_STUB(jp_cxx_061, "__ZN7JetPack21CFReleaseIgnoringNullEPKv")
JP_CXX_STUB(jp_cxx_062, "__ZN7JetPack22parseDataSegmentHeaderERNS_10BaseStreamERNS_17DiagnosticContextE")
JP_CXX_STUB(jp_cxx_063, "__ZN7JetPack22parseRootDynamicRegionERNS_10BaseStreamERNS_17DiagnosticContextE")
JP_CXX_STUB(jp_cxx_064, "__ZN7JetPack24readSerializationSegmentERNS_12ReaderConfigENSt3__110shared_ptrINS_10BaseStreamEEE")
JP_CXX_STUB(jp_cxx_065, "__ZN7JetPack24throwLibArchiveExceptionEP7archiveNSt3__112basic_stringIcNS2_11char_traitsIcEENS2_9allocatorIcEEEE")
JP_CXX_STUB(jp_cxx_066, "__ZN7JetPack25FileEntryWriteToDirectoryERNS_17DiagnosticContextEPvRNS_13ArchiveStreamENSt3__112basic_stringIcNS5_11char_traitsIcEENS5_9allocatorIcEEEE")
JP_CXX_STUB(jp_cxx_067, "__ZN7JetPack25readMultiSegmentContainerERNS_12ReaderConfigENSt3__110shared_ptrINS_10BaseStreamEEENS2_8functionIFbS1_S5_EEE")
JP_CXX_STUB(jp_cxx_068, "__ZN7JetPack27AppleDecompressionInterface10isFinishedEv")
JP_CXX_STUB(jp_cxx_069, "__ZN7JetPack27AppleDecompressionInterface7processEPmPPKhS1_PPhb")
JP_CXX_STUB(jp_cxx_070, "__ZN7JetPack27AppleDecompressionInterfaceC1Ev")
JP_CXX_STUB(jp_cxx_071, "__ZN7JetPack27AppleDecompressionInterfaceC2Ev")
JP_CXX_STUB(jp_cxx_072, "__ZN7JetPack27AppleDecompressionInterfaceD0Ev")
JP_CXX_STUB(jp_cxx_073, "__ZN7JetPack27AppleDecompressionInterfaceD1Ev")
JP_CXX_STUB(jp_cxx_074, "__ZN7JetPack27AppleDecompressionInterfaceD2Ev")
JP_CXX_STUB(jp_cxx_075, "__ZN7JetPack27parseEncryptedSegmentHeaderERNS_10BaseStreamERNS_17DiagnosticContextE")
JP_CXX_STUB(jp_cxx_076, "__ZN7JetPack27parseSegmentContainerHeaderENSt3__110shared_ptrINS_10BaseStreamEEERNS_17DiagnosticContextE")
JP_CXX_STUB(jp_cxx_077, "__ZN7JetPack29CCKDFParametersDestroyWrapperEP15CCKDFParameters")
JP_CXX_STUB(jp_cxx_078, "__ZN7JetPack29CommonCryptoSignatureVerifier16signatureIsValidENSt3__16vectorIhNS1_9allocatorIhEEEES5_")
JP_CXX_STUB(jp_cxx_079, "__ZN7JetPack29UnsafeIgnoreSignatureVerifier16signatureIsValidENSt3__16vectorIhNS1_9allocatorIhEEEES5_")
JP_CXX_STUB(jp_cxx_080, "__ZN7JetPack32CCKDFParametersCreateHkdfWrapperEPKvmS1_mPi")
JP_CXX_STUB(jp_cxx_081, "__ZN7JetPack6detail12openCallbackEP7archivePv")
JP_CXX_STUB(jp_cxx_082, "__ZN7JetPack6detail12readCallbackEP7archivePvPPKv")
JP_CXX_STUB(jp_cxx_083, "__ZN7JetPack6detail13closeCallbackEP7archivePv")
JP_CXX_STUB(jp_cxx_084, "__ZN7JetPack6detail15copyArchiveDataEP7archiveS2_")
JP_CXX_STUB(jp_cxx_085, "__ZN7JetPack6detail17pathIsContainedByENSt3__14__fs10filesystem4pathES4_")
JP_CXX_STUB(jp_cxx_086, "__ZN7JetPack6detail37resolvingAllSymlinksInNonExistentPathENSt3__14__fs10filesystem4pathE")

/* GUESS: zero-initialized RTTI/vtable placeholders; not valid C++ ABI objects. */
#define JP_CXX_RTTI(id, zti_label, zts_label, zts_str, ztv_label) \
	JP_EXPORT const void * const id##_zti[2] __asm__(zti_label) = { NULL, NULL }; \
	JP_EXPORT const char id##_zts[] __asm__(zts_label) = zts_str; \
	JP_EXPORT const void * const id##_ztv[4] __asm__(ztv_label) = { NULL, NULL, NULL, NULL }

JP_CXX_RTTI(jp_rtti_01, "__ZTIN7JetPack10FileStreamE", "__ZTSN7JetPack10FileStreamE", "N7JetPack10FileStreamE", "__ZTVN7JetPack10FileStreamE");
JP_CXX_RTTI(jp_rtti_02, "__ZTIN7JetPack12BufferStreamE", "__ZTSN7JetPack12BufferStreamE", "N7JetPack12BufferStreamE", "__ZTVN7JetPack12BufferStreamE");
JP_CXX_RTTI(jp_rtti_03, "__ZTIN7JetPack13ArchiveStreamE", "__ZTSN7JetPack13ArchiveStreamE", "N7JetPack13ArchiveStreamE", "__ZTVN7JetPack13ArchiveStreamE");
JP_CXX_RTTI(jp_rtti_04, "__ZTIN7JetPack14BufferedStreamE", "__ZTSN7JetPack14BufferedStreamE", "N7JetPack14BufferedStreamE", "__ZTVN7JetPack14BufferedStreamE");
JP_CXX_RTTI(jp_rtti_05, "__ZTIN7JetPack14CallbackStreamE", "__ZTSN7JetPack14CallbackStreamE", "N7JetPack14CallbackStreamE", "__ZTVN7JetPack14CallbackStreamE");
JP_CXX_RTTI(jp_rtti_06, "__ZTIN7JetPack16AESDecoderStreamE", "__ZTSN7JetPack16AESDecoderStreamE", "N7JetPack16AESDecoderStreamE", "__ZTVN7JetPack16AESDecoderStreamE");
JP_CXX_RTTI(jp_rtti_07, "__ZTIN7JetPack19CommonCryptoBackendE", "__ZTSN7JetPack19CommonCryptoBackendE", "N7JetPack19CommonCryptoBackendE", "__ZTVN7JetPack19CommonCryptoBackendE");
JP_CXX_RTTI(jp_rtti_08, "__ZTIN7JetPack19SignedStreamDecoderE", "__ZTSN7JetPack19SignedStreamDecoderE", "N7JetPack19SignedStreamDecoderE", "__ZTVN7JetPack19SignedStreamDecoderE");
JP_CXX_RTTI(jp_rtti_09, "__ZTIN7JetPack20UnownedPartialStreamE", "__ZTSN7JetPack20UnownedPartialStreamE", "N7JetPack20UnownedPartialStreamE", "__ZTVN7JetPack20UnownedPartialStreamE");
JP_CXX_RTTI(jp_rtti_10, "__ZTIN7JetPack27AppleDecompressionInterfaceE", "__ZTSN7JetPack27AppleDecompressionInterfaceE", "N7JetPack27AppleDecompressionInterfaceE", "__ZTVN7JetPack27AppleDecompressionInterfaceE");
JP_CXX_RTTI(jp_rtti_11, "__ZTIN7JetPack29CommonCryptoSignatureVerifierE", "__ZTSN7JetPack29CommonCryptoSignatureVerifierE", "N7JetPack29CommonCryptoSignatureVerifierE", "__ZTVN7JetPack29CommonCryptoSignatureVerifierE");
JP_CXX_RTTI(jp_rtti_12, "__ZTIN7JetPack29UnsafeIgnoreSignatureVerifierE", "__ZTSN7JetPack29UnsafeIgnoreSignatureVerifierE", "N7JetPack29UnsafeIgnoreSignatureVerifierE", "__ZTVN7JetPack29UnsafeIgnoreSignatureVerifierE");
