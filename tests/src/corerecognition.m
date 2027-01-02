// CFLAGS: -Isrc/private-frameworks/CoreRecognition/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework CoreRecognition -framework AppKit -framework QuartzCore -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for CoreRecognition.framework (MRC). */

#if !defined(__LP64__)
#error "corerecognition.m is LP64-only"
#endif

#import <Foundation/Foundation.h>
#import <CoreRecognition/CoreRecognition.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <libkern/OSByteOrder.h>
#include <mach-o/dyld.h>
#include <mach-o/fat.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <objc/runtime.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#if __has_feature(objc_arc)
#error "corerecognition.m must be compiled with MRC (-fno-objc-arc)"
#endif

static const char *const kTail = "/CoreRecognition.framework/Versions/A/CoreRecognition";
static const uint32_t kCompatVer = 0x00010000U, kCurVer = 0x00010000U; /* 1.0.0 / 1.0.0 */

static const char *const kExpectedSyms[] = {
	"_CRCameraReaderErrorDomain", "_CRCameraReaderIDCardCapturePathAutomatic", "_CRCameraReaderIDCardCapturePathFallback", "_CRCodeRedeemerErrorDomain",
	"_CRCodeRedeemerInfoCodeKey", "_CRCodeRedeemerInfoErrorKey", "_CRCodeRedeemerInfoStatsKey", "_CRInsightsCardImageCutBufferKey",
	"_CRInsightsCardImageCutEmbossedBufferKey", "_CRInsightsCardImageFixedCutLandscape", "_CRInsightsCardImageFreeformLandscape",
	"_CRInsightsCardImageFreeformLandscapeInverted", "_CRInsightsCardImageFreeformPortrait", "_CRInsightsCardPointsKey", "_CRInsightsCardholderNameKey",
	"_CRInsightsCodeKey", "_CRInsightsContextImageOrientation", "_CRInsightsContextImageOrientationLandscape",
	"_CRInsightsContextImageOrientationLandscapeInverted", "_CRInsightsContextImageOrientationPortrait",
	"_CRInsightsContextImageOrientationPortraitInverted", "_CRInsightsContextImagePath", "_CRInsightsContextImagePathFixedCut",
	"_CRInsightsContextImagePathFreeform", "_CRInsightsContextRecognitionTextFeature", "_CRInsightsContextRecognitionTextFeatureGroup",
	"_CRInsightsDateResultsKey", "_CRInsightsEmbossedRegionsExpirationDate", "_CRInsightsEmbossedRegionsName", "_CRInsightsEmbossedRegionsNumber",
	"_CRInsightsEmbossedResultsFixedCutLandscape", "_CRInsightsEmbossedResultsFreeformLandscape", "_CRInsightsEmbossedResultsFreeformLandscapeInverted",
	"_CRInsightsEndToEndTimeKey", "_CRInsightsExpirationKey", "_CRInsightsNameResultsKey", "_CRInsightsNumberResultsKey", "_CRInsightsPerFrameTimeKey",
	"_CRInsightsRecognitionResultForExpDateEmbossed", "_CRInsightsRecognitionResultForNameEmbossed", "_CRInsightsRecognitionResultForNumberEmbossed",
	"_CRInsightsRecognitionResultsForRegion", "_CRInsightsReferenceExpirationKey", "_CRInsightsTextDetectorRegionsFixedCutLandscape",
	"_CRInsightsTextDetectorRegionsFreeformLandscape", "_CRInsightsTextDetectorRegionsFreeformLandscapeInverted",
	"_CRInsightsTextDetectorRegionsFreeformPortrait", "_CRInsightsTextDetectorResultsFixedCutLandscape", "_CRInsightsTextDetectorResultsFreeformLandscape",
	"_CRInsightsTextDetectorResultsFreeformLandscapeInverted", "_CRInsightsTextDetectorResultsFreeformPortrait", "_CRInsightsTextFeatureRecognitionTime",
	"_CRInsightsTotalRecognitionTimeCountKey", "_CRInsightsTotalRecognitionTimeKey", "_CROutputTypeCameraText", "_CROutputTypeCreditCardCardholderName",
	"_CROutputTypeCreditCardExpirationDate", "_CROutputTypeCreditCardNumber", "_CROutputTypeHomeKitCode", "_CROutputTypeIDCardBack",
	"_CROutputTypeIDCardFront", "_CROutputTypeQRCode", "_CoreRecognitionVersionNumber", "_CoreRecognitionVersionString", "_OBJC_CLASS_$_CRCameraReader",
	"_OBJC_CLASS_$_CRCameraReaderOutput", "_OBJC_CLASS_$_CRCameraReaderOutputCameraText", "_OBJC_CLASS_$_CRCameraReaderOutputExpirationDate",
	"_OBJC_CLASS_$_CRCameraReaderOutputIDCard", "_OBJC_CLASS_$_CRCodeRedeemerController", "_OBJC_CLASS_$_CRCodeRedeemerLayer",
	"_OBJC_CLASS_$_CRCodeRedeemerView", "_OBJC_CLASS_$_CRInsights", "_OBJC_CLASS_$_CRInsightsCodeSection", "_OBJC_CLASS_$_CRInsightsContext",
	"_OBJC_CLASS_$_CRMLCCModel", "_OBJC_CLASS_$_CRMLEmbossedCardholderModel", "_OBJC_CLASS_$_CRMLEmbossedExpirationModel",
	"_OBJC_CLASS_$_CRMLEmbossedNumberModel", "_OBJC_CLASS_$_CRMLFlatModel", "_OBJC_CLASS_$_CRPollingTimer", "_OBJC_METACLASS_$_CRCameraReader",
	"_OBJC_METACLASS_$_CRCameraReaderOutput", "_OBJC_METACLASS_$_CRCameraReaderOutputCameraText", "_OBJC_METACLASS_$_CRCameraReaderOutputExpirationDate",
	"_OBJC_METACLASS_$_CRCameraReaderOutputIDCard", "_OBJC_METACLASS_$_CRCodeRedeemerController", "_OBJC_METACLASS_$_CRCodeRedeemerLayer",
	"_OBJC_METACLASS_$_CRCodeRedeemerView", "_OBJC_METACLASS_$_CRInsights", "_OBJC_METACLASS_$_CRInsightsCodeSection",
	"_OBJC_METACLASS_$_CRInsightsContext", "_OBJC_METACLASS_$_CRMLCCModel", "_OBJC_METACLASS_$_CRMLEmbossedCardholderModel",
	"_OBJC_METACLASS_$_CRMLEmbossedExpirationModel", "_OBJC_METACLASS_$_CRMLEmbossedNumberModel", "_OBJC_METACLASS_$_CRMLFlatModel",
	"_OBJC_METACLASS_$_CRPollingTimer", "__createCGImageFromFile", "__findCodeRectInImage", "__findCodeRectInImageWithModel",
	"__perspectiveCorrectImageWithTargetRect", "__recognizeCodeImages", "__segmentCodeImages", "__segmentHomeKitCodeImages", "_allocatePixel8Buffer",
	"_bestMatchInStringCandidates", "_calculateImageBlur", "_calculatePointsWithPaddingInCorrectedSpace", "_ccArea1Rect", "_ccArea1RectScaleIndependent",
	"_ccArea2Rect", "_ccArea2RectScaleIndependent", "_ccCardRect", "_ccMMRectToUnitRect", "_ccMMRectToUnitRectIsPortait", "_ccUnitRectToMMRect",
	"_ccUnitRectToMMRectIsPortrait", "_checkCardCode", "_checkCodePrefix", "_checkPartialCodePrefix", "_closestNameInContacts", "_codeImage2char",
	"_codeImage2char10", "_codeImage2char12", "_computeReferenceDateFromString", "_cr_dispatch_async", "_createCGImageFromFile", "_createCachedContact",
	"_createFlippedImage", "_createImageFromBitmap", "_createImageScaledToSize", "_createPlanar420PixelBufferFromImageFile",
	"_cropImageRectangleFromImage", "_deviceModel", "_enrichedNumbersListHK", "_extractBestDateString", "_extractCardCode", "_extractCardCodeHK",
	"_extractCardNumberResults", "_extractCardholderNameResults", "_extractDigitCodeImages", "_extractExpirationDateResults",
	"_extractRotationCorrectedImage", "_extractValidDateStrings", "_isLeastBlurryFrame", "_isNonNameString", "_isValidCodeLocation",
	"_isValidNameLocationForCode", "_isValidNameString", "_kCRMLModelArrayResultKey", "_kCROverrideCaptureSessionManager",
	"_kCROverrideRegionsFixedCutLandscape", "_kCROverrideRegionsFreeformLandscape", "_kCROverrideRegionsFreeformLandscapeInverted",
	"_kCROverrideRegionsFreeformPortrait", "_kCROverrideShouldRunEmbossedPath", "_kCROverrideShouldRunFixedCutPath",
	"_kCROverrideShouldRunFreeformInvertedPath", "_kCROverrideShouldRunFreeformPath", "_kCROverrideShouldRunLandscapeFlatPrintedPath",
	"_kCROverrideShouldRunOffline", "_kCROverrideShouldRunPortraitFlatPrintedPath", "_keepAllLayersWithinHorizontalBounds", "_matchAgainstContact",
	"_recognizeCodeImages", "_rectFromPoints", "_rotateBuffer180", "_rotationFromPoints", "_secondsBetweenTimestamps", "_shouldLogImages",
	"_sortOverlappingCALayers", "_stringByTransliteratingNameToPinyin", "_stringCandidatesByTransliteratingNameToRomaji",
};

