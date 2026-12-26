/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* Minimal clean-room pure-C stub for AppleCVA.framework.
 * Exports 185 verified CFStringRef constants and 33 unprobed GUESS stubs
 * returning 0. Pure C with CFSTR avoids linking libobjc.A.dylib. No logging
 * is emitted so no extra dependencies or stderr side effects are introduced. */

#include <CoreFoundation/CoreFoundation.h>
#include <stdint.h>

/* Probed CFStringRef constants (185; verbatim UTF-8 values). */

/* kCVAFaceTrackingLiteFilterClientAccessibility_* (12) */
const CFStringRef kCVAFaceTrackingLiteFilterClientAccessibility_ExpressionBrowsUp = CFSTR("browsUp");
const CFStringRef kCVAFaceTrackingLiteFilterClientAccessibility_ExpressionEyeBlink = CFSTR("eyeBlink");
const CFStringRef kCVAFaceTrackingLiteFilterClientAccessibility_ExpressionJawOpen = CFSTR("jawOpen");
const CFStringRef kCVAFaceTrackingLiteFilterClientAccessibility_ExpressionMouthPuckerCenter = CFSTR("mouthPuckerCenter");
const CFStringRef kCVAFaceTrackingLiteFilterClientAccessibility_ExpressionMouthPuckerLeft = CFSTR("mouthPuckerLeft");
const CFStringRef kCVAFaceTrackingLiteFilterClientAccessibility_ExpressionMouthPuckerRight = CFSTR("mouthPuckerRight");
const CFStringRef kCVAFaceTrackingLiteFilterClientAccessibility_ExpressionNoseSneer = CFSTR("noseSneer");
const CFStringRef kCVAFaceTrackingLiteFilterClientAccessibility_ExpressionSmile = CFSTR("smile");
const CFStringRef kCVAFaceTrackingLiteFilterClientAccessibility_ExpressionTongueOut = CFSTR("tongueOut");
const CFStringRef kCVAFaceTrackingLiteFilterClientAccessibility_Expressions = CFSTR("expressions");
const CFStringRef kCVAFaceTrackingLiteFilterClientAccessibility_LandmarkNoseBaseCenter = CFSTR("landmarkNoseBaseCenter");
const CFStringRef kCVAFaceTrackingLiteFilterClientAccessibility_Landmarks = CFSTR("landmarks");

/* kCVAFaceTrackingLiteFilter_* (3) */
const CFStringRef kCVAFaceTrackingLiteFilter_ClientData = CFSTR("lite_clientdata");
const CFStringRef kCVAFaceTrackingLiteFilter_ClientDataAccessibility = CFSTR("lite_clientdata_accessibility");
const CFStringRef kCVAFaceTrackingLiteFilter_SharedData = CFSTR("lite_shareddata");

