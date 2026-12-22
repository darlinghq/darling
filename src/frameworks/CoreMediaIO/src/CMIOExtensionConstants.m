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

// String values come from a guest probe of the exported constants.

#include <CoreMediaIO/CoreMediaIO.h>

// Public constants (declared in the SDK's CMIOExtension and CMIOSampleBuffer headers).
NSString * const CMIOExtensionInfoDictionaryKey = @"CMIOExtension";
NSString * const CMIOExtensionMachServiceNameKey = @"CMIOExtensionMachServiceName";
CMIOExtensionProperty const CMIOExtensionPropertyDeviceCanBeDefaultInputDevice = @"CMIOExtensionPropertyDeviceCanBeDefaultInputDevice";
CMIOExtensionProperty const CMIOExtensionPropertyDeviceCanBeDefaultOutputDevice = @"CMIOExtensionPropertyDeviceCanBeDefaultOutputDevice";
CMIOExtensionProperty const CMIOExtensionPropertyDeviceIsSuspended = @"CMIOExtensionPropertyDeviceIsSuspended";
CMIOExtensionProperty const CMIOExtensionPropertyDeviceLatency = @"CMIOExtensionPropertyDeviceLatency";
CMIOExtensionProperty const CMIOExtensionPropertyDeviceLinkedCoreAudioDeviceUID = @"CMIOExtensionPropertyDeviceLinkedCoreAudioDeviceUID";
CMIOExtensionProperty const CMIOExtensionPropertyDeviceModel = @"CMIOExtensionPropertyDeviceModel";
CMIOExtensionProperty const CMIOExtensionPropertyDeviceTransportType = @"CMIOExtensionPropertyDeviceTransportType";
CMIOExtensionProperty const CMIOExtensionPropertyProviderManufacturer = @"CMIOExtensionPropertyProviderManufacturer";
CMIOExtensionProperty const CMIOExtensionPropertyProviderName = @"CMIOExtensionPropertyProviderName";
CMIOExtensionProperty const CMIOExtensionPropertyStreamActiveFormatIndex = @"CMIOExtensionPropertyStreamActiveFormatIndex";
CMIOExtensionProperty const CMIOExtensionPropertyStreamFrameDuration = @"CMIOExtensionPropertyStreamFrameDuration";
CMIOExtensionProperty const CMIOExtensionPropertyStreamLatency = @"CMIOExtensionPropertyStreamLatency";
CMIOExtensionProperty const CMIOExtensionPropertyStreamMaxFrameDuration = @"CMIOExtensionPropertyStreamMaxFrameDuration";
CMIOExtensionProperty const CMIOExtensionPropertyStreamSinkBufferQueueSize = @"CMIOExtensionPropertyStreamSinkBufferQueueSize";
CMIOExtensionProperty const CMIOExtensionPropertyStreamSinkBufferUnderrunCount = @"CMIOExtensionPropertyStreamSinkBufferUnderrunCount";
CMIOExtensionProperty const CMIOExtensionPropertyStreamSinkBuffersRequiredForStartup = @"CMIOExtensionPropertyStreamSinkBuffersRequiredForStartup";
CMIOExtensionProperty const CMIOExtensionPropertyStreamSinkEndOfData = @"CMIOExtensionPropertyStreamSinkEndOfData";
CFStringRef kCMIOBlockBufferAttachmentKey_CVPixelBufferReference = (CFStringRef)@"com.apple.cmio.block_buffer_attachment.cv_pixel_buffer_reference";
CFStringRef kCMIOSampleBufferAttachmentKey_CAAudioTimeStamp = (CFStringRef)@"com.apple.cmio.buffer_attachment.audio.core_audio_audio_time_stamp";
CFStringRef kCMIOSampleBufferAttachmentKey_ClientSequenceID = (CFStringRef)@"com.apple.cmio.buffer_attachment.client_sequence_id";
CFStringRef kCMIOSampleBufferAttachmentKey_ClosedCaptionSampleBuffer = (CFStringRef)@"com.apple.cmio.buffer_attachment.closed_caption_sample_buffer";
CFStringRef kCMIOSampleBufferAttachmentKey_DiscontinuityFlags = (CFStringRef)@"com.apple.cmio.buffer_attachment.discontinuity_flags";
CFStringRef kCMIOSampleBufferAttachmentKey_HDV1_PackData = (CFStringRef)@"com.apple.cmio.buffer_attachment.hdv1.pack_data";
CFStringRef kCMIOSampleBufferAttachmentKey_HDV2_VAUX = (CFStringRef)@"com.apple.cmio.buffer_attachment.hdv2.vaux";
CFStringRef kCMIOSampleBufferAttachmentKey_HostTime = (CFStringRef)@"com.apple.cmio.buffer_attachment.hosttime";
CFStringRef kCMIOSampleBufferAttachmentKey_MouseAndKeyboardModifiers = (CFStringRef)@"com.apple.cmio.buffer_attachment.mouse_and_keyboard_modifiers";
CFStringRef kCMIOSampleBufferAttachmentKey_MuxedSourcePresentationTimeStamp = (CFStringRef)@"com.apple.cmio.buffer_attachment.muxed.source_presentation_timestamp";
CFStringRef kCMIOSampleBufferAttachmentKey_NativeSMPTEFrameCount = (CFStringRef)@"com.apple.cmio.buffer_attachment.native_smpte_framecount";
CFStringRef kCMIOSampleBufferAttachmentKey_NoDataMarker = (CFStringRef)@"com.apple.cmio.buffer_attachment.marker.no_data";
CFStringRef kCMIOSampleBufferAttachmentKey_NumberOfVideoFramesInBuffer = (CFStringRef)@"com.apple.cmio.buffer_attachment.video.number_of_frames_in_buffer";
CFStringRef kCMIOSampleBufferAttachmentKey_NumberOfVideoFramesInGOP = (CFStringRef)@"com.apple.cmio.buffer_attachment.video.number_of_frames_in_gop";
CFStringRef kCMIOSampleBufferAttachmentKey_PixelBufferOverlaidByStaticImage = (CFStringRef)@"com.apple.cmio.buffer_attachment.overlaid_by_static_image";
CFStringRef kCMIOSampleBufferAttachmentKey_PulldownCadenceInfo = (CFStringRef)@"com.apple.cmio.buffer_attachment.pulldown_cadence_info";
CFStringRef kCMIOSampleBufferAttachmentKey_RepeatedBufferContents = (CFStringRef)@"com.apple.cmio.buffer_attachment.repeated_buffer_contents";
CFStringRef kCMIOSampleBufferAttachmentKey_SMPTETime = (CFStringRef)@"com.apple.cmio.buffer_attachment.core_audio_smpte_time";
CFStringRef kCMIOSampleBufferAttachmentKey_SequenceNumber = (CFStringRef)@"com.apple.cmio.buffer_attachment.sequence_number";
CFStringRef kCMIOSampleBufferAttachmentKey_SourceAudioFormatDescription = (CFStringRef)@"com.apple.cmio.buffer_attachment.source_audio_format_description";
CFStringRef kCMIOSampleBufferAttachment_MouseAndKeyboardModifiersKey_CursorFrameRect = (CFStringRef)@"com.apple.cmio.buffer_attachment.mouse_and_keyboard_modifiers.cursor_frame_rect";
CFStringRef kCMIOSampleBufferAttachment_MouseAndKeyboardModifiersKey_CursorIsDrawnInFramebuffer = (CFStringRef)@"com.apple.cmio.buffer_attachment.mouse_and_keyboard_modifiers.cursor_is_drawn_in_frame_buffer";
CFStringRef kCMIOSampleBufferAttachment_MouseAndKeyboardModifiersKey_CursorIsVisible = (CFStringRef)@"com.apple.cmio.buffer_attachment.mouse_and_keyboard_modifiers.cursor_visible";
CFStringRef kCMIOSampleBufferAttachment_MouseAndKeyboardModifiersKey_CursorPositionX = (CFStringRef)@"com.apple.cmio.buffer_attachment.mouse_and_keyboard_modifiers.cursor_position_x";
CFStringRef kCMIOSampleBufferAttachment_MouseAndKeyboardModifiersKey_CursorPositionY = (CFStringRef)@"com.apple.cmio.buffer_attachment.mouse_and_keyboard_modifiers.cursor_position_y";
CFStringRef kCMIOSampleBufferAttachment_MouseAndKeyboardModifiersKey_CursorReference = (CFStringRef)@"com.apple.cmio.buffer_attachment.mouse_and_keyboard_modifiers.cursor_reference";
CFStringRef kCMIOSampleBufferAttachment_MouseAndKeyboardModifiersKey_CursorScale = (CFStringRef)@"com.apple.cmio.buffer_attachment.mouse_and_keyboard_modifiers.cursor_scale";
CFStringRef kCMIOSampleBufferAttachment_MouseAndKeyboardModifiersKey_CursorSeed = (CFStringRef)@"com.apple.cmio.buffer_attachment.mouse_and_keyboard_modifiers.cursor_seed";
CFStringRef kCMIOSampleBufferAttachment_MouseAndKeyboardModifiersKey_KeyboardModifiers = (CFStringRef)@"com.apple.cmio.buffer_attachment.mouse_and_keyboard_modifiers.key_modifiers";
CFStringRef kCMIOSampleBufferAttachment_MouseAndKeyboardModifiersKey_KeyboardModifiersEvent = (CFStringRef)@"com.apple.cmio.buffer_attachment.mouse_and_keyboard_modifiers.key_modifiers_event";
CFStringRef kCMIOSampleBufferAttachment_MouseAndKeyboardModifiersKey_MouseButtonState = (CFStringRef)@"com.apple.cmio.buffer_attachment.mouse_and_keyboard_modifiers.mouse_button_state";

