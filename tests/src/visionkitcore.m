// CFLAGS: -Isrc/private-frameworks/VisionKitCore/include -framework Foundation -framework AppKit -F/System/Library/PrivateFrameworks -framework VisionKitCore -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <VisionKitCore/VisionKitCore.h>
#include <dlfcn.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <objc/runtime.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static const struct { const char *name, *super; } kClasses[34] = {
	{"VKAnalysisExecutionDurations", "NSObject"}, {"VKAnalyticsAnalyzerEvent", "VKAnalyticsEvent"},
	{"VKAnalyticsDDEvent", "VKAnalyticsEvent"}, {"VKAnalyticsDataScannerEvent", "VKAnalyticsEvent"},
	{"VKAnalyticsEvent", "NSObject"}, {"VKAnalyticsInteractionEvent", "VKAnalyticsEvent"},
	{"VKAnalyticsMRCEvent", "VKAnalyticsEvent"}, {"VKAnalyticsQuickActionEvent", "VKAnalyticsEvent"},
	{"VKAnalyticsSubjectEvent", "VKAnalyticsEvent"}, {"VKAnalyticsTextEvent", "VKAnalyticsEvent"},
	{"VKAnalyticsVisualSearchEvent", "VKAnalyticsEvent"}, {"VKCFormRegion", "NSObject"},
	{"VKCImageAnalysis", "VKImageAnalysis"}, {"VKCImageAnalysisOverlayView", "NSView"},
	{"VKCImageAnalysisTranslation", "NSObject"}, {"VKCImageAnalyzer", "NSObject"},
	{"VKCImageAnalyzerRequest", "NSObject"}, {"VKCImageAnalyzerRequestVIConfiguration", "NSObject"},
	{"VKCRemoveBackgroundRequest", "NSObject"}, {"VKCRemoveBackgroundRequestHandler", "NSObject"},
	{"VKCRemoveBackgroundResult", "NSObject"}, {"VKCTextRecognitionResult", "NSObject"},
	{"VKCTranslatedParagraph", "NSObject"}, {"VKCVisualSearchResultInfo", "NSObject"},
	{"VKFeedbackAttachment", "NSObject"}, {"VKFeedbackProvider", "NSObject"}, {"VKImageAnalysis", "NSObject"},
	{"VKImageAnalysisOverlayView", "VKCImageAnalysisOverlayView"}, {"VKImageAnalyzer", "VKCImageAnalyzer"},
	{"VKImageAnalyzerRequest", "VKCImageAnalyzerRequest"}, {"VKQuad", "NSObject"},
	{"VKWKDataDetectorInfo", "NSObject"}, {"VKWKLineInfo", "VKWKTextInfo"}, {"VKWKTextInfo", "NSObject"},
};

/* 18 function stubs and the two functions that remove a background, then 12 guessed constants (never called), then 7 strings. */
static const char *const kSymbols[39] = {
	"VKCDistanceSquared", "VKCFlipPoint", "VKCNormalizedPointInRect", "VKCNormalizedSubrectInRect",
	"VKCRectFromNormalizedSubrect", "VKMNearlyEqualVKQuads", "vk_cgImagePropertyOrientationFromVKOrientation",
	"vk_cgImageRemoveBackgroundIsValidSize", "vk_clockwiseRotationsFromUpToMatchOrientation",
	"vk_counterClockwiseRotationsFromUpToMatchOrientation", "vk_imageOrientationFromTransform",
	"vk_orientationApplyToRectAtPoint", "vk_orientationByRotatingLeft", "vk_orientationByRotatingRight",
	"vk_orientationFromCGImagePropertyOrientation", "vk_swapLeftAndRightImageOrientation",
	"vk_transformFromImageOrientation", "vk_transformToImageOrientation",
	"vk_cgImageRemoveBackground", "vk_cgImageRemoveBackgroundWithDownsizing",
	"VKCImageRemoveBackgroundMaxAspectRatio", "VKCImageRemoveBackgroundMaxLength",
	"VKCImageRemoveBackgroundMaxResolution", "VKCImageRemoveBackgroundMinAspectRatio",
	"VKMMininumQuadSideLength", "VKMMultiplyQuadSideLengthScaler", "VKMenuTagCopyImage", "VKMenuTagCopySubject",
	"VKMenuTagRecommendedAppItems", "VKMenuTagShareImage", "VKMenuTagShareSubject", "VKMenuTagVSItem",
	"VKAnalysisDidUpdateNotification", "VKAnalysisUpdatedTypesKey",
	"VKFeedbackMetadataKeyAdditionalDescriptionText", "VKFeedbackMetadataKeyClientID",
	"VKFeedbackMetadataKeyComponentID", "VKFeedbackMetadataKeyComponentName",
	"VKFeedbackMetadataKeyComponentVersion",
};

static int failures;

static void expect(int ok, const char *what, const char *name)
{
	if (!ok) {
		fprintf(stderr, "FAIL %s: %s\n", what, name);
		++failures;
	}
}

