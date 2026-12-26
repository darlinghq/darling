// CFLAGS: -framework CoreFoundation
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* Contract test for AppleCVA.framework clean-room stub. */

#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <libkern/OSByteOrder.h>
#include <mach-o/dyld.h>
#include <mach-o/fat.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define EXPECTED_CONSTS 185u
#define EXPECTED_STUBS 33u
#define EXPECTED_TOTAL (EXPECTED_CONSTS + EXPECTED_STUBS)
#define EXPECTED_VER ((1002u << 16) | (101u << 8) | 0u)

struct cva_const { const char *name; const char *val; };

static const struct cva_const k_consts[EXPECTED_CONSTS] = {
	{"kCVAFaceTrackingLiteFilterClientAccessibility_ExpressionBrowsUp","browsUp"}, {"kCVAFaceTrackingLiteFilterClientAccessibility_ExpressionEyeBlink","eyeBlink"}, {"kCVAFaceTrackingLiteFilterClientAccessibility_ExpressionJawOpen","jawOpen"},
	{"kCVAFaceTrackingLiteFilterClientAccessibility_ExpressionMouthPuckerCenter","mouthPuckerCenter"}, {"kCVAFaceTrackingLiteFilterClientAccessibility_ExpressionMouthPuckerLeft","mouthPuckerLeft"}, {"kCVAFaceTrackingLiteFilterClientAccessibility_ExpressionMouthPuckerRight","mouthPuckerRight"},
	{"kCVAFaceTrackingLiteFilterClientAccessibility_ExpressionNoseSneer","noseSneer"}, {"kCVAFaceTrackingLiteFilterClientAccessibility_ExpressionSmile","smile"}, {"kCVAFaceTrackingLiteFilterClientAccessibility_ExpressionTongueOut","tongueOut"},
	{"kCVAFaceTrackingLiteFilterClientAccessibility_Expressions","expressions"}, {"kCVAFaceTrackingLiteFilterClientAccessibility_LandmarkNoseBaseCenter","landmarkNoseBaseCenter"}, {"kCVAFaceTrackingLiteFilterClientAccessibility_Landmarks","landmarks"},
	{"kCVAFaceTrackingLiteFilter_ClientData","lite_clientdata"}, {"kCVAFaceTrackingLiteFilter_ClientDataAccessibility","lite_clientdata_accessibility"}, {"kCVAFaceTrackingLiteFilter_SharedData","lite_shareddata"},
	{"kCVAFaceTracking_AddDebugInfo","add_debug"}, {"kCVAFaceTracking_AddIdentityModelUUID","add_identity_model_uuid"}, {"kCVAFaceTracking_AddKeyPoints","add_keypoints"},
	{"kCVAFaceTracking_AddMesh","add_mesh"}, {"kCVAFaceTracking_Animation","animation"}, {"kCVAFaceTracking_AnimationBlendshapes","blendshapes"},
	{"kCVAFaceTracking_AnimationGaze","gaze"}, {"kCVAFaceTracking_AnimationLeftEyePitch","left_eye_pitch"}, {"kCVAFaceTracking_AnimationLeftEyeYaw","left_eye_yaw"},
	{"kCVAFaceTracking_AnimationRightEyePitch","right_eye_pitch"}, {"kCVAFaceTracking_AnimationRightEyeYaw","right_eye_yaw"}, {"kCVAFaceTracking_AnimationStudioBlinkLeftEye","studio_blink_left"},
	{"kCVAFaceTracking_AnimationStudioBlinkRightEye","studio_blink_right"}, {"kCVAFaceTracking_AnimationTongueOut","tongue_out"}, {"kCVAFaceTracking_AnimationVirtualBlinkLeftEye","virtual_blink_left"},
	{"kCVAFaceTracking_AnimationVirtualBlinkRightEye","virtual_blink_right"}, {"kCVAFaceTracking_BlendshapeActivations","blendshape_activations"}, {"kCVAFaceTracking_BlendshapeNames","blendshape_names"},
	{"kCVAFaceTracking_Callback","callback"}, {"kCVAFaceTracking_CameraColor","rgb_camera"}, {"kCVAFaceTracking_CameraDepth","depth_camera"},
	{"kCVAFaceTracking_ClearTrackedFaces","clear_faces"}, {"kCVAFaceTracking_Color","rgb"}, {"kCVAFaceTracking_ColorMetaData","RgbMetadata"},
	{"kCVAFaceTracking_ColorOnly","rgb_only"}, {"kCVAFaceTracking_Confidence","confidence"}, {"kCVAFaceTracking_ConfidenceLevel","confidence_level"},
	{"kCVAFaceTracking_CustomResourceDir","custom_resource_dir"}, {"kCVAFaceTracking_DataFailure","data_failure"}, {"kCVAFaceTracking_DataFailureImageTooDark","image_too_dark"},
	{"kCVAFaceTracking_DataFailureSensorCovered","sensor_covered"}, {"kCVAFaceTracking_DataFailureTimestampGap","timestamp_gap"}, {"kCVAFaceTracking_DataFailureTrackedFacesCleared","faces_cleared"},
	{"kCVAFaceTracking_DebugFaceprintSnapshot","faceprint_snapshot_coefficients"}, {"kCVAFaceTracking_DebugIdentitySnapshot","identity_snapshot_coefficients"}, {"kCVAFaceTracking_DebugInfo","debug"},
	{"kCVAFaceTracking_DebugInitialBoundingBox","inital_bounding_box"}, {"kCVAFaceTracking_DebugLandmarks","initial_landmarks"}, {"kCVAFaceTracking_DebugRGBCrop","rgb_crop"},
	{"kCVAFaceTracking_DebugRecognitionFrameworkVersion","recognition_framework_version"}, {"kCVAFaceTracking_Depth","depth"}, {"kCVAFaceTracking_DepthMetaData","depth_meta_data"},
	{"kCVAFaceTracking_DepthSource","depth_source"}, {"kCVAFaceTracking_DepthSource_Pearl","depth_source_pearl"}, {"kCVAFaceTracking_DepthSource_SMPRaw","depth_source_smpraw"},
	{"kCVAFaceTracking_DepthUnit","depth_unit"}, {"kCVAFaceTracking_DetectedFaceAngleInfoRoll","AngleInfoRoll"}, {"kCVAFaceTracking_DetectedFaceFaceID","FaceID"},
	{"kCVAFaceTracking_DetectedFaceRect","Rect"}, {"kCVAFaceTracking_DetectedFacesArray","DetectedFacesArray"}, {"kCVAFaceTracking_Deterministic","deterministic"},
	{"kCVAFaceTracking_DisparityInvalidValue","disparity_invalid_value"}, {"kCVAFaceTracking_DisparityNormalizationMultiplier","disparity_normalization_multiplier"}, {"kCVAFaceTracking_DisparityNormalizationOffset","disparity_normalization_offset"},
	{"kCVAFaceTracking_ExceededDefaultThresholdsMask","exceeded_default_thresholds_mask"}, {"kCVAFaceTracking_ExposureTime","ExposureTime"}, {"kCVAFaceTracking_Extrinsics","extrinsics"},
	{"kCVAFaceTracking_FaceID","face_id"}, {"kCVAFaceTracking_FailureType","failure_type"}, {"kCVAFaceTracking_FittingEnabled","fittingEnabled"},
	{"kCVAFaceTracking_ForceCPU","force_cpu"}, {"kCVAFaceTracking_Geometry","geometry"}, {"kCVAFaceTracking_GeometryKeyPoints","keypoints"},
	{"kCVAFaceTracking_GeometryKeyPointsModelVersion","keypoints_model_version"}, {"kCVAFaceTracking_GeometryLandmarks","landmarks"}, {"kCVAFaceTracking_GeometryLeftEye","left_eye"},
	{"kCVAFaceTracking_GeometryLeftInfraorbital","infraorbital_left"}, {"kCVAFaceTracking_GeometryLeftTragion","tragion_left"}, {"kCVAFaceTracking_GeometryRightEye","right_eye"},
	{"kCVAFaceTracking_GeometryRightInfraorbital","infraorbital_right"}, {"kCVAFaceTracking_GeometryRightTragion","tragion_right"}, {"kCVAFaceTracking_GeometryVertices","vertices"},
	{"kCVAFaceTracking_HoleFilledMesh","hole_filled_mesh"}, {"kCVAFaceTracking_ISPProcessingSession","isp_processing_session"}, {"kCVAFaceTracking_Identity","identity_coefficients"},
	{"kCVAFaceTracking_IdentityModelUUID","identity_model_uuid"}, {"kCVAFaceTracking_Intrinsics","intrinsics"}, {"kCVAFaceTracking_LandmarkCoordinateIds","landmark_coordinate_ids"},
	{"kCVAFaceTracking_LandmarkCoordinateWeights","landmark_coordinate_weights"}, {"kCVAFaceTracking_LandmarkCoordinates","landmark_coordinates"}, {"kCVAFaceTracking_LandmarkNames","landmark_names"},
	{"kCVAFaceTracking_LegacyBlendshapeNames","legacy_blendshape_names"}, {"kCVAFaceTracking_LuxLevel","LuxLevel"}, {"kCVAFaceTracking_MaxAngleDegrees","max_angle_degrees"},
	{"kCVAFaceTracking_Mesh","mesh"}, {"kCVAFaceTracking_MeshQuadIndices","mesh_quad_indices"}, {"kCVAFaceTracking_MeshTexcoords","mesh_texcoords"},
	{"kCVAFaceTracking_MeshTriIndices","mesh_tri_indices"}, {"kCVAFaceTracking_MeshVertices","mesh_vertices"}, {"kCVAFaceTracking_Meta","meta"},
	{"kCVAFaceTracking_MetaVersion","version"}, {"kCVAFaceTracking_NetworkFailureThresholdMultiplier","network_failure_threshold_multiplier"}, {"kCVAFaceTracking_NormalizedDisparity","normalized_disparity"},
	{"kCVAFaceTracking_NumTrackedFaces","num_tracked_faces"}, {"kCVAFaceTracking_Pose","pose"}, {"kCVAFaceTracking_PoseRefinementHeadScale","head_scale"},
	{"kCVAFaceTracking_PostProcessingBlendshapeBrowMultiplier","postprocessing_blendshape_brow_multiplier"}, {"kCVAFaceTracking_PostProcessingBlendshapeEyeMultiplier","postprocessing_blendshape_eye_multiplier"}, {"kCVAFaceTracking_PostProcessingBlendshapeMouthMultiplier","postprocessing_blendshape_mouth_multiplier"},
	{"kCVAFaceTracking_PostProcessingBlendshapeStd","postprocessing_blendshape_std"}, {"kCVAFaceTracking_PostProcessingKernelSize","postprocessing_kernel_size"}, {"kCVAFaceTracking_PostProcessingRotationStd","postprocessing_rotation_std"},
	{"kCVAFaceTracking_PostProcessingTimeStd","postprocessing_time_std"}, {"kCVAFaceTracking_PostProcessingTranslationStd","postprocessing_translation_std"}, {"kCVAFaceTracking_RawData","raw_data"},
	{"kCVAFaceTracking_RecognitionMaxAngleDegrees","recognition_max_angle_degrees"}, {"kCVAFaceTracking_RecognitionPrereqFailureType","recognition_prereq_failure_type"}, {"kCVAFaceTracking_RecognitionPreviousIDs","recognition_previous_ids"},
	{"kCVAFaceTracking_RecognitionUpdatePeriod","recognition_update_period"}, {"kCVAFaceTracking_RefinePose","refine_pose"}, {"kCVAFaceTracking_RobustTongue","robust_tongue"},
	{"kCVAFaceTracking_Rotation","rotation"}, {"kCVAFaceTracking_SeparateThreadGroup","thread_separate_group"}, {"kCVAFaceTracking_SetCameraDepthFromColor","set_camera_depth_from_rgb"},
	{"kCVAFaceTracking_SmoothData","smooth_data"}, {"kCVAFaceTracking_StructuredLightOccluded","structured_light_occluded"}, {"kCVAFaceTracking_ThreadPolicy","thread_policy"},
	{"kCVAFaceTracking_ThreadPriority","thread_priority"}, {"kCVAFaceTracking_Timestamp","timestamp"}, {"kCVAFaceTracking_TotalGain","TotalGain"},
	{"kCVAFaceTracking_TrackedFacesArray","tracked_faces"}, {"kCVAFaceTracking_TrackingFailureFieldOfViewModifier","failure_fov_modifier"}, {"kCVAFaceTracking_Translation","translation"},
	{"kCVAFaceTracking_TriangulatedMesh","triangulated_mesh"}, {"kCVAFaceTracking_UseFaceDetector","use_face_detector"}, {"kCVAFaceTracking_UseRecognition","use_recognition"},
	{"kCVAFaceTracking_UseTongue","use_tongue"}, {"kCVA_aZUZUIKi1SJ7vFd5h8tqxqYH","e_e"}, {"kCVA_djFOfwkPKZLtBeTcoU4KH4u1","e_d"},
	{"kCVA_n9SpNhl1ZjIEV72xycCXDkSP_0","e_u0"}, {"kCVA_n9SpNhl1ZjIEV72xycCXDkSP_1","e_u1"}, {"kCVA_n9SpNhl1ZjIEV72xycCXDkSP_10","e_u10"},
	{"kCVA_n9SpNhl1ZjIEV72xycCXDkSP_11","e_u11"}, {"kCVA_n9SpNhl1ZjIEV72xycCXDkSP_12","e_u12"}, {"kCVA_n9SpNhl1ZjIEV72xycCXDkSP_13","e_u13"},
	{"kCVA_n9SpNhl1ZjIEV72xycCXDkSP_14","e_u14"}, {"kCVA_n9SpNhl1ZjIEV72xycCXDkSP_15","e_u15"}, {"kCVA_n9SpNhl1ZjIEV72xycCXDkSP_16","e_u16"},
	{"kCVA_n9SpNhl1ZjIEV72xycCXDkSP_17","e_u17"}, {"kCVA_n9SpNhl1ZjIEV72xycCXDkSP_18","e_u18"}, {"kCVA_n9SpNhl1ZjIEV72xycCXDkSP_19","e_u19"},
	{"kCVA_n9SpNhl1ZjIEV72xycCXDkSP_2","e_u2"}, {"kCVA_n9SpNhl1ZjIEV72xycCXDkSP_3","e_u3"}, {"kCVA_n9SpNhl1ZjIEV72xycCXDkSP_4","e_u4"},
	{"kCVA_n9SpNhl1ZjIEV72xycCXDkSP_5","e_u5"}, {"kCVA_n9SpNhl1ZjIEV72xycCXDkSP_6","e_u6"}, {"kCVA_n9SpNhl1ZjIEV72xycCXDkSP_7","e_u7"},
	{"kCVA_n9SpNhl1ZjIEV72xycCXDkSP_8","e_u8"}, {"kCVA_n9SpNhl1ZjIEV72xycCXDkSP_9","e_u9"}, {"kCVA_smaCIWvZLZm3xF2T6BixNtj6_0","e_k0"},
	{"kCVA_smaCIWvZLZm3xF2T6BixNtj6_1","e_k1"}, {"kCVA_smaCIWvZLZm3xF2T6BixNtj6_2","e_k2"}, {"kCVA_smaCIWvZLZm3xF2T6BixNtj6_3","e_k3"},
	{"kCVA_smaCIWvZLZm3xF2T6BixNtj6_4","e_k4"}, {"kCVA_smaCIWvZLZm3xF2T6BixNtj6_5","e_k5"}, {"kCVA_smaCIWvZLZm3xF2T6BixNtj6_6","e_k6"},
	{"kCVA_smaCIWvZLZm3xF2T6BixNtj6_7","e_k7"}, {"kCVA_tmrLADzZUFnL94QtJ4Eb9fgi","e_u"}, {"kCVA_wiynFaZQYeLg1fqOn2pZOXAG","e_k"},
	{"kCVA_wl3RU4qwZ9WJc4CWA4sqfmN4","e_u"}, {"kCVA_wxhFo3gWXB27xJ3OSacmO9bj_0","e_e0"}, {"kCVA_wxhFo3gWXB27xJ3OSacmO9bj_1","e_e1"},
	{"kCVA_wxhFo3gWXB27xJ3OSacmO9bj_2","e_e2"}, {"kCVA_wxhFo3gWXB27xJ3OSacmO9bj_3","e_e3"}, {"kCVA_wxhFo3gWXB27xJ3OSacmO9bj_4","e_e4"},
	{"kCVA_wxhFo3gWXB27xJ3OSacmO9bj_5","e_e5"}, {"kCVA_wxhFo3gWXB27xJ3OSacmO9bj_6","e_e6"}, {"kCVA_wxhFo3gWXB27xJ3OSacmO9bj_7","e_e7"},
	{"kCVA_wxhFo3gWXB27xJ3OSacmO9bj_8","e_e8"}, {"kCVA_wxhFo3gWXB27xJ3OSacmO9bj_9","e_e9"},
};

