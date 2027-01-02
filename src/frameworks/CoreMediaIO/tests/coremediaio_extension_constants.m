/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// Checks that every constant added in CMIOExtensionConstants.m is exported with the value
// a guest probe of the system CoreMediaIO reported.

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

static const struct { const char *name, *value; } expected[] = {
    {"CMIOExtensionInfoDictionaryKey", "CMIOExtension"},
    {"CMIOExtensionMachServiceNameKey", "CMIOExtensionMachServiceName"},
    {"CMIOExtensionPropertyClientObservingSystemPreferredDevice", "CMIOExtensionPropertyClientObservingSystemPreferredDevice"},
    {"CMIOExtensionPropertyClientStreamingFromDALDevice", "CMIOExtensionPropertyClientStreamingFromDALDevice"},
    {"CMIOExtensionPropertyDeviceCanBeDefaultInputDevice", "CMIOExtensionPropertyDeviceCanBeDefaultInputDevice"},
    {"CMIOExtensionPropertyDeviceCanBeDefaultOutputDevice", "CMIOExtensionPropertyDeviceCanBeDefaultOutputDevice"},
    {"CMIOExtensionPropertyDeviceCinematicFramingDualStream", "4cc_cfds_glob_0000"},
    {"CMIOExtensionPropertyDeviceCompanionDeskcamDeviceUUID", "CMIOExtensionPropertyDeviceCompanionDeskcamDeviceUUID"},
    {"CMIOExtensionPropertyDeviceDockedTrackingActive", "DockedTrackingActive"},
    {"CMIOExtensionPropertyDeviceIsSuspended", "CMIOExtensionPropertyDeviceIsSuspended"},
    {"CMIOExtensionPropertyDeviceLatency", "CMIOExtensionPropertyDeviceLatency"},
    {"CMIOExtensionPropertyDeviceLinkedCoreAudioDeviceUID", "CMIOExtensionPropertyDeviceLinkedCoreAudioDeviceUID"},
    {"CMIOExtensionPropertyDeviceManufacturer", "4cc_lmak_glob_0000"},
    {"CMIOExtensionPropertyDeviceModel", "CMIOExtensionPropertyDeviceModel"},
    {"CMIOExtensionPropertyDeviceNameNonLocalized", "4cc_namr_glob_0000"},
    {"CMIOExtensionPropertyDeviceSpecialDeviceType", "CMIOExtensionPropertyDeviceSpecialDeviceType"},
    {"CMIOExtensionPropertyDeviceTransportType", "CMIOExtensionPropertyDeviceTransportType"},
    {"CMIOExtensionPropertyProviderManufacturer", "CMIOExtensionPropertyProviderManufacturer"},
    {"CMIOExtensionPropertyProviderName", "CMIOExtensionPropertyProviderName"},
    {"CMIOExtensionPropertyStreamActiveFormatIndex", "CMIOExtensionPropertyStreamActiveFormatIndex"},
    {"CMIOExtensionPropertyStreamAsyncStillCaptureConfigurations", "AsyncStillCaptureConfigurations"},
    {"CMIOExtensionPropertyStreamAsyncStillCaptureEnabled", "AsyncStillCaptureEnabled"},
    {"CMIOExtensionPropertyStreamBackgroundReplacementActive", "BackgroundReplacementActive"},
    {"CMIOExtensionPropertyStreamBackgroundReplacementEnabled", "BackgroundReplacementEnabled"},
    {"CMIOExtensionPropertyStreamBackgroundReplacementPixelBuffer", "BackgroundReplacementPixelBuffer"},
    {"CMIOExtensionPropertyStreamCatBodyDetectionEnabled", "CatBodyDetectionEnabled"},
    {"CMIOExtensionPropertyStreamCatHeadDetectionEnabled", "CatHeadDetectionEnabled"},
    {"CMIOExtensionPropertyStreamCenterStageFramingMode", "4cc_cffm_glob_0000"},
    {"CMIOExtensionPropertyStreamCenterStageRectOfInterest", "4cc_cfri_glob_0000"},
    {"CMIOExtensionPropertyStreamCinematicFramingActive", "4cc_cfac_glob_0000"},
    {"CMIOExtensionPropertyStreamDeskViewCameraZoomFactor", "DeskViewCameraZoomFactor"},
    {"CMIOExtensionPropertyStreamDeviceHasUltraWideCamera", "DeviceHasUltraWideCamera"},
    {"CMIOExtensionPropertyStreamDeviceHasWideCamera", "DeviceHasWideCamera"},
    {"CMIOExtensionPropertyStreamDogBodyDetectionEnabled", "DogBodyDetectionEnabled"},
    {"CMIOExtensionPropertyStreamDogHeadDetectionEnabled", "DogHeadDetectionEnabled"},
    {"CMIOExtensionPropertyStreamFaceDetectionEnabled", "FaceDetectionEnabled"},
    {"CMIOExtensionPropertyStreamFaceTrackingEnabled", "FaceTrackingEnabled"},
    {"CMIOExtensionPropertyStreamFaceTrackingFailureFieldOfViewModifier", "FaceTrackingFailureFieldOfViewModifier"},
    {"CMIOExtensionPropertyStreamFaceTrackingMaxFaces", "FaceTrackingMaxFaces"},
    {"CMIOExtensionPropertyStreamFaceTrackingNetworkFailureThresholdMultiplier", "FaceTrackingNetworkFailureThresholdMultiplier"},
    {"CMIOExtensionPropertyStreamFlashSupported", "Flash"},
    {"CMIOExtensionPropertyStreamFrameDuration", "CMIOExtensionPropertyStreamFrameDuration"},
    {"CMIOExtensionPropertyStreamGesturesEnabled", "GesturesEnabled"},
    {"CMIOExtensionPropertyStreamHumanBodyDetectionEnabled", "HumanBodyDetectionEnabled"},
    {"CMIOExtensionPropertyStreamHumanFullBodyDetectionEnabled", "HumanFullBodyDetectionEnabled"},
    {"CMIOExtensionPropertyStreamHumanHandDetectionEnabled", "HumanHandDetectionEnabled"},
    {"CMIOExtensionPropertyStreamHumanHeadDetectionEnabled", "HumanHeadDetectionEnabled"},
    {"CMIOExtensionPropertyStreamInputBufferQueueSize", "CMIOExtensionPropertyStreamInputBufferQueueSize"},
    {"CMIOExtensionPropertyStreamLatency", "CMIOExtensionPropertyStreamLatency"},
    {"CMIOExtensionPropertyStreamManualFramingDeviceType", "ManualFramingDeviceType"},
    {"CMIOExtensionPropertyStreamManualFramingSupported", "ManualFramingSupported"},
    {"CMIOExtensionPropertyStreamMaxFrameDuration", "CMIOExtensionPropertyStreamMaxFrameDuration"},
    {"CMIOExtensionPropertyStreamOverheadCameraMode", "OverheadCameraMode"},
    {"CMIOExtensionPropertyStreamPanWithTranslation", "PanWithTranslation"},
    {"CMIOExtensionPropertyStreamPerFrameExifDataEnabled", "PerFrameExifDataEnabled"},
    {"CMIOExtensionPropertyStreamPortraitEffectActive", "PortraitEffectActive"},
    {"CMIOExtensionPropertyStreamPortraitEffectAperture", "PortraitEffectAperture"},
    {"CMIOExtensionPropertyStreamPortraitEffectEnabled", "PortraitEffectEnabled"},
    {"CMIOExtensionPropertyStreamReactionEffectsActive", "ReactionEffectsActive"},
    {"CMIOExtensionPropertyStreamReactionEffectsEnabled", "ReactionEffectsEnabled"},
    {"CMIOExtensionPropertyStreamReactionsInProgress", "ReactionsInProgress"},
    {"CMIOExtensionPropertyStreamSalientObjectDetectionEnabled", "SalientObjectDetectionEnabled"},
    {"CMIOExtensionPropertyStreamSinkBufferQueueSize", "CMIOExtensionPropertyStreamSinkBufferQueueSize"},
    {"CMIOExtensionPropertyStreamSinkBufferUnderrunCount", "CMIOExtensionPropertyStreamSinkBufferUnderrunCount"},
    {"CMIOExtensionPropertyStreamSinkBuffersRequiredForStartup", "CMIOExtensionPropertyStreamSinkBuffersRequiredForStartup"},
    {"CMIOExtensionPropertyStreamSinkEndOfData", "CMIOExtensionPropertyStreamSinkEndOfData"},
    {"CMIOExtensionPropertyStreamStartPanningAtPoint", "StartPanningAtPoint"},
    {"CMIOExtensionPropertyStreamStudioLightingActive", "StudioLightingActive"},
    {"CMIOExtensionPropertyStreamStudioLightingEnabled", "StudioLightingEnabled"},
    {"CMIOExtensionPropertyStreamStudioLightingIntensity", "StudioLightingIntensity"},
    {"CMIOExtensionPropertyStreamSuppressVideoEffects", "SuppressVideoEffects"},
    {"CMIOExtensionPropertyStreamSuppressedGesture", "SuppressedGesture"},
    {"CMIOExtensionPropertyStreamSuppressedGesturesEnabled", "SuppressedGesturesEnabled"},
    {"CMIOExtensionPropertyStreamZoom", "VideoZoomFactor"},
    {"CMIOExtensionPropertyStreamZoomFactorConstantsByManualFramingDeviceType", "ZoomFactorConstantsByManualFramingDeviceType"},
    {"CMIOExtensionPropertyStreamZoomUsingRamp", "VideoZoomUsingRamp"},
    {"kCMIOAsyncStillImageConfigurationsKey_MaxPhotoQualityPrioritization", "MaxPhotoQualityPrioritization"},
    {"kCMIOAsyncStillImageOptionsKey_CompressedFormat", "CompressedFormat"},
    {"kCMIOAsyncStillImageOptionsKey_FlashMode", "FlashMode"},
    {"kCMIOAsyncStillImageOptionsKey_HighResolutionCapture", "HighResolutionCapture"},
    {"kCMIOAsyncStillImageOptionsKey_MaxPhotoDimensionsHeight", "MaxPhotoDimensionsHeight"},
    {"kCMIOAsyncStillImageOptionsKey_MaxPhotoDimensionsWidth", "MaxPhotoDimensionsWidth"},
    {"kCMIOAsyncStillImageOptionsKey_PhotoQualityPrioritization", "PhotoQualityPrioritization"},
    {"kCMIOBlockBufferAttachmentKey_CVPixelBufferReference", "com.apple.cmio.block_buffer_attachment.cv_pixel_buffer_reference"},
    {"kCMIOExtensionAsyncStillImageConfigurationsKey_MaxPhotoQualityPrioritization", "MaxPhotoQualityPrioritization"},
    {"kCMIOExtensionAsyncStillImageOptionsKey_CompressedFormat", "CompressedFormat"},
    {"kCMIOExtensionAsyncStillImageOptionsKey_FlashMode", "FlashMode"},
    {"kCMIOExtensionAsyncStillImageOptionsKey_HighResolutionCapture", "HighResolutionCapture"},
    {"kCMIOExtensionAsyncStillImageOptionsKey_MaxPhotoDimensionsHeight", "MaxPhotoDimensionsHeight"},
    {"kCMIOExtensionAsyncStillImageOptionsKey_MaxPhotoDimensionsWidth", "MaxPhotoDimensionsWidth"},
    {"kCMIOExtensionAsyncStillImageOptionsKey_PhotoQualityPrioritization", "PhotoQualityPrioritization"},
    {"kCMIOFileWritingOptionsKey_AudioChunkBlockSize", "com.apple.cmio.unit.file_writing_options.audio_chunk_block_size"},
    {"kCMIOFileWritingOptionsKey_AudioChunkDuration", "com.apple.cmio.unit.file_writing_options.audio_chunk_duration"},
    {"kCMIOFileWritingOptionsKey_AudioEnabled", "com.apple.cmio.unit.file_writing_options.audio_enabled"},
    {"kCMIOFileWritingOptionsKey_AudioFileType", "com.apple.cmio.unit.file_writing_options.audio_file_type"},
    {"kCMIOFileWritingOptionsKey_AudioID3Metadata", "com.apple.cmio.unit.file_writing_options.audio_ID3_metadata"},
    {"kCMIOFileWritingOptionsKey_AudioMetadata", "com.apple.cmio.unit.file_writing_options.audio_metadata"},
    {"kCMIOFileWritingOptionsKey_ClosedCaptionsChunkBlockSize", "com.apple.cmio.unit.file_writing_options.closedcaptions_chunk_block_size"},
    {"kCMIOFileWritingOptionsKey_ClosedCaptionsChunkDuration", "com.apple.cmio.unit.file_writing_options.closedcaptions_chunk_duration"},
    {"kCMIOFileWritingOptionsKey_ClosedCaptionsEnabled", "com.apple.cmio.unit.file_writing_options.closedcaptions_enabled"},
    {"kCMIOFileWritingOptionsKey_ClosedCaptionsMetadata", "com.apple.cmio.unit.file_writing_options.closedcaptions_metadata"},
    {"kCMIOFileWritingOptionsKey_FileCompletionCallback", "com.apple.cmio.unit.file_writing_options.file_completion_callback"},
    {"kCMIOFileWritingOptionsKey_FileOptimizationEnabled", "com.apple.cmio.unit.file_writing_options.file_optimization_enabled"},
    {"kCMIOFileWritingOptionsKey_FragmentCheckpointInterval", "com.apple.cmio.unit.file_writing_options.fragment_checkpoint_interval"},
    {"kCMIOFileWritingOptionsKey_MaximumAudioChunkSize", "com.apple.cmio.unit.file_writing_options.maximum_audio_chunk_size"},
    {"kCMIOFileWritingOptionsKey_MaximumAudioFileSize", "com.apple.cmio.unit.file_writing_options.maximum_audio_file_size"},
    {"kCMIOFileWritingOptionsKey_MaximumClosedCaptionsChunkSize", "com.apple.cmio.unit.file_writing_options.maximum_closedcaptions_chunk_size"},
    {"kCMIOFileWritingOptionsKey_MaximumFileSize", "com.apple.cmio.unit.file_writing_options.maximum_file_size"},
    {"kCMIOFileWritingOptionsKey_MaximumRecordDuration", "com.apple.cmio.unit.file_writing_options.maximum_record_duration"},
    {"kCMIOFileWritingOptionsKey_MaximumVideoChunkSize", "com.apple.cmio.unit.file_writing_options.maximum_video_chunk_size"},
    {"kCMIOFileWritingOptionsKey_MaximumVideoFileSize", "com.apple.cmio.unit.file_writing_options.maximum_video_file_size"},
    {"kCMIOFileWritingOptionsKey_MinimumFreeSpace", "com.apple.cmio.unit.file_writing_options.minimum_free_space"},
    {"kCMIOFileWritingOptionsKey_MovieMetadata", "com.apple.cmio.unit.file_writing_options.movie_metadata"},
    {"kCMIOFileWritingOptionsKey_MovieMetadataSpaceSizesToReserve", "com.apple.cmio.unit.file_writing_options.movie_metadata_space_sizes_to_reserve"},
    {"kCMIOFileWritingOptionsKey_OutputFilePath", "com.apple.cmio.unit.file_writing_options.output_file_path"},
    {"kCMIOFileWritingOptionsKey_OutputFilePathsForAudio", "com.apple.cmio.unit.file_writing_options.output_file_paths_for_audio"},
    {"kCMIOFileWritingOptionsKey_OutputFilePathsForVideo", "com.apple.cmio.unit.file_writing_options.output_file_paths_for_video"},
    {"kCMIOFileWritingOptionsKey_ScreenCaptureMetadata", "com.apple.cmio.unit.file_writing_options.screen_capture_metadata"},
    {"kCMIOFileWritingOptionsKey_TimeCodeMetadata", "com.apple.cmio.unit.file_writing_options.timecode_metadata"},
    {"kCMIOFileWritingOptionsKey_TimecodeEnabled", "com.apple.cmio.unit.file_writing_options.timecode_enabled"},
    {"kCMIOFileWritingOptionsKey_VideoChunkBlockSize", "com.apple.cmio.unit.file_writing_options.video_chunk_block_size"},
    {"kCMIOFileWritingOptionsKey_VideoChunkDuration", "com.apple.cmio.unit.file_writing_options.video_chunk_duration"},
    {"kCMIOFileWritingOptionsKey_VideoEnabled", "com.apple.cmio.unit.file_writing_options.video_enabled"},
    {"kCMIOFileWritingOptionsKey_VideoMatrix", "com.apple.cmio.unit.file_writing_options.video_matrix"},
    {"kCMIOFileWritingOptionsKey_VideoMetadata", "com.apple.cmio.unit.file_writing_options.video_metadata"},
    {"kCMIOFormatDescriptionExtensionKey_DecompressedFromFormatType", "com.apple.cmio.format_extension.decompressed_from_format_type"},
    {"kCMIOFormatDescriptionExtensionKey_MuxedAudioConstituentDescription", "com.apple.cmio.format_extension.muxed.audio_constituent_format"},
    {"kCMIOFormatDescriptionExtensionKey_MuxedVideoConstituentDescription", "com.apple.cmio.format_extension.muxed.video_constituent_format"},
    {"kCMIOFormatDescriptionExtensionKey_OnlyHasIFrames", "com.apple.cmio.format_extension.video.only_has_i_frames"},
    {"kCMIOGraphCreateAndConfigureForUnits_CanUseLowLatencyMovieFormatFileWriterUnit", "com.apple.cmio.graph.create_and_configure_for_units.options.can_use_low_latency_movie_format_file_writer_unit"},
    {"kCMIOGraphCreateAndConfigureForUnits_FFRInputUnit", "com.apple.cmio.graph.create_and_configure_for_units.options.ffr_input_unit"},
    {"kCMIOGraphCreateAndConfigureForUnits_NeedsIOSurfaceEffectUnit", "com.apple.cmio.graph.create_and_configure_for_units.options.needs_iosurface_effect_unit"},
    {"kCMIOGraphCreateAndConfigureForUnits_NeedsImageQueueVideoPreview", "com.apple.cmio.graph.create_and_configure_for_units.options.needs_image_queue_video_preview"},
    {"kCMIOGraphCreateAndConfigureForUnits_NeedsVideoFrameRateGovernorUnit", "com.apple.cmio.graph.create_and_configure_for_units.options.needs_video_frame_rate_governor_unit"},
    {"kCMIOGraphCreateAndConfigureForUnits_NeedsVideoToolboxUnits", "com.apple.cmio.graph.create_and_configure_for_units.options.needs_video_toolbox_units"},
    {"kCMIOIOSurfaceEffectSpecification_RequiredPixelFormatKey", "com.apple.cmio.unit.iosurface_effect.required_pixel_format_key"},
    {"kCMIOImageQueueBaggageKey_SourceFrame", "com.apple.cmio.unit.image_queue_baggage.source_frame"},
    {"kCMIOInputUnitMediaSetKey_Path", "MediaSetPath"},
    {"kCMIOInputUnitMediaSetKey_SizeInBytes", "MediaSetSizeInBytes"},
    {"kCMIOInputUnitMediaSetKey_StartingByteOffset", "MediaSetStartingByteOffset"},
    {"kCMIOMetadataDictionaryKey_Key", "com.apple.cmio.metadata_dictionary_key.key"},
    {"kCMIOMetadataDictionaryKey_KeySpace", "com.apple.cmio.metadata_dictionary_key.key_space"},
    {"kCMIOMetadataDictionaryKey_Properties", "com.apple.cmio.metadata_dictionary_key.properties"},
    {"kCMIOMetadataDictionaryKey_Value", "com.apple.cmio.metadata_dictionary_key.value"},
    {"kCMIOOutputCoordinatorNotification_AllAudioOutputsPrimed", "com.apple.cmio.output_coordinator.notification.all_audio_outputs_primed"},
    {"kCMIOOutputCoordinatorNotification_AllVideoOutputSynchronizersPrimed", "com.apple.cmio.output_coordinator.notification.all_video_output_synchronizers_primed"},
    {"kCMIOOutputCoordinatorNotification_AllVideoOutputsPrimed", "com.apple.cmio.output_coordinator.notification.all_video_outputs_primed"},
    {"kCMIOOutputCoordinatorNotification_Reset", "com.apple.cmio.output_coordinator.notification.reset"},
    {"kCMIOOutputCoordinatorNotification_Restarting", "com.apple.cmio.output_coordinator.notification.restarting"},
    {"kCMIOOutputCoordinatorNotification_StartingToRun", "com.apple.cmio.output_coordinator.notification.starting_to_run"},
    {"kCMIOOutputCoordinatorNotification_StartupComplete", "com.apple.cmio.output_coordinator.notification.startup_complete"},
    {"kCMIOSampleBufferAttachmentKey_CAAudioTimeStamp", "com.apple.cmio.buffer_attachment.audio.core_audio_audio_time_stamp"},
    {"kCMIOSampleBufferAttachmentKey_CMIOAsyncSMPTETimeStamp", "com.apple.cmio.buffer_attachment.cmio_async_smpte_time_stamp"},
    {"kCMIOSampleBufferAttachmentKey_ClientSequenceID", "com.apple.cmio.buffer_attachment.client_sequence_id"},
    {"kCMIOSampleBufferAttachmentKey_ClosedCaptionSampleBuffer", "com.apple.cmio.buffer_attachment.closed_caption_sample_buffer"},
    {"kCMIOSampleBufferAttachmentKey_ContinuityCaptureTryItNowActive", "com.apple.cmio.buffer_attachment.continuity_capture_try_it_now_active"},
    {"kCMIOSampleBufferAttachmentKey_DiscontinuityFlags", "com.apple.cmio.buffer_attachment.discontinuity_flags"},
    {"kCMIOSampleBufferAttachmentKey_FireWirePacketInformation", "com.apple.cmio.buffer_attachment.firewire_packet_information"},
    {"kCMIOSampleBufferAttachmentKey_HDV1_PackData", "com.apple.cmio.buffer_attachment.hdv1.pack_data"},
    {"kCMIOSampleBufferAttachmentKey_HDV2_VAUX", "com.apple.cmio.buffer_attachment.hdv2.vaux"},
    {"kCMIOSampleBufferAttachmentKey_HostTime", "com.apple.cmio.buffer_attachment.hosttime"},
    {"kCMIOSampleBufferAttachmentKey_MouseAndKeyboardModifiers", "com.apple.cmio.buffer_attachment.mouse_and_keyboard_modifiers"},
    {"kCMIOSampleBufferAttachmentKey_MuxedSourcePresentationTimeStamp", "com.apple.cmio.buffer_attachment.muxed.source_presentation_timestamp"},
    {"kCMIOSampleBufferAttachmentKey_NativeSMPTEFrameCount", "com.apple.cmio.buffer_attachment.native_smpte_framecount"},
    {"kCMIOSampleBufferAttachmentKey_NoDataMarker", "com.apple.cmio.buffer_attachment.marker.no_data"},
    {"kCMIOSampleBufferAttachmentKey_NumberOfVideoFramesInBuffer", "com.apple.cmio.buffer_attachment.video.number_of_frames_in_buffer"},
    {"kCMIOSampleBufferAttachmentKey_NumberOfVideoFramesInGOP", "com.apple.cmio.buffer_attachment.video.number_of_frames_in_gop"},
    {"kCMIOSampleBufferAttachmentKey_PixelBufferOverlaidByStaticImage", "com.apple.cmio.buffer_attachment.overlaid_by_static_image"},
    {"kCMIOSampleBufferAttachmentKey_PrivateAttachments", "com.apple.cmio.buffer_attachment.private_attachments"},
    {"kCMIOSampleBufferAttachmentKey_PrivateAttachments_HorizontallyFlipped", "com.apple.cmio.buffer_attachment.private_attachments.horizontally_flipped"},
    {"kCMIOSampleBufferAttachmentKey_PrivateAttachments_VerticallyFlipped", "com.apple.cmio.buffer_attachment.private_attachments.vertically_flipped"},
    {"kCMIOSampleBufferAttachmentKey_PulldownCadenceInfo", "com.apple.cmio.buffer_attachment.pulldown_cadence_info"},
    {"kCMIOSampleBufferAttachmentKey_RepeatedBufferContents", "com.apple.cmio.buffer_attachment.repeated_buffer_contents"},
    {"kCMIOSampleBufferAttachmentKey_SMPTETime", "com.apple.cmio.buffer_attachment.core_audio_smpte_time"},
    {"kCMIOSampleBufferAttachmentKey_SequenceNumber", "com.apple.cmio.buffer_attachment.sequence_number"},
    {"kCMIOSampleBufferAttachmentKey_SourceAudioFormatDescription", "com.apple.cmio.buffer_attachment.source_audio_format_description"},
    {"kCMIOSampleBufferAttachment_MouseAndKeyboardModifiersKey_CursorFrameRect", "com.apple.cmio.buffer_attachment.mouse_and_keyboard_modifiers.cursor_frame_rect"},
    {"kCMIOSampleBufferAttachment_MouseAndKeyboardModifiersKey_CursorIsDrawnInFramebuffer", "com.apple.cmio.buffer_attachment.mouse_and_keyboard_modifiers.cursor_is_drawn_in_frame_buffer"},
    {"kCMIOSampleBufferAttachment_MouseAndKeyboardModifiersKey_CursorIsVisible", "com.apple.cmio.buffer_attachment.mouse_and_keyboard_modifiers.cursor_visible"},
    {"kCMIOSampleBufferAttachment_MouseAndKeyboardModifiersKey_CursorPositionX", "com.apple.cmio.buffer_attachment.mouse_and_keyboard_modifiers.cursor_position_x"},
    {"kCMIOSampleBufferAttachment_MouseAndKeyboardModifiersKey_CursorPositionY", "com.apple.cmio.buffer_attachment.mouse_and_keyboard_modifiers.cursor_position_y"},
    {"kCMIOSampleBufferAttachment_MouseAndKeyboardModifiersKey_CursorReference", "com.apple.cmio.buffer_attachment.mouse_and_keyboard_modifiers.cursor_reference"},
    {"kCMIOSampleBufferAttachment_MouseAndKeyboardModifiersKey_CursorScale", "com.apple.cmio.buffer_attachment.mouse_and_keyboard_modifiers.cursor_scale"},
    {"kCMIOSampleBufferAttachment_MouseAndKeyboardModifiersKey_CursorSeed", "com.apple.cmio.buffer_attachment.mouse_and_keyboard_modifiers.cursor_seed"},
    {"kCMIOSampleBufferAttachment_MouseAndKeyboardModifiersKey_KeyboardModifiers", "com.apple.cmio.buffer_attachment.mouse_and_keyboard_modifiers.key_modifiers"},
    {"kCMIOSampleBufferAttachment_MouseAndKeyboardModifiersKey_KeyboardModifiersEvent", "com.apple.cmio.buffer_attachment.mouse_and_keyboard_modifiers.key_modifiers_event"},
    {"kCMIOSampleBufferAttachment_MouseAndKeyboardModifiersKey_MouseButtonState", "com.apple.cmio.buffer_attachment.mouse_and_keyboard_modifiers.mouse_button_state"},
    {"kCMIOUnitNotification_ProcessingBandwithWatermarkReached", "com.apple.cmio.unit.notification.processing_bandwith_watermark_reached"},
    {"kPrivateCMIOFileWritingOptionsKey_DontConsolidateMovieFragments", "com.apple.cmio.unit.file_writing_options.dont_consolidate_movie_fragments"},
    {"kPrivateCMIOFileWritingOptionsKey_DontValidateTimeCodeWhenWriting", "com.apple.cmio.unit.file_writing_options.dont_validate_timecode_when_writing"},
    {"kPrivateCMIOFileWritingOptionsKey_FCPLegacyVideoTimeScaleModeEnabled", "com.apple.cmio.unit.file_writing_options.fcp_legacy_video_timescale_mode_enabled"},
    {"kPrivateCMIOFileWritingOptionsKey_NumberOfAudioFramesToTrimFromAudioTrack", "com.apple.cmio.unit.file_writing_options.number_of_audio_frames_to_trim_from_audio_track"},
    {"kPrivateCMIOFileWritingOptionsKey_NumberOfVideoFramesToTrimFromVideoTrack", "com.apple.cmio.unit.file_writing_options.number_of_video_frames_to_trim_from_video_track"},
    {"kPrivateCMIOFileWritingOptionsKey_ReferenceAudioMoviesInVideoMovie", "com.apple.cmio.unit.file_writing_options.reference_audio_movies_in_video_movie"},
    {"kPrivateCMIOFileWritingOptionsKey_SampleDurationToTrimFromClosedCaptionsTrack", "com.apple.cmio.unit.file_writing_options.sample_duration_to_trim_from_closed_captions_track"},
    {"kPrivateCMIOFileWritingOptionsKey_TimeCodeSourceReferenceName", "com.apple.cmio.unit.file_writing_options.timecode_source_reference_name"},
    {"kPrivateCMIOFileWritingOptionsKey_TimecodeTrackEnabled", "com.apple.cmio.unit.file_writing_options.timecode_track_enabled"},
    {"kPrivateCMIOFileWritingOptionsKey_VideoTrackDimensionsAdjustmentUsingPASPEnabled", "com.apple.cmio.unit.file_writing_options.video_track_dimensions_adjustment_using_pasp_enabled"},
    {"kPrivateCMIOUnitNotification_SyncCorrectionAmountNeeded", "com.apple.cmio.unit.notification.sync_correction_amount_needed"},
};

int main(void) {
    int failures = 0;
    void *h = dlopen("/System/Library/Frameworks/CoreMediaIO.framework/CoreMediaIO", RTLD_NOW);
    if (!h) {
        printf("FAIL dlopen: %s\n", dlerror());
        return 1;
    }
    for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); i++) {
        NSString **slot = (NSString **)dlsym(h, expected[i].name);
        if (!slot) {
            printf("FAIL %s: not exported\n", expected[i].name);
            failures++;
        } else if (![*slot isEqualToString:@(expected[i].value)]) {
            printf("FAIL %s: got '%s', want '%s'\n", expected[i].name, [*slot UTF8String], expected[i].value);
            failures++;
        }
    }
    if (failures) {
        printf("%d failure(s)\n", failures);
        return 1;
    }
    printf("PASS: coremediaio-extension-constants\n");
    return 0;
}