static const struct { const char *sym; const char *val; } kExpectedStrings[] = {
	{"CRCameraReaderErrorDomain", "Core Recognition Error Domain"},
	{"CRCameraReaderIDCardCapturePathAutomatic", "CRCameraReaderIDCardCapturePathAutomatic"},
	{"CRCameraReaderIDCardCapturePathFallback", "CRCameraReaderIDCardCapturePathFallback"}, {"CRCodeRedeemerErrorDomain", "Core Recognition Error Domain"},
	{"CRCodeRedeemerInfoCodeKey", "Code"}, {"CRCodeRedeemerInfoErrorKey", "Error"}, {"CRCodeRedeemerInfoStatsKey", "Stats"},
	{"CRInsightsCardImageCutBufferKey", "CRInsightsCardImageCutBufferKey"},
	{"CRInsightsCardImageCutEmbossedBufferKey", "CRInsightsCardImageCutEmbossedBufferKey"},
	{"CRInsightsCardImageFixedCutLandscape", "CRInsightsCardImageFixedCutLandscape"},
	{"CRInsightsCardImageFreeformLandscape", "CRInsightsCardImageFreeformLandscape"},
	{"CRInsightsCardImageFreeformLandscapeInverted", "CRInsightsCardImageFreeformLandscapeInverted"},
	{"CRInsightsCardImageFreeformPortrait", "CRInsightsCardImageFreeformPortrait"}, {"CRInsightsCardPointsKey", "boxPoints"},
	{"CRInsightsCardholderNameKey", "cardholderName"}, {"CRInsightsCodeKey", "code"},
	{"CRInsightsContextImageOrientation", "CRInsightsContextImageOrientation"},
	{"CRInsightsContextImageOrientationLandscape", "CRInsightsContextImageOrientationLandscape"},
	{"CRInsightsContextImageOrientationLandscapeInverted", "CRInsightsContextImageOrientationLandscapeInverted"},
	{"CRInsightsContextImageOrientationPortrait", "CRInsightsContextImageOrientationPortrait"},
	{"CRInsightsContextImageOrientationPortraitInverted", "CRInsightsContextImageOrientationPortraitInverted"},
	{"CRInsightsContextImagePath", "CRInsightsContextImagePath"}, {"CRInsightsContextImagePathFixedCut", "CRInsightsContextImagePathFixedCut"},
	{"CRInsightsContextImagePathFreeform", "CRInsightsContextImagePathFreeform"},
	{"CRInsightsContextRecognitionTextFeature", "CRInsightsContextRecognitionTextFeature"},
	{"CRInsightsContextRecognitionTextFeatureGroup", "CRInsightsContextRecognitionTextFeatureGroup"}, {"CRInsightsDateResultsKey", "expDateResults"},
	{"CRInsightsEmbossedRegionsExpirationDate", "CRInsightsEmbossedRegionsExpirationDate"},
	{"CRInsightsEmbossedRegionsName", "CRInsightsEmbossedRegionsName"}, {"CRInsightsEmbossedRegionsNumber", "CRInsightsEmbossedRegionsNumber"},
	{"CRInsightsEmbossedResultsFixedCutLandscape", "CRInsightsEmbossedResultsFixedCutLandscape"},
	{"CRInsightsEmbossedResultsFreeformLandscape", "CRInsightsEmbossedResultsFreeformLandscape"},
	{"CRInsightsEmbossedResultsFreeformLandscapeInverted", "CRInsightsEmbossedResultsFreeformLandscapeInverted"},
	{"CRInsightsEndToEndTimeKey", "endToEndTime"}, {"CRInsightsExpirationKey", "expirationDate"}, {"CRInsightsNameResultsKey", "nameResults"},
	{"CRInsightsNumberResultsKey", "numberResults"}, {"CRInsightsPerFrameTimeKey", "perFrameTime"},
	{"CRInsightsRecognitionResultForExpDateEmbossed", "CRInsightsRecognitionResultForExpDateEmbossed"},
	{"CRInsightsRecognitionResultForNameEmbossed", "CRInsightsRecognitionResultForNameEmbossed"},
	{"CRInsightsRecognitionResultForNumberEmbossed", "CRInsightsRecognitionResultForNumberEmbossed"},
	{"CRInsightsRecognitionResultsForRegion", "CRInsightsRecognitionResultsForRegion"}, {"CRInsightsReferenceExpirationKey", "referenceExpirationDate"},
	{"CRInsightsTextDetectorRegionsFixedCutLandscape", "CRInsightsTextDetectorRegionsFixedCutLandscape"},
	{"CRInsightsTextDetectorRegionsFreeformLandscape", "CRInsightsTextDetectorRegionsFreeformLandscape"},
	{"CRInsightsTextDetectorRegionsFreeformLandscapeInverted", "CRInsightsTextDetectorRegionsFreeformLandscapeInverted"},
	{"CRInsightsTextDetectorRegionsFreeformPortrait", "CRInsightsTextDetectorRegionsFreeformPortrait"},
	{"CRInsightsTextDetectorResultsFixedCutLandscape", "CRInsightsTextDetectorResultsFixedCutLandscape"},
	{"CRInsightsTextDetectorResultsFreeformLandscape", "CRInsightsTextDetectorResultsFreeformLandscape"},
	{"CRInsightsTextDetectorResultsFreeformLandscapeInverted", "CRInsightsTextDetectorResultsFreeformLandscapeInverted"},
	{"CRInsightsTextDetectorResultsFreeformPortrait", "CRInsightsTextDetectorResultsFreeformPortrait"},
	{"CRInsightsTextFeatureRecognitionTime", "CRInsightsTextFeatureRecognitionTime"}, {"CRInsightsTotalRecognitionTimeCountKey", "recognitionTimeCount"},
	{"CRInsightsTotalRecognitionTimeKey", "recognitionTime"}, {"CROutputTypeCameraText", "CROutputTypeCameraText"},
	{"CROutputTypeCreditCardCardholderName", "CROutputTypeCreditCardName"},
	{"CROutputTypeCreditCardExpirationDate", "CRCameraReaderCreditCardExpirationDate"}, {"CROutputTypeCreditCardNumber", "CROutputTypeCreditCardNumber"},
	{"CROutputTypeHomeKitCode", "CROutputTypeHomeKitCode"}, {"CROutputTypeIDCardBack", "CROutputTypeIDCardBack"},
	{"CROutputTypeIDCardFront", "CROutputTypeIDCardFront"}, {"CROutputTypeQRCode", "CROutputTypeQRCode"}, {"kCRMLModelArrayResultKey", "arrayResult"},
	{"kCROverrideCaptureSessionManager", "kCROverrideCaptureSessionManager"},
	{"kCROverrideRegionsFixedCutLandscape", "kCROverrideRegionsFixedCutLandscape"},
	{"kCROverrideRegionsFreeformLandscape", "kCROverrideRegionsFreeformLandscape"},
	{"kCROverrideRegionsFreeformLandscapeInverted", "kCROverrideRegionsFreeformLandscapeInverted"},
	{"kCROverrideRegionsFreeformPortrait", "kCROverrideRegionsFreeformPortrait"}, {"kCROverrideShouldRunEmbossedPath", "kCROverrideShouldRunEmbossedPath"},
	{"kCROverrideShouldRunFixedCutPath", "kOverrideShouldRunFixedCutPath"},
	{"kCROverrideShouldRunFreeformInvertedPath", "kCROverrideShouldRunFreeformInvertedPath"},
	{"kCROverrideShouldRunFreeformPath", "kOverrideShouldRunFreeformPath"},
	{"kCROverrideShouldRunLandscapeFlatPrintedPath", "kCROverrideShouldRunLandscapeFlatPrintedPath"},
	{"kCROverrideShouldRunOffline", "kCROverrideShouldRunOffline"},
	{"kCROverrideShouldRunPortraitFlatPrintedPath", "kCROverrideShouldRunPortraitFlatPrintedPath"},
};