static const char *const k_stubs[EXPECTED_STUBS] = {
	"CVAFaceTrackingCopySemantics", "CVAFaceTrackingCreate", "CVAFaceTrackingGetAPIVersion",
	"CVAFaceTrackingGetErrorDescription", "CVAFaceTrackingGetTypeID", "CVAFaceTrackingMaximumNumberOfTrackedFaces",
	"CVAFaceTrackingPostProcessRecordingExt", "CVAFaceTrackingProcess", "CVAFaceTrackingLiteCreate",
	"CVAFaceTrackingLiteGetAPIVersion", "CVAFaceTrackingLiteGetCreateOptionsForFeatures", "CVAFaceTrackingLiteGetDefaultCreateOptions",
	"CVAFaceTrackingLiteGetOpaqueOutput", "CVAFaceTrackingLiteGetTypeID", "CVAFaceTrackingLiteProcess",
	"CVAFaceTrackingLiteProcessSecondary", "CVAFaceTrackingLiteSetColorImage", "CVAFaceTrackingLiteSetColorImageWithDistortion",
	"CVAFaceTrackingLiteSetDetectedFaces", "CVAFaceTrackingLiteSetLuxLevel", "CVAFaceTrackingLiteSetTimestamp",
	"CVAFaceTrackingLiteFilterCopyDecodedOutput", "CVAFaceTrackingLiteFilterCreate", "CVAFaceTrackingLiteFilterGetAPIVersion",
	"CVAFaceTrackingLiteFilterGetOutput", "CVAFaceTrackingLiteFilterGetTypeID", "CVAFaceTrackingLiteFilterProcess",
	"CVAFaceTrackingLiteFilterProcessVanilla", "CVAFaceTrackingLiteFilterClientAccessibilityCopyDecodedOutput", "CVAFaceTrackingLiteFilterClientAccessibilityCreate",
	"CVAFaceTrackingLiteFilterClientAccessibilityGetAPIVersion", "CVAFaceTrackingLiteFilterClientAccessibilityGetTypeID", "CVAFaceTrackingLiteFilterClientAccessibilityProcess",
};

