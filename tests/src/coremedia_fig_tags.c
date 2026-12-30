// CFLAGS: -Wall -Wextra -Werror -framework CoreFoundation -framework CoreMedia
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */
/*
 * Verifies the 18 private FigTag symbols exported by CoreMedia for Xcode 26's CoreRE and MediaToolbox:
 * 13 public-equivalent tag constants match their CMTag counterparts bit-for-bit,
 * kFigTagResourceTypeVenueDescription is a valid tag distinct from all 17 public CMTag constants
 * and public CMTagCategory values, and FigTagEqualToTag / FigTagGetSInt64Value /
 * FigTagCollectionContainsTag / FigTagCollectionGetTagsWithCategory match the public CMTag contract.
 */
#include <CoreFoundation/CoreFoundation.h>
#include <CoreMedia/CoreMedia.h>
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int failures;

static void check(const char *label, int ok)
{
	if (!ok) {
		fprintf(stderr, "FAIL: %s\n", label);
		failures++;
	}
}

int main(void)
{
	const struct {
		const char *name;
		const CMTag *expected;
	} pairs[] = {
		{ "kFigTagInvalid", &kCMTagInvalid },
		{ "kFigTagMediaTypeVideo", &kCMTagMediaTypeVideo },
		{ "kFigTagMediaTypeMetadata", &kCMTagMediaTypeMetadata },
		{ "kFigTagMediaSubTypeMebx", &kCMTagMediaSubTypeMebx },
		{ "kFigTagPackingTypeNone", &kCMTagPackingTypeNone },
		{ "kFigTagPackingTypeSideBySide", &kCMTagPackingTypeSideBySide },
		{ "kFigTagPackingTypeOverUnder", &kCMTagPackingTypeOverUnder },
		{ "kFigTagProjectionTypeRectangular", &kCMTagProjectionTypeRectangular },
		{ "kFigTagProjectionTypeFisheye", &kCMTagProjectionTypeFisheye },
		{ "kFigTagStereoLeftAndRightEye", &kCMTagStereoLeftAndRightEye },
		{ "kFigTagStereoLeftEye", &kCMTagStereoLeftEye },
		{ "kFigTagStereoRightEye", &kCMTagStereoRightEye },
		{ "kFigTagStereoNone", &kCMTagStereoNone },
	};
	const CMTag *allPublicTags[] = {
		&kCMTagInvalid,
		&kCMTagMediaTypeVideo,
		&kCMTagMediaTypeAudio,
		&kCMTagMediaTypeMetadata,
		&kCMTagMediaSubTypeMebx,
		&kCMTagPackingTypeNone,
		&kCMTagPackingTypeSideBySide,
		&kCMTagPackingTypeOverUnder,
		&kCMTagProjectionTypeRectangular,
		&kCMTagProjectionTypeEquirectangular,
		&kCMTagProjectionTypeHalfEquirectangular,
		&kCMTagProjectionTypeFisheye,
		&kCMTagStereoInterpretationOrderReversed,
		&kCMTagStereoLeftAndRightEye,
		&kCMTagStereoLeftEye,
		&kCMTagStereoRightEye,
		&kCMTagStereoNone,
	};
	const CMTagCategory publicCategories[] = {
		kCMTagCategory_Undefined,
		kCMTagCategory_MediaType,
		kCMTagCategory_MediaSubType,
		kCMTagCategory_TrackID,
		kCMTagCategory_ChannelID,
		kCMTagCategory_VideoLayerID,
		kCMTagCategory_PixelFormat,
		kCMTagCategory_PackingType,
		kCMTagCategory_ProjectionType,
		kCMTagCategory_StereoView,
		kCMTagCategory_StereoViewInterpretation,
	};

	Boolean (*figEqual)(CMTag, CMTag) = dlsym(RTLD_DEFAULT, "FigTagEqualToTag");
	int64_t (*figGetSInt64)(CMTag) = dlsym(RTLD_DEFAULT, "FigTagGetSInt64Value");
	Boolean (*figContains)(CMTagCollectionRef, CMTag) = dlsym(RTLD_DEFAULT, "FigTagCollectionContainsTag");
	OSStatus (*figGetByCat)(CMTagCollectionRef, CMTagCategory, CMTag *, CMItemCount, CMItemCount *) =
		dlsym(RTLD_DEFAULT, "FigTagCollectionGetTagsWithCategory");

	check("dlsym FigTagEqualToTag", figEqual != NULL);
	check("dlsym FigTagGetSInt64Value", figGetSInt64 != NULL);
	check("dlsym FigTagCollectionContainsTag", figContains != NULL);
	check("dlsym FigTagCollectionGetTagsWithCategory", figGetByCat != NULL);

	const CMTag *venue = dlsym(RTLD_DEFAULT, "kFigTagResourceTypeVenueDescription");
	check("dlsym kFigTagResourceTypeVenueDescription", venue != NULL);
	if (venue != NULL) {
		check("venue is valid CMTag", CMTagIsValid(*venue));
		for (size_t i = 0; i < sizeof(allPublicTags) / sizeof(allPublicTags[0]); i++) {
			check("venue distinct from all 17 public CMTag constants",
				!CMTagEqualToTag(*venue, *allPublicTags[i]));
		}
		for (size_t i = 0; i < sizeof(publicCategories) / sizeof(publicCategories[0]); i++) {
			check("venue category distinct from public CMTagCategory",
				venue->category != publicCategories[i]);
		}
	}

	for (size_t i = 0; i < sizeof(pairs) / sizeof(pairs[0]); i++) {
		const CMTag *sym = dlsym(RTLD_DEFAULT, pairs[i].name);
		check(pairs[i].name, sym != NULL);
		if (sym != NULL) {
			check(pairs[i].name, memcmp(sym, pairs[i].expected, sizeof(CMTag)) == 0);
			if (figEqual != NULL)
				check(pairs[i].name, figEqual(*sym, *pairs[i].expected));
		}
	}

	if (figEqual == NULL || figGetSInt64 == NULL || figContains == NULL || figGetByCat == NULL) {
		return 1;
	}

	/* FigTagEqualToTag: equality and non-equality across category, dataType, value, and signed zero. */
	CMTag s1 = CMTagMakeWithSInt64Value(kCMTagCategory_TrackID, 42);
	CMTag s2 = CMTagMakeWithSInt64Value(kCMTagCategory_TrackID, 42);
	CMTag sDiffVal = CMTagMakeWithSInt64Value(kCMTagCategory_TrackID, 43);
	CMTag sDiffCat = CMTagMakeWithSInt64Value(kCMTagCategory_ChannelID, 42);
	CMTag sDiffType = CMTagMakeWithFlagsValue(kCMTagCategory_TrackID, 42);
	CMTag fPosZero = CMTagMakeWithFloat64Value(kCMTagCategory_VideoLayerID, 0.0);
	CMTag fNegZero = CMTagMakeWithFloat64Value(kCMTagCategory_VideoLayerID, -0.0);
	check("equal SInt64 tags", figEqual(s1, s2));
	check("differing value", !figEqual(s1, sDiffVal));
	check("differing category", !figEqual(s1, sDiffCat));
	check("differing dataType", !figEqual(s1, sDiffType));
	check("+0.0 != -0.0 raw bit equality", !figEqual(fPosZero, fNegZero));

	/* FigTagGetSInt64Value: boundary values and raw conversion. */
	check("SInt64 42", figGetSInt64(s1) == 42);
	check("SInt64 -7", figGetSInt64(CMTagMakeWithSInt64Value(kCMTagCategory_TrackID, -7)) == -7);
	check("SInt64 INT64_MIN", figGetSInt64(CMTagMakeWithSInt64Value(kCMTagCategory_TrackID, INT64_MIN)) == INT64_MIN);
	check("SInt64 INT64_MAX", figGetSInt64(CMTagMakeWithSInt64Value(kCMTagCategory_TrackID, INT64_MAX)) == INT64_MAX);
	check("OSType raw SInt64", figGetSInt64(kCMTagMediaTypeVideo) == (int64_t)kCMMediaType_Video);

	/* FigTagCollectionContainsTag and FigTagCollectionGetTagsWithCategory. */
	CMTag items[] = {
		kCMTagMediaTypeVideo,
		CMTagMakeWithSInt64Value(kCMTagCategory_TrackID, 1),
		CMTagMakeWithSInt64Value(kCMTagCategory_TrackID, 2),
		fPosZero,
	};
	CMTagCollectionRef coll = NULL;
	OSStatus st = CMTagCollectionCreate(kCFAllocatorDefault, items, 4, &coll);
	check("CMTagCollectionCreate", st == noErr && coll != NULL);
	if (coll != NULL) {
		check("contains NULL -> false", !figContains(NULL, kCMTagMediaTypeVideo));
		check("contains present video tag", figContains(coll, kCMTagMediaTypeVideo));
		check("contains present track 2", figContains(coll, items[2]));
		check("contains absent audio tag -> false", !figContains(coll, kCMTagMediaTypeAudio));
		check("contains -0.0 when only +0.0 present -> false", !figContains(coll, fNegZero));

		CMTag out[4];
		CMItemCount copied = 99;
		check("NULL coll -> ParamErr",
			figGetByCat(NULL, kCMTagCategory_TrackID, out, 4, &copied) == kCMTagCollectionError_ParamErr && copied == 0);
		check("NULL coll + NULL copied -> ParamErr",
			figGetByCat(NULL, kCMTagCategory_TrackID, out, 4, NULL) == kCMTagCollectionError_ParamErr);
		copied = 99;
		check("NULL buffer -> ParamErr",
			figGetByCat(coll, kCMTagCategory_TrackID, NULL, 4, &copied) == kCMTagCollectionError_ParamErr && copied == 0);
		copied = 99;
		check("negative buffer count -> ParamErr",
			figGetByCat(coll, kCMTagCategory_TrackID, out, -1, &copied) == kCMTagCollectionError_ParamErr && copied == 0);

		/* Zero-length buffer with matching tags returns ExhaustedBufferSize; with no matches returns noErr. */
		copied = 99;
		check("zero count with matches -> ExhaustedBufferSize",
			figGetByCat(coll, kCMTagCategory_TrackID, out, 0, &copied) == kCMTagCollectionError_ExhaustedBufferSize
				&& copied == 0);
		copied = 99;
		check("zero count without matches -> noErr",
			figGetByCat(coll, kCMTagCategory_PackingType, out, 0, &copied) == noErr && copied == 0);

		/* Exact / oversized buffer fills remaining slots with kCMTagInvalid. */
		memset(out, 0x55, sizeof(out));
		copied = 99;
		st = figGetByCat(coll, kCMTagCategory_TrackID, out, 4, &copied);
		check("oversized TrackID fetch ok", st == noErr && copied == 2);
		check("TrackID slot 0", figEqual(out[0], items[1]));
		check("TrackID slot 1", figEqual(out[1], items[2]));
		check("TrackID trailing slot 2 invalid", figEqual(out[2], kCMTagInvalid));
		check("TrackID trailing slot 3 invalid", figEqual(out[3], kCMTagInvalid));

		/* NULL numberOfTagsCopied on success and ExhaustedBufferSize. */
		memset(out, 0x55, sizeof(out));
		check("oversized with NULL copied -> noErr",
			figGetByCat(coll, kCMTagCategory_TrackID, out, 4, NULL) == noErr
				&& figEqual(out[0], items[1]) && figEqual(out[1], items[2])
				&& figEqual(out[2], kCMTagInvalid));
		memset(out, 0x55, sizeof(out));
		check("undersized with NULL copied -> ExhaustedBufferSize",
			figGetByCat(coll, kCMTagCategory_TrackID, out, 1, NULL) == kCMTagCollectionError_ExhaustedBufferSize
				&& figEqual(out[0], items[1]));

		/* Undersized buffer returns ExhaustedBufferSize and copies what fits. */
		memset(out, 0x55, sizeof(out));
		copied = 99;
		st = figGetByCat(coll, kCMTagCategory_TrackID, out, 1, &copied);
		check("undersized TrackID -> ExhaustedBufferSize",
			st == kCMTagCollectionError_ExhaustedBufferSize && copied == 1 && figEqual(out[0], items[1]));

		/* Category with zero matches. */
		copied = 99;
		st = figGetByCat(coll, kCMTagCategory_PackingType, out, 2, &copied);
		check("missing category -> noErr, 0 copied",
			st == noErr && copied == 0 && figEqual(out[0], kCMTagInvalid) && figEqual(out[1], kCMTagInvalid));

		CFRelease(coll);
	}

	if (failures)
		return 1;
	printf("PASS: coremedia-fig-tags\n");
	return 0;
}