static const char *const kFunctions[] = {
	"_createCGImageFromFile", "_findCodeRectInImage", "_findCodeRectInImageWithModel", "_perspectiveCorrectImageWithTargetRect", "_recognizeCodeImages",
	"_segmentCodeImages", "_segmentHomeKitCodeImages", "allocatePixel8Buffer", "bestMatchInStringCandidates", "calculateImageBlur",
	"calculatePointsWithPaddingInCorrectedSpace", "ccArea1Rect", "ccArea1RectScaleIndependent", "ccArea2Rect", "ccArea2RectScaleIndependent", "ccCardRect",
	"ccMMRectToUnitRect", "ccMMRectToUnitRectIsPortait", "ccUnitRectToMMRect", "ccUnitRectToMMRectIsPortrait", "checkCardCode", "checkCodePrefix",
	"checkPartialCodePrefix", "closestNameInContacts", "codeImage2char", "codeImage2char10", "codeImage2char12", "computeReferenceDateFromString",
	"cr_dispatch_async", "createCGImageFromFile", "createCachedContact", "createFlippedImage", "createImageFromBitmap", "createImageScaledToSize",
	"createPlanar420PixelBufferFromImageFile", "cropImageRectangleFromImage", "deviceModel", "enrichedNumbersListHK", "extractBestDateString",
	"extractCardCode", "extractCardCodeHK", "extractCardNumberResults", "extractCardholderNameResults", "extractDigitCodeImages",
	"extractExpirationDateResults", "extractRotationCorrectedImage", "extractValidDateStrings", "isLeastBlurryFrame", "isNonNameString",
	"isValidCodeLocation", "isValidNameLocationForCode", "isValidNameString", "keepAllLayersWithinHorizontalBounds", "matchAgainstContact",
	"recognizeCodeImages", "rectFromPoints", "rotateBuffer180", "rotationFromPoints", "secondsBetweenTimestamps", "shouldLogImages",
	"sortOverlappingCALayers", "stringByTransliteratingNameToPinyin", "stringCandidatesByTransliteratingNameToRomaji",
};