static int read_exact_at(int fd, void *buf, size_t len, uint64_t off)
{
	uint8_t *p = (uint8_t *)buf;
	for (size_t done = 0; done < len; ) {
		ssize_t n = pread(fd, p + done, len - done, (off_t)(off + done));
		if (n < 0 && errno == EINTR) continue;
		if (n <= 0) return -1;
		done += (size_t)n;
	}
	return 0;
}

static const char *dylib_cmd_name(const struct load_command *lc)
{
	if (lc->cmdsize < sizeof(struct dylib_command)) return NULL;
	const struct dylib_command *dc = (const struct dylib_command *)lc;
	uint32_t noff = dc->dylib.name.offset;
	if (noff < sizeof(struct dylib_command) || noff >= lc->cmdsize) return NULL;
	const char *s = (const char *)lc + noff;
	return strnlen(s, lc->cmdsize - noff) < lc->cmdsize - noff ? s : NULL;
}

static int match_expected_export(const char *macho_name, uint8_t *seen)
{
	if (macho_name[0] != '_') return -1;
	const char *name = macho_name + 1;
	for (size_t i = 0; i < EXPECTED_CONSTS; ++i) {
		if (strcmp(name, k_consts[i].name) == 0) {
			if (seen[i]) return -2;
			seen[i] = 1;
			return 0;
		}
	}
	for (size_t i = 0; i < EXPECTED_STUBS; ++i) {
		if (strcmp(name, k_stubs[i]) == 0) {
			size_t idx = EXPECTED_CONSTS + i;
			if (seen[idx]) return -2;
			seen[idx] = 1;
			return 0;
		}
	}
	return -1;
}

