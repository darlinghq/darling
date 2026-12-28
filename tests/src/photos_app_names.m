// CFLAGS: -framework Foundation -framework Photos -fno-objc-arc
//
// Private names that the Photos app links, and the parents of the Photos classes. Also passes on macOS 26.7.3.
// Prints PASS, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

// Superclass, and the protocols among copying (C) and secure coding (S); "-": not checked
static const char *const classes[][3] = {
	{ "PHAssetDeleteOptions", "NSObject", "C" },
	{ "PHCollectionShareAssetSource", "NSObject", "" },
	{ "PHDuplicateDetection", "NSObject", "" },
	{ "PHPhotoLibraryManager", "NSObject", "" },
	{ "PHPublicEventInfo", "NSObject", "CS" },
	{ "PHResourceLocalAvailabilityRequest", "NSObject", "" },
	{ "PHResourceLocalAvailabilityRequestOptions", "NSObject", "" },
	{ "PHSearchQueryAnnotation", "NSObject", "S" },
	{ "PHSearchQueryManager", "NSObject", "" },
	{ "PHSearchQueryOptions", "NSObject", "C" },
	{ "PHSearchResult", "NSObject", "S" },
	{ "PHSearchUtility", "NSObject", "" },
	{ "PHSensitiveContentAnalysisUtility", "NSObject", "" },
	{ "PHTransientAssetCollectionOptions", "NSObject", "" },
	{ "PHUserFeedback", "NSObject", "CS" },
	{ "PHCollectionShare", "PHAssetCollection", "-" },
	{ "PHCollectionShareChangeRequest", "PHChangeRequest", "-" },
	{ "PHShareParticipant", "PHObject", "-" },
	{ "PHSocialGroup", "PHObject", "-" },
	{ "PHSocialGroupReference", "PHObjectReference", "-" },
	{ "PHUtilityCollection", "PHAssetCollection", "-" },
	{ "PHUtilityCollectionReference", "PHAssetCollectionReference", "-" },
	// Classes that were here before
	{ "PHAdjustmentDataRequestContext", "PHMediaRequestContext", "-" },
	{ "PHAdjustmentDataRequest", "PHMediaRequest", "-" },
	{ "PHAdjustmentDataResult", "PHCompositeMediaResult", "-" },
	{ "PHAlbum", "PHAssetCollection", "-" },
	{ "PHAnimatedImageRequestOptions", "PHImageRequestOptions", "-" },
	{ "PHAssetAdjustmentProperties", "PHAssetPropertySet", "-" },
	{ "PHAssetAestheticProperties", "PHAssetPropertySet", "-" },
	{ "PHAssetAnalysisStateProperties", "PHAssetPropertySet", "-" },
	{ "PHAssetChangeRequest", "PHChangeRequest", "-" },
	{ "PHAssetCollectionChangeRequest", "PHChangeRequest", "-" },
	{ "PHAssetCollection", "PHCollection", "-" },
	{ "PHAssetCollectionReference", "PHCollectionReference", "-" },
	{ "PHAssetComment", "PHObject", "-" },
	{ "PHAssetCreationRequest", "PHAssetChangeRequest", "-" },
	{ "PHAssetCreationRequestPlaceholderSupport", "PHAssetCreationRequest", "-" },
	{ "_PHAssetCreationRequestValidator", "PHValidator", "-" },
	{ "PHAssetCurationProperties", "PHAssetPropertySet", "-" },
	{ "PHAssetDeleteRequest", "PHTrashableObjectDeleteRequest", "-" },
	{ "PHAssetDescriptionProperties", "PHAssetPropertySet", "-" },
	{ "PHAssetDestinationAssetCopyProperties", "PHAssetPropertySet", "-" },
	{ "PHAssetGridMetadataProperties", "PHAssetPropertySet", "-" },
	{ "PHAssetImportProperties", "PHAssetPropertySet", "-" },
	{ "PHAssetKeywordProperties", "PHAssetPropertySet", "-" },
	{ "PHAssetLocalDateProperties", "PHAssetPropertySet", "-" },
	{ "PHAssetMediaAnalysisProperties", "PHAssetPropertySet", "-" },
	{ "PHAssetOriginalMetadataProperties", "PHAssetPropertySet", "-" },
	{ "PHAsset", "PHObject", "-" },
	{ "PHAssetPhotoCommentProperties", "PHAssetPropertySet", "-" },
	{ "PHAssetPhotoIrisProperties", "PHAssetPropertySet", "-" },
	{ "PHAssetPhotosInfoPanelExtendedProperties", "PHAssetPropertySet", "-" },
	{ "PHAssetPhotosInfoPanelLocationProperties", "PHAssetPropertySet", "-" },
	{ "PHAssetPhotosOneUpProperties", "PHAssetPropertySet", "-" },
	{ "PHAssetPLAdapter", "PHObjectPLAdapter", "-" },
	{ "PHAssetReference", "PHObjectReference", "-" },
	{ "PHAssetSceneAnalysisProperties", "PHAssetPropertySet", "-" },
	{ "PHAssetSceneprintProperties", "PHAssetPropertySet", "-" },
	{ "PHAssetUserActivityProperties", "PHAssetPropertySet", "-" },
	{ "PHCachingImageManager", "PHImageManager", "-" },
	{ "PHCloudInvitation", "PHObject", "-" },
	{ "PHCloudSharedAlbum", "PHAssetCollection", "-" },
	{ "PHCloudSharedAssetExportRequest", "PHAssetExportRequest", "-" },
	{ "PHCloudSharedPhoto", "PHAsset", "-" },
	{ "PHCollectionDeleteRequest", "PHTrashableObjectDeleteRequest", "-" },
	{ "PHCollectionListChangeRequest", "PHChangeRequest", "-" },
	{ "PHCollectionList", "PHCollection", "-" },
	{ "PHCollectionListReference", "PHCollectionReference", "-" },
	{ "PHCollection", "PHObject", "-" },
	{ "PHCollectionReference", "PHObjectReference", "-" },
	{ "PHContentEditingInputRequestContext", "PHMediaRequestContext", "-" },
	{ "PHContentEditingInputResult", "PHCompositeMediaResult", "-" },
	{ "PHFaceChangeRequest", "PHChangeRequest", "-" },
	{ "PHFaceClusteringProperties", "PHFacePropertySet", "-" },
	{ "PHFaceCropChangeRequest", "PHChangeRequest", "-" },
	{ "PHFaceCropDeleteRequest", "PHObjectDeleteRequest", "-" },
	{ "PHFaceCrop", "PHObject", "-" },
	{ "PHFaceDeleteRequest", "PHObjectDeleteRequest", "-" },
	{ "PHFaceGroupChangeRequest", "PHChangeRequest", "-" },
	{ "PHFaceGroupDeleteRequest", "PHObjectDeleteRequest", "-" },
	{ "PHFaceGroup", "PHObject", "-" },
	{ "PHFaceGroupPLAdapter", "PHObjectPLAdapter", "-" },
	{ "PHFace", "PHObject", "-" },
	{ "PHFacePLAdapter", "PHObjectPLAdapter", "-" },
	{ "PHFigDecoder", "PHImageDecoder", "-" },
	{ "PHImageIODecoder", "PHImageDecoder", "-" },
	{ "PHImageRequestContext", "PHMediaRequestContext", "-" },
	{ "PHImageRequest", "PHMediaRequest", "-" },
	{ "PHImageResult", "PHCompositeMediaResult", "-" },
	{ "PHImportAvchdAsset", "PHImportAsset", "-" },
	{ "PHImportDeviceAsset", "PHImportAsset", "-" },
	{ "PHImportDeviceSource", "PHImportSource", "-" },
	{ "PHImportRecord", "PHImportExceptionRecorder", "-" },
	{ "PHImportResults", "PHImportExceptionRecorder", "-" },
	{ "PHImportSession", "PHAssetCollection", "-" },
	{ "PHImportSource", "PHImportExceptionRecorder", "-" },
	{ "PHImportUrlSource", "PHImportSource", "-" },
	{ "PHInternalAssetExportRequest", "PHAssetExportRequest", "-" },
	{ "PHKeywordChangeRequest", "PHChangeRequest", "-" },
	{ "PHKeywordDeleteRequest", "PHObjectDeleteRequest", "-" },
	{ "PHKeyword", "PHObject", "-" },
	{ "PHLivePhotoRequestContext", "PHMediaRequestContext", "-" },
	{ "PHLivePhotoResult", "PHCompositeMediaResult", "-" },
	{ "PHManualFetchResult", "PHFetchResult", "-" },
	{ "PHMediaResourceRequest", "PHMediaRequest", "-" },
	{ "PHMediaResourceResult", "PHCompositeMediaResult", "-" },
	{ "PHMemoryChangeRequest", "PHChangeRequest", "-" },
	{ "PHMemoryDeleteRequest", "PHObjectDeleteRequest", "-" },
	{ "PHMemory", "PHAssetCollection", "-" },
	{ "PHMomentChangeRequest", "PHChangeRequest", "-" },
	{ "PHMomentList", "PHCollectionList", "-" },
	{ "PHMoment", "PHAssetCollection", "-" },
	{ "PHMomentShareChangeRequest", "PHChangeRequest", "-" },
	{ "PHMomentShareDeleteRequest", "PHObjectDeleteRequest", "-" },
	{ "PHMomentShare", "PHAssetCollection", "-" },
	{ "PHObjectDeleteRequest", "PHChangeRequest", "-" },
	{ "PHObjectPlaceholder", "PHObject", "-" },
	{ "PHPersonChangeRequest", "PHChangeRequest", "-" },
	{ "PHPersonDeleteRequest", "PHObjectDeleteRequest", "-" },
	{ "PHPerson", "PHObject", "-" },
	{ "PHPersonPLAdapter", "PHObjectPLAdapter", "-" },
	{ "PHPersonReference", "PHObjectReference", "-" },
	{ "_PHPhotoLibraryValidator", "PHValidator", "-" },
	{ "PHPhotosHighlightChangeRequest", "PHChangeRequest", "-" },
	{ "PHPhotosHighlightDeleteRequest", "PHObjectDeleteRequest", "-" },
	{ "PHPhotosHighlight", "PHAssetCollection", "-" },
	{ "PHProject", "PHAssetCollection", "-" },
	{ "PHQuestionChangeRequest", "PHChangeRequest", "-" },
	{ "PHQuestionDeleteRequest", "PHObjectDeleteRequest", "-" },
	{ "PHQuestion", "PHObject", "-" },
	{ "PHSingleMediaRequestContext", "PHMediaRequestContext", "-" },
	{ "PHSmartAlbumChangeRequest", "PHChangeRequest", "-" },
	{ "PHSmartAlbum", "PHAssetCollection", "-" },
	{ "PHSuggestionChangeRequest", "PHChangeRequest", "-" },
	{ "PHSuggestionDeleteRequest", "PHObjectDeleteRequest", "-" },
	{ "PHSuggestion", "PHAssetCollection", "-" },
	{ "PHTrashableObjectDeleteRequest", "PHObjectDeleteRequest", "-" },
	{ "PHUnauthorizedFetchResult", "PHFetchResult", "-" },
	{ "PHVideoRequestContext", "PHMediaRequestContext", "-" },
	{ "PHVideoRequest", "PHMediaRequest", "-" },
	{ "PHVideoResult", "PHCompositeMediaResult", "-" },
};