enum {
	kExpectedCount = (int)(sizeof(kExpectedSyms) / sizeof(kExpectedSyms[0])),
	kStringCount = (int)(sizeof(kExpectedStrings) / sizeof(kExpectedStrings[0])),
	kFunctionCount = (int)(sizeof(kFunctions) / sizeof(kFunctions[0])),
	kClassCount = 17,
};

static int ends_with(const char *s, const char *suf) {
	size_t n = s ? strlen(s) : 0, m = suf ? strlen(suf) : 0;
	return s && suf && n >= m && strcmp(s + (n - m), suf) == 0;
}
static int dup2_eintr(int a, int b) { int rc; do { rc = dup2(a, b); } while (rc < 0 && errno == EINTR); return rc; }
static int cmp_strp(const void *a, const void *b) { return strcmp(*(const char *const *)a, *(const char *const *)b); }

static int dylib_name(const struct load_command *lc, const char **out)
{
	if (lc->cmdsize < sizeof(struct dylib_command)) return -1;
	uint32_t noff = ((const struct dylib_command *)lc)->dylib.name.offset;
	if (noff < sizeof(struct dylib_command) || noff >= lc->cmdsize) return -1;
	const char *name = (const char *)lc + noff;
	if (!memchr(name, '\0', (size_t)(lc->cmdsize - noff))) return -1;
	*out = name;
	return 0;
}