/* kCVAFaceTracking_* (127) */
const CFStringRef kCVAFaceTracking_AddDebugInfo = CFSTR("add_debug");
const CFStringRef kCVAFaceTracking_AddIdentityModelUUID = CFSTR("add_identity_model_uuid");
const CFStringRef kCVAFaceTracking_AddKeyPoints = CFSTR("add_keypoints");
const CFStringRef kCVAFaceTracking_AddMesh = CFSTR("add_mesh");
const CFStringRef kCVAFaceTracking_Animation = CFSTR("animation");
const CFStringRef kCVAFaceTracking_AnimationBlendshapes = CFSTR("blendshapes");
const CFStringRef kCVAFaceTracking_AnimationGaze = CFSTR("gaze");
const CFStringRef kCVAFaceTracking_AnimationLeftEyePitch = CFSTR("left_eye_pitch");
const CFStringRef kCVAFaceTracking_AnimationLeftEyeYaw = CFSTR("left_eye_yaw");
const CFStringRef kCVAFaceTracking_AnimationRightEyePitch = CFSTR("right_eye_pitch");
const CFStringRef kCVAFaceTracking_AnimationRightEyeYaw = CFSTR("right_eye_yaw");
const CFStringRef kCVAFaceTracking_AnimationStudioBlinkLeftEye = CFSTR("studio_blink_left");
const CFStringRef kCVAFaceTracking_AnimationStudioBlinkRightEye = CFSTR("studio_blink_right");
const CFStringRef kCVAFaceTracking_AnimationTongueOut = CFSTR("tongue_out");
const CFStringRef kCVAFaceTracking_AnimationVirtualBlinkLeftEye = CFSTR("virtual_blink_left");
const CFStringRef kCVAFaceTracking_AnimationVirtualBlinkRightEye = CFSTR("virtual_blink_right");
const CFStringRef kCVAFaceTracking_BlendshapeActivations = CFSTR("blendshape_activations");
const CFStringRef kCVAFaceTracking_BlendshapeNames = CFSTR("blendshape_names");
const CFStringRef kCVAFaceTracking_Callback = CFSTR("callback");
const CFStringRef kCVAFaceTracking_CameraColor = CFSTR("rgb_camera");
const CFStringRef kCVAFaceTracking_CameraDepth = CFSTR("depth_camera");
const CFStringRef kCVAFaceTracking_ClearTrackedFaces = CFSTR("clear_faces");
const CFStringRef kCVAFaceTracking_Color = CFSTR("rgb");
const CFStringRef kCVAFaceTracking_ColorMetaData = CFSTR("RgbMetadata");
const CFStringRef kCVAFaceTracking_ColorOnly = CFSTR("rgb_only");
const CFStringRef kCVAFaceTracking_Confidence = CFSTR("confidence");
const CFStringRef kCVAFaceTracking_ConfidenceLevel = CFSTR("confidence_level");
const CFStringRef kCVAFaceTracking_CustomResourceDir = CFSTR("custom_resource_dir");
const CFStringRef kCVAFaceTracking_DataFailure = CFSTR("data_failure");
const CFStringRef kCVAFaceTracking_DataFailureImageTooDark = CFSTR("image_too_dark");
const CFStringRef kCVAFaceTracking_DataFailureSensorCovered = CFSTR("sensor_covered");
const CFStringRef kCVAFaceTracking_DataFailureTimestampGap = CFSTR("timestamp_gap");
const CFStringRef kCVAFaceTracking_DataFailureTrackedFacesCleared = CFSTR("faces_cleared");
const CFStringRef kCVAFaceTracking_DebugFaceprintSnapshot = CFSTR("faceprint_snapshot_coefficients");
const CFStringRef kCVAFaceTracking_DebugIdentitySnapshot = CFSTR("identity_snapshot_coefficients");
const CFStringRef kCVAFaceTracking_DebugInfo = CFSTR("debug");
const CFStringRef kCVAFaceTracking_DebugInitialBoundingBox = CFSTR("inital_bounding_box"); /* verbatim typo */
const CFStringRef kCVAFaceTracking_DebugLandmarks = CFSTR("initial_landmarks");
const CFStringRef kCVAFaceTracking_DebugRGBCrop = CFSTR("rgb_crop");
const CFStringRef kCVAFaceTracking_DebugRecognitionFrameworkVersion = CFSTR("recognition_framework_version");
const CFStringRef kCVAFaceTracking_Depth = CFSTR("depth");
const CFStringRef kCVAFaceTracking_DepthMetaData = CFSTR("depth_meta_data");
const CFStringRef kCVAFaceTracking_DepthSource = CFSTR("depth_source");
const CFStringRef kCVAFaceTracking_DepthSource_Pearl = CFSTR("depth_source_pearl");
const CFStringRef kCVAFaceTracking_DepthSource_SMPRaw = CFSTR("depth_source_smpraw");
const CFStringRef kCVAFaceTracking_DepthUnit = CFSTR("depth_unit");
const CFStringRef kCVAFaceTracking_DetectedFaceAngleInfoRoll = CFSTR("AngleInfoRoll");
const CFStringRef kCVAFaceTracking_DetectedFaceFaceID = CFSTR("FaceID");
const CFStringRef kCVAFaceTracking_DetectedFaceRect = CFSTR("Rect");
const CFStringRef kCVAFaceTracking_DetectedFacesArray = CFSTR("DetectedFacesArray");
const CFStringRef kCVAFaceTracking_Deterministic = CFSTR("deterministic");
const CFStringRef kCVAFaceTracking_DisparityInvalidValue = CFSTR("disparity_invalid_value");
const CFStringRef kCVAFaceTracking_DisparityNormalizationMultiplier = CFSTR("disparity_normalization_multiplier");
const CFStringRef kCVAFaceTracking_DisparityNormalizationOffset = CFSTR("disparity_normalization_offset");
const CFStringRef kCVAFaceTracking_ExceededDefaultThresholdsMask = CFSTR("exceeded_default_thresholds_mask");
const CFStringRef kCVAFaceTracking_ExposureTime = CFSTR("ExposureTime");
const CFStringRef kCVAFaceTracking_Extrinsics = CFSTR("extrinsics");
const CFStringRef kCVAFaceTracking_FaceID = CFSTR("face_id");
const CFStringRef kCVAFaceTracking_FailureType = CFSTR("failure_type");
const CFStringRef kCVAFaceTracking_FittingEnabled = CFSTR("fittingEnabled");
const CFStringRef kCVAFaceTracking_ForceCPU = CFSTR("force_cpu");
const CFStringRef kCVAFaceTracking_Geometry = CFSTR("geometry");
const CFStringRef kCVAFaceTracking_GeometryKeyPoints = CFSTR("keypoints");
const CFStringRef kCVAFaceTracking_GeometryKeyPointsModelVersion = CFSTR("keypoints_model_version");
const CFStringRef kCVAFaceTracking_GeometryLandmarks = CFSTR("landmarks");
const CFStringRef kCVAFaceTracking_GeometryLeftEye = CFSTR("left_eye");
const CFStringRef kCVAFaceTracking_GeometryLeftInfraorbital = CFSTR("infraorbital_left");
const CFStringRef kCVAFaceTracking_GeometryLeftTragion = CFSTR("tragion_left");
const CFStringRef kCVAFaceTracking_GeometryRightEye = CFSTR("right_eye");
const CFStringRef kCVAFaceTracking_GeometryRightInfraorbital = CFSTR("infraorbital_right");
const CFStringRef kCVAFaceTracking_GeometryRightTragion = CFSTR("tragion_right");
const CFStringRef kCVAFaceTracking_GeometryVertices = CFSTR("vertices");
const CFStringRef kCVAFaceTracking_HoleFilledMesh = CFSTR("hole_filled_mesh");
const CFStringRef kCVAFaceTracking_ISPProcessingSession = CFSTR("isp_processing_session");
const CFStringRef kCVAFaceTracking_Identity = CFSTR("identity_coefficients");
const CFStringRef kCVAFaceTracking_IdentityModelUUID = CFSTR("identity_model_uuid");
const CFStringRef kCVAFaceTracking_Intrinsics = CFSTR("intrinsics");
const CFStringRef kCVAFaceTracking_LandmarkCoordinateIds = CFSTR("landmark_coordinate_ids");
const CFStringRef kCVAFaceTracking_LandmarkCoordinateWeights = CFSTR("landmark_coordinate_weights");
const CFStringRef kCVAFaceTracking_LandmarkCoordinates = CFSTR("landmark_coordinates");
const CFStringRef kCVAFaceTracking_LandmarkNames = CFSTR("landmark_names");
const CFStringRef kCVAFaceTracking_LegacyBlendshapeNames = CFSTR("legacy_blendshape_names");
const CFStringRef kCVAFaceTracking_LuxLevel = CFSTR("LuxLevel");
const CFStringRef kCVAFaceTracking_MaxAngleDegrees = CFSTR("max_angle_degrees");
const CFStringRef kCVAFaceTracking_Mesh = CFSTR("mesh");
const CFStringRef kCVAFaceTracking_MeshQuadIndices = CFSTR("mesh_quad_indices");
const CFStringRef kCVAFaceTracking_MeshTexcoords = CFSTR("mesh_texcoords");
const CFStringRef kCVAFaceTracking_MeshTriIndices = CFSTR("mesh_tri_indices");
const CFStringRef kCVAFaceTracking_MeshVertices = CFSTR("mesh_vertices");
const CFStringRef kCVAFaceTracking_Meta = CFSTR("meta");
const CFStringRef kCVAFaceTracking_MetaVersion = CFSTR("version");
const CFStringRef kCVAFaceTracking_NetworkFailureThresholdMultiplier = CFSTR("network_failure_threshold_multiplier");
const CFStringRef kCVAFaceTracking_NormalizedDisparity = CFSTR("normalized_disparity");
const CFStringRef kCVAFaceTracking_NumTrackedFaces = CFSTR("num_tracked_faces");
const CFStringRef kCVAFaceTracking_Pose = CFSTR("pose");
const CFStringRef kCVAFaceTracking_PoseRefinementHeadScale = CFSTR("head_scale");
const CFStringRef kCVAFaceTracking_PostProcessingBlendshapeBrowMultiplier = CFSTR("postprocessing_blendshape_brow_multiplier");
const CFStringRef kCVAFaceTracking_PostProcessingBlendshapeEyeMultiplier = CFSTR("postprocessing_blendshape_eye_multiplier");
const CFStringRef kCVAFaceTracking_PostProcessingBlendshapeMouthMultiplier = CFSTR("postprocessing_blendshape_mouth_multiplier");
const CFStringRef kCVAFaceTracking_PostProcessingBlendshapeStd = CFSTR("postprocessing_blendshape_std");
const CFStringRef kCVAFaceTracking_PostProcessingKernelSize = CFSTR("postprocessing_kernel_size");
const CFStringRef kCVAFaceTracking_PostProcessingRotationStd = CFSTR("postprocessing_rotation_std");
const CFStringRef kCVAFaceTracking_PostProcessingTimeStd = CFSTR("postprocessing_time_std");
const CFStringRef kCVAFaceTracking_PostProcessingTranslationStd = CFSTR("postprocessing_translation_std");
const CFStringRef kCVAFaceTracking_RawData = CFSTR("raw_data");
const CFStringRef kCVAFaceTracking_RecognitionMaxAngleDegrees = CFSTR("recognition_max_angle_degrees");
const CFStringRef kCVAFaceTracking_RecognitionPrereqFailureType = CFSTR("recognition_prereq_failure_type");
const CFStringRef kCVAFaceTracking_RecognitionPreviousIDs = CFSTR("recognition_previous_ids");
const CFStringRef kCVAFaceTracking_RecognitionUpdatePeriod = CFSTR("recognition_update_period");
const CFStringRef kCVAFaceTracking_RefinePose = CFSTR("refine_pose");
const CFStringRef kCVAFaceTracking_RobustTongue = CFSTR("robust_tongue");
const CFStringRef kCVAFaceTracking_Rotation = CFSTR("rotation");
const CFStringRef kCVAFaceTracking_SeparateThreadGroup = CFSTR("thread_separate_group");
const CFStringRef kCVAFaceTracking_SetCameraDepthFromColor = CFSTR("set_camera_depth_from_rgb");
const CFStringRef kCVAFaceTracking_SmoothData = CFSTR("smooth_data");
const CFStringRef kCVAFaceTracking_StructuredLightOccluded = CFSTR("structured_light_occluded");
const CFStringRef kCVAFaceTracking_ThreadPolicy = CFSTR("thread_policy");
const CFStringRef kCVAFaceTracking_ThreadPriority = CFSTR("thread_priority");
const CFStringRef kCVAFaceTracking_Timestamp = CFSTR("timestamp");
const CFStringRef kCVAFaceTracking_TotalGain = CFSTR("TotalGain");
const CFStringRef kCVAFaceTracking_TrackedFacesArray = CFSTR("tracked_faces");
const CFStringRef kCVAFaceTracking_TrackingFailureFieldOfViewModifier = CFSTR("failure_fov_modifier");
const CFStringRef kCVAFaceTracking_Translation = CFSTR("translation");
const CFStringRef kCVAFaceTracking_TriangulatedMesh = CFSTR("triangulated_mesh");
const CFStringRef kCVAFaceTracking_UseFaceDetector = CFSTR("use_face_detector");
const CFStringRef kCVAFaceTracking_UseRecognition = CFSTR("use_recognition");
const CFStringRef kCVAFaceTracking_UseTongue = CFSTR("use_tongue");