/* The symbol must be found, and be defined by VisionKitCore itself. */
static void *own_symbol(void *image, const void *base, const char *prefix, const char *name)
{
	char full[128];
	Dl_info info;
	snprintf(full, sizeof(full), "%s%s", prefix, name);
	void *address = dlsym(image, full);
	int ok = address && dladdr(address, &info) && info.dli_fbase == base;
	expect(ok, "export", full);
	return ok ? address : NULL;
}

static uint32_t count_exports(const struct mach_header_64 *header)
{
	const struct load_command *command = (const void *)(header + 1);
	const struct symtab_command *symtab = NULL;
	const struct segment_command_64 *text = NULL, *linkedit = NULL;
	for (uint32_t i = 0; i < header->ncmds; ++i) {
		const struct segment_command_64 *segment = (const void *)command;
		if (command->cmd == LC_SYMTAB)
			symtab = (const void *)command;
		else if (command->cmd == LC_SEGMENT_64 && !strcmp(segment->segname, SEG_TEXT))
			text = segment;
		else if (command->cmd == LC_SEGMENT_64 && !strcmp(segment->segname, SEG_LINKEDIT))
			linkedit = segment;
		command = (const void *)((const char *)command + command->cmdsize);
	}
	if (!symtab || !text || !linkedit)
		return 0;
	const char *base = (const char *)header - text->vmaddr + linkedit->vmaddr - linkedit->fileoff;
	const struct nlist_64 *symbols = (const void *)(base + symtab->symoff);
	uint32_t count = 0;
	for (uint32_t i = 0; i < symtab->nsyms; ++i) {
		uint8_t type = symbols[i].n_type;
		count += !(type & N_STAB) && (type & N_EXT) && (type & N_TYPE) != N_UNDF;
	}
	return count;
}

static void check_forwarding(id target, const char *name)
{
	expect([target performSelector:sel_registerName("vkcStubProbe")] == nil, "forward", name);
}

int main(void)
{
	@autoreleasepool {
		Dl_info info;
		if (!dladdr([VKImageAnalysis class], &info) ||
		    !strstr(info.dli_fname, "/VisionKitCore.framework/Versions/A/VisionKitCore")) {
			fprintf(stderr, "FAIL image: VKImageAnalysis is not from VisionKitCore\n");
			return 1;
		}
		void *image = dlopen(info.dli_fname, RTLD_LAZY | RTLD_NOLOAD);
		if (!image) {
			fprintf(stderr, "FAIL dlopen: %s\n", dlerror());
			return 1;
		}
		/* 34 classes and 34 metaclasses, plus the 39 other symbols. */
		expect(count_exports(info.dli_fbase) == 107, "export count", "VisionKitCore");

		for (size_t i = 0; i < 34; ++i) {
			const char *name = kClasses[i].name;
			Class cls = objc_getClass(name);
			expect(cls && own_symbol(image, info.dli_fbase, "OBJC_CLASS_$_", name) == cls, "class", name);
			expect(cls && own_symbol(image, info.dli_fbase, "OBJC_METACLASS_$_", name) == object_getClass(cls),
			      "metaclass", name);
			if (!cls)
				continue;
			expect(class_getSuperclass(cls) == objc_getClass(kClasses[i].super), "superclass", name);
			check_forwarding(cls, name);
			/* No init or dealloc: the view classes would need a window server. */
			id object = class_createInstance(cls, 0);
			check_forwarding(object, name);
			object_dispose(object);
		}

		for (size_t i = 0; i < 39; ++i) {
			void *address = own_symbol(image, info.dli_fbase, "", kSymbols[i]);
			if (address && i < 18) // visionkitcore_analyzer.m has the two that remove a background
				expect(((void *(*)(void))address)() == NULL, "stub result", kSymbols[i]);
		}

		const struct { NSString *actual, *expected; const char *name; } strings[7] = {
			{VKAnalysisDidUpdateNotification, @"VKAnalysisDidUpdateNotification", "VKAnalysisDidUpdateNotification"},
			{VKAnalysisUpdatedTypesKey, @"updatedTypes", "VKAnalysisUpdatedTypesKey"},
			{VKFeedbackMetadataKeyAdditionalDescriptionText, @"AdditionalText", "VKFeedbackMetadataKeyAdditionalDescriptionText"},
			{VKFeedbackMetadataKeyClientID, @"Client", "VKFeedbackMetadataKeyClientID"},
			{VKFeedbackMetadataKeyComponentID, @"ComponentID", "VKFeedbackMetadataKeyComponentID"},
			{VKFeedbackMetadataKeyComponentName, @"ComponentName", "VKFeedbackMetadataKeyComponentName"},
			{VKFeedbackMetadataKeyComponentVersion, @"ComponentVersion", "VKFeedbackMetadataKeyComponentVersion"},
		};
		for (size_t i = 0; i < 7; ++i)
			expect([strings[i].actual isEqualToString:strings[i].expected], "string", strings[i].name);
		dlclose(image);
	}
	if (failures) {
		fprintf(stderr, "FAIL visionkitcore_test: %d failure(s)\n", failures);
		return 1;
	}
	printf("PASS: visionkitcore_test\n");
	return 0;
}