static int select_slice(const uint8_t *buf, size_t sz, const struct mach_header_64 *loaded,
                        const uint8_t **out_base, size_t *out_sz)
{
	if (sz < sizeof(struct mach_header_64)) return -1;
	uint32_t magic; memcpy(&magic, buf, sizeof(magic));
	if (magic == MH_MAGIC_64) {
		if ((((const struct mach_header_64 *)buf)->cputype & CPU_ARCH_ABI64) == 0) return -1;
		*out_base = buf; *out_sz = sz; return 0;
	}
	if (magic != FAT_CIGAM || sz < sizeof(struct fat_header)) return -1;
	uint32_t nfat = OSSwapBigToHostInt32(((const struct fat_header *)buf)->nfat_arch);
	if (nfat > (sz - sizeof(struct fat_header)) / sizeof(struct fat_arch)) return -1;
	const struct fat_arch *fa = (const struct fat_arch *)(buf + sizeof(struct fat_header));
	int found = 0;
	for (uint32_t i = 0; i < nfat; ++i) {
		cpu_type_t ct = (cpu_type_t)OSSwapBigToHostInt32(fa[i].cputype);
		cpu_subtype_t cs = (cpu_subtype_t)OSSwapBigToHostInt32(fa[i].cpusubtype);
		if ((ct & CPU_ARCH_ABI64) == 0) { fprintf(stderr, "FAIL fat: non-64-bit slice\n"); return -1; }
		if (ct == loaded->cputype && (cs & ~CPU_SUBTYPE_MASK) == (loaded->cpusubtype & ~CPU_SUBTYPE_MASK)) {
			uint32_t off = OSSwapBigToHostInt32(fa[i].offset), ssz = OSSwapBigToHostInt32(fa[i].size);
			if (off > sz || ssz > sz - off || ssz < sizeof(struct mach_header_64)) return -1;
			*out_base = buf + off; *out_sz = ssz; found = 1;
		}
	}
	return found ? 0 : -1;
}

static int is_adhoc_sig(const uint8_t *base, size_t sz, uint32_t off, uint32_t dsz)
{
	if (off > sz || dsz > sz - off || dsz < 12) return 0;
	const uint8_t *sb = base + off;
	uint32_t magic, len, cnt;
	memcpy(&magic, sb, 4); memcpy(&len, sb + 4, 4); memcpy(&cnt, sb + 8, 4);
	magic = OSSwapBigToHostInt32(magic); len = OSSwapBigToHostInt32(len); cnt = OSSwapBigToHostInt32(cnt);
	if (magic != 0xfade0cc0U || len < 12 || len > dsz || cnt > (len - 12) / 8) return 0;
	for (uint32_t i = 0; i < cnt; ++i) {
		uint32_t btype, boff;
		memcpy(&btype, sb + 12 + i * 8, 4); memcpy(&boff, sb + 16 + i * 8, 4);
		btype = OSSwapBigToHostInt32(btype); boff = OSSwapBigToHostInt32(boff);
		if (btype != 0 || boff > len || len - boff < 16) continue;
		uint32_t cm, cl, cf;
		memcpy(&cm, sb + boff, 4); memcpy(&cl, sb + boff + 4, 4); memcpy(&cf, sb + boff + 12, 4);
		cm = OSSwapBigToHostInt32(cm); cl = OSSwapBigToHostInt32(cl); cf = OSSwapBigToHostInt32(cf);
		return cm == 0xfade0c02U && cl >= 16 && cl <= len - boff && (cf & 0x2U) != 0;
	}
	return 0;
}