// Constants the SDK headers do not declare.
NSString * const CMIOExtensionPropertyClientObservingSystemPreferredDevice = @"CMIOExtensionPropertyClientObservingSystemPreferredDevice";
NSString * const CMIOExtensionPropertyClientStreamingFromDALDevice = @"CMIOExtensionPropertyClientStreamingFromDALDevice";
NSString * const CMIOExtensionPropertyDeviceCinematicFramingDualStream = @"4cc_cfds_glob_0000";
NSString * const CMIOExtensionPropertyDeviceCompanionDeskcamDeviceUUID = @"CMIOExtensionPropertyDeviceCompanionDeskcamDeviceUUID";
NSString * const CMIOExtensionPropertyDeviceDockedTrackingActive = @"DockedTrackingActive";
NSString * const CMIOExtensionPropertyDeviceManufacturer = @"4cc_lmak_glob_0000";
NSString * const CMIOExtensionPropertyDeviceNameNonLocalized = @"4cc_namr_glob_0000";
NSString * const CMIOExtensionPropertyDeviceSpecialDeviceType = @"CMIOExtensionPropertyDeviceSpecialDeviceType";
NSString * const CMIOExtensionPropertyStreamAsyncStillCaptureConfigurations = @"AsyncStillCaptureConfigurations";
NSString * const CMIOExtensionPropertyStreamAsyncStillCaptureEnabled = @"AsyncStillCaptureEnabled";
NSString * const CMIOExtensionPropertyStreamBackgroundReplacementActive = @"BackgroundReplacementActive";
NSString * const CMIOExtensionPropertyStreamBackgroundReplacementEnabled = @"BackgroundReplacementEnabled";
NSString * const CMIOExtensionPropertyStreamBackgroundReplacementPixelBuffer = @"BackgroundReplacementPixelBuffer";
NSString * const CMIOExtensionPropertyStreamCatBodyDetectionEnabled = @"CatBodyDetectionEnabled";
NSString * const CMIOExtensionPropertyStreamCatHeadDetectionEnabled = @"CatHeadDetectionEnabled";
NSString * const CMIOExtensionPropertyStreamCenterStageFramingMode = @"4cc_cffm_glob_0000";
NSString * const CMIOExtensionPropertyStreamCenterStageRectOfInterest = @"4cc_cfri_glob_0000";
NSString * const CMIOExtensionPropertyStreamCinematicFramingActive = @"4cc_cfac_glob_0000";
NSString * const CMIOExtensionPropertyStreamDeskViewCameraZoomFactor = @"DeskViewCameraZoomFactor";
NSString * const CMIOExtensionPropertyStreamDeviceHasUltraWideCamera = @"DeviceHasUltraWideCamera";
NSString * const CMIOExtensionPropertyStreamDeviceHasWideCamera = @"DeviceHasWideCamera";
NSString * const CMIOExtensionPropertyStreamDogBodyDetectionEnabled = @"DogBodyDetectionEnabled";
NSString * const CMIOExtensionPropertyStreamDogHeadDetectionEnabled = @"DogHeadDetectionEnabled";
NSString * const CMIOExtensionPropertyStreamFaceDetectionEnabled = @"FaceDetectionEnabled";
NSString * const CMIOExtensionPropertyStreamFaceTrackingEnabled = @"FaceTrackingEnabled";
NSString * const CMIOExtensionPropertyStreamFaceTrackingFailureFieldOfViewModifier = @"FaceTrackingFailureFieldOfViewModifier";
NSString * const CMIOExtensionPropertyStreamFaceTrackingMaxFaces = @"FaceTrackingMaxFaces";
NSString * const CMIOExtensionPropertyStreamFaceTrackingNetworkFailureThresholdMultiplier = @"FaceTrackingNetworkFailureThresholdMultiplier";
NSString * const CMIOExtensionPropertyStreamFlashSupported = @"Flash";
NSString * const CMIOExtensionPropertyStreamGesturesEnabled = @"GesturesEnabled";
NSString * const CMIOExtensionPropertyStreamHumanBodyDetectionEnabled = @"HumanBodyDetectionEnabled";
NSString * const CMIOExtensionPropertyStreamHumanFullBodyDetectionEnabled = @"HumanFullBodyDetectionEnabled";
NSString * const CMIOExtensionPropertyStreamHumanHandDetectionEnabled = @"HumanHandDetectionEnabled";
NSString * const CMIOExtensionPropertyStreamHumanHeadDetectionEnabled = @"HumanHeadDetectionEnabled";
NSString * const CMIOExtensionPropertyStreamInputBufferQueueSize = @"CMIOExtensionPropertyStreamInputBufferQueueSize";
NSString * const CMIOExtensionPropertyStreamManualFramingDeviceType = @"ManualFramingDeviceType";
NSString * const CMIOExtensionPropertyStreamManualFramingSupported = @"ManualFramingSupported";
NSString * const CMIOExtensionPropertyStreamOverheadCameraMode = @"OverheadCameraMode";
NSString * const CMIOExtensionPropertyStreamPanWithTranslation = @"PanWithTranslation";
NSString * const CMIOExtensionPropertyStreamPerFrameExifDataEnabled = @"PerFrameExifDataEnabled";
NSString * const CMIOExtensionPropertyStreamPortraitEffectActive = @"PortraitEffectActive";
NSString * const CMIOExtensionPropertyStreamPortraitEffectAperture = @"PortraitEffectAperture";
NSString * const CMIOExtensionPropertyStreamPortraitEffectEnabled = @"PortraitEffectEnabled";
NSString * const CMIOExtensionPropertyStreamReactionEffectsActive = @"ReactionEffectsActive";
NSString * const CMIOExtensionPropertyStreamReactionEffectsEnabled = @"ReactionEffectsEnabled";
NSString * const CMIOExtensionPropertyStreamReactionsInProgress = @"ReactionsInProgress";
NSString * const CMIOExtensionPropertyStreamSalientObjectDetectionEnabled = @"SalientObjectDetectionEnabled";
NSString * const CMIOExtensionPropertyStreamStartPanningAtPoint = @"StartPanningAtPoint";
NSString * const CMIOExtensionPropertyStreamStudioLightingActive = @"StudioLightingActive";
NSString * const CMIOExtensionPropertyStreamStudioLightingEnabled = @"StudioLightingEnabled";
NSString * const CMIOExtensionPropertyStreamStudioLightingIntensity = @"StudioLightingIntensity";
NSString * const CMIOExtensionPropertyStreamSuppressVideoEffects = @"SuppressVideoEffects";
NSString * const CMIOExtensionPropertyStreamSuppressedGesture = @"SuppressedGesture";
NSString * const CMIOExtensionPropertyStreamSuppressedGesturesEnabled = @"SuppressedGesturesEnabled";
NSString * const CMIOExtensionPropertyStreamZoom = @"VideoZoomFactor";
NSString * const CMIOExtensionPropertyStreamZoomFactorConstantsByManualFramingDeviceType = @"ZoomFactorConstantsByManualFramingDeviceType";
NSString * const CMIOExtensionPropertyStreamZoomUsingRamp = @"VideoZoomUsingRamp";
NSString * const kCMIOAsyncStillImageConfigurationsKey_MaxPhotoQualityPrioritization = @"MaxPhotoQualityPrioritization";
NSString * const kCMIOAsyncStillImageOptionsKey_CompressedFormat = @"CompressedFormat";
NSString * const kCMIOAsyncStillImageOptionsKey_FlashMode = @"FlashMode";
NSString * const kCMIOAsyncStillImageOptionsKey_HighResolutionCapture = @"HighResolutionCapture";
NSString * const kCMIOAsyncStillImageOptionsKey_MaxPhotoDimensionsHeight = @"MaxPhotoDimensionsHeight";
NSString * const kCMIOAsyncStillImageOptionsKey_MaxPhotoDimensionsWidth = @"MaxPhotoDimensionsWidth";
NSString * const kCMIOAsyncStillImageOptionsKey_PhotoQualityPrioritization = @"PhotoQualityPrioritization";
NSString * const kCMIOExtensionAsyncStillImageConfigurationsKey_MaxPhotoQualityPrioritization = @"MaxPhotoQualityPrioritization";
NSString * const kCMIOExtensionAsyncStillImageOptionsKey_CompressedFormat = @"CompressedFormat";
NSString * const kCMIOExtensionAsyncStillImageOptionsKey_FlashMode = @"FlashMode";
NSString * const kCMIOExtensionAsyncStillImageOptionsKey_HighResolutionCapture = @"HighResolutionCapture";
NSString * const kCMIOExtensionAsyncStillImageOptionsKey_MaxPhotoDimensionsHeight = @"MaxPhotoDimensionsHeight";
NSString * const kCMIOExtensionAsyncStillImageOptionsKey_MaxPhotoDimensionsWidth = @"MaxPhotoDimensionsWidth";
NSString * const kCMIOExtensionAsyncStillImageOptionsKey_PhotoQualityPrioritization = @"PhotoQualityPrioritization";
NSString * const kCMIOFileWritingOptionsKey_AudioChunkBlockSize = @"com.apple.cmio.unit.file_writing_options.audio_chunk_block_size";
NSString * const kCMIOFileWritingOptionsKey_AudioChunkDuration = @"com.apple.cmio.unit.file_writing_options.audio_chunk_duration";
NSString * const kCMIOFileWritingOptionsKey_AudioEnabled = @"com.apple.cmio.unit.file_writing_options.audio_enabled";
NSString * const kCMIOFileWritingOptionsKey_AudioFileType = @"com.apple.cmio.unit.file_writing_options.audio_file_type";
NSString * const kCMIOFileWritingOptionsKey_AudioID3Metadata = @"com.apple.cmio.unit.file_writing_options.audio_ID3_metadata";
NSString * const kCMIOFileWritingOptionsKey_AudioMetadata = @"com.apple.cmio.unit.file_writing_options.audio_metadata";
NSString * const kCMIOFileWritingOptionsKey_ClosedCaptionsChunkBlockSize = @"com.apple.cmio.unit.file_writing_options.closedcaptions_chunk_block_size";
NSString * const kCMIOFileWritingOptionsKey_ClosedCaptionsChunkDuration = @"com.apple.cmio.unit.file_writing_options.closedcaptions_chunk_duration";
NSString * const kCMIOFileWritingOptionsKey_ClosedCaptionsEnabled = @"com.apple.cmio.unit.file_writing_options.closedcaptions_enabled";
NSString * const kCMIOFileWritingOptionsKey_ClosedCaptionsMetadata = @"com.apple.cmio.unit.file_writing_options.closedcaptions_metadata";
NSString * const kCMIOFileWritingOptionsKey_FileCompletionCallback = @"com.apple.cmio.unit.file_writing_options.file_completion_callback";
NSString * const kCMIOFileWritingOptionsKey_FileOptimizationEnabled = @"com.apple.cmio.unit.file_writing_options.file_optimization_enabled";
NSString * const kCMIOFileWritingOptionsKey_FragmentCheckpointInterval = @"com.apple.cmio.unit.file_writing_options.fragment_checkpoint_interval";
NSString * const kCMIOFileWritingOptionsKey_MaximumAudioChunkSize = @"com.apple.cmio.unit.file_writing_options.maximum_audio_chunk_size";
NSString * const kCMIOFileWritingOptionsKey_MaximumAudioFileSize = @"com.apple.cmio.unit.file_writing_options.maximum_audio_file_size";
NSString * const kCMIOFileWritingOptionsKey_MaximumClosedCaptionsChunkSize = @"com.apple.cmio.unit.file_writing_options.maximum_closedcaptions_chunk_size";
NSString * const kCMIOFileWritingOptionsKey_MaximumFileSize = @"com.apple.cmio.unit.file_writing_options.maximum_file_size";
NSString * const kCMIOFileWritingOptionsKey_MaximumRecordDuration = @"com.apple.cmio.unit.file_writing_options.maximum_record_duration";
NSString * const kCMIOFileWritingOptionsKey_MaximumVideoChunkSize = @"com.apple.cmio.unit.file_writing_options.maximum_video_chunk_size";
NSString * const kCMIOFileWritingOptionsKey_MaximumVideoFileSize = @"com.apple.cmio.unit.file_writing_options.maximum_video_file_size";
NSString * const kCMIOFileWritingOptionsKey_MinimumFreeSpace = @"com.apple.cmio.unit.file_writing_options.minimum_free_space";
NSString * const kCMIOFileWritingOptionsKey_MovieMetadata = @"com.apple.cmio.unit.file_writing_options.movie_metadata";
NSString * const kCMIOFileWritingOptionsKey_MovieMetadataSpaceSizesToReserve = @"com.apple.cmio.unit.file_writing_options.movie_metadata_space_sizes_to_reserve";
NSString * const kCMIOFileWritingOptionsKey_OutputFilePath = @"com.apple.cmio.unit.file_writing_options.output_file_path";
NSString * const kCMIOFileWritingOptionsKey_OutputFilePathsForAudio = @"com.apple.cmio.unit.file_writing_options.output_file_paths_for_audio";
NSString * const kCMIOFileWritingOptionsKey_OutputFilePathsForVideo = @"com.apple.cmio.unit.file_writing_options.output_file_paths_for_video";
NSString * const kCMIOFileWritingOptionsKey_ScreenCaptureMetadata = @"com.apple.cmio.unit.file_writing_options.screen_capture_metadata";
NSString * const kCMIOFileWritingOptionsKey_TimeCodeMetadata = @"com.apple.cmio.unit.file_writing_options.timecode_metadata";
NSString * const kCMIOFileWritingOptionsKey_TimecodeEnabled = @"com.apple.cmio.unit.file_writing_options.timecode_enabled";
NSString * const kCMIOFileWritingOptionsKey_VideoChunkBlockSize = @"com.apple.cmio.unit.file_writing_options.video_chunk_block_size";
NSString * const kCMIOFileWritingOptionsKey_VideoChunkDuration = @"com.apple.cmio.unit.file_writing_options.video_chunk_duration";
NSString * const kCMIOFileWritingOptionsKey_VideoEnabled = @"com.apple.cmio.unit.file_writing_options.video_enabled";
NSString * const kCMIOFileWritingOptionsKey_VideoMatrix = @"com.apple.cmio.unit.file_writing_options.video_matrix";
NSString * const kCMIOFileWritingOptionsKey_VideoMetadata = @"com.apple.cmio.unit.file_writing_options.video_metadata";
NSString * const kCMIOFormatDescriptionExtensionKey_DecompressedFromFormatType = @"com.apple.cmio.format_extension.decompressed_from_format_type";
NSString * const kCMIOFormatDescriptionExtensionKey_MuxedAudioConstituentDescription = @"com.apple.cmio.format_extension.muxed.audio_constituent_format";
NSString * const kCMIOFormatDescriptionExtensionKey_MuxedVideoConstituentDescription = @"com.apple.cmio.format_extension.muxed.video_constituent_format";
NSString * const kCMIOFormatDescriptionExtensionKey_OnlyHasIFrames = @"com.apple.cmio.format_extension.video.only_has_i_frames";
NSString * const kCMIOGraphCreateAndConfigureForUnits_CanUseLowLatencyMovieFormatFileWriterUnit = @"com.apple.cmio.graph.create_and_configure_for_units.options.can_use_low_latency_movie_format_file_writer_unit";
NSString * const kCMIOGraphCreateAndConfigureForUnits_FFRInputUnit = @"com.apple.cmio.graph.create_and_configure_for_units.options.ffr_input_unit";
NSString * const kCMIOGraphCreateAndConfigureForUnits_NeedsIOSurfaceEffectUnit = @"com.apple.cmio.graph.create_and_configure_for_units.options.needs_iosurface_effect_unit";
NSString * const kCMIOGraphCreateAndConfigureForUnits_NeedsImageQueueVideoPreview = @"com.apple.cmio.graph.create_and_configure_for_units.options.needs_image_queue_video_preview";
NSString * const kCMIOGraphCreateAndConfigureForUnits_NeedsVideoFrameRateGovernorUnit = @"com.apple.cmio.graph.create_and_configure_for_units.options.needs_video_frame_rate_governor_unit";
NSString * const kCMIOGraphCreateAndConfigureForUnits_NeedsVideoToolboxUnits = @"com.apple.cmio.graph.create_and_configure_for_units.options.needs_video_toolbox_units";
NSString * const kCMIOIOSurfaceEffectSpecification_RequiredPixelFormatKey = @"com.apple.cmio.unit.iosurface_effect.required_pixel_format_key";
NSString * const kCMIOImageQueueBaggageKey_SourceFrame = @"com.apple.cmio.unit.image_queue_baggage.source_frame";
NSString * const kCMIOInputUnitMediaSetKey_Path = @"MediaSetPath";
NSString * const kCMIOInputUnitMediaSetKey_SizeInBytes = @"MediaSetSizeInBytes";
NSString * const kCMIOInputUnitMediaSetKey_StartingByteOffset = @"MediaSetStartingByteOffset";
NSString * const kCMIOMetadataDictionaryKey_Key = @"com.apple.cmio.metadata_dictionary_key.key";
NSString * const kCMIOMetadataDictionaryKey_KeySpace = @"com.apple.cmio.metadata_dictionary_key.key_space";
NSString * const kCMIOMetadataDictionaryKey_Properties = @"com.apple.cmio.metadata_dictionary_key.properties";
NSString * const kCMIOMetadataDictionaryKey_Value = @"com.apple.cmio.metadata_dictionary_key.value";
NSString * const kCMIOOutputCoordinatorNotification_AllAudioOutputsPrimed = @"com.apple.cmio.output_coordinator.notification.all_audio_outputs_primed";
NSString * const kCMIOOutputCoordinatorNotification_AllVideoOutputSynchronizersPrimed = @"com.apple.cmio.output_coordinator.notification.all_video_output_synchronizers_primed";
NSString * const kCMIOOutputCoordinatorNotification_AllVideoOutputsPrimed = @"com.apple.cmio.output_coordinator.notification.all_video_outputs_primed";
NSString * const kCMIOOutputCoordinatorNotification_Reset = @"com.apple.cmio.output_coordinator.notification.reset";
NSString * const kCMIOOutputCoordinatorNotification_Restarting = @"com.apple.cmio.output_coordinator.notification.restarting";
NSString * const kCMIOOutputCoordinatorNotification_StartingToRun = @"com.apple.cmio.output_coordinator.notification.starting_to_run";
NSString * const kCMIOOutputCoordinatorNotification_StartupComplete = @"com.apple.cmio.output_coordinator.notification.startup_complete";
NSString * const kCMIOSampleBufferAttachmentKey_CMIOAsyncSMPTETimeStamp = @"com.apple.cmio.buffer_attachment.cmio_async_smpte_time_stamp";
NSString * const kCMIOSampleBufferAttachmentKey_ContinuityCaptureTryItNowActive = @"com.apple.cmio.buffer_attachment.continuity_capture_try_it_now_active";
NSString * const kCMIOSampleBufferAttachmentKey_FireWirePacketInformation = @"com.apple.cmio.buffer_attachment.firewire_packet_information";
NSString * const kCMIOSampleBufferAttachmentKey_PrivateAttachments = @"com.apple.cmio.buffer_attachment.private_attachments";
NSString * const kCMIOSampleBufferAttachmentKey_PrivateAttachments_HorizontallyFlipped = @"com.apple.cmio.buffer_attachment.private_attachments.horizontally_flipped";
NSString * const kCMIOSampleBufferAttachmentKey_PrivateAttachments_VerticallyFlipped = @"com.apple.cmio.buffer_attachment.private_attachments.vertically_flipped";
NSString * const kCMIOUnitNotification_ProcessingBandwithWatermarkReached = @"com.apple.cmio.unit.notification.processing_bandwith_watermark_reached";
NSString * const kPrivateCMIOFileWritingOptionsKey_DontConsolidateMovieFragments = @"com.apple.cmio.unit.file_writing_options.dont_consolidate_movie_fragments";
NSString * const kPrivateCMIOFileWritingOptionsKey_DontValidateTimeCodeWhenWriting = @"com.apple.cmio.unit.file_writing_options.dont_validate_timecode_when_writing";
NSString * const kPrivateCMIOFileWritingOptionsKey_FCPLegacyVideoTimeScaleModeEnabled = @"com.apple.cmio.unit.file_writing_options.fcp_legacy_video_timescale_mode_enabled";
NSString * const kPrivateCMIOFileWritingOptionsKey_NumberOfAudioFramesToTrimFromAudioTrack = @"com.apple.cmio.unit.file_writing_options.number_of_audio_frames_to_trim_from_audio_track";
NSString * const kPrivateCMIOFileWritingOptionsKey_NumberOfVideoFramesToTrimFromVideoTrack = @"com.apple.cmio.unit.file_writing_options.number_of_video_frames_to_trim_from_video_track";
NSString * const kPrivateCMIOFileWritingOptionsKey_ReferenceAudioMoviesInVideoMovie = @"com.apple.cmio.unit.file_writing_options.reference_audio_movies_in_video_movie";
NSString * const kPrivateCMIOFileWritingOptionsKey_SampleDurationToTrimFromClosedCaptionsTrack = @"com.apple.cmio.unit.file_writing_options.sample_duration_to_trim_from_closed_captions_track";
NSString * const kPrivateCMIOFileWritingOptionsKey_TimeCodeSourceReferenceName = @"com.apple.cmio.unit.file_writing_options.timecode_source_reference_name";
NSString * const kPrivateCMIOFileWritingOptionsKey_TimecodeTrackEnabled = @"com.apple.cmio.unit.file_writing_options.timecode_track_enabled";
NSString * const kPrivateCMIOFileWritingOptionsKey_VideoTrackDimensionsAdjustmentUsingPASPEnabled = @"com.apple.cmio.unit.file_writing_options.video_track_dimensions_adjustment_using_pasp_enabled";
NSString * const kPrivateCMIOUnitNotification_SyncCorrectionAmountNeeded = @"com.apple.cmio.unit.notification.sync_correction_amount_needed";