static int select_slice(int fd, uint64_t total_sz, const struct mach_header_64 *mh,
			uint64_t *base_out, uint64_t *size_out)
{
	uint32_t magic = 0;
	if (total_sz < sizeof(magic) || read_exact_at(fd, &magic, sizeof(magic), 0) != 0)
		return -1;
	if (magic == MH_MAGIC_64) {
		*base_out = 0;
		*size_out = total_sz;
		return 0;
	}
	if (magic != FAT_CIGAM && magic != FAT_MAGIC)
		return -1;
	int swap = (magic == FAT_CIGAM);
	struct fat_header fh;
	if (total_sz < sizeof(fh) || read_exact_at(fd, &fh, sizeof(fh), 0) != 0)
		return -1;
	uint32_t nfat = swap ? OSSwapBigToHostInt32(fh.nfat_arch) : fh.nfat_arch;
	if (nfat == 0 || (uint64_t)nfat > (total_sz - sizeof(fh)) / sizeof(struct fat_arch))
		return -1;
	for (uint32_t i = 0; i < nfat; ++i) {
		struct fat_arch fa;
		uint64_t aoff = sizeof(fh) + (uint64_t)i * sizeof(fa);
		if (read_exact_at(fd, &fa, sizeof(fa), aoff) != 0)
			return -1;
		uint32_t ct = swap ? OSSwapBigToHostInt32((uint32_t)fa.cputype) : (uint32_t)fa.cputype;
		uint32_t cs = swap ? OSSwapBigToHostInt32((uint32_t)fa.cpusubtype) : (uint32_t)fa.cpusubtype;
		uint32_t mask = ~(uint32_t)CPU_SUBTYPE_MASK;
		if ((cpu_type_t)ct == mh->cputype && (cs & mask) == ((uint32_t)mh->cpusubtype & mask)) {
			uint64_t off = swap ? OSSwapBigToHostInt32(fa.offset) : fa.offset;
			uint64_t sz = swap ? OSSwapBigToHostInt32(fa.size) : fa.size;
			if (off > total_sz || sz > total_sz - off || sz < sizeof(struct mach_header_64))
				return -1;
			*base_out = off;
			*size_out = sz;
			return 0;
		}
	}
	return -1;
}