static int check_macho(const uint8_t *base, size_t sz)
{
	const struct mach_header_64 *mh = (const struct mach_header_64 *)base;
	if (sz < sizeof(*mh) || mh->magic != MH_MAGIC_64 || mh->sizeofcmds > sz - sizeof(*mh)) { fprintf(stderr, "FAIL macho: header\n"); return 1; }
	uint32_t off = 0, id_n = 0, load_n = 0, extra_n = 0, sym_n = 0, dysym_n = 0, csig_n = 0, csig_ok = 0;
	uint32_t has_sys = 0, has_objc = 0, has_fnd = 0, has_ext = 0, nextdef = 0;
	struct symtab_command st = {0};
	const uint8_t *cmds = base + sizeof(*mh);
	int f = 0;
	for (uint32_t i = 0; i < mh->ncmds; ++i) {
		if (mh->sizeofcmds - off < sizeof(struct load_command)) { fprintf(stderr, "FAIL macho: trunc lc\n"); return f + 1; }
		const struct load_command *lc = (const struct load_command *)(cmds + off);
		if (lc->cmdsize < sizeof(struct load_command) || lc->cmdsize > mh->sizeofcmds - off) { fprintf(stderr, "FAIL macho: bad cmdsize\n"); return f + 1; }
		if (lc->cmd == LC_ID_DYLIB) {
			++id_n; const char *nm = NULL;
			const struct dylib_command *dc = (const struct dylib_command *)lc;
			if (dylib_name(lc, &nm) != 0 || !ends_with(nm, kTail) ||
			    dc->dylib.compatibility_version != kCompatVer || dc->dylib.current_version != kCurVer) { fprintf(stderr, "FAIL macho: bad LC_ID_DYLIB\n"); ++f; }
		} else if (lc->cmd == LC_LOAD_DYLIB || lc->cmd == LC_LOAD_WEAK_DYLIB || lc->cmd == LC_REEXPORT_DYLIB ||
		           lc->cmd == LC_LOAD_UPWARD_DYLIB || lc->cmd == LC_LAZY_LOAD_DYLIB) {
			const char *nm = NULL;
			if (dylib_name(lc, &nm) != 0) { fprintf(stderr, "FAIL macho: bad dylib name\n"); ++f; }
			else if (lc->cmd != LC_LOAD_DYLIB) { fprintf(stderr, "FAIL macho: non-LOAD dep %s\n", nm); ++extra_n; }
			else {
				++load_n;
				if (ends_with(nm, "/libSystem.B.dylib") || strcmp(nm, "libSystem.B.dylib") == 0) ++has_sys;
				else if (ends_with(nm, "/libobjc.A.dylib") || strcmp(nm, "libobjc.A.dylib") == 0) ++has_objc;
				else if (strstr(nm, "/Foundation.framework/") && ends_with(nm, "/Foundation")) ++has_fnd;
				else if (strstr(nm, "/AppKit.framework/") && ends_with(nm, "/AppKit")) ++has_ext;
				else if (strstr(nm, "/QuartzCore.framework/") && ends_with(nm, "/QuartzCore")) ++has_ext;
				else { fprintf(stderr, "FAIL macho: unexpected dep %s\n", nm); ++f; }
			}
		} else if (lc->cmd == LC_SYMTAB && lc->cmdsize >= sizeof(st)) { ++sym_n; memcpy(&st, lc, sizeof(st)); }
		else if (lc->cmd == LC_DYSYMTAB && lc->cmdsize >= sizeof(struct dysymtab_command)) { ++dysym_n; nextdef = ((const struct dysymtab_command *)lc)->nextdefsym; }
		else if (lc->cmd == LC_CODE_SIGNATURE) {
			++csig_n;
			if (lc->cmdsize >= sizeof(struct linkedit_data_command)) {
				const struct linkedit_data_command *cs = (const struct linkedit_data_command *)lc;
				if (is_adhoc_sig(base, sz, cs->dataoff, cs->datasize)) ++csig_ok;
			}
		}
		off += lc->cmdsize;
	}
	if (off != mh->sizeofcmds || id_n != 1 || extra_n != 0 || load_n != 5 || has_sys != 1 || has_objc != 1 ||
	    has_fnd != 1 || has_ext != 2 || sym_n != 1 || dysym_n != 1 || nextdef != kExpectedCount || csig_n != 1 || csig_ok != 1) {
		fprintf(stderr, "FAIL macho: id=%u load=%u(%u,%u,%u,%u) extra=%u nextdef=%u csig=%u/%u\n",
		        id_n, load_n, has_sys, has_objc, has_fnd, has_ext, extra_n, nextdef, csig_ok, csig_n);
		return f + 1;
	}
	if (st.symoff > sz || st.nsyms > (sz - st.symoff) / sizeof(struct nlist_64) ||
	    st.stroff > sz || st.strsize > sz - st.stroff) { fprintf(stderr, "FAIL symtab bounds\n"); return f + 1; }
	const struct nlist_64 *syms = (const struct nlist_64 *)(base + st.symoff);
	const char *strtab = (const char *)(base + st.stroff);
	const char *found[kExpectedCount + 1]; int count = 0;
	for (uint32_t i = 0; i < st.nsyms; ++i) {
		if ((syms[i].n_type & (N_STAB | N_PEXT | N_TYPE | N_EXT)) != (N_SECT | N_EXT)) continue;
		uint32_t sx = syms[i].n_un.n_strx;
		if (sx >= st.strsize || !memchr(strtab + sx, '\0', st.strsize - sx)) { fprintf(stderr, "FAIL strx\n"); return f + 1; }
		const char *nm = strtab + sx;
		if (strstr(nm, "_OBJC_IVAR_")) { fprintf(stderr, "FAIL ivar leak %s\n", nm); ++f; }
		if (count < kExpectedCount + 1) found[count] = nm;
		++count;
	}
	if (count != kExpectedCount) { fprintf(stderr, "FAIL export count=%d\n", count); return f + 1; }
	qsort(found, (size_t)count, sizeof(found[0]), cmp_strp);
	for (int i = 0; i < kExpectedCount; ++i)
		if (strcmp(found[i], kExpectedSyms[i]) != 0) { fprintf(stderr, "FAIL exp[%d]=%s\n", i, found[i]); ++f; }
	return f;
}

static int check_sym_owner(const void *addr, const void *fbase, const char *sym)
{
	Dl_info di; memset(&di, 0, sizeof(di));
	if (!addr || dladdr(addr, &di) == 0 || di.dli_fbase != fbase || di.dli_saddr != addr ||
	    !di.dli_sname || strcmp(di.dli_sname, sym) != 0) { fprintf(stderr, "FAIL dladdr %s\n", sym); return 1; }
	return 0;
}

static int check_nsstring(void *h, const void *fbase, const char *sym, const char *expected_utf8)
{
	void *p = dlsym(h, sym);
	if (check_sym_owner(p, fbase, sym) != 0) return 1;
	NSString *val = *(NSString * const *)p, *exp = [NSString stringWithUTF8String:expected_utf8];
	Dl_info di; memset(&di, 0, sizeof(di));
	if (!val || ![val isKindOfClass:[NSString class]] || ![val isEqualToString:exp] ||
	    dladdr((const void *)val, &di) == 0 || di.dli_fbase != fbase) { fprintf(stderr, "FAIL nsstring %s\n", sym); return 1; }
	return 0;
}

static int count_substr(const char *hay, const char *needle) {
	int n = 0; size_t nl = strlen(needle);
	for (const char *p = hay; nl > 0 && (p = strstr(p, needle)) != NULL; p += nl) ++n;
	return n;
}