/* kCVA_* obfuscated (43) */
const CFStringRef kCVA_aZUZUIKi1SJ7vFd5h8tqxqYH = CFSTR("e_e");
const CFStringRef kCVA_djFOfwkPKZLtBeTcoU4KH4u1 = CFSTR("e_d");
const CFStringRef kCVA_n9SpNhl1ZjIEV72xycCXDkSP_0 = CFSTR("e_u0");
const CFStringRef kCVA_n9SpNhl1ZjIEV72xycCXDkSP_1 = CFSTR("e_u1");
const CFStringRef kCVA_n9SpNhl1ZjIEV72xycCXDkSP_10 = CFSTR("e_u10");
const CFStringRef kCVA_n9SpNhl1ZjIEV72xycCXDkSP_11 = CFSTR("e_u11");
const CFStringRef kCVA_n9SpNhl1ZjIEV72xycCXDkSP_12 = CFSTR("e_u12");
const CFStringRef kCVA_n9SpNhl1ZjIEV72xycCXDkSP_13 = CFSTR("e_u13");
const CFStringRef kCVA_n9SpNhl1ZjIEV72xycCXDkSP_14 = CFSTR("e_u14");
const CFStringRef kCVA_n9SpNhl1ZjIEV72xycCXDkSP_15 = CFSTR("e_u15");
const CFStringRef kCVA_n9SpNhl1ZjIEV72xycCXDkSP_16 = CFSTR("e_u16");
const CFStringRef kCVA_n9SpNhl1ZjIEV72xycCXDkSP_17 = CFSTR("e_u17");
const CFStringRef kCVA_n9SpNhl1ZjIEV72xycCXDkSP_18 = CFSTR("e_u18");
const CFStringRef kCVA_n9SpNhl1ZjIEV72xycCXDkSP_19 = CFSTR("e_u19");
const CFStringRef kCVA_n9SpNhl1ZjIEV72xycCXDkSP_2 = CFSTR("e_u2");
const CFStringRef kCVA_n9SpNhl1ZjIEV72xycCXDkSP_3 = CFSTR("e_u3");
const CFStringRef kCVA_n9SpNhl1ZjIEV72xycCXDkSP_4 = CFSTR("e_u4");
const CFStringRef kCVA_n9SpNhl1ZjIEV72xycCXDkSP_5 = CFSTR("e_u5");
const CFStringRef kCVA_n9SpNhl1ZjIEV72xycCXDkSP_6 = CFSTR("e_u6");
const CFStringRef kCVA_n9SpNhl1ZjIEV72xycCXDkSP_7 = CFSTR("e_u7");
const CFStringRef kCVA_n9SpNhl1ZjIEV72xycCXDkSP_8 = CFSTR("e_u8");
const CFStringRef kCVA_n9SpNhl1ZjIEV72xycCXDkSP_9 = CFSTR("e_u9");
const CFStringRef kCVA_smaCIWvZLZm3xF2T6BixNtj6_0 = CFSTR("e_k0");
const CFStringRef kCVA_smaCIWvZLZm3xF2T6BixNtj6_1 = CFSTR("e_k1");
const CFStringRef kCVA_smaCIWvZLZm3xF2T6BixNtj6_2 = CFSTR("e_k2");
const CFStringRef kCVA_smaCIWvZLZm3xF2T6BixNtj6_3 = CFSTR("e_k3");
const CFStringRef kCVA_smaCIWvZLZm3xF2T6BixNtj6_4 = CFSTR("e_k4");
const CFStringRef kCVA_smaCIWvZLZm3xF2T6BixNtj6_5 = CFSTR("e_k5");
const CFStringRef kCVA_smaCIWvZLZm3xF2T6BixNtj6_6 = CFSTR("e_k6");
const CFStringRef kCVA_smaCIWvZLZm3xF2T6BixNtj6_7 = CFSTR("e_k7");
const CFStringRef kCVA_tmrLADzZUFnL94QtJ4Eb9fgi = CFSTR("e_u");
const CFStringRef kCVA_wiynFaZQYeLg1fqOn2pZOXAG = CFSTR("e_k");
const CFStringRef kCVA_wl3RU4qwZ9WJc4CWA4sqfmN4 = CFSTR("e_u");
const CFStringRef kCVA_wxhFo3gWXB27xJ3OSacmO9bj_0 = CFSTR("e_e0");
const CFStringRef kCVA_wxhFo3gWXB27xJ3OSacmO9bj_1 = CFSTR("e_e1");
const CFStringRef kCVA_wxhFo3gWXB27xJ3OSacmO9bj_2 = CFSTR("e_e2");
const CFStringRef kCVA_wxhFo3gWXB27xJ3OSacmO9bj_3 = CFSTR("e_e3");
const CFStringRef kCVA_wxhFo3gWXB27xJ3OSacmO9bj_4 = CFSTR("e_e4");
const CFStringRef kCVA_wxhFo3gWXB27xJ3OSacmO9bj_5 = CFSTR("e_e5");
const CFStringRef kCVA_wxhFo3gWXB27xJ3OSacmO9bj_6 = CFSTR("e_e6");
const CFStringRef kCVA_wxhFo3gWXB27xJ3OSacmO9bj_7 = CFSTR("e_e7");
const CFStringRef kCVA_wxhFo3gWXB27xJ3OSacmO9bj_8 = CFSTR("e_e8");
const CFStringRef kCVA_wxhFo3gWXB27xJ3OSacmO9bj_9 = CFSTR("e_e9");