static int check_macho(const struct mach_header_64 *mh, const char *path)
{
	int f = 0, fd = open(path, O_RDONLY);
	if (fd < 0) { printf("FAIL open %s: %s\n", path, strerror(errno)); return 1; }
	struct stat st;
	if (fstat(fd, &st) < 0) {
		int saved_errno = errno;
		close(fd);
		printf("FAIL fstat %s: %s\n", path, strerror(saved_errno));
		return 1;
	}
	if (st.st_size < 0 || (uint64_t)st.st_size < sizeof(struct mach_header_64)) {
		close(fd);
		printf("FAIL short Mach-O file %s\n", path);
		return 1;
	}
	uint64_t base = 0, fsz = 0;
	if (select_slice(fd, (uint64_t)st.st_size, mh, &base, &fsz) != 0) {
		close(fd); printf("FAIL select Mach-O slice %s\n", path); return 1;
	}
	struct mach_header_64 fmh;
	if (read_exact_at(fd, &fmh, sizeof(fmh), base) != 0) {
		close(fd); printf("FAIL read Mach-O header %s\n", path); return 1;
	}
	if (mh->magic != MH_MAGIC_64 || fmh.magic != MH_MAGIC_64 ||
	    fmh.cputype != mh->cputype ||
	    fmh.ncmds != mh->ncmds || fmh.sizeofcmds != mh->sizeofcmds) {
		close(fd); printf("FAIL Mach-O header mismatch %s\n", path); return 1;
	}
	/* Unconditional sizeofcmds file-size bound. */
	if (mh->sizeofcmds > fsz - sizeof(struct mach_header_64)) {
		close(fd); printf("FAIL sizeofcmds exceeds file size (%u)\n", mh->sizeofcmds); return 1;
	}
	const uint8_t *cmds = (const uint8_t *)(mh + 1);
	uint32_t off = 0, id_n = 0, load_n = 0, forb_n = 0;
	uint32_t symtab_n = 0, dysym_n = 0, sig_n = 0, cf_n = 0, sys_n = 0;
	struct symtab_command symtab;
	struct dysymtab_command dysym;
	memset(&symtab, 0, sizeof(symtab));
	memset(&dysym, 0, sizeof(dysym));

	for (uint32_t i = 0; i < mh->ncmds; ++i) {
		if (sizeof(struct load_command) > mh->sizeofcmds - off) {
			printf("FAIL load command %u truncated\n", i); close(fd); return 1;
		}
		const struct load_command *lc = (const struct load_command *)(cmds + off);
		if (lc->cmdsize < sizeof(struct load_command) || (lc->cmdsize & 7u) != 0 ||
		    lc->cmdsize > mh->sizeofcmds - off) {
			printf("FAIL load command %u bad cmdsize=%u\n", i, lc->cmdsize); close(fd); return 1;
		}
		if (lc->cmd == LC_ID_DYLIB) {
			++id_n;
			int ok = (dylib_cmd_name(lc) != NULL);
			if (!ok) {
				printf("FAIL malformed LC_ID_DYLIB\n"); ++f;
			} else {
				const struct dylib_command *dc = (const struct dylib_command *)lc;
				if (dc->dylib.compatibility_version != EXPECTED_VER ||
				    dc->dylib.current_version != EXPECTED_VER) {
					printf("FAIL LC_ID_DYLIB versions 0x%x/0x%x\n",
					       dc->dylib.compatibility_version, dc->dylib.current_version);
					++f;
				}
			}
		} else if (lc->cmd == LC_LOAD_DYLIB) {
			++load_n;
			const char *dep = dylib_cmd_name(lc);
			if (dep == NULL) {
				printf("FAIL malformed LC_LOAD_DYLIB\n"); ++f;
			} else {
				size_t dlen = strlen(dep), slen = sizeof("/libSystem.B.dylib") - 1;
				if (strstr(dep, "/CoreFoundation.framework/") != NULL) {
					++cf_n;
				} else if (strcmp(dep, "libSystem.B.dylib") == 0 ||
					   (dlen >= slen && strcmp(dep + dlen - slen, "/libSystem.B.dylib") == 0)) {
					++sys_n;
				} else {
					printf("FAIL unexpected LC_LOAD_DYLIB: %s\n", dep); ++f;
				}
			}
		} else if (lc->cmd == LC_LOAD_WEAK_DYLIB || lc->cmd == LC_REEXPORT_DYLIB ||
			   lc->cmd == LC_LOAD_UPWARD_DYLIB || lc->cmd == LC_LAZY_LOAD_DYLIB) {
			++forb_n; printf("FAIL forbidden load command 0x%x\n", lc->cmd); ++f;
		} else if (lc->cmd == LC_SYMTAB) {
			++symtab_n;
			if (lc->cmdsize < sizeof(struct symtab_command)) { printf("FAIL malformed LC_SYMTAB\n"); ++f; }
			else memcpy(&symtab, lc, sizeof(symtab));
		} else if (lc->cmd == LC_DYSYMTAB) {
			++dysym_n;
			if (lc->cmdsize < sizeof(struct dysymtab_command)) { printf("FAIL malformed LC_DYSYMTAB\n"); ++f; }
			else memcpy(&dysym, lc, sizeof(dysym));
		} else if (lc->cmd == LC_CODE_SIGNATURE) {
			++sig_n;
			if (lc->cmdsize < sizeof(struct linkedit_data_command)) {
				printf("FAIL malformed LC_CODE_SIGNATURE\n"); ++f;
			} else {
				const struct linkedit_data_command *sc = (const struct linkedit_data_command *)lc;
				if (sc->datasize == 0 || sc->dataoff > fsz || sc->datasize > fsz - sc->dataoff) {
					printf("FAIL invalid LC_CODE_SIGNATURE range\n"); ++f;
				}
			}
		}
		off += lc->cmdsize;
	}
	if (off != mh->sizeofcmds) { printf("FAIL sizeofcmds trailing bytes (%u != %u)\n", off, mh->sizeofcmds); ++f; }
	if (id_n != 1) { printf("FAIL LC_ID_DYLIB count=%u\n", id_n); ++f; }
	if (load_n != 2 || cf_n != 1 || sys_n != 1) {
		printf("FAIL LC_LOAD_DYLIB count=%u cf=%u sys=%u\n", load_n, cf_n, sys_n); ++f;
	}
	if (forb_n != 0) { printf("FAIL forbidden load cmd count=%u\n", forb_n); ++f; }
	if (symtab_n != 1 || dysym_n != 1) { printf("FAIL symtab=%u dysymtab=%u\n", symtab_n, dysym_n); close(fd); return f + 1; }
	if (dysym.nextdefsym != EXPECTED_TOTAL) { printf("FAIL nextdefsym=%u\n", dysym.nextdefsym); ++f; }
	if (sig_n != 1) { printf("FAIL LC_CODE_SIGNATURE count=%u\n", sig_n); ++f; }

	if (dysym.iextdefsym > symtab.nsyms || dysym.nextdefsym > symtab.nsyms - dysym.iextdefsym ||
	    symtab.symoff > fsz || (uint64_t)symtab.nsyms > (fsz - symtab.symoff) / sizeof(struct nlist_64) ||
	    symtab.stroff > fsz || symtab.strsize > fsz - symtab.stroff) {
		printf("FAIL symtab/strtab out of bounds\n"); close(fd); return f + 1;
	}
	size_t ntab_bytes = (size_t)dysym.nextdefsym * sizeof(struct nlist_64);
	struct nlist_64 *ntab = (struct nlist_64 *)malloc(ntab_bytes);
	char *strtab = (char *)malloc(symtab.strsize);
	if (ntab == NULL || strtab == NULL) {
		printf("FAIL malloc symtab/strtab\n"); free(ntab); free(strtab); close(fd); return f + 1;
	}
	uint64_t ext_off = base + (uint64_t)symtab.symoff + (uint64_t)dysym.iextdefsym * sizeof(struct nlist_64);
	if (read_exact_at(fd, ntab, ntab_bytes, ext_off) != 0 ||
	    read_exact_at(fd, strtab, symtab.strsize, base + (uint64_t)symtab.stroff) != 0) {
		printf("FAIL read symtab/strtab\n"); free(ntab); free(strtab); close(fd); return f + 1;
	}
	uint8_t seen[EXPECTED_TOTAL];
	memset(seen, 0, sizeof(seen));
	for (uint32_t i = 0; i < dysym.nextdefsym; ++i) {
		uint8_t ntype = ntab[i].n_type & N_TYPE;
		if ((ntab[i].n_type & N_EXT) == 0 || ntype == N_UNDF || ntype == N_INDR) {
			printf("FAIL non-defined or indirect export at %u (n_type=0x%x)\n", i, ntab[i].n_type);
			++f; continue;
		}
		uint32_t sx = ntab[i].n_un.n_strx;
		if (sx >= symtab.strsize || strnlen(strtab + sx, symtab.strsize - sx) == symtab.strsize - sx) {
			printf("FAIL bad nlist strx at %u\n", i); ++f; continue;
		}
		if (match_expected_export(strtab + sx, seen) != 0) {
			printf("FAIL unexpected or duplicate export: %s\n", strtab + sx); ++f;
		}
	}
	for (size_t i = 0; i < EXPECTED_TOTAL; ++i) {
		if (!seen[i]) {
			const char *miss = (i < EXPECTED_CONSTS) ? k_consts[i].name : k_stubs[i - EXPECTED_CONSTS];
			printf("FAIL missing export: _%s\n", miss); ++f;
		}
	}
	free(ntab); free(strtab); close(fd);
	return f;
}