static int check_fwd_pipe(id target, SEL sel, int is_direct, const char *cname)
{
	int sfd = -1, pfd[2] = {-1, -1}, threw = 0, after1 = 0, after2 = 0, rfail = 0;
	void *ret1 = (void *)(uintptr_t)0x1, *ret2 = (void *)(uintptr_t)0x1;
	NSMethodSignature *sig = [target methodSignatureForSelector:sel];
	if (!sig || [sig methodReturnLength] != sizeof(void *)) { fprintf(stderr, "FAIL sig %s\n", cname); return 1; }
	NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
	if (!inv) { fprintf(stderr, "FAIL inv %s\n", cname); return 1; }
	[inv setSelector:sel]; [inv setTarget:target];
	if (fflush(stderr) != 0 || (sfd = dup(STDERR_FILENO)) < 0 || pipe(pfd) != 0 || dup2_eintr(pfd[1], STDERR_FILENO) < 0) {
		if (sfd >= 0) close(sfd); if (pfd[0] >= 0) close(pfd[0]); if (pfd[1] >= 0) close(pfd[1]);
		fprintf(stderr, "FAIL pipe setup %s\n", cname); return 1;
	}
	close(pfd[1]);
	@try {
		[inv setReturnValue:&ret1]; errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after1 = errno; [inv getReturnValue:&ret1]; }
		else { ret1 = (void *)[target performSelector:sel]; after1 = errno; }
		[inv setReturnValue:&ret2]; errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after2 = errno; [inv getReturnValue:&ret2]; }
		else { ret2 = (void *)[target performSelector:sel]; after2 = errno; }
	} @catch (NSException *e) { (void)e; threw = 1; }
	fflush(stderr); clearerr(stderr);
	int rrc = dup2_eintr(sfd, STDERR_FILENO); close(sfd);
	char cap[4096] = {0}, chunk[4096]; size_t total = 0;
	if (rrc >= 0) {
		for (;;) {
			ssize_t n = read(pfd[0], chunk, sizeof(chunk));
			if (n < 0) { if (errno == EINTR) continue; rfail = 1; break; }
			if (n == 0) break;
			if (total < sizeof(cap) - 1) {
				size_t take = (size_t)n < (sizeof(cap) - 1) - total ? (size_t)n : (sizeof(cap) - 1) - total;
				memcpy(cap + total, chunk, take); total += take; cap[total] = '\0';
			}
		}
	}
	close(pfd[0]);
	char tag[256]; snprintf(tag, sizeof(tag), "Stub called: %s in %s\n", sel_getName(sel), cname);
	int hits = count_substr(cap, tag);
	if (rrc < 0 || rfail || threw || ret1 != NULL || ret2 != NULL ||
	    (is_direct && (after1 != EACCES || after2 != EACCES)) || hits != 2) {
		fprintf(stderr, "FAIL pipe %s dir=%d hits=%d threw=%d ret=%p/%p errno=%d/%d\n", tag, is_direct, hits, threw, ret1, ret2, after1, after2);
		return 1;
	}
	return 0;
}

static int check_fwd_closed(id target, SEL sel, int is_direct, const char *label)
{
	int sfd = -1, threw = 0, after = 0;
	if (fflush(stderr) != 0 || (sfd = dup(STDERR_FILENO)) < 0) { fprintf(stderr, "FAIL dup %s\n", label); return 1; }
	NSMethodSignature *sig = [target methodSignatureForSelector:sel];
	if (!sig || [sig methodReturnLength] != sizeof(void *)) { close(sfd); fprintf(stderr, "FAIL sig %s\n", label); return 1; }
	NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
	if (!inv) { close(sfd); fprintf(stderr, "FAIL inv %s\n", label); return 1; }
	[inv setSelector:sel]; [inv setTarget:target];
	void *ret = (void *)(uintptr_t)0x1; [inv setReturnValue:&ret];
	close(STDERR_FILENO);
	@try {
		errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after = errno; [inv getReturnValue:&ret]; }
		else { ret = (void *)[target performSelector:sel]; after = errno; }
	} @catch (NSException *e) { (void)e; threw = 1; }
	clearerr(stderr);
	int rrc = dup2_eintr(sfd, STDERR_FILENO), rerr = errno;
	close(sfd);
	if (rrc < 0) { printf("FAIL closed %s restore errno=%d\n", label, rerr); fflush(stdout); return 1; }
	if (threw || ret != NULL || (is_direct && after != EACCES)) {
		fprintf(stderr, "FAIL closed %s threw=%d ret=%p errno=%d\n", label, threw, ret, after); return 1;
	}
	return 0;
}

// The classes that do not derive from NSObject directly.
static const struct { const char *name; const char *super; } kSupers[] = {
	{"CRCameraReader", "NSViewController"},
	{"CRCameraReaderOutputCameraText", "CRCameraReaderOutput"},
	{"CRCameraReaderOutputExpirationDate", "CRCameraReaderOutput"},
	{"CRCameraReaderOutputIDCard", "CRCameraReaderOutput"},
	{"CRCodeRedeemerController", "CRCameraReader"},
	{"CRCodeRedeemerLayer", "CALayer"},
	{"CRCodeRedeemerView", "NSView"},
	{"CRMLCCModel", "CRMLModel"},
	{"CRMLEmbossedCardholderModel", "CRMLCCModel"},
	{"CRMLEmbossedExpirationModel", "CRMLCCModel"},
	{"CRMLEmbossedNumberModel", "CRMLCCModel"},
	{"CRMLFlatModel", "CRMLCCModel"},
};