/* GUESS: 33 unprobed exports by elimination from the 218-name export list.
 * Exact kinds, parameter counts/types, and return semantics are unknown.
 * Returning intptr_t 0 zeroes the return register on LP64/ILP32 without
 * touching caller arguments; callers may interpret 0 as success (noErr),
 * NULL (Create/Copy), _kCFRuntimeNotATypeID (GetTypeID), or version 0. */

/* Core (8) */
intptr_t CVAFaceTrackingCopySemantics(void) { return 0; }
intptr_t CVAFaceTrackingCreate(void) { return 0; }
intptr_t CVAFaceTrackingGetAPIVersion(void) { return 0; }
intptr_t CVAFaceTrackingGetErrorDescription(void) { return 0; }
intptr_t CVAFaceTrackingGetTypeID(void) { return 0; }
/* GUESS: ambiguous function vs data global (no verb, no k prefix); revisit if read as data. */
intptr_t CVAFaceTrackingMaximumNumberOfTrackedFaces(void) { return 0; }
intptr_t CVAFaceTrackingPostProcessRecordingExt(void) { return 0; }
intptr_t CVAFaceTrackingProcess(void) { return 0; }

/* Lite (13) */
intptr_t CVAFaceTrackingLiteCreate(void) { return 0; }
intptr_t CVAFaceTrackingLiteGetAPIVersion(void) { return 0; }
intptr_t CVAFaceTrackingLiteGetCreateOptionsForFeatures(void) { return 0; }
intptr_t CVAFaceTrackingLiteGetDefaultCreateOptions(void) { return 0; }
intptr_t CVAFaceTrackingLiteGetOpaqueOutput(void) { return 0; }
intptr_t CVAFaceTrackingLiteGetTypeID(void) { return 0; }
intptr_t CVAFaceTrackingLiteProcess(void) { return 0; }
intptr_t CVAFaceTrackingLiteProcessSecondary(void) { return 0; }
intptr_t CVAFaceTrackingLiteSetColorImage(void) { return 0; }
intptr_t CVAFaceTrackingLiteSetColorImageWithDistortion(void) { return 0; }
intptr_t CVAFaceTrackingLiteSetDetectedFaces(void) { return 0; }
intptr_t CVAFaceTrackingLiteSetLuxLevel(void) { return 0; }
intptr_t CVAFaceTrackingLiteSetTimestamp(void) { return 0; }