int main(void)
{
	int failures = 0;
	@autoreleasepool {
		for (size_t i = 0; i < sizeof(classes) / sizeof(*classes); i++) {
			Class class = objc_getClass(classes[i][0]);
			const char *super = class ? class_getName(class_getSuperclass(class)) : "none, class missing";
			char protocols[3] = "";
			if ([class conformsToProtocol: @protocol(NSCopying)])
				strcat(protocols, "C");
			if ([class conformsToProtocol: @protocol(NSSecureCoding)])
				strcat(protocols, "S");
			if (strcmp(super, classes[i][1]) != 0 || (strcmp(classes[i][2], "-") != 0 && strcmp(protocols, classes[i][2]) != 0)) {
				printf("FAIL %s: superclass %s, protocols %s\n", classes[i][0], super, protocols);
				failures++;
			}
		}
		const NSUInteger *events = dlsym(RTLD_DEFAULT, "PHAssetExportRequestMaximumAnalyticsIntervalEvents");
		BOOL (*trip)(NSUInteger) = dlsym(RTLD_DEFAULT, "PHPhotosHighlightTypeConsideredTrip");
		// The answer differs: YES on macOS, NO in Darling
		void *available = dlsym(RTLD_DEFAULT, "PHSensitiveContentAnalysisAvailable");
		if (!events || *events != 10 || !trip || !available) {
			puts("FAIL constant or function");
			failures++;
		}
		for (NSUInteger type = 0; trip && type < 8; type++) {
			if (!!trip(type) != (type == 1 || type == 2 || type == 4)) {
				printf("FAIL trip %d\n", (int)type);
				failures++;
			}
		}
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