static int check_class(void *h, const void *fbase, const char *name)
{
	Class cls = objc_getClass(name);
	const char *super = "NSObject";
	for (size_t i = 0; i < sizeof(kSupers) / sizeof(kSupers[0]); ++i)
		if (strcmp(kSupers[i].name, name) == 0) super = kSupers[i].super;
	if (!cls || NSClassFromString([NSString stringWithUTF8String:name]) != cls ||
	    !class_getSuperclass(cls) || strcmp(class_getName(class_getSuperclass(cls)), super) != 0) { fprintf(stderr, "FAIL class %s\n", name); return 1; }
	char csym[128], msym[128];
	snprintf(csym, sizeof(csym), "OBJC_CLASS_$_%s", name); snprintf(msym, sizeof(msym), "OBJC_METACLASS_$_%s", name);
	void *cp = dlsym(h, csym), *mp = dlsym(h, msym);
	int f = check_sym_owner(cp, fbase, csym) + check_sym_owner(mp, fbase, msym);
	if ((Class)cp != cls || (Class)mp != object_getClass(cls)) { fprintf(stderr, "FAIL class sym mismatch %s\n", name); ++f; }
	unsigned int ivc = 0; Ivar *iv = class_copyIvarList(cls, &ivc); free(iv);
	if (strcmp(super, "CRMLModel") == 0 && class_getSuperclass(class_getSuperclass(cls)) != [NSObject class]) { fprintf(stderr, "FAIL superclass of CRMLModel\n"); ++f; }
	if (ivc != 0) { fprintf(stderr, "FAIL ivars %s=%u\n", name, ivc); ++f; }
	f += check_fwd_pipe((id)cls, NSSelectorFromString(@"crPipeClsDirSel"), 1, name) + check_fwd_pipe((id)cls, NSSelectorFromString(@"crPipeClsIndSel"), 0, name);
	f += check_fwd_closed((id)cls, NSSelectorFromString(@"crClosedClsDirSel"), 1, name) + check_fwd_closed((id)cls, NSSelectorFromString(@"crClosedClsIndSel"), 0, name);
	BOOL gui = [cls isSubclassOfClass:[NSResponder class]];
	id inst = nil;
	@try { inst = [[cls alloc] init]; } @catch (NSException *e) { fprintf(stderr, "%s init: %s\n", name, [[e name] UTF8String]); }
	if (!inst && gui) { printf("SKIP instance of %s: init failed (no window server?)\n", name); return f; }
	if (!inst || object_getClass(inst) != cls) { if (inst) [inst release]; fprintf(stderr, "FAIL alloc %s\n", name); return f + 1; }
	f += check_fwd_pipe(inst, NSSelectorFromString(@"crPipeInstDirSel"), 1, name) + check_fwd_pipe(inst, NSSelectorFromString(@"crPipeInstIndSel"), 0, name);
	f += check_fwd_closed(inst, NSSelectorFromString(@"crClosedInstDirSel"), 1, name) + check_fwd_closed(inst, NSSelectorFromString(@"crClosedInstIndSel"), 0, name);
	[inst release];
	return f;
}

int main(void)
{
	@autoreleasepool {
		const char *path = NULL; const struct mach_header_64 *hdr = NULL;
		for (uint32_t i = 0; i < _dyld_image_count(); ++i) {
			const char *nm = _dyld_get_image_name(i);
			if (ends_with(nm, kTail)) { path = nm; hdr = (const struct mach_header_64 *)_dyld_get_image_header(i); break; }
		}
		if (!path || !hdr) { fprintf(stderr, "FAIL image not loaded\n"); return 1; }
		int fd = open(path, O_RDONLY); struct stat st;
		if (fd < 0 || fstat(fd, &st) != 0 || st.st_size <= 0) { if (fd >= 0) close(fd); fprintf(stderr, "FAIL open\n"); return 1; }
		size_t fsz = (size_t)st.st_size; uint8_t *buf = malloc(fsz);
		if (!buf || pread(fd, buf, fsz, 0) != (ssize_t)fsz) { free(buf); close(fd); fprintf(stderr, "FAIL read\n"); return 1; }
		close(fd);
		const uint8_t *sb = NULL; size_t ss = 0;
		int f = select_slice(buf, fsz, hdr, &sb, &ss) == 0 ? check_macho(sb, ss) : 1;
		free(buf);
		(void)dlerror();
		void *h = dlopen(path, RTLD_LAZY | RTLD_NOLOAD);
		if (!h || dlerror()) { fprintf(stderr, "FAIL dlopen\n"); return 1; }
		for (int i = 0; i < kExpectedCount; ++i) f += check_sym_owner(dlsym(h, kExpectedSyms[i] + 1), hdr, kExpectedSyms[i] + 1);
		for (int i = 0; i < kStringCount; ++i) f += check_nsstring(h, hdr, kExpectedStrings[i].sym, kExpectedStrings[i].val);
		for (int i = 0; i < kFunctionCount; ++i) {
			void *(*fn)(void) = (void *(*)(void))dlsym(h, kFunctions[i]);
			f += check_sym_owner((void *)fn, hdr, kFunctions[i]);
			if (fn && fn()) { fprintf(stderr, "FAIL %s returned a value\n", kFunctions[i]); ++f; }
		}
		int classes = 0;
		for (int i = 0; i < kExpectedCount; ++i) {
			if (strncmp(kExpectedSyms[i], "_OBJC_CLASS_$_", 14) != 0) continue;
			f += check_class(h, hdr, kExpectedSyms[i] + 14); ++classes;
		}
		if (classes != kClassCount) { fprintf(stderr, "FAIL class table\n"); ++f; }
		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL corerecognition_test: %d\n", f); return 1; }
		printf("PASS: corerecognition_test\n");
		return 0;
	}
}