/* LiteFilter (7) */
intptr_t CVAFaceTrackingLiteFilterCopyDecodedOutput(void) { return 0; }
intptr_t CVAFaceTrackingLiteFilterCreate(void) { return 0; }
intptr_t CVAFaceTrackingLiteFilterGetAPIVersion(void) { return 0; }
intptr_t CVAFaceTrackingLiteFilterGetOutput(void) { return 0; }
intptr_t CVAFaceTrackingLiteFilterGetTypeID(void) { return 0; }
intptr_t CVAFaceTrackingLiteFilterProcess(void) { return 0; }
intptr_t CVAFaceTrackingLiteFilterProcessVanilla(void) { return 0; }

/* LiteFilterClientAccessibility (5) */
intptr_t CVAFaceTrackingLiteFilterClientAccessibilityCopyDecodedOutput(void) { return 0; }
intptr_t CVAFaceTrackingLiteFilterClientAccessibilityCreate(void) { return 0; }
intptr_t CVAFaceTrackingLiteFilterClientAccessibilityGetAPIVersion(void) { return 0; }
intptr_t CVAFaceTrackingLiteFilterClientAccessibilityGetTypeID(void) { return 0; }
intptr_t CVAFaceTrackingLiteFilterClientAccessibilityProcess(void) { return 0; }