int main(void)
{
	int f = 0;
	const char *fw_path = "/System/Library/PrivateFrameworks/AppleCVA.framework/AppleCVA";
	(void)dlerror();
	void *h = dlopen(fw_path, RTLD_LAZY | RTLD_LOCAL);
	if (h == NULL) { printf("FAIL dlopen %s: %s\n", fw_path, dlerror()); return 1; }
	const struct mach_header_64 *mh = NULL;
	const char *img_name = NULL;
	for (uint32_t i = 0, count = _dyld_image_count(); i < count; ++i) {
		const char *n = _dyld_get_image_name(i);
		const struct mach_header *hdr = _dyld_get_image_header(i);
		if (n != NULL && hdr != NULL && strstr(n, "/AppleCVA.framework/") != NULL) {
			mh = (const struct mach_header_64 *)hdr;
			img_name = n;
			break;
		}
	}
	if (mh == NULL || img_name == NULL) {
		printf("FAIL AppleCVA image not found via dyld\n"); dlclose(h); return 1;
	}
	f += check_macho(mh, img_name);

	for (size_t i = 0; i < EXPECTED_CONSTS; ++i) {
		const void *sym = dlsym(h, k_consts[i].name);
		if (sym == NULL) { printf("FAIL dlsym %s\n", k_consts[i].name); ++f; continue; }
		CFStringRef val = *(const CFStringRef *)sym;
		if (val == NULL || CFGetTypeID(val) != CFStringGetTypeID()) {
			printf("FAIL type %s\n", k_consts[i].name); ++f; continue;
		}
		char buf[128];
		if (!CFStringGetCString(val, buf, sizeof(buf), kCFStringEncodingUTF8) ||
		    strcmp(buf, k_consts[i].val) != 0 ||
		    (size_t)CFStringGetLength(val) != strlen(k_consts[i].val)) {
			printf("FAIL value %s\n", k_consts[i].name); ++f;
		}
	}
	const void *eu_a = dlsym(h, "kCVA_tmrLADzZUFnL94QtJ4Eb9fgi");
	const void *eu_b = dlsym(h, "kCVA_wl3RU4qwZ9WJc4CWA4sqfmN4");
	const void *lm_a = dlsym(h, "kCVAFaceTrackingLiteFilterClientAccessibility_Landmarks");
	const void *lm_b = dlsym(h, "kCVAFaceTracking_GeometryLandmarks");
	if (eu_a == NULL || eu_b == NULL || eu_a == eu_b) { printf("FAIL dup addr e_u\n"); ++f; }
	if (lm_a == NULL || lm_b == NULL || lm_a == lm_b) { printf("FAIL dup addr landmarks\n"); ++f; }

	/* Calling _CVAFaceTrackingMaximumNumberOfTrackedFaces validates only the current
	 * GUESS stub and must be revisited if future probing shows it is a data global. */
	for (size_t i = 0; i < EXPECTED_STUBS; ++i) {
		const void *sym = dlsym(h, k_stubs[i]);
		if (sym == NULL) { printf("FAIL dlsym stub %s\n", k_stubs[i]); ++f; continue; }
		intptr_t (*fn)(void) = (intptr_t (*)(void))sym;
		intptr_t ret = fn();
		if (ret != 0) { printf("FAIL stub %s returned %" PRIdPTR "\n", k_stubs[i], ret); ++f; }
	}
	dlclose(h);
	if (f != 0) { printf("FAIL AppleCVA: %d failure(s)\n", f); return 1; }
	printf("PASS AppleCVA: 218 exports (185 CFStringRef, 33 GUESS stubs), versions 1002.101.0/1002.101.0, 2 deps ok\n");
	return 0;
}
