/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <MediaRemote/MediaRemote.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "MediaRemote.m must be compiled with MRC (-fno-objc-arc)"
#endif

MEDIAREMOTE_EXPORT NSString * const MRAVEndpointCarPlayVideoIsActiveDidChangeNotification = @"MRAVEndpointCarPlayVideoIsActiveDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVEndpointCarPlayVideoIsAllowedDidChangeNotification = @"MRAVEndpointCarPlayVideoIsAllowedDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVEndpointDeviceInfoDidChangeNotification = @"MRAVEndpointDeviceInfoDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVEndpointDeviceInfoUserInfoKey = @"MRAVEndpointDeviceInfoUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MRAVEndpointDidAddOutputDeviceNotification = @"MRAVEndpointDidAddOutputDeviceNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVEndpointDidChangeOutputDeviceNotification = @"MRAVEndpointDidChangeOutputDeviceNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVEndpointDidConnectNotification = @"MRAVEndpointDidConnectNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVEndpointDidDisconnectNotification = @"MRAVEndpointDidDisconnectNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVEndpointDidRemoveOutputDeviceNotification = @"MRAVEndpointDidRemoveOutputDeviceNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVEndpointGroupSessionHostingEligibilityDidChangeNotification = @"MRAVEndpointGroupSessionHostingEligibilityDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVEndpointGroupSessionInfoDidChangeNotification = @"MRAVEndpointGroupSessionInfoDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVEndpointGroupSessionInfoUserInfoKey = @"MRAVEndpointGroupSessionInfoUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MRAVEndpointOutputDeviceDataUserInfoKey = @"MRAVEndpointOutputDeviceDataUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MRAVEndpointOutputDeviceUserInfoKey = @"MRAVEndpointOutputDeviceUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MRAVEndpointOutputDevicesDidChangeNotification = @"kMRAVEndpointOutputDevicesDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVEndpointPreviousDeviceInfoUserInfoKey = @"MRAVEndpointPreviousDeviceInfoUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MRAVEndpointVolumeControlCapabilitiesDidChangeNotification = @"kMRAVEndpointVolumeControlCapabilitiesDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVEndpointVolumeControlCapabilitiesUserInfoKey = @"kMRAVEndpointVolumeControlCapabilitiesUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MRAVEndpointVolumeDidChangeNotification = @"kMRAVEndpointVolumeDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVEndpointVolumeMutedDidChangeNotification = @"MRAVEndpointVolumeMutedDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVEndpointVolumeMutedUserInfoKey = @"MRAVEndpointVolumeMutedUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MRAVEndpointVolumeUserInfoKey = @"kMRAVEndpointVolumeUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextDidAddLocalDeviceNotification = @"MRAVOutputContextDidAddLocalDeviceNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextDidAddOutputDeviceNotification = @"MRAVOutputContextDidAddOutputDeviceNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextDidAddPersonalDeviceNotification = @"MRAVOutputContextDidAddPersonalDeviceNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextDidBeginModificationNotification = @"MRAVOutputContextDidBeginModificationNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextDidChangeNotification = @"MRAVOutputContextDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextDidFinishModificationNotification = @"MRAVOutputContextDidFinishModificationNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextDidRemoveLocalDeviceNotification = @"MRAVOutputContextDidRemoveLocalDeviceNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextDidRemoveOutputDeviceNotification = @"MRAVOutputContextDidRemoveOutputDeviceNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextDidRemovePersonalDeviceNotification = @"MRAVOutputContextDidRemovePersonalDeviceNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextExistingOutputDeviceIdentifiersUserInfoKey = @"MRAVOutputContextExistingOutputDeviceIdentifiersUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextLocalDeviceDidChangeNotification = @"MRAVOutputContextLocalDeviceDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextManagerLocalDeviceDidChangeOutputContextNotification = @"MRAVOutputContextManagerLocalDeviceDidChangeOutputContextNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextModificationErrorUserInfoKey = @"kMRAVOutputContextModificationErrorUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextModificationIdentifierUserInfoKey = @"MRAVOutputContextModificationIdentifierUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextModificationInitiatorUserInfoKey = @"MRAVOutputContextModificationInitiatorUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextModificationOutputDeviceIdentifiersUserInfoKey = @"MRAVOutputContextModificationOutputDeviceIdentifiersUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextModificationRequestToAddLocalDeviceNotification = @"MRAVOutputContextModificationRequestToAddLocalDeviceNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextModificationRequestToAddOutputDeviceNotification = @"MRAVOutputContextModificationRequestToAddOutputDeviceNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextModificationRequestToClearPredictedRoutesNotifications = @"MRAVOutputContextModificationRequestToClearPredictedRoutesNotifications";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextModificationRequestToRemoveLocalDeviceNotification = @"MRAVOutputContextModificationRequestToRemoveLocalDeviceNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextModificationRequestToRemoveOutputDeviceNotification = @"MRAVOutputContextModificationRequestToRemoveOutputDeviceNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextModificationTypeUserInfoKey = @"kMRAVOutputContextModificationTypeUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextModificationWillAddLocalDeviceNotification = @"MRAVOutputContextModificationWillAddLocalDeviceNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextModificationWillAddOutputDeviceNotification = @"MRAVOutputContextModificationWillAddOutputDeviceNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextModificationWillRemoveLocalDeviceNotification = @"MRAVOutputContextModificationWillRemoveLocalDeviceNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextModificationWillRemoveOutputDeviceNotification = @"MRAVOutputContextModificationWillRemoveOutputDeviceNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextOutputDeviceDidChangeNotification = @"MRAVOutputContextOutputDeviceDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextOutputDeviceUserInfoKey = @"MRAVOutputContextOutputDeviceUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextOutputDevicesDidChangeNotification = @"MRAVOutputContextOutputDevicesDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextVolumeControlCapabilitiesDidChangeNotification = @"MRAVOutputContextVolumeControlCapabilitiesDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextVolumeControlCapabilitiesUserInfoKey = @"MRAVOutputContextVolumeControlCapabilitiesUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextVolumeDidChangeNotification = @"MRAVOutputContextVolumeDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextVolumeMutedDidChangeNotification = @"MRAVOutputContextVolumeMutedDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextVolumeMutedUserInfoKey = @"MRAVOutputContextVolumeMutedUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputContextVolumeUserInfoKey = @"MRAVOutputContextVolumeUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputDeviceB238ModelIDPrefix = @"AudioAccessory1,";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputDeviceB515CWiredModelID = @"05AC:110C";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputDeviceB520ModelID = @"AudioAccessory5,1";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputDeviceB520ModelIDPrefix = @"AudioAccessory5,";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputDeviceB620ModelIDPrefix = @"AudioAccessory6,";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputDeviceB825ModelID = @"76,4363";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputDeviceBeatsHeadphonesModelID = @"10507";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputDeviceBeatsPillModelID = @"204";
MEDIAREMOTE_EXPORT NSString * const MRAVOutputDeviceStudioDisplayModelID = @"Studio Display Audio Control";
MEDIAREMOTE_EXPORT NSString * const MRActiveGroupSessionInfoDidChangeNotification = @"MRActiveGroupSessionInfoDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const MRActiveGroupSessionInfoUserInfoKey = @"MRActiveGroupSessionInfoUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MRActivityAttributesKeyDiscoveredGroupSessionData = @"MRActivityAttributesKeyDiscoveredGroupSessionData";
MEDIAREMOTE_EXPORT NSString * const MRActivityAttributesKeyGroupSessionIdentifier = @"MRActivityAttributesKeyGroupSessionIdentifier";
MEDIAREMOTE_EXPORT NSString * const MRActivityAttributesKeyRelevanceScore = @"MRActivityAttributesKeyRelevanceScore";
MEDIAREMOTE_EXPORT NSString * const MRActivityAttributesKeyRouteIdentifier = @"MRActivityAttributesKeyRouteIdentifier";
MEDIAREMOTE_EXPORT NSString * const MRActivityAttributesKeyUIContext = @"MRActivityAttributesKeyUIContext";
MEDIAREMOTE_EXPORT NSString * const MRActivityDynamicAttributesKeyNowPlayingActivitySuppressedBundleIdentifiers = @"MRActivityDynamicAttributesKeyNowPlayingActivitySuppressedBundleIdentifiers";
MEDIAREMOTE_EXPORT NSString * const MRActivityDynamicAttributesKeyNowPlayingActivityUIState = @"MRActivityDynamicAttributesKeyNowPlayingActivityUIState";
MEDIAREMOTE_EXPORT NSString * const MRActivityDynamicAttributesKeyNowPlayingActivityUIStateLastUpdate = @"MRActivityDynamicAttributesKeyNowPlayingActivityUIStateLastUpdate";
MEDIAREMOTE_EXPORT NSString * const MRCSurfaceAmbient = @"Ambient";
MEDIAREMOTE_EXPORT NSString * const MRCSurfaceMirrorModule = @"MirrorModule";
MEDIAREMOTE_EXPORT NSString * const MRCSurfaceVolumeCC = @"VolumeCC";
MEDIAREMOTE_EXPORT NSString * const MRCSurfaceVolumeLockScreen = @"VolumeLockScreen";
MEDIAREMOTE_EXPORT NSString * const MRCompanionLinkClientActiveSystemEndpointUIDUserInfoKey = @"activeSystemEndpointUID";
MEDIAREMOTE_EXPORT NSString * const MRCompanionLinkClientEventAirplayActiveChanged = @"isAirplayActiveChangedEvent";
MEDIAREMOTE_EXPORT NSString * const MRCompanionLinkClientEventIsPlaying = @"isPlayingEvent";
MEDIAREMOTE_EXPORT NSString * const MRCompanionLinkClientEventOutputContextChanged = @"outputContextChangedEvent";
MEDIAREMOTE_EXPORT NSString * const MRCompanionLinkClientEventPlaybackSessionChanged = @"playbackSessionChanged";
MEDIAREMOTE_EXPORT NSString * const MRCompanionLinkClientEventShouldUpdateActiveSystemEndpoint = @"shouldUpdateActiveSystemEndpoint";
MEDIAREMOTE_EXPORT NSString * const MRCompanionLinkClientEventUpdateActiveSystemEndpoint = @"updateActiveSystemEndpoint";
MEDIAREMOTE_EXPORT NSString * const MRCompanionLinkClientRequestNowPlayingState = @"requestNowPlayingState";
MEDIAREMOTE_EXPORT NSString * const MRCompanionLinkClientRequestPlaybackSession = @"requestPlaybackSession";
MEDIAREMOTE_EXPORT NSString * const MRContentItemAnimatedArtworkFormatSquare = @"MRContentItemAnimatedArtworkFormatSquare";
MEDIAREMOTE_EXPORT NSString * const MRContentItemAnimatedArtworkFormatTall = @"MRContentItemAnimatedArtworkFormatTall";
MEDIAREMOTE_EXPORT NSString * const MRContentItemArtworkFormatStandard = @"MRContentItemArtworkFormatStandard";
MEDIAREMOTE_EXPORT NSString * const MRCriticalSectionTransitionKey = @"transition";
MEDIAREMOTE_EXPORT NSString * const MRCriticalSectionTransitionNotification = @"MRCriticalSectionTransitionNotification";
MEDIAREMOTE_EXPORT NSString * const MREndpointConnectionCorrelationIDUserInfoKey = @"MREndpointConnectionCorrelationIDUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MREndpointConnectionReasonUserInfoKey = @"MREndpointConnectionReasonUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MRExternalDeviceConnectionClientBundleIDUserInfoKey = @"MRExternalDeviceConnectionClientBundleIDUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MRExternalDeviceConnectionCorrelationIDUserInfoKey = @"MRExternalDeviceConnectionCorrelationIDUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MRExternalDeviceConnectionReasonUserInfoKey = @"MRExternalDeviceConnectionReasonUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MRExternalDeviceDeviceInfoDidChangeNotification = @"MRExternalDeviceDeviceInfoDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const MRExternalDeviceDeviceInfoUserInfoKey = @"MRExternalDeviceDeviceInfoUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MRExternalDevicePreviousDeviceInfoUserInfoKey = @"MRExternalDevicePreviousDeviceInfoUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MRExternalDeviceTransportDeviceInfoDidChangeNotification = @"MRExternalDeviceTransportDeviceInfoDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const MRExternalDeviceTransportNewDeviceInfoUserInfoKey = @"NewDeviceInfo";
MEDIAREMOTE_EXPORT NSString * const MRExternalDeviceTransportOldDeviceInfoUserInfoKey = @"OldDeviceInfo";
MEDIAREMOTE_EXPORT NSString * const MRGenericMessageSetNameKey = @"MRGenericMessageSetNameKey";
MEDIAREMOTE_EXPORT NSString * const MRGroupSessionEligibilityDidChangeNotification = @"MRGroupSessionEligibilityDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const MRGroupSessionEligibilityStatusUserInfoKey = @"MRGroupSessionEligibilityStatusUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MRGroupSessionError = @"MRGroupSessionError";
MEDIAREMOTE_EXPORT NSString * const MRGroupSessionEventOptionAssertionIdentifier = @"MRGroupSessionEventOptionAssertionIdentifier";
MEDIAREMOTE_EXPORT NSString * const MRGroupSessionEventOptionDiscoveredSessionIdentifier = @"MRGroupSessionEventOptionDiscoveredSessionIdentifier";
MEDIAREMOTE_EXPORT NSString * const MRGroupSessionEventOptionEventType = @"MRGroupSessionEventOptionEventType";
MEDIAREMOTE_EXPORT NSString * const MRGroupSessionEventOptionLaunchInBackground = @"MRGroupSessionEventOptionLaunchInBackground";
MEDIAREMOTE_EXPORT NSString * const MRGroupSessionEventOptionSessionIdentifier = @"MRGroupSessionEventOptionSessionIdentifier";
MEDIAREMOTE_EXPORT NSString * const MRGroupSessionNearbyContactDiscoveryPreferenceDidChangeNotification = @"MRGroupSessionNearbyContactDiscoveryPreferenceDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const MRIDSCompanionConnectionDeviceDidConnect = @"MRIDSCompanionConnectionDeviceDidConnect";
MEDIAREMOTE_EXPORT NSString * const MRIDSCompanionConnectionDeviceDidDisconnect = @"MRIDSCompanionConnectionDeviceDidDisconnect";
MEDIAREMOTE_EXPORT NSString * const MRIDSServiceMessageExternalDeviceConnectOptionsUserInfoKey = @"MRIDSServiceMessageExternalDeviceConnectOptionsUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MRIDSServiceMessageTypeConnectRemoteControl = @"ConnectRemoteControl";
MEDIAREMOTE_EXPORT NSString * const MRIDSServiceMessageTypeDisconnectRemoteControl = @"DisconnectRemoteControl";
MEDIAREMOTE_EXPORT NSString * const MRIDSServiceMessageTypeDiscovery = @"Discovery";
MEDIAREMOTE_EXPORT NSString * const MRIDSServiceMessageTypeProtobuf = @"Protobuf";
MEDIAREMOTE_EXPORT NSString * const MRIDSServiceMessageTypeRemoteControl = @"RemoteControl";
MEDIAREMOTE_EXPORT NSString * const MRIDSServiceMessageTypeResetConnection = @"Reset";
MEDIAREMOTE_EXPORT NSString * const MRIRRouteDeviceSpeakerRoute = @"Speaker";
MEDIAREMOTE_EXPORT NSString * const MRIRServiceTokenIdentifier = @"com.apple.mediaremoted";
MEDIAREMOTE_EXPORT NSString * const MRImageUtilitiesError = @"MRImageUtilitiesError";
MEDIAREMOTE_EXPORT NSString * const MRLocalGroupSessionInfoDidChangeNotification = @"MRActiveGroupSessionInfoDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const MRLocalGroupSessionInfoUserInfoKey = @"MRActiveGroupSessionInfoUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MRMediaRemoteDidUnregisterForNowPlayingNotification = @"MRMediaRemoteUnregisterForNowPlayingNotifications";
MEDIAREMOTE_EXPORT NSString * const MRMediaRemoteLockScreenControlsDidChangeDistributedNotification = @"com.apple.MediaRemote.lockScreenControlsDidChange";
MEDIAREMOTE_EXPORT NSString * const MRMediaRemoteOptionPrepareForSetQueueProactiveReasonType = @"MRMediaRemoteOptionPrepareForSetQueueProactiveReasonType";
MEDIAREMOTE_EXPORT NSString * const MRMediaRemoteOptionSystemAppPlaybackQueue = @"MRMediaRemoteOptionSystemAppPlaybackQueue";
MEDIAREMOTE_EXPORT NSString * const MRMediaRemotePickedRouteVolumeMutedDidChangeNotification = @"MRMediaRemotePickedRouteVolumeMutedDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const MRMediaRemoteProactiveRecommendedPlayerDidChangeNotification = @"MRMediaRemoteProactiveRecommendedPlayerDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const MRMediaRemoteProactiveRecommendedPlayerReasonUserInfoKey = @"MRMediaRemoteProactiveRecommendedPlayerReasonUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MRMediaRemoteServiceDidInvalidateNotification = @"MRMediaRemoteServiceDidInvalidateNotification";
MEDIAREMOTE_EXPORT NSString * const MRNowPlayingActivityActiveRouteIdentifier = @"ACTIVE";
MEDIAREMOTE_EXPORT NSString * const MRNowPlayingActivityLocalRouteIdentifier = @"LOCAL";
MEDIAREMOTE_EXPORT NSString * const MRNowPlayingPlaybackQueueNowPlayingItemChangedNotification = @"MRNowPlayingPlaybackQueueNowPlayingItemChangedNotification";
MEDIAREMOTE_EXPORT NSString * const MRNowPlayingRequestLocalRouteIdentifier = @"MRNowPlayingRequestLocalRouteIdentifier";
MEDIAREMOTE_EXPORT NSString * const MRNowPlayingSessionManagerActiveSessionWillBeHijackedByNativePlayback = @"MRNowPlayingSessionManagerActiveSessionWillBeHijackedByNativePlayback";
MEDIAREMOTE_EXPORT NSString * const MRNowPlayingSessionManagerIsSilentPrimaryDidChange = @"MRNowPlayingSessionManagerIsSilentPrimaryDidChange";
MEDIAREMOTE_EXPORT NSString * const MRNowPlayingSessionManagerLocalDeviceRoutingContextIDDidChange = @"MRNowPlayingSessionManagerLocalDeviceRoutingContextIDDidChange";
MEDIAREMOTE_EXPORT NSString * const MROriginNowPlayingPlaybackQueueNowPlayingItemChangedNotification = @"MROriginNowPlayingPlaybackQueueNowPlayingItemChangedNotification";
MEDIAREMOTE_EXPORT NSString * const MROutputContextDataSourceDidAddOutputDeviceNotification = @"MROutputContextDataSourceDidAddOutputDeviceNotification";
MEDIAREMOTE_EXPORT NSString * const MROutputContextDataSourceDidChangeOutputDeviceNotification = @"MROutputContextDataSourceDidChangeOutputDeviceNotification";
MEDIAREMOTE_EXPORT NSString * const MROutputContextDataSourceDidChangePredictedOutputDeviceNotification = @"MROutputContextDataSourceDidChangePredictedOutputDeviceNotification";
MEDIAREMOTE_EXPORT NSString * const MROutputContextDataSourceDidReloadNotification = @"MROutputContextDataSourceDidReloadNotification";
MEDIAREMOTE_EXPORT NSString * const MROutputContextDataSourceDidRemoveOutputDeviceNotification = @"MROutputContextDataSourceDidRemoveOutputDeviceNotification";
MEDIAREMOTE_EXPORT NSString * const MROutputContextDataSourceOutputDeviceDidChangeVolumeControlCapabilitiesNotification = @"MROutputContextDataSourceOutputDeviceDidChangeVolumeControlCapabilitiesNotification";
MEDIAREMOTE_EXPORT NSString * const MROutputContextDataSourceOutputDeviceDidChangeVolumeMutedNotification = @"MROutputContextDataSourceOutputDeviceDidChangeVolumeMutedNotification";
MEDIAREMOTE_EXPORT NSString * const MROutputContextDataSourceOutputDeviceDidChangeVolumeNotification = @"MROutputContextDataSourceOutputDeviceDidChangeVolumeNotification";
MEDIAREMOTE_EXPORT NSString * const MROutputContextDataSourceOutputDeviceUserInfoKey = @"MROutputContextDataSourceOutputDeviceUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MROutputContextDataSourceVolumeCapabilitiesUserInfoKey = @"MROutputContextDataSourceVolumeCapabilitiesUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MROutputContextDataSourceVolumeMutedUserInfoKey = @"MROutputContextDataSourceVolumeMutedUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MROutputContextDataSourceVolumeUserInfoKey = @"MROutputContextDataSourceVolumeUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MRPlaybackQueueParticipantsDidChangeForPlayerNotification = @"MRPlaybackQueueParticipantsDidChangeForPlayerNotification";
MEDIAREMOTE_EXPORT NSString * const MRPlayerPlaybackQueueNowPlayingItemChangedNotification = @"MRPlayerPlaybackQueueNowPlayingItemChangedNotification";
MEDIAREMOTE_EXPORT NSString * const MRPowerLogEventRemoteControlSession = @"RemoteControlSession";
MEDIAREMOTE_EXPORT NSString * const MRPowerLogInfoKeyClientBundleID = @"BundleID";
MEDIAREMOTE_EXPORT NSString * const MRPowerLogInfoKeyDeviceType = @"DeviceType";
MEDIAREMOTE_EXPORT NSString * const MRPowerLogInfoKeyReason = @"Reason";
MEDIAREMOTE_EXPORT NSString * const MRPowerLogInfoKeyRemoteControlConnectionID = @"ConnectionID";
MEDIAREMOTE_EXPORT NSString * const MRPowerLogInfoKeyRemoteControlConnectionIsActive = @"Active";
MEDIAREMOTE_EXPORT NSString * const MRPowerLogInfoKeyRemoteControlConnectionTransportType = @"TransportType";
MEDIAREMOTE_EXPORT NSString * const MRRequestDetailsInitiatorAccessory = @"Accessory";
MEDIAREMOTE_EXPORT NSString * const MRRequestDetailsInitiatorAirPlay = @"AirPlay";
MEDIAREMOTE_EXPORT NSString * const MRRequestDetailsInitiatorAirPlaySessionController = @"AirPlaySessionController";
MEDIAREMOTE_EXPORT NSString * const MRRequestDetailsInitiatorAlarm = @"Alarm";
MEDIAREMOTE_EXPORT NSString * const MRRequestDetailsInitiatorAutomation = @"Automation";
MEDIAREMOTE_EXPORT NSString * const MRRequestDetailsInitiatorBanner = @"Banner";
MEDIAREMOTE_EXPORT NSString * const MRRequestDetailsInitiatorCLI = @"CLI";
MEDIAREMOTE_EXPORT NSString * const MRRequestDetailsInitiatorInfer = @"Infer";
MEDIAREMOTE_EXPORT NSString * const MRRequestDetailsInitiatorIntent = @"Intent";
MEDIAREMOTE_EXPORT NSString * const MRRequestDetailsInitiatorPrewarming = @"Prewarming";
MEDIAREMOTE_EXPORT NSString * const MRRequestDetailsInitiatorProximity = @"Proximity";
MEDIAREMOTE_EXPORT NSString * const MRRequestDetailsInitiatorRoutePicker = @"RoutePicker";
MEDIAREMOTE_EXPORT NSString * const MRRequestDetailsInitiatorShortcut = @"Shortcut";
MEDIAREMOTE_EXPORT NSString * const MRRequestDetailsInitiatorSiri = @"Siri";
MEDIAREMOTE_EXPORT NSString * const MRRequestDetailsInitiatorStateRestoration = @"StateRestoration";
MEDIAREMOTE_EXPORT NSString * const MRRequestDetailsInitiatorSystemEndpointHelper = @"SystemEndpointHelper";
MEDIAREMOTE_EXPORT NSString * const MRRequestDetailsInitiatorUnknownAPIUsage = @"API";
MEDIAREMOTE_EXPORT NSString * const MRRequestDetailsInitiatorVolumeSlider = @"VolumeSlider";
MEDIAREMOTE_EXPORT NSString * const MRRequestDetailsInitiatorWorkout = @"Workout";
MEDIAREMOTE_EXPORT NSString * const MRUIContextGroupSession = @"MRUIContextGroupSession";
MEDIAREMOTE_EXPORT NSString * const MRUIContextGroupSessionNearby = @"MRUIContextGroupSessionNearby";
MEDIAREMOTE_EXPORT NSString * const MRUIContextNowPlaying = @"MRUIContextNowPlaying";
MEDIAREMOTE_EXPORT NSString * const MRUIContextRouteRecommendation = @"MRUIContextRouteRecommendation";
MEDIAREMOTE_EXPORT NSString * const MRUIContextScreenMirroring = @"MRUIContextScreenMirroring";
MEDIAREMOTE_EXPORT NSString * const MRUIContextUnknown = @"MRUIContextUnknown";
MEDIAREMOTE_EXPORT NSString * const MRUpdateActiveSystemEndpointRequestUserInfoKey = @"MRUpdateActiveSystemEndpointRequestUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const MRUserSettingsSystemVolumeCapabilitiesOverrideDidChange = @"MRUserSettingsSystemVolumeCapabilitiesOverrideDidChange";
MEDIAREMOTE_EXPORT NSString * const MRUserSettingsSystemVolumeOverrideDidChange = @"MRUserSettingsSystemVolumeOverrideDidChange";
MEDIAREMOTE_EXPORT NSString * const _MRCriticalSectionMonitorDidBecomeCriticalNotification = @"_MRCriticalSectionMonitorDidBecomeCriticalNotification";
MEDIAREMOTE_EXPORT NSString * const _MRCriticalSectionMonitorDidStopBeingCriticalNotification = @"_MRCriticalSectionMonitorDidStopBeingCriticalNotification";
MEDIAREMOTE_EXPORT NSString * const _MRDeviceInfoDidChangeNotification = @"_MRDeviceInfoDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const _MRGroupSessionEligibilityDidChangeNotification = @"_MRGroupSessionEligibilityDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const _MRGroupSessionEligibilityStatusDataUserInfoKey = @"_MRGroupSessionEligibilityStatusDataUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const _MRGroupSessionInfoDataUserInfoKey = @"_MRGroupSessionInfoDataUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const _MRGroupSessionInfoDidChangeNotification = @"_MRGroupSessionInfoDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const _MRGroupSessionMembersInitialSyncKey = @"_MRGroupSessionMembersInitialSyncKey";
MEDIAREMOTE_EXPORT NSString * const _MRGroupSessionParticipantsInitialSyncKey = @"_MRGroupSessionParticipantsInitialSyncKey";
MEDIAREMOTE_EXPORT NSString * const _MRGroupSessionPendingParticipantsInitialSyncKey = @"_MRGroupSessionPendingParticipantsInitialSyncKey";
MEDIAREMOTE_EXPORT NSString * const _MRGroupSessionPlaceholderInitialSyncKey = @"_MRGroupSessionPlaceholderInitialSyncKey";
MEDIAREMOTE_EXPORT NSString * const _MRGroupSessionStateInitialSyncKey = @"_MRGroupSessionStateInitialSyncKey";
MEDIAREMOTE_EXPORT NSString * const _MRGroupSessionTokenInitialSyncKey = @"_MRGroupSessionTokenInitialSyncKey";
MEDIAREMOTE_EXPORT NSString * const _MRMediaRemoteActiveOriginDidChangeNotification = @"_MRMediaRemoteActiveOriginDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const _MRMediaRemoteActivePlayerDidChange = @"_MRMediaRemoteActivePlayerDidChange";
MEDIAREMOTE_EXPORT NSString * const _MRMediaRemoteActiveSystemEndpointDidChangeNotification = @"_kMRMediaRemoteActiveSystemEndpointDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const _MRMediaRemoteApplicationClientStateDidChange = @"_MRMediaRemoteApplicationClientStateDidChange";
MEDIAREMOTE_EXPORT NSString * const _MRMediaRemoteApplicationDidForegroundNotification = @"_MRMediaRemoteApplicationDidForegroundNotification";
MEDIAREMOTE_EXPORT NSString * const _MRMediaRemoteApplicationDisplayNameDidChangeNotification = @"_MRMediaRemoteApplicationDisplayNameDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const _MRMediaRemoteApplicationHasDefaultSupportedCommandsUserInfoKey = @"_MRMediaRemoteApplicationHasSupportedCommandsUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const _MRMediaRemoteDefaultSupportedCommandsDidChangeNotification = @"_MRMediaRemoteDefaultSupportedCommandsDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const _MRMediaRemoteDeviceAvailableForMediaSuggestionsNotification = @"_MRMediaRemoteDeviceAvailableForMediaSuggestionsNotification";
MEDIAREMOTE_EXPORT NSString * const _MRMediaRemoteIsImplicitNowPlayingNotificationUserInfoKey = @"_MRMediaRemoteIsImplicitNowPlayingNotificationUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const _MRMediaRemoteIsImplicitPlayerNotificationUserInfoKey = @"_MRMediaRemoteIsImplicitPlayerNotificationUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const _MRMediaRemoteIsRestoringClientStateUserInfoKey = @"_MRMediaRemoteIsRestoringClientStateUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const _MRMediaRemoteNowPlayingApplicationDidRegister = @"_MRMediaRemoteNowPlayingApplicationDidRegister";
MEDIAREMOTE_EXPORT NSString * const _MRMediaRemoteNowPlayingApplicationDidUnregister = @"_MRMediaRemoteNowPlayingApplicationDidUnregister";
MEDIAREMOTE_EXPORT NSString * const _MRMediaRemoteNowPlayingPlayerDidRegister = @"_MRMediaRemoteNowPlayingPlayerDidRegister";
MEDIAREMOTE_EXPORT NSString * const _MRMediaRemoteNowPlayingPlayerDidUnregister = @"_MRMediaRemoteNowPlayingPlayerDidUnregister";
MEDIAREMOTE_EXPORT NSString * const _MRMediaRemoteOriginDidRegisterNotification = @"_MRMediaRemoteOriginDidRegisterNotification";
MEDIAREMOTE_EXPORT NSString * const _MRMediaRemoteOriginDidUnregisterNotification = @"_MRMediaRemoteOriginDidUnregisterNotification";
MEDIAREMOTE_EXPORT NSString * const _MRMediaRemoteOriginLastPlayingTimestampUserInfoKey = @"_MRMediaRemoteOriginLastPlayingTimestampUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const _MRMediaRemoteOriginNowPlayingApplicationDidChangeNotification = @"_MRMediaRemoteOriginNowPlayingApplicationDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const _MRMediaRemotePickedRouteIsMutedUserInfoKey = @"_MRMediaRemotePickedRouteIsMutedUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const _MRMediaRemotePickedRouteVolumeControlAvailabilityDidChangeNotification = @"_MPMediaRemotePickedRouteVolumeControlAvailabilityDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const _MRMediaRemotePickedRouteVolumeDidChangeNotification = @"_MPMediaRemotePickedRouteVolumeDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const _MRMediaRemotePlaybackDidTimeoutNotification = @"_MRMediaRemotePlaybackDidTimeoutNotification";
MEDIAREMOTE_EXPORT NSString * const _MRMediaRemotePlayerIsPlayingDidChangeNotification = @"_MRMediaRemotePlayerIsPlayingDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const _MRMediaRemotePlayerNowPlayingInfoDidChangeNotification = @"_MRMediaRemotePlayerNowPlayingInfoDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const _MRMediaRemotePlayerPlaybackStateDidChangeNotification = @"_MRMediaRemotePlayerPlaybackStateDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const _MRMediaRemotePlayerStateDidChange = @"_MRMediaRemotePlayerStateDidChange";
MEDIAREMOTE_EXPORT NSString * const _MRMediaRemotePlayerSupportedCommandsDidChangeNotification = @"_MRMediaRemotePlayerSupportedCommandsDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const _MRMediaRemoteWillSendCommandToPlayerNotification = @"_MRMediaRemoteWillSendCommandToPlayerNotification";
MEDIAREMOTE_EXPORT NSString * const _MRNowPlayingPlaybackQueueChangedNotification = @"_kMRNowPlayingPlaybackQueueChangedNotification";
MEDIAREMOTE_EXPORT NSString * const _MRPlayerPlaybackQueueContentItemArtworkChangedNotification = @"_MRPlayerPlaybackQueueContentItemArtworkChangedNotification";
MEDIAREMOTE_EXPORT NSString * const _MRPlayerPlaybackQueueContentItemsChangedNotification = @"_MRPlayerPlaybackQueueContentItemsChangedNotification";
MEDIAREMOTE_EXPORT NSString * const _MRPlayerPlaybackQueueNowPlayingItemDidChangeUserInfoKey = @"_MRPlayerPlaybackQueueNowPlayingItemDidChangeUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const _MRUserIdentityDataUserInfoKey = @"_MRUserIdentityDataUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const _MRUserIdentityDidChangeNotification = @"_MRUserIdentityDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const _kMRMediaRemotePlaybackErrorDataUserInfoKey = @"_kMRMediaRemotePlaybackErrorDataUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const _kMRPlaybackQueueRequestIDUserInfoKey = @"_kMRPlaybackQueueRequestIDUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRAVEndpointExternalDeviceInvalidatedNotification = @"kMRAVEndpointExternalDeviceInvalidatedNotification";
MEDIAREMOTE_EXPORT NSString * const kMRAVEndpointIdentifierUserInfoKey = @"kMRAVEndpointIdentifierUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRAVEndpointOutputDeviceIdentifierUserInfoKey = @"kMRAVEndpointOutputDeviceIdentifierUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRAVEndpointOutputDevicesDidChangeNotification = @"kMRAVEndpointOutputDevicesDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRAVEndpointPredictedOutputDeviceDidChangeNotification = @"kMRAVEndpointPredictedOutputDeviceDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRAVEndpointTopologyModificationFailureReasonUserInfoKey = @"kMRAVEndpointTopologyModificationFailureReasonUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRAVEndpointVolumeControlCapabilitiesDidChangeNotification = @"kMRAVEndpointVolumeControlCapabilitiesDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRAVEndpointVolumeControlCapabilitiesUserInfoKey = @"kMRAVEndpointVolumeControlCapabilitiesUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRAVEndpointVolumeDidChangeNotification = @"kMRAVEndpointVolumeDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRAVEndpointVolumeUserInfoKey = @"kMRAVEndpointVolumeUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRAVOutputContextDevicesDidChangeNotification = @"kMRAVOutputContextDevicesDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRAVOutputContextIdentifierUserInfoKey = @"kMRAVOutputContextIdentifierUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRAVOutputContextOutputDeviceIdentifierUserInfoKey = @"kMRAVOutputContextOutputDeviceIdentifierUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRAVOutputContextPredictedOutputDeviceDidChangeNotification = @"kMRAVOutputContextPredictedOutputDeviceDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRActiveDeviceInfoDidChangeNotification = @"kMRActiveDeviceInfoDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRActiveNowPlayingPlayerPathDataUserInfoKey = @"kMRActiveNowPlayingPlayerPathDataUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRActiveNowPlayingPlayerPathUserInfoKey = @"kMRActiveNowPlayingPlayerPathUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRApplicationActivityHasBegunNotification = @"kMRApplicationActivityHasBegunNotification";
MEDIAREMOTE_EXPORT NSString * const kMRApplicationActivityHasEndedNotification = @"kMRApplicationActivityHasEndedNotification";
MEDIAREMOTE_EXPORT NSString * const kMRApplicationActivityStatusDidChangeNotification = @"kMRApplicationActivityStatusDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRApplicationActivityUserInfoDataKey = @"kMRApplicationActivityUserInfoDataKey";
MEDIAREMOTE_EXPORT NSString * const kMRApplicationActivityUserInfoKey = @"kMRApplicationActivityUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRChangeActiveSystemEndpointChangeTypeKey = @"changeType";
MEDIAREMOTE_EXPORT NSString * const kMRChangeActiveSystemEndpointClientKey = @"client";
MEDIAREMOTE_EXPORT NSString * const kMRChangeActiveSystemEndpointIsLocalKey = @"isLocal";
MEDIAREMOTE_EXPORT NSString * const kMRChangeActiveSystemEndpointReasonKey = @"reason";
MEDIAREMOTE_EXPORT NSString * const kMRChangeActiveSystemEndpointTimeSinceLastChangeKey = @"timeSinceLastChange";
MEDIAREMOTE_EXPORT NSString * const kMRChangeActiveSystemEndpointTypeKey = @"endpointType";
MEDIAREMOTE_EXPORT NSString * const kMRChangeActiveSystemReasonExternalDevice = @"External device change request";
MEDIAREMOTE_EXPORT NSString * const kMRChangeActiveSystemReasonFallbackCouldNotResolve = @"Fallback to local: could not resolve UID";
MEDIAREMOTE_EXPORT NSString * const kMRChangeActiveSystemReasonInvalidRoute = @"Fallback to local: Invalid route connection";
MEDIAREMOTE_EXPORT NSString * const kMRChangeActiveSystemReasonMigrate = @"Queue handoff";
MEDIAREMOTE_EXPORT NSString * const kMRConnectionAllowAuthenticationPromptKey = @"allowsAuthenticationPrompt";
MEDIAREMOTE_EXPORT NSString * const kMRConnectionCreateIOStreamsDurationKey = @"createIOStreamsDuration";
MEDIAREMOTE_EXPORT NSString * const kMRConnectionFailureReasonKey = @"connectionFailureReason";
MEDIAREMOTE_EXPORT NSString * const kMRConnectionIsRetryKey = @"isRetry";
MEDIAREMOTE_EXPORT NSString * const kMRConnectionLoadDeviceInfoDurationKey = @"loadDeviceInfoDuration";
MEDIAREMOTE_EXPORT NSString * const kMRConnectionOpenSecuritySessionDurationKey = @"openSecuritySessionDuration";
MEDIAREMOTE_EXPORT NSString * const kMRConnectionReasonKey = @"reason";
MEDIAREMOTE_EXPORT NSString * const kMRConnectionRegisterCustomOriginDurationKey = @"registerCustomOriginDuration";
MEDIAREMOTE_EXPORT NSString * const kMRConnectionSyncClientStateDurationKey = @"syncClientStateDuration";
MEDIAREMOTE_EXPORT NSString * const kMRCredentialRequirementCharacterCountUserInfoKey = @"kMRCredentialRequirementCharacterCountUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRCredentialRequirementTypeUserInfoKey = @"kMRCredentialRequirementTypeUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRDeviceInfoDidChangeNotification = @"kMRDeviceInfoDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRDisconnectionRetryCount = @"retryCount";
MEDIAREMOTE_EXPORT NSString * const kMRDisconnectionWillAttemptReconnection = @"willAttemptReconnection";
MEDIAREMOTE_EXPORT NSString * const kMREventAppBundleIntKey = @"appBundleInt";
MEDIAREMOTE_EXPORT NSString * const kMREventAppBundleKey = @"appBundle";
MEDIAREMOTE_EXPORT NSString * const kMREventChangeActiveSystemEndpoint = @"com.apple.mediaremote.change-active-system-endpoint";
MEDIAREMOTE_EXPORT NSString * const kMREventConnection = @"com.apple.mediaremote.connection";
MEDIAREMOTE_EXPORT NSString * const kMREventDestinationCountKey = @"destinationCount";
MEDIAREMOTE_EXPORT NSString * const kMREventDestinationKey = @"destination";
MEDIAREMOTE_EXPORT NSString * const kMREventDisconnection = @"com.apple.mediaremote.disconnection";
MEDIAREMOTE_EXPORT NSString * const kMREventDurationKey = @"duration";
MEDIAREMOTE_EXPORT NSString * const kMREventErrorCodeKey = @"errorCode";
MEDIAREMOTE_EXPORT NSString * const kMREventErrorDescriptionKey = @"errorDescription";
MEDIAREMOTE_EXPORT NSString * const kMREventErrorDomainKey = @"errorDomain";
MEDIAREMOTE_EXPORT NSString * const kMREventGroupSessionCreate = @"com.apple.mediaremote.group-session.create";
MEDIAREMOTE_EXPORT NSString * const kMREventGroupSessionEnd = @"com.apple.mediaremote.group-session.end";
MEDIAREMOTE_EXPORT NSString * const kMREventGroupSessionIsHostKey = @"isHost";
MEDIAREMOTE_EXPORT NSString * const kMREventGroupSessionJoin = @"com.apple.mediaremote.group-session.join";
MEDIAREMOTE_EXPORT NSString * const kMREventGroupSessionJoinAttempt = @"com.apple.mediaremote.group-session.join-attempt";
MEDIAREMOTE_EXPORT NSString * const kMREventGroupSessionJoinAttemptWHAConnectionDurationKey = @"whaConnectionDuration";
MEDIAREMOTE_EXPORT NSString * const kMREventGroupSessionJoinAttemptWHAReconDurationKey = @"whaReconDuration";
MEDIAREMOTE_EXPORT NSString * const kMREventGroupSessionJoinPresenceAssertionDurationKey = @"presenceAssertionDuration";
MEDIAREMOTE_EXPORT NSString * const kMREventGroupSessionJoinProviderJoinDurationKey = @"providerJoinDuration";
MEDIAREMOTE_EXPORT NSString * const kMREventGroupSessionJoinRequestAutoApprovedReasonKey = @"autoApproveReasonEnum";
MEDIAREMOTE_EXPORT NSString * const kMREventGroupSessionJoinRequestHasOOBKeysKey = @"hasOobKeys";
MEDIAREMOTE_EXPORT NSString * const kMREventGroupSessionJoinRequestIsProxy = @"proxy";
MEDIAREMOTE_EXPORT NSString * const kMREventGroupSessionJoinRequestReceived = @"com.apple.mediaremote.group-session.join-request-received";
MEDIAREMOTE_EXPORT NSString * const kMREventGroupSessionJoinRequestSent = @"com.apple.mediaremote.group-session.join-request-sent";
MEDIAREMOTE_EXPORT NSString * const kMREventGroupSessionJoinResponseApprovedKey = @"approved";
MEDIAREMOTE_EXPORT NSString * const kMREventGroupSessionJoinResponseReceived = @"com.apple.mediaremote.group-session.join-response-received";
MEDIAREMOTE_EXPORT NSString * const kMREventGroupSessionJoinResponseSent = @"com.apple.mediaremote.group-session.join-response-sent";
MEDIAREMOTE_EXPORT NSString * const kMREventGroupSessionJoinResponseSentByHostKey = @"sentByHost";
MEDIAREMOTE_EXPORT NSString * const kMREventGroupSessionJoinSessionYieldDurationKey = @"sessionYieldDuration";
MEDIAREMOTE_EXPORT NSString * const kMREventGroupSessionJoinStateConnectedDurationKey = @"stateConnectedDuration";
MEDIAREMOTE_EXPORT NSString * const kMREventGroupSessionJoinStateJoinedDurationKey = @"stateJoinedDuration";
MEDIAREMOTE_EXPORT NSString * const kMREventGroupSessionLeaderLost = @"com.apple.mediaremote.group-session.leader-lost";
MEDIAREMOTE_EXPORT NSString * const kMREventGroupSessionNearbyNotificationDisplayed = @"com.apple.mediaremote.group-session.nearby-notification-displayed";
MEDIAREMOTE_EXPORT NSString * const kMREventGroupSessionPreLMIRequestReceived = @"com.apple.mediaremote.group-session.pre-lmi-request";
MEDIAREMOTE_EXPORT NSString * const kMREventGroupSessionPreLMIResponseSent = @"com.apple.mediaremote.group-session.pre-lmi-response";
MEDIAREMOTE_EXPORT NSString * const kMREventInformationalErrorCodeKey = @"informationalErrorCode";
MEDIAREMOTE_EXPORT NSString * const kMREventJoinSessionModeKey = @"joinModeEnum";
MEDIAREMOTE_EXPORT NSString * const kMREventNearbyNotificationTypeKey = @"notificationType";
MEDIAREMOTE_EXPORT NSString * const kMREventOriginatorKey = @"originator";
MEDIAREMOTE_EXPORT NSString * const kMREventQueueMigrate = @"com.apple.mediaremote.qhop";
MEDIAREMOTE_EXPORT NSString * const kMREventSendMRCommand = @"com.apple.mediaremote.send-mr-command";
MEDIAREMOTE_EXPORT NSString * const kMREventSessionCreatedNearbyGroupDurationKey = @"nearbyGroupDuration";
MEDIAREMOTE_EXPORT NSString * const kMREventSessionCreatedNearbyInvitationDurationKey = @"nearbyInvitationDuration";
MEDIAREMOTE_EXPORT NSString * const kMREventSessionCreatedRouteKey = @"routeEnum";
MEDIAREMOTE_EXPORT NSString * const kMREventTopologyModification = @"com.apple.mediaremote.topology-modification";
MEDIAREMOTE_EXPORT NSString * const kMREventVolumeModuleANCValueChanged = @"com.apple.mediaremote.volume-module.anc-value-changed";
MEDIAREMOTE_EXPORT NSString * const kMREventVolumeModuleExpand = @"com.apple.mediaremote.volume-module-expand";
MEDIAREMOTE_EXPORT NSString * const kMREventVolumeModuleNewValueKey = @"newValue";
MEDIAREMOTE_EXPORT NSString * const kMREventVolumeModuleOutputContextDescriptionKey = @"outputContextDescription";
MEDIAREMOTE_EXPORT NSString * const kMREventVolumeModulePreviousValueKey = @"previousValue";
MEDIAREMOTE_EXPORT NSString * const kMREventVolumeModuleSpatialValueChanged = @"com.apple.mediaremote.volume-module.spatial-value-changed";
MEDIAREMOTE_EXPORT NSString * const kMRExternalDeviceAllowPairingTXTRecordKey = @"AllowPairing";
MEDIAREMOTE_EXPORT NSString * const kMRExternalDeviceBluetoothAddressTXTRecordKey = @"BluetoothAddress";
MEDIAREMOTE_EXPORT NSString * const kMRExternalDeviceBonjourTypeGeneric = @"_mediaremote._tcp.";
MEDIAREMOTE_EXPORT NSString * const kMRExternalDeviceBonjourTypeTelevision = @"_mediaremotetv._tcp.";
MEDIAREMOTE_EXPORT NSString * const kMRExternalDeviceConnectionStateDidChangeNotification = @"kMRExternalDeviceConnectionStateDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRExternalDeviceConnectionStateUserInfoKey = @"kMRExternalDeviceConnectionStateUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRExternalDeviceEndpointDidChangeNotification = @"kMRExternalDeviceEndpointDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRExternalDeviceEndpointUserInfoKeyEndpoint = @"kMRExternalDeviceEndpointUserInfoKeyEndpoint";
MEDIAREMOTE_EXPORT NSString * const kMRExternalDeviceLocalAirPlayReceiverPairingIdentityKey = @"LocalAirPlayReceiverPairingIdentity";
MEDIAREMOTE_EXPORT NSString * const kMRExternalDeviceModelNameTXTRecordKey = @"ModelName";
MEDIAREMOTE_EXPORT NSString * const kMRExternalDeviceNameTXTRecordKey = @"Name";
MEDIAREMOTE_EXPORT NSString * const kMRExternalDeviceRemoteNowPlayingArtworkChanged = @"kMRTelevisionRemoteNowPlayingArtworkChanged";
MEDIAREMOTE_EXPORT NSString * const kMRExternalDeviceSystemBuildVersionTXTRecordKey = @"SystemBuildVersion";
MEDIAREMOTE_EXPORT NSString * const kMRExternalDeviceUniqueIdentifierTXTRecordKey = @"UniqueIdentifier";
MEDIAREMOTE_EXPORT NSString * const kMRExternalManagedConfigDeviceIDKey = @"macAddress";
MEDIAREMOTE_EXPORT NSString * const kMRLanguageOptionCharacteristicContainsOnlyForcedSubtitles = @"public.subtitles.forced-only";
MEDIAREMOTE_EXPORT NSString * const kMRLanguageOptionCharacteristicDescribesMusicAndSound = @"public.accessibility.describes-music-and-sound";
MEDIAREMOTE_EXPORT NSString * const kMRLanguageOptionCharacteristicDescribesVideo = @"public.accessibility.describes-video";
MEDIAREMOTE_EXPORT NSString * const kMRLanguageOptionCharacteristicDubbedTranslation = @"public.translation.dubbed";
MEDIAREMOTE_EXPORT NSString * const kMRLanguageOptionCharacteristicEasyToRead = @"public.easy-to-read";
MEDIAREMOTE_EXPORT NSString * const kMRLanguageOptionCharacteristicIsAuxiliaryContent = @"public.auxiliary-content";
MEDIAREMOTE_EXPORT NSString * const kMRLanguageOptionCharacteristicIsMainProgramContent = @"public.main-program-content";
MEDIAREMOTE_EXPORT NSString * const kMRLanguageOptionCharacteristicLanguageTranslation = @"public.translation";
MEDIAREMOTE_EXPORT NSString * const kMRLanguageOptionCharacteristicTranscribesSpokenDialog = @"public.accessibility.transcribes-spoken-dialog";
MEDIAREMOTE_EXPORT NSString * const kMRLanguageOptionCharacteristicVoiceOverTranslation = @"public.translation.voice-over";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteActiveEndpointChangeTypeUserInfoKey = @"kMRMediaRemoteActiveEndpointChangeTypeUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteActiveEndpointReasonUserInfoKey = @"kMRMediaRemoteActiveEndpointReasonUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteActiveEndpointTypeUserInfoKey = @"kMRMediaRemoteActiveEndpointTypeUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteActiveOriginDidChangeNotification = @"kMRMediaRemoteActiveOriginDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteActivePlayerDidChange = @"kMRMediaRemoteActivePlayerDidChange";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteActivePlayerPathsDidChange = @"kMRMediaRemoteActivePlayerPathsDidChange";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteActiveSystemEndpointDidChangeNotification = @"kMRMediaRemoteActiveSystemEndpointDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteApplicationClientStateDidChange = @"kMRMediaRemoteApplicationClientStateDidChange";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteApplicationDidForegroundNotification = @"kMRMediaRemoteApplicationDidForeground";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteApplicationDidReportPlaybackErrorNotification = @"kMRMediaRemoteApplicationDidReportPlaybackErrorNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteApplicationDisplayNameDidChangeNotification = @"kMRMediaRemoteApplicationDisplayNameDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteApplicationFinishedLoadingContentNotification = @"kMRMediaRemoteApplicationFinishedLoadingContentNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteApplicationForegroundUserInfoKey = @"kMRMediaRemoteApplicationForegroundUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteApplicationInitiatedPlaybackOfContentItemNotification = @"kMRMediaRemoteApplicationInitiatedPlaybackOfContentItemNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteApplicationInvalidatedBrowsableContentDataSourceNotification = @"kMRMediaRemoteApplicationInvalidatedBrowsableContentDataSourceNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteAudioFormatContentInfoDidChange = @"kMRMediaRemoteAudioFormatContentInfoDidChange";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteAvailableOriginsDidChangeNotification = @"kMRMediaRemoteAvailableOriginsDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteBrowsableContentAPIChangedNotification = @"kMRMediaRemoteBrowsableContentAPIChangedNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteBrowsableContentBundleIdentifierUserInfoKey = @"kMRMediaRemoteBrowsableContentBundleIdentifierUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteBrowsableContentEndpointChangedNotification = @"kMRMediaRemoteBrowsableContentEndpointChangedNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteBrowsableContentErrorCodeKey = @"kMRMediaRemoteBrowsableContentErrorCodeKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteBrowsableContentErrorDomainKey = @"kMRMediaRemoteBrowsableContentErrorDomainKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteBrowsableContentErrorLocalizedDescriptionKey = @"kMRMediaRemoteBrowsableContentErrorLocalizedDescriptionKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteBrowsableContentNowPlayingIdentifiersUpdatedNotification = @"kMRMediaRemoteBrowsableContentNowPlayingIdentifiersUpdatedNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandBundleIdentifierUserInfoKey = @"kMRMediaRemoteCommandBundleIdentifierUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoCanBeControlledByScrubbingKey = @"kMRMediaRemoteCommandInfoCanBeControlledByScrubbingKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoCurrentPlaybackSessionTypes = @"kMRMediaRemoteCommandInfoCurrentPlaybackSessionTypes";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoCurrentQueueEndAction = @"kMRMediaRemoteCommandInfoCurrentQueueEndAction";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoDialogOptions = @"kMRMediaRemoteCommandInfoDialogOptions";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoDisabledReason = @"kMRMediaRemoteCommandInfoDisabledReason";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoDoNotProxy = @"kMRMediaRemoteCommandInfoDoNotProxy";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoDoNotSync = @"kMRMediaRemoteCommandInfoDoNotSync";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoExtendedSupportedPlaybackRates = @"kMRMediaRemoteCommandInfoExtendedSupportedPlaybackRates";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoIsActiveKey = @"kMRMediaRemoteCommandInfoIsActiveKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoLastSectionContentItemID = @"kMRMediaRemoteCommandInfoLastSectionContentItemID";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoLocalizedShortTitleKey = @"kMRMediaRemoteCommandInfoLocalizedShortTitleKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoLocalizedTitleKey = @"kMRMediaRemoteCommandInfoLocalizedTitleKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoMaximumRatingKey = @"kMRMediaRemoteCommandInfoMaximumRatingKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoMinimumRatingKey = @"kMRMediaRemoteCommandInfoMinimumRatingKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoNumberOfAvailableSkips = @"kMRMediaRemoteCommandInfoNumberOfAvailableSkips";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoPlaybackQueueType = @"kMRMediaRemoteCommandInfoPlaybackQueueType";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoPlaybackSessionIdentifier = @"kMRMediaRemoteCommandInfoPlaybackSessionIdentifier";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoPlaybackSessionPriority = @"kMRMediaRemoteCommandInfoPlaybackSessionPriority";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoPlaybackSessionRequirements = @"kMRMediaRemoteCommandInfoPlaybackSessionRequirements";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoPlaybackSessionRevision = @"kMRMediaRemoteCommandInfoPlaybackSessionRevision";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoPreferredIntervalsKey = @"kMRMediaRemoteCommandInfoPreferredIntervalsKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoPreferredPlaybackRate = @"kMRMediaRemoteCommandInfoPreferredPlaybackRate";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoPresentationStyleKey = @"kMRMediaRemoteCommandInfoPresentationStyleKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoPreservesQueueEndActionKey = @"kMRMediaRemoteCommandInfoPreservesQueueEndActionKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoPreservesRepeatModeKey = @"kMRMediaRemoteCommandInfoPreservesRepeatModeKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoPreservesShuffleModeKey = @"kMRMediaRemoteCommandInfoPreservesShuffleModeKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoProactiveCommandOptions = @"kMRMediaRemoteCommandInfoProactiveCommandOptions";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoPurchaseCommandState = @"kMRMediaRemoteCommandInfoPurchaseCommandState";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoRepeatMode = @"kMRMediaRemoteCommandInfoRepeatMode";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoShuffleMode = @"kMRMediaRemoteCommandInfoShuffleMode";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoSkipFrequency = @"kMRMediaRemoteCommandInfoSkipFrequency";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoSkipInterval = @"kMRMediaRemoteCommandInfoSkipInterval";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoSleepTimerFireDate = @"kMRMediaRemoteCommandInfoSleepTimerFireDate";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoSleepTimerStopMode = @"kMRMediaRemoteCommandInfoSleepTimerStopMode";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoSleepTimerTime = @"kMRMediaRemoteCommandInfoSleepTimerTime";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoSpecializedQueues = @"kMRMediaRemoteCommandInfoSpecializedQueues";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoSupportedCustomPlaybackQueueIdentifiers = @"kMRMediaRemoteCommandInfoSupportedCustomPlaybackQueueIdentifiers";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoSupportedInsertionPositions = @"kMRMediaRemoteCommandInfoSupportedInsertionPositions";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoSupportedPlaybackQueueTypes = @"kMRMediaRemoteCommandInfoSupportedPlaybackQueueTypes";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoSupportedPlaybackRates = @"kMRMediaRemoteCommandInfoSupportedPlaybackRates";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoSupportedPlaybackSessionIdentifiers = @"kMRMediaRemoteCommandInfoSupportedPlaybackSessionIdentifiers";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoSupportedPlaybackSessionTypes = @"kMRMediaRemoteCommandInfoSupportedPlaybackSessionTypes";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoSupportedQueueEndActions = @"kMRMediaRemoteCommandInfoSupportedQueueEndActions";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoSupportedRepeatModes = @"kMRMediaRemoteCommandInfoSupportedRepeatModes";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoSupportedShuffleModes = @"kMRMediaRemoteCommandInfoSupportedShuffleModes";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoSupportsReferencePosition = @"kMRMediaRemoteCommandInfoSupportsReferencePosition";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoTailInsertionContentItemID = @"kMRMediaRemoteCommandInfoTailInsertionContentItemID";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoTransitionStyle = @"kMRMediaRemoteCommandInfoTransitionStyle";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoUpNextItemCount = @"kMRMediaRemoteCommandInfoUpNextItemCount";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoVocalsControlActive = @"kMRMediaRemoteCommandInfoVocalsControlActive";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoVocalsControlContinuous = @"kMRMediaRemoteCommandInfoVocalsControlContinuous";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoVocalsControlLevel = @"kMRMediaRemoteCommandInfoVocalsControlLevel";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoVocalsControlMaxLevel = @"kMRMediaRemoteCommandInfoVocalsControlMaxLevel";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandInfoVocalsControlMinLevel = @"kMRMediaRemoteCommandInfoVocalsControlMinLevel";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandPIDUserInfoKey = @"kMRMediaRemoteCommandPIDUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteCommandResponseUserInfoKey = @"kMRMediaRemoteCommandResponseUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteContentItemsUpdatedNotification = @"kMRMediaRemoteContentItemsUpdatedNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteElectedPlayerDidChangeNotification = @"kMRMediaRemoteElectedPlayerDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteElectedPlayerReasonUserInfoKey = @"kMRMediaRemoteElectedPlayerReasonUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteErrorExternalDevicePairingLockOutDelayUserInfoKey = @"kMRMediaRemoteErrorExternalDevicePairingLockOutDelayUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteErrorTelevisionPairingLockOutDelayUserInfoKey = @"kMRMediaRemoteErrorTelevisionPairingLockOutDelayUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteExternalScreenTypeDidChangeNotification = @"kMRMediaRemoteExternalScreenTypeDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteExternalScreenTypeUserInfoKey = @"kMRMediaRemoteExternalScreenTypeUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteFrameworkBundleIdentifier = @"com.apple.MediaRemote";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteFrameworkErrorDomain = @"kMRMediaRemoteFrameworkErrorDomain";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteIndexPathDataUserInfoKey = @"kMRMediaRemoteIndexPathDataUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteLockScreenControlsDidActivateNotification = @"kMRMediaRemoteLockScreenControlsDidActivateNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteLockScreenControlsDidAppearNotification = @"kMRMediaRemoteLockScreenControlsDidAppearNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteLockScreenControlsDidDeactivateNotification = @"kMRMediaRemoteLockScreenControlsDidDeactivateNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteLockScreenControlsDidDisappearNotification = @"kMRMediaRemoteLockScreenControlsDidDisappearNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteLockScreenControlsPlayerPathDidChangeNotification = @"kMRMediaRemoteLockScreenControlsPlayerPathDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteMediaControlsConfigurationKey = @"kMRMediaRemoteMediaControlsConfigurationKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteMediaControlsLanguageOptionsCenterKey = @"kMRMediaRemoteMediaControlsLanguageOptionsCenterKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteMediaControlsLanguageOptionsRouteUIDKey = @"kMRMediaRemoteMediaControlsLanguageOptionsRouteUIDKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteMediaTypeAudio = @"kMRMediaRemoteNowPlayingInfoTypeAudio";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteMediaTypeAudioBook = @"MRMediaRemoteMediaTypeAudioBook";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteMediaTypeITunesRadio = @"kMRMediaRemoteMediaTypeITunesRadio";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteMediaTypeITunesU = @"MRMediaRemoteMediaTypeITunesU";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteMediaTypeImage = @"kMRMediaRemoteMediaTypeImage";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteMediaTypeMusic = @"MRMediaRemoteMediaTypeMusic";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteMediaTypePodcast = @"MRMediaRemoteMediaTypePodcast";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteMediaTypeVideo = @"kMRMediaRemoteNowPlayingInfoTypeVideo";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingApplicationClientStateDidChange = @"kMRMediaRemoteNowPlayingApplicationClientStateDidChange";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingApplicationDidChangeNotification = @"kMRMediaRemoteNowPlayingApplicationDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingApplicationDidForegroundNotification = @"kMRMediaRemoteNowPlayingApplicationDidForegroundNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingApplicationDidRegister = @"kMRMediaRemoteNowPlayingApplicationDidRegister";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingApplicationDidRegisterCanBeNowPlaying = @"kMRMediaRemoteNowPlayingApplicationDidRegisterCanBeNowPlaying";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingApplicationDidUnregister = @"kMRMediaRemoteNowPlayingApplicationDidUnregister";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingApplicationDidUnregisterCanBeNowPlaying = @"kMRMediaRemoteNowPlayingApplicationDidUnregisterCanBeNowPlaying";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingApplicationDisplayNameDidChangeNotification = @"kMRMediaRemoteNowPlayingApplicationDisplayNameDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingApplicationDisplayNameUserInfoKey = @"kMRMediaRemoteNowPlayingApplicationDisplayNameUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingApplicationIsPlayingDidChangeNotification = @"kMRMediaRemoteNowPlayingApplicationIsPlayingDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingApplicationIsPlayingUserInfoKey = @"kMRMediaRemoteNowPlayingApplicationIsPlayingUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingApplicationPIDUserInfoKey = @"kMRMediaRemoteNowPlayingApplicationPIDUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingApplicationPlaybackStateDidChangeNotification = @"kMRMediaRemoteNowPlayingApplicationPlaybackStateDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingCollectionInfoCollectionTypeAlbum = @"kMRMediaRemoteNowPlayingCollectionInfoCollectionTypeAlbum";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingCollectionInfoCollectionTypePlaylist = @"kMRMediaRemoteNowPlayingCollectionInfoCollectionTypePlaylist";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingCollectionInfoCollectionTypeRadio = @"kMRMediaRemoteNowPlayingCollectionInfoCollectionTypeRadio";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingCollectionInfoKeyCollectionType = @"kMRMediaRemoteNowPlayingCollectionInfoKeyCollectionType";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingCollectionInfoKeyIdentifiers = @"kMRMediaRemoteNowPlayingCollectionInfoKeyIdentifiers";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingCollectionInfoKeyTitle = @"kMRMediaRemoteNowPlayingCollectionInfoKeyTitle";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingExternalTouchBarInvocationNotification = @"kMRMediaRemoteNowPlayingExternalTouchBarInvocationNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoAlbum = @"kMRMediaRemoteNowPlayingInfoAlbum";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoAlbumiTunesStoreAdamIdentifier = @"kMRMediaRemoteNowPlayingInfoAlbumiTunesStoreAdamIdentifier";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoAppMetrics = @"kMRMediaRemoteNowPlayingInfoAppMetrics";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoArtist = @"kMRMediaRemoteNowPlayingInfoArtist";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoArtistiTunesStoreAdamIdentifier = @"kMRMediaRemoteNowPlayingInfoArtistiTunesStoreAdamIdentifier";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoArtworkData = @"kMRMediaRemoteNowPlayingInfoArtworkData";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoArtworkDataHeight = @"kMRMediaRemoteNowPlayingInfoArtworkDataHeight";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoArtworkDataWidth = @"kMRMediaRemoteNowPlayingInfoArtworkDataWidth";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoArtworkIdentifier = @"kMRMediaRemoteNowPlayingInfoArtworkIdentifier";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoArtworkMIMEType = @"kMRMediaRemoteNowPlayingInfoArtworkMIMEType";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoArtworkURL = @"kMRMediaRemoteNowPlayingInfoArtworkURL";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoAssetURL = @"kMRMediaRemoteNowPlayingInfoAssetURL";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoAvailableLanguageOptionsData = @"kMRMediaRemoteNowPlayingInfoAvailableLanguageOptionsData";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoBrandIdentifier = @"kMRMediaRemoteNowPlayingInfoBrandIdentifier";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoCalculatedElapsedTime = @"kMRMediaRemoteNowPlayingInfoCalculatedElapsedTime";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoChapterNumber = @"kMRMediaRemoteNowPlayingInfoChapterNumber";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoClientPropertiesData = @"kMRMediaRemoteNowPlayingInfoClientPropertiesData";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoCollectionIdentifier = @"kMRMediaRemoteNowPlayingInfoCollectionIdentifier";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoCollectionInfo = @"kMRMediaRemoteNowPlayingInfoCollectionInfo";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoComposer = @"kMRMediaRemoteNowPlayingInfoComposer";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoContentItemIdentifier = @"kMRMediaRemoteNowPlayingInfoContentItemIdentifier";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoCurrentLanguageOptionsData = @"kMRMediaRemoteNowPlayingInfoCurrentLanguageOptionsData";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoCurrentPlaybackDate = @"kMRMediaRemoteNowPlayingInfoCurrentPlaybackDate";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoDefaultPlaybackRate = @"kMRMediaRemoteNowPlayingInfoDefaultPlaybackRate";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoDidChangeNotification = @"kMRMediaRemoteNowPlayingInfoDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoDiscNumber = @"kMRMediaRemoteNowPlayingInfoDiscNumber";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoDownloadProgress = @"kMRMediaRemoteNowPlayingInfoDownloadProgress";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoDownloadState = @"kMRMediaRemoteNowPlayingInfoDownloadState";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoDuration = @"kMRMediaRemoteNowPlayingInfoDuration";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoElapsedTime = @"kMRMediaRemoteNowPlayingInfoElapsedTime";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoExcludeFromSuggestions = @"kMRMediaRemoteNowPlayingInfoExcludeFromSuggestions";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoExternalContentIdentifier = @"kMRMediaRemoteNowPlayingInfoExternalContentIdentifier";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoExternalProfileIdentifier = @"kMRMediaRemoteNowPlayingInfoExternalProfileIdentifier";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoGenre = @"kMRMediaRemoteNowPlayingInfoGenre";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoInternationalStandardRecordingCode = @"kMRMediaRemoteNowPlayingInfoInternationalStandardRecordingCode";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoIsAdvertisement = @"kMRMediaRemoteNowPlayingInfoIsAdvertisement";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoIsAlwaysLive = @"kMRMediaRemoteNowPlayingInfoIsAlwaysLive";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoIsBanned = @"kMRMediaRemoteNowPlayingInfoIsBanned";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoIsExplicitTrack = @"kMRMediaRemoteNowPlayingInfoIsExplicitTrack";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoIsInTransition = @"kMRMediaRemoteNowPlayingInfoIsInTransition";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoIsInWishList = @"kMRMediaRemoteNowPlayingInfoIsInWishList";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoIsLiked = @"kMRMediaRemoteNowPlayingInfoIsLiked";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoIsLoading = @"kMRMediaRemoteNowPlayingInfoIsLoading";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoIsMusicApp = @"kMRMediaRemoteNowPlayingInfoIsMusicApp";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoIsSharable = @"kMRMediaRemoteNowPlayingInfoIsSharable";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoIsSteerable = @"kMRMediaRemoteNowPlayingInfoIsSteerable";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoIsVideosApp = @"kMRMediaRemoteNowPlayingInfoIsVideosApp";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoMediaType = @"kMRMediaRemoteNowPlayingInfoMediaType";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoPlaybackProgress = @"kMRMediaRemoteNowPlayingInfoPlaybackProgress";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoPlaybackRate = @"kMRMediaRemoteNowPlayingInfoPlaybackRate";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoPlaylistGlobalIdentifier = @"kMRMediaRemoteNowPlayingInfoPlaylistGlobalIdentifier";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoProhibitsSkip = @"kMRMediaRemoteNowPlayingInfoProhibitsSkip";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoPurchaseInfoData = @"kMRMediaRemoteNowPlayingInfoPurchaseInfoData";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoQueueIndex = @"kMRMediaRemoteNowPlayingInfoQueueIndex";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoRadioStationHash = @"kMRMediaRemoteNowPlayingInfoRadioStationHash";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoRadioStationIdentifier = @"kMRMediaRemoteNowPlayingInfoRadioStationIdentifier";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoRadioStationName = @"kMRMediaRemoteNowPlayingInfoRadioStationName";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoRadioStationStringIdentifier = @"kMRMediaRemoteNowPlayingInfoRadioStationStringIdentifier";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoRepeatMode = @"kMRMediaRemoteNowPlayingInfoRepeatMode";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoServiceIdentifier = @"kMRMediaRemoteNowPlayingInfoServiceIdentifier";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoShuffleMode = @"kMRMediaRemoteNowPlayingInfoShuffleMode";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoSquareAnimatedArtwork = @"kMRMediaRemoteNowPlayingInfoSquareAnimatedArtwork";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoSquareAnimatedArtworkIdentifier = @"kMRMediaRemoteNowPlayingInfoSquareAnimatedArtworkIdentifier";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoStartTime = @"kMRMediaRemoteNowPlayingInfoStartTime";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoSupportsFastForward15Seconds = @"kMRMediaRemoteNowPlayingInfoSupportsFastForward15Seconds";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoSupportsIsBanned = @"kMRMediaRemoteNowPlayingInfoSupportsIsBanned";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoSupportsIsLiked = @"kMRMediaRemoteNowPlayingInfoSupportsIsLiked";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoSupportsRewind15Seconds = @"kMRMediaRemoteNowPlayingInfoSupportsRewind15Seconds";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoSupportsWishlisting = @"kMRMediaRemoteNowPlayingInfoSupportsWishlisting";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoTallAnimatedArtwork = @"kMRMediaRemoteNowPlayingInfoTallAnimatedArtwork";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoTallAnimatedArtworkIdentifier = @"kMRMediaRemoteNowPlayingInfoTallAnimatedArtworkIdentifier";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoTimestamp = @"kMRMediaRemoteNowPlayingInfoTimestamp";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoTitle = @"kMRMediaRemoteNowPlayingInfoTitle";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoTotalChapterCount = @"kMRMediaRemoteNowPlayingInfoTotalChapterCount";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoTotalDiscCount = @"kMRMediaRemoteNowPlayingInfoTotalDiscCount";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoTotalQueueCount = @"kMRMediaRemoteNowPlayingInfoTotalQueueCount";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoTotalTrackCount = @"kMRMediaRemoteNowPlayingInfoTotalTrackCount";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoTrackNumber = @"kMRMediaRemoteNowPlayingInfoTrackNumber";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoTypeAudio = @"kMRMediaRemoteNowPlayingInfoTypeAudio";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoTypeVideo = @"kMRMediaRemoteNowPlayingInfoTypeVideo";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoUniqueIdentifier = @"kMRMediaRemoteNowPlayingInfoUniqueIdentifier";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoUserInfo = @"kMRMediaRemoteNowPlayingInfoUserInfo";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoiTunesStoreIdentifier = @"kMRMediaRemoteNowPlayingInfoiTunesStoreIdentifier";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingInfoiTunesStoreSubscriptionAdamIdentifier = @"kMRMediaRemoteNowPlayingInfoiTunesStoreSubscriptionAdamIdentifier";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingPlaybackQueueDidChangeNotification = @"kMRMediaRemoteNowPlayingPlaybackQueueDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingPlayerDidChange = @"kMRMediaRemoteNowPlayingPlayerDidChange";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingPlayerDidRegister = @"kMRMediaRemoteNowPlayingPlayerDidRegister";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingPlayerDidRegisterCanBeNowPlaying = @"kMRMediaRemoteNowPlayingPlayerDidRegisterCanBeNowPlaying";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingPlayerDidUnregister = @"kMRMediaRemoteNowPlayingPlayerDidUnregister";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingPlayerDidUnregisterCanBeNowPlaying = @"kMRMediaRemoteNowPlayingPlayerDidUnregisterCanBeNowPlaying";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteNowPlayingPlayerStateDidChange = @"kMRMediaRemoteNowPlayingPlayerStateDidChange";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionAffiliateIdentifier = @"kMRMediaRemoteOptionAffiliateIdentifier";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionAlwaysIgnoreDuringCall = @"kMRMediaRemoteOptionAlwaysIgnoreDuringCall";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionAlwaysIgnoreDuringSharePlay = @"kMRMediaRemoteOptionAlwaysIgnoreDuringSharePlay";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionApplicationUserIdentity = @"kMRMediaRemoteOptionApplicationUserIdentity";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionAssistantCommandSendTimestamp = @"kMRMediaRemoteOptionAssistantCommandSendTimestamp";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionAssistantSetQueueTrueCompletion = @"kMRMediaRemoteOptionAssistantSetQueueTrueCompletion";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionAssistantTTSEndTimestamp = @"kMRMediaRemoteOptionAssistantTTSEndTimestamp";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionAssociatedParticipantIdentifier = @"kMRMediaRemoteOptionAssociatedParticipantIdentifier";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionBeginSeek = @"kMRMediaRemoteOptionBeginSeek";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionBookmarkiTunesDestination = @"kMRMediaRemoteOptionBookmarkiTunesDestination";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionChangeLanguageOptionSetting = @"kMRMediaRemoteOptionChangeLanguageOptionSetting";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionClientPreferredLanguages = @"kMRMediaRemoteOptionClientPreferredLanguages";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionCommandBroadcasted = @"kMRMediaRemoteOptionCommandBroadcasted";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionCommandID = @"kMRMediaRemoteOptionCommandID";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionCommandSequenceUUID = @"kMRMediaRemoteOptionCommandSequenceUUID";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionCommandTimeout = @"kMRMediaRemoteOptionCommandTimeout";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionCommandType = @"kMRMediaRemoteOptionCommandType";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionContentItemID = @"kMRMediaRemoteOptionContentItemID";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionContextID = @"kMRMediaRemoteOptionContextID";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionDelegateAccountData = @"kMRMediaRemoteOptionDelegateAccountData";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionDelegateAccountDataType = @"kMRMediaRemoteOptionDelegateAccountDataType";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionDesiredSessionID = @"kMRMediaRemoteOptionDesiredSessionID";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionDestinationAppDisplayID = @"kMRMediaRemoteOptionDestinationAppDisplayID";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionDestinationDeviceUIDs = @"kMRMediaRemoteOptionDestinationDeviceUIDs";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionDialogOptions = @"kMRMediaRemoteOptionDialogOptions";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionDirectUserInteraction = @"kMRMediaRemoteOptionDirectUserInteraction";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionDisableFallbackContent = @"kMRMediaRemoteOptionDisableFallbackContent";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionDisableImplicitAppLaunchBehaviors = @"kMRMediaRemoteOptionDisableImplicitAppLaunchBehaviors";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionEndSeek = @"kMRMediaRemoteOptionEndSeek";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionEnhanceDialogueActive = @"kMRMediaRemoteOptionEnhanceDialogueActive";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionEventNoticeIdentifier = @"kMRMediaRemoteOptionEventNoticeIdentifier";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionEventNoticeType = @"kMRMediaRemoteOptionEventNoticeType";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionHomeKitUserIdentifier = @"kMRMediaRemoteOptionHomeKitUserIdentifier";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionInsertAfterContentItemID = @"kMRMediaRemoteOptionInsertAfterContentItemID";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionInsertBeforeContentItemID = @"kMRMediaRemoteOptionInsertBeforeContentItemID";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionInterruptionEvent = @"kMRMediaRemoteOptionInterruptionEvent";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionIsExternalPlayerCommand = @"kMRMediaRemoteOptionIsExternalPlayerCommand";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionIsNegative = @"kMRMediaRemoteOptionIsNegative";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionIsRedirectingCommand = @"kMRMediaRemoteOptionIsRedirectingCommand";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionLanguageOptionData = @"kMRMediaRemoteOptionLanguageOptionData";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionMediaType = @"kMRMediaRemoteOptionMediaType";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionNowPlayingContentItemID = @"kMRMediaRemoteOptionNowPlayingContentItemID";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionOriginatedFromRemoteDevice = @"kMRMediaRemoteOptionOriginatedFromRemoteDevice";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionOriginatingDeviceUID = @"kMRMediaRemoteOptionOriginatingDeviceUID";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionPlaybackAuthorizationToken = @"kMRMediaRemoteOptionPlaybackAuthorizationToken";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionPlaybackPosition = @"kMRMediaRemoteOptionPlaybackPosition";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionPlaybackProgress = @"kMRMediaRemoteOptionPlaybackProgress";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionPlaybackQueueDestinationOffset = @"kMRMediaRemoteOptionPlaybackQueueDestinationOffset";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionPlaybackQueueInsertionPosition = @"kMRMediaRemoteOptionPlaybackQueueInsertionPosition";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionPlaybackQueueOffset = @"kMRMediaRemoteOptionPlaybackQueueOffset";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionPlaybackRate = @"kMRMediaRemoteOptionPlaybackRate";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionPlaybackSessionData = @"kMRMediaRemoteOptionPlaybackSessionData";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionPlaybackSessionFilePath = @"kMRMediaRemoteOptionPlaybackSessionFilePath";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionPlaybackSessionIdentifier = @"kMRMediaRemoteOptionPlaybackSessionIdentifier";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionPlaybackSessionMetadata = @"kMRMediaRemoteOptionPlaybackSessionMetadata";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionPlaybackSessionPriority = @"kMRMediaRemoteOptionPlaybackSessionPriority";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionPlaybackSessionRevision = @"kMRMediaRemoteOptionPlaybackSessionRevision";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionPlaybackSessionType = @"kMRMediaRemoteOptionPlaybackSessionType";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionPredefinedPlaybackRate = @"kMRMediaRemoteOptionPredefinedPlaybackRate";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionPrepareForSetQueueIsProactive = @"kMRMediaRemoteOptionPrepareForSetQueueIsProactive";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionPrepareForSetQueueProactiveReason = @"kMRMediaRemoteOptionPrepareForSetQueueProactiveReason";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionPrivateListeningEnabled = @"kMRMediaRemoteOptionPrivateListeningEnabled";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionQueueEndAction = @"kMRMediaRemoteOptionQueueEndAction";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionRating = @"kMRMediaRemoteOptionRating";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionReferencePosition = @"kMRMediaRemoteOptionReferencePosition";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionRemoteControlInterfaceIdentifier = @"kMRMediaRemoteOptionRemoteControlInterfaceIdentifier";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionRepeatMode = @"kMRMediaRemoteOptionRepeatMode";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionRequestDefermentToPlaybackQueuePosition = @"kMRMediaRemoteOptionRequestDefermentToPlaybackQueuePosition";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionSandboxExtensionToken = @"kMRMediaRemoteOptionSanboxExtensionToken";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionSendOptionsNumber = @"kMRMediaRemoteOptionSendOptionsNumber";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionSenderID = @"kMRMediaRemoteOptionSenderID";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionSharedPlaybackSessionIdentifier = @"kMRMediaRemoteOptionSharedPlaybackSessionIdentifier";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionShouldBeginRadioPlayback = @"kMRMediaRemoteOptionShouldBeginRadioPlayback";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionShuffleMode = @"kMRMediaRemoteOptionShuffleMode";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionSiriSearchDataSetIdentifier = @"kMRMediaRemoteOptionSiriSearchDataSetIdentifier";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionSiriTurnIdentifier = @"kMRMediaRemoteOptionSiriTurnIdentifier";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionSkipInterval = @"kMRMediaRemoteOptionSkipInterval";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionSleepTimerStopMode = @"kMRMediaRemoteOptionSleepTimerStopMode";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionSleepTimerTime = @"kMRMediaRemoteOptionSleepTimerTime";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionSourceID = @"kMRMediaRemoteOptionSourceID";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionStationHash = @"kMRMediaRemoteOptionStationHash";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionStationID = @"kMRMediaRemoteOptionStationID";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionStationURL = @"kMRMediaRemoteOptionStationURL";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionSystemAppPlaybackQueueData = @"kMRMediaRemoteOptionSystemAppPlaybackQueueData";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionTrackID = @"kMRMediaRemoteOptionTrackID";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionUserIdentityData = @"kMRMediaRemoteOptionUserIdentityData";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionVerifySupportedCommands = @"kMRMediaRemoteOptionVerifySupportedCommands";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionVocalsControlActive = @"kMRMediaRemoteOptionVocalsControlActive";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionVocalsControlContinuous = @"kMRMediaRemoteOptionVocalsControlContinuous";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionVocalsControlLevel = @"kMRMediaRemoteOptionVocalsControlLevel";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionVocalsControlMaxLevel = @"kMRMediaRemoteOptionVocalsControlMaxLevel";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOptionVocalsControlMinLevel = @"kMRMediaRemoteOptionVocalsControlMinLevel";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOriginDataUserInfoKey = @"kMRMediaRemoteOriginDataUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOriginDidRegisterNotification = @"kMRMediaRemoteOriginDidRegisterNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOriginDidUnregisterNotification = @"kMRMediaRemoteOriginDidUnregisterNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOriginNowPlayingApplicationClientStateDidChange = @"kMRMediaRemoteOriginNowPlayingApplicationClientStateDidChange";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOriginNowPlayingApplicationDidChangeNotification = @"kMRMediaRemoteOriginNowPlayingApplicationDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOriginNowPlayingApplicationDidForegroundNotification = @"kMRMediaRemoteOriginNowPlayingApplicationDidForegroundNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOriginNowPlayingApplicationDisplayNameDidChangeNotification = @"kMRMediaRemoteOriginNowPlayingApplicationDisplayNameDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOriginNowPlayingApplicationIsPlayingDidChangeNotification = @"kMRMediaRemoteOriginNowPlayingApplicationIsPlayingDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOriginNowPlayingApplicationPlaybackStateDidChangeNotification = @"kMRMediaRemoteOriginNowPlayingApplicationPlaybackStateDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOriginNowPlayingInfoDidChangeNotification = @"kMRMediaRemoteOriginNowPlayingInfoDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOriginNowPlayingPlayerDidChange = @"kMRMediaRemoteOriginNowPlayingPlayerDidChange";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOriginNowPlayingPlayerStateDidChange = @"kMRMediaRemoteOriginNowPlayingPlayerStateDidChange";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOriginSupportedCommandsDidChangeNotification = @"kMRMediaRemoteOriginSupportedCommandsDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteOriginUserInfoKey = @"kMRMediaRemoteOriginUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemotePairingHandlerNotification = @"kMRMediaRemotePairingHandlerNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemotePairingHandlerRouteUIDUserInfoKey = @"kMRMediaRemotePairingHandlerRouteUIDUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemotePickableRoutesDidChangeNotification = @"kMRMediaRemotePickableRoutesDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemotePickedRouteVolumeControlAvailabilityDidChangeNotification = @"kMRMediaRemotePickedRouteVolumeControlAvailabilityDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemotePickedRouteVolumeControlAvailabilityUserInfoKey = @"kMRMediaRemotePickedRouteVolumeControlAvailabilityUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemotePickedRouteVolumeControlCapabilitiesUserInfoKey = @"kMRMediaRemotePickedRouteVolumeControlCapabilitiesUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemotePickedRouteVolumeDidChangeNotification = @"kMRMediaRemotePickedRouteVolumeDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemotePickedRouteVolumeUserInfoKey = @"kMRMediaRemotePickedRouteVolumeUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemotePlaybackErrorApplicationUserInfoKey = @"kMRMediaRemotePlaybackErrorApplicationUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemotePlaybackErrorReasonUserInfoKey = @"kMRMediaRemotePlaybackErrorReasonUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemotePlaybackErrorUserInfoKey = @"kMRMediaRemotePlaybackErrorUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemotePlaybackStateUserInfoKey = @"kMRMediaRemotePlaybackStateUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemotePlayerIsPlayingDidChangeNotification = @"kMRMediaRemotePlayerIsPlayingDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemotePlayerNowPlayingInfoDidChangeNotification = @"kMRMediaRemotePlayerNowPlayingInfoDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemotePlayerPictureInPictureDidChange = @"kMRMediaRemotePlayerPictureInPictureDidChange";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemotePlayerPictureInPictureEnabledUserInfoKey = @"kMRMediaRemotePlayerPictureInPictureEnabledUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemotePlayerPlaybackStateDidChangeNotification = @"_kMRMediaRemotePlayerPlaybackStateDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemotePlayerStateDidChange = @"kMRMediaRemotePlayerStateDidChange";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemotePlayerSupportedCommandsDidChangeNotification = @"kMRMediaRemotePlayerSupportedCommandsDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteRouteDescriptionUserInfoKey = @"kMRMediaRemoteRouteDescriptionUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteRouteIsLocalDeviceRouteKey = @"kMRMediaRemoteRouteIsLocalDeviceRouteKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteRouteStatusDidChangeNotification = @"kMRMediaRemoteRouteStatusDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteRouteStatusUserInfoKey = @"kMRMediaRemoteRouteStatusUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteServiceClientDidRestoreConnectionNotification = @"kMRMediaRemoteServiceClientDidRestoreConnectionNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteSupportedCommandsDidChangeNotification = @"kMRMediaRemoteSupportedCommandsDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteSystemAppDidSkipTrackNotification = @"kMRMediaRemoteSystemAppDidSkipTrackNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteSystemBooksApplicationDisplayIdentifier = @"(System Books Application)";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteSystemClassicalRoomApplicationDisplayIdentifier = @"(System Classical Room Application)";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteSystemMediaApplicationDisplayIdentifier = @"(System Media Application)";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteSystemPodcastApplicationDisplayIdentifier = @"(System Podcast Application)";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteTelevisionPairingExtendedInfoIdentifierKey = @"MediaRemote_PeerIdentifier";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteTelevisionPairingExtendedInfoKey = @"MediaRemote_ExtendedInfo";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteTelevisionPairingExtendedInfoNameKey = @"MediaRemote_PeerName";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteUpdatedContentItemsDataUserInfoKey = @"kMRMediaRemoteUpdatedContentItemsDataUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteUpdatedContentItemsUserInfoKey = @"kMRMediaRemoteUpdatedContentItemsUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteUpdatedNowPlayingIdentifiersInfoKey = @"kMRMediaRemoteUpdatedNowPlayingIdentifiersInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteVirtualDevicesDidChangeNotification = @"kMRMediaRemoteVirtualDevicesDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMediaRemoteWillPresentRouteAuthenticationPromptNotification = @"kMRMediaRemoteWillPresentRouteAuthenticationPromptNotification";
MEDIAREMOTE_EXPORT NSString * const kMRMigrateInitiatorModernPicker = @"papika";
MEDIAREMOTE_EXPORT NSString * const kMRMigrateInitiatorProximity = @"proximity";
MEDIAREMOTE_EXPORT NSString * const kMRMigrateInitiatorRoutePicker = @"routePicker";
MEDIAREMOTE_EXPORT NSString * const kMRMigrateInitiatorShortcuts = @"shortcuts";
MEDIAREMOTE_EXPORT NSString * const kMRNowPlayingActivePlayerPathDidChangeDistributedNotificationName = @"com.apple.MediaRemote.activePlayerPathDidChange";
MEDIAREMOTE_EXPORT NSString * const kMRNowPlayingActivePlayersIsPlayingDidChangeDistributedNotificationName = @"com.apple.MediaRemote.nowPlayingActivePlayersIsPlayingDidChange";
MEDIAREMOTE_EXPORT NSString * const kMRNowPlayingAppIsPlayingDidChangeDistributedNotificationName = @"com.apple.MediaRemote.nowPlayingApplicationIsPlayingDidChange";
MEDIAREMOTE_EXPORT NSString * const kMRNowPlayingClientDataUserInfoKey = @"kMRNowPlayingClientDataUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRNowPlayingClientUserInfoKey = @"kMRNowPlayingClientUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRNowPlayingPlaybackQueueChangedNotification = @"kMRNowPlayingPlaybackQueueChangedNotification";
MEDIAREMOTE_EXPORT NSString * const kMRNowPlayingPlayerDataUserInfoKey = @"kMRNowPlayingPlayerDataUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRNowPlayingPlayerPathDataUserInfoKey = @"kMRNowPlayingPlayerPathDataUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRNowPlayingPlayerPathUserInfoKey = @"kMRNowPlayingPlayerPathUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRNowPlayingPlayerUserInfoKey = @"kMRNowPlayingPlayerUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMROriginActiveNowPlayingPlayerPathDataUserInfoKey = @"kMROriginActiveNowPlayingPlayerPathDataUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMROriginActiveNowPlayingPlayerPathUserInfoKey = @"kMROriginActiveNowPlayingPlayerPathUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMROriginNowPlayingPlaybackQueueChangedNotification = @"kMROriginNowPlayingPlaybackQueueChangedNotification";
MEDIAREMOTE_EXPORT NSString * const kMROriginPlaybackQueueContentItemArtworkChangedNotification = @"kMROriginPlaybackQueueContentItemArtworkChangedNotification";
MEDIAREMOTE_EXPORT NSString * const kMROriginPlaybackQueueContentItemsChangedNotification = @"kMROriginPlaybackQueueContentItemsChangedNotification";
MEDIAREMOTE_EXPORT NSString * const kMRPairedDeviceUserInfoDataKey = @"kMRPairedDeviceUserInfoDataKey";
MEDIAREMOTE_EXPORT NSString * const kMRPairedDeviceUserInfoKey = @"kMRPairedDeviceUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRPlaybackQueueCapabilitiesChangedNotification = @"kMRPlaybackQueueCapabilitiesChangedNotification";
MEDIAREMOTE_EXPORT NSString * const kMRPlaybackQueueCapabilitiesUserInfoKey = @"kMRPlaybackQueueCapabilitiesUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRPlaybackQueueContentItemArtworkChangedNotification = @"kMRPlaybackQueueContentItemArtworkChangedNotification";
MEDIAREMOTE_EXPORT NSString * const kMRPlaybackQueueContentItemsChangedNotification = @"kMRPlaybackQueueContentItemsChangedNotification";
MEDIAREMOTE_EXPORT NSString * const kMRPlaybackQueueDataUserInfoKey = @"kMRPlaybackQueueDataUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRPlaybackQueueRequestDataUserInfoKey = @"kMRPlaybackQueueRequestDataUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRPlaybackQueueRequestUserInfoKey = @"kMRPlaybackQueueRequestUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRPlaybackQueueUserInfoKey = @"kMRPlaybackQueueUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRPlaybackSessionDataUserInfoKey = @"kMRPlaybackSessionDataUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRPlaybackSessionRequestDataUserInfoKey = @"kMRPlaybackSessionRequestDataUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRPlaybackSessionRequestUserInfoKey = @"kMRPlaybackSessionRequestUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRPlaybackSessionUserInfoKey = @"kMRPlaybackSessionUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRPlayerPlaybackQueueChangedNotification = @"kMRPlayerPlaybackQueueChangedNotification";
MEDIAREMOTE_EXPORT NSString * const kMRPlayerPlaybackQueueContentItemArtworkChangedNotification = @"kMRPlayerPlaybackQueueContentItemArtworkChangedNotification";
MEDIAREMOTE_EXPORT NSString * const kMRPlayerPlaybackQueueContentItemsChangedNotification = @"kMRPlayerPlaybackQueueContentItemsChangedNotification";
MEDIAREMOTE_EXPORT NSString * const kMRPreviousPairedDeviceUserInfoDataKey = @"kMRPreviousPairedDeviceUserInfoDataKey";
MEDIAREMOTE_EXPORT NSString * const kMRPreviousPairedDeviceUserInfoKey = @"kMRPreviousPairedDeviceUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRQueueMigrateErrorStepKey = @"errorStep";
MEDIAREMOTE_EXPORT NSString * const kMRQueueMigrateEventTypeKey = @"type";
MEDIAREMOTE_EXPORT NSString * const kMRQueueMigrateFailedPlayingAudioKey = @"failedPlayingAudio";
MEDIAREMOTE_EXPORT NSString * const kMRQueueMigrateFallbackErrorKey = @"fallbackError";
MEDIAREMOTE_EXPORT NSString * const kMRQueueMigrateFallbackReasonKey = @"fallbackReason";
MEDIAREMOTE_EXPORT NSString * const kMRQueueMigrateFallbackStatusError = @"byMigrateError";
MEDIAREMOTE_EXPORT NSString * const kMRQueueMigrateFallbackStatusKey = @"fallbackStatus";
MEDIAREMOTE_EXPORT NSString * const kMRQueueMigrateFallbackStatusPolicy = @"byPolicy";
MEDIAREMOTE_EXPORT NSString * const kMRQueueMigrateInitiatorKey = @"initiator";
MEDIAREMOTE_EXPORT NSString * const kMRQueueMigrateQueueSizeKey = @"queueSize";
MEDIAREMOTE_EXPORT NSString * const kMRQueueMigrateSendPlaybackSessionThroughputKey = @"sendPlaybackSessionThroughput";
MEDIAREMOTE_EXPORT NSString * const kMRSendMRCommandDescriptionKey = @"commandDescription";
MEDIAREMOTE_EXPORT NSString * const kMRSendMRCommandDestinationAppBundle = @"destinationAppBundle";
MEDIAREMOTE_EXPORT NSString * const kMRSendMRCommandDestinationAppBundleInt = @"destinationAppBundleInt";
MEDIAREMOTE_EXPORT NSString * const kMRSendMRCommandDirectUserInteractionKey = @"directUserInteraction";
MEDIAREMOTE_EXPORT NSString * const kMRSendMRCommandErrorKey = @"sendError";
MEDIAREMOTE_EXPORT NSString * const kMRSendMRCommandHasContextID = @"contextID";
MEDIAREMOTE_EXPORT NSString * const kMRSendMRCommandIsLocalAppKey = @"isLocalApp";
MEDIAREMOTE_EXPORT NSString * const kMRSendMRCommandIsLocalDeviceKey = @"isLocalDevice";
MEDIAREMOTE_EXPORT NSString * const kMRSendMRCommandPlaceholder = @"placeholder";
MEDIAREMOTE_EXPORT NSString * const kMRSendMRCommandRemoteControlInterface = @"remoteControlInterface";
MEDIAREMOTE_EXPORT NSString * const kMRSendMRCommandRemoteControlInterfaceInt = @"remoteControlInterfaceInt";
MEDIAREMOTE_EXPORT NSString * const kMRSendMRCommandReturnStatusesKey = @"returnStatuses";
MEDIAREMOTE_EXPORT NSString * const kMRSendMRCommandTargetedKey = @"targeted";
MEDIAREMOTE_EXPORT NSString * const kMRSupportedCommandsDataUserInfoKey = @"kMRSupportedCommandsDataUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRSupportedCommandsUserInfoKey = @"kMRSupportedCommandsUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRSystemAppPlaybackQueueReplaceIntentKey = @"PQri";
MEDIAREMOTE_EXPORT NSString * const kMRSystemAppPlaybackQueueShouldOverrideManuallyCuratedQueueKey = @"PQso";
MEDIAREMOTE_EXPORT NSString * const kMRTelevisionServiceIsPairingAllowedDidChangeNotification = @"kMRTelevisionServiceIsPairingAllowedDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRTelevisionServicePairedDevicesDidChangeNotification = @"kMRTelevisionServicePairedDevicesDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRTopologyModificationChangeSetSizeKey = @"changeSetSize";
MEDIAREMOTE_EXPORT NSString * const kMRTopologyModificationInitialGroupSizeKey = @"initialGroupSize";
MEDIAREMOTE_EXPORT NSString * const kMRTopologyModificationInitiatorKey = @"initiator";
MEDIAREMOTE_EXPORT NSString * const kMRTopologyModificationIsLocalKey = @"isLocal";
MEDIAREMOTE_EXPORT NSString * const kMRTopologyModificationLeaderCompositionKey = @"leader";
MEDIAREMOTE_EXPORT NSString * const kMRTopologyModificationTypeAdd = @"add";
MEDIAREMOTE_EXPORT NSString * const kMRTopologyModificationTypeKey = @"type";
MEDIAREMOTE_EXPORT NSString * const kMRTopologyModificationTypeRemove = @"remove";
MEDIAREMOTE_EXPORT NSString * const kMRTopologyModificationTypeSet = @"set";
MEDIAREMOTE_EXPORT NSString * const kMRVirtualVoiceInputDeviceIDUserInfoKey = @"kMRVirtualVoiceInputDeviceIDUserInfoKey";
MEDIAREMOTE_EXPORT NSString * const kMRVirtualVoiceInputRecordingStateDidChangeNotification = @"kMRVirtualVoiceInputRecordingStateDidChangeNotification";
MEDIAREMOTE_EXPORT NSString * const kMRVirtualVoiceInputRecordingStateUserInfoKey = @"kMRVirtualVoiceInputRecordingStateUserInfoKey";

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define MEDIAREMOTE_STUB_FN(fn) MEDIAREMOTE_EXPORT void *fn(void) { return NULL; }
MEDIAREMOTE_STUB_FN(MRAVAirPlaySecuritySettingsCreate)
MEDIAREMOTE_STUB_FN(MRAVAirPlaySecuritySettingsCreateExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRAVAirPlaySecuritySettingsCreateFromExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRAVAirPlaySecuritySettingsGetPassword)
MEDIAREMOTE_STUB_FN(MRAVAirPlaySecuritySettingsGetSecurityMode)
MEDIAREMOTE_STUB_FN(MRAVCopyOutputDevicesSubstitutingLocalDevice)
MEDIAREMOTE_STUB_FN(MRAVEndpointAddOutputDevices)
MEDIAREMOTE_STUB_FN(MRAVEndpointAddOutputDevicesToGroup)
MEDIAREMOTE_STUB_FN(MRAVEndpointAddOutputDevicesToGroupFromSource)
MEDIAREMOTE_STUB_FN(MRAVEndpointAddOutputDevicesWithInitiator)
MEDIAREMOTE_STUB_FN(MRAVEndpointCanModifyGroupMembership)
MEDIAREMOTE_STUB_FN(MRAVEndpointCopyDesignatedGroupLeader)
MEDIAREMOTE_STUB_FN(MRAVEndpointCopyLocalizedName)
MEDIAREMOTE_STUB_FN(MRAVEndpointCopyOrigin)
MEDIAREMOTE_STUB_FN(MRAVEndpointCopyOutputDevices)
MEDIAREMOTE_STUB_FN(MRAVEndpointCopyPersonalOutputDevices)
MEDIAREMOTE_STUB_FN(MRAVEndpointCopyUniqueIdentifier)
MEDIAREMOTE_STUB_FN(MRAVEndpointCreateUniqueIdentifier)
MEDIAREMOTE_STUB_FN(MRAVEndpointCreateWithDevices)
MEDIAREMOTE_STUB_FN(MRAVEndpointCreateWithDevicesAsync)
MEDIAREMOTE_STUB_FN(MRAVEndpointForceEnableRemoteControllability)
MEDIAREMOTE_STUB_FN(MRAVEndpointGetActiveSystemEndpointUID)
MEDIAREMOTE_STUB_FN(MRAVEndpointGetClass)
MEDIAREMOTE_STUB_FN(MRAVEndpointGetConnectionType)
MEDIAREMOTE_STUB_FN(MRAVEndpointGetDesignatedGroupLeader)
MEDIAREMOTE_STUB_FN(MRAVEndpointGetExternalDevice)
MEDIAREMOTE_STUB_FN(MRAVEndpointGetLocalEndpoint)
MEDIAREMOTE_STUB_FN(MRAVEndpointGetLocalizedName)
MEDIAREMOTE_STUB_FN(MRAVEndpointGetMyGroupLeaderWithTimeout)
MEDIAREMOTE_STUB_FN(MRAVEndpointGetOutputDeviceUIDVolume)
MEDIAREMOTE_STUB_FN(MRAVEndpointGetOutputDeviceUIDVolumeControlCapabilities)
MEDIAREMOTE_STUB_FN(MRAVEndpointGetOutputDeviceVolume)
MEDIAREMOTE_STUB_FN(MRAVEndpointGetOutputDeviceVolumeControlCapabilities)
MEDIAREMOTE_STUB_FN(MRAVEndpointGetUniqueIdentifier)
MEDIAREMOTE_STUB_FN(MRAVEndpointGetVolume)
MEDIAREMOTE_STUB_FN(MRAVEndpointGetVolumeControlCapabilities)
MEDIAREMOTE_STUB_FN(MRAVEndpointGroupDevicesAndSendCommand)
MEDIAREMOTE_STUB_FN(MRAVEndpointGroupDevicesAndSendCommandWithResult)
MEDIAREMOTE_STUB_FN(MRAVEndpointIsLocalEndpoint)
MEDIAREMOTE_STUB_FN(MRAVEndpointIsOutputDeviceVolumeControlAvailable)
MEDIAREMOTE_STUB_FN(MRAVEndpointIsProxyGroupPlayer)
MEDIAREMOTE_STUB_FN(MRAVEndpointMigrate)
MEDIAREMOTE_STUB_FN(MRAVEndpointMoveOutputGroupToDevices)
MEDIAREMOTE_STUB_FN(MRAVEndpointMoveOutputGroupToDevicesFromSource)
MEDIAREMOTE_STUB_FN(MRAVEndpointObserverAddEndpointChangedCallback)
MEDIAREMOTE_STUB_FN(MRAVEndpointObserverBegin)
MEDIAREMOTE_STUB_FN(MRAVEndpointObserverCreateWithOutputDeviceUID)
MEDIAREMOTE_STUB_FN(MRAVEndpointObserverEnd)
MEDIAREMOTE_STUB_FN(MRAVEndpointPredictGroupLeader)
MEDIAREMOTE_STUB_FN(MRAVEndpointRemoveOutputDevices)
MEDIAREMOTE_STUB_FN(MRAVEndpointRemoveOutputDevicesFromGroup)
MEDIAREMOTE_STUB_FN(MRAVEndpointRemoveOutputDevicesFromGroupFromSource)
MEDIAREMOTE_STUB_FN(MRAVEndpointRemoveOutputDevicesWithInitiator)
MEDIAREMOTE_STUB_FN(MRAVEndpointResolveActiveSystemEndpoint)
MEDIAREMOTE_STUB_FN(MRAVEndpointResolveActiveSystemEndpointWithTimeout)
MEDIAREMOTE_STUB_FN(MRAVEndpointResolveActiveSystemEndpointWithType)
MEDIAREMOTE_STUB_FN(MRAVEndpointSetOutputDeviceUIDVolume)
MEDIAREMOTE_STUB_FN(MRAVEndpointSetOutputDeviceVolume)
MEDIAREMOTE_STUB_FN(MRAVEndpointSetOutputDevices)
MEDIAREMOTE_STUB_FN(MRAVEndpointSetOutputDevicesWithInitiator)
MEDIAREMOTE_STUB_FN(MRAVEndpointSetVolume)
MEDIAREMOTE_STUB_FN(MRAVEndpointUpdateActiveSystemEndpoint)
MEDIAREMOTE_STUB_FN(MRAVEndpointUpdateActiveSystemEndpointForOutputDeviceUIDWithChangeType)
MEDIAREMOTE_STUB_FN(MRAVEndpointUpdateActiveSystemEndpointForOutputDeviceUIDWithReason)
MEDIAREMOTE_STUB_FN(MRAVEndpointUpdateActiveSystemEndpointWithReason)
MEDIAREMOTE_STUB_FN(MRAVOutputContextAddOutputDevice)
MEDIAREMOTE_STUB_FN(MRAVOutputContextAddOutputDeviceWithInitiator)
MEDIAREMOTE_STUB_FN(MRAVOutputContextAddOutputDevices)
MEDIAREMOTE_STUB_FN(MRAVOutputContextAddOutputDevicesWithInitiator)
MEDIAREMOTE_STUB_FN(MRAVOutputContextCopyOutputDevices)
MEDIAREMOTE_STUB_FN(MRAVOutputContextCopyPredictedOutputDevice)
MEDIAREMOTE_STUB_FN(MRAVOutputContextCopyUniqueIdentifier)
MEDIAREMOTE_STUB_FN(MRAVOutputContextCreateRoutingContext)
MEDIAREMOTE_STUB_FN(MRAVOutputContextCreateiTunesAudioContext)
MEDIAREMOTE_STUB_FN(MRAVOutputContextGetSharedAudioPresentationContext)
MEDIAREMOTE_STUB_FN(MRAVOutputContextGetSharedSystemAudioContext)
MEDIAREMOTE_STUB_FN(MRAVOutputContextGetSharedSystemScreenContext)
MEDIAREMOTE_STUB_FN(MRAVOutputContextGetType)
MEDIAREMOTE_STUB_FN(MRAVOutputContextGetUniqueIdentifier)
MEDIAREMOTE_STUB_FN(MRAVOutputContextRemoveAllDevices)
MEDIAREMOTE_STUB_FN(MRAVOutputContextRemoveOutputDevice)
MEDIAREMOTE_STUB_FN(MRAVOutputContextRemoveOutputDeviceWithInitiator)
MEDIAREMOTE_STUB_FN(MRAVOutputContextRemoveOutputDevices)
MEDIAREMOTE_STUB_FN(MRAVOutputContextRemoveOutputDevicesWithInitiator)
MEDIAREMOTE_STUB_FN(MRAVOutputContextResetPredictedOutputDevice)
MEDIAREMOTE_STUB_FN(MRAVOutputContextSetOutputDevice)
MEDIAREMOTE_STUB_FN(MRAVOutputContextSetOutputDeviceWithInitiator)
MEDIAREMOTE_STUB_FN(MRAVOutputContextSetOutputDeviceWithPassword)
MEDIAREMOTE_STUB_FN(MRAVOutputContextSetOutputDevices)
MEDIAREMOTE_STUB_FN(MRAVOutputContextSetOutputDevicesWithInitiator)
MEDIAREMOTE_STUB_FN(MRAVOutputContextSupportsMultipleBluetoothOutputDevices)
MEDIAREMOTE_STUB_FN(MRAVOutputContextTypeCopyDescription)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceAllowsHeadTrackedSpatialAudio)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceArrayContainsLocalDevice)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceArrayContainsOnlyAirPlayDevices)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceArrayContainsOnlyGroupableDevices)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceArrayContainsOnlyLocalDevices)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceArrayDescription)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceArrayNumberOfLogicalDevices)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceCanAccessAppleMusic)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceCanAccessRemoteAssets)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceCanFetchMediaDataFromSender)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceCanPlayEncryptedProgressiveDownloadAssets)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceCanRelayCommunicationChannel)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceClusterTypeFromAVClusterType)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceCopyAvailableBluetoothListeningMode)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceCopyBluetoothID)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceCopyCurrentBluetoothListeningMode)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceCopyDNSNames)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceCopyFirmwareVersion)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceCopyGroupIdentifier)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceCopyHeadTrackedSpatialAudioMode)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceCopyLocalDeviceLocalizedName)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceCopyLogicalDeviceID)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceCopyMACAddress)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceCopyModelID)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceCopyModelSpecificInformation)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceCopyName)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceCopyPlayingPairedDeviceName)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceCopySourceInfo)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceCopyUniqueIdentifier)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceCreateFromAVOutputDevice)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceCreateLocalDevice)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceGetAVOutputDevice)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceGetBatteryLevel)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceGetEndpoint)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceGetGroupIdentifier)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceGetMACAddress)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceGetModelID)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceGetModelSpecificInformation)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceGetName)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceGetRecentAVOutputDeviceUIDs)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceGetSubtype)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceGetType)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceGetUniqueIdentifier)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceGroupContainsGroupLeader)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceHasBatteryLevel)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceHeadTrackedSpatialAudioActive)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceIsAddedToHomeKit)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceIsGroupLeader)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceIsGroupable)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceIsLocalDevice)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceIsPickedOnPairedDevice)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceIsProxyGroupPlayer)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceIsRemoteControllable)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceIsVolumeControlAvailable)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceParentGroupContainsDiscoverableLeader)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceParentGroupIdentifier)
MEDIAREMOTE_STUB_FN(MRAVOutputDevicePresentsOptimizedUserInterfaceWhenPlayingFetchedAudioOnlyAssets)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceRemoveFromParentGroup)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceRequiresAuthorization)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceSetAllowsHeadTrackedSpatialAudio)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceSetCurrentBluetoothListeningMode)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceSetRecentAVOutputDeviceUID)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceSourceInfoCopyRoutingContextUID)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceSourceInfoMultipleBuiltInDevices)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceSubstituteLocalDevice)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceSubtypeCopyDescription)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceSubtypeFromAVSubtype)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceSupportsBluetoothSharing)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceSupportsBufferedAirPlay)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceSupportsExternalScreen)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceSupportsHAP)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceSupportsHeadTrackedSpatialAudio)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceSupportsRapport)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceTypeCopyDescription)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceTypeFromAVType)
MEDIAREMOTE_STUB_FN(MRAVOutputDeviceisAirPlayReceiverSessionActive)
MEDIAREMOTE_STUB_FN(MRAVReconnaissanceSessionBeginEndpointsSearch)
MEDIAREMOTE_STUB_FN(MRAVReconnaissanceSessionBeginSearch)
MEDIAREMOTE_STUB_FN(MRAVReconnaissanceSessionCancelSearch)
MEDIAREMOTE_STUB_FN(MRAVReconnaissanceSessionCreate)
MEDIAREMOTE_STUB_FN(MRAVReconnaissanceSessionCreateWithEndpointFeatures)
MEDIAREMOTE_STUB_FN(MRAVReconnaissanceSessionCreateWithMatchingLogicalDeviceIDs)
MEDIAREMOTE_STUB_FN(MRAVReconnaissanceSessionCreateWithMatchingOutputGroupID)
MEDIAREMOTE_STUB_FN(MRAVReconnaissanceSessionCreateWithMatchingOutputGroupIDFeatures)
MEDIAREMOTE_STUB_FN(MRAVReconnaissanceSessionGetMatchingOutputDeviceUIDs)
MEDIAREMOTE_STUB_FN(MRAVReconnaissanceSessionSetExpectedLogicalDevices)
MEDIAREMOTE_STUB_FN(MRAVReconnaissanceSessionSetReturnPartialResults)
MEDIAREMOTE_STUB_FN(MRAVReconnaissanceSessionSetTargetAudioSessionID)
MEDIAREMOTE_STUB_FN(MRAVReconnaissanceSessionSetUseWeakMatching)
MEDIAREMOTE_STUB_FN(MRAVReconnaissanceSessionSetWaitForCompleteClusters)
MEDIAREMOTE_STUB_FN(MRAVReconnaissanceSessionSetWaitForUnanimousEndpoints)
MEDIAREMOTE_STUB_FN(MRAVReconnaissanceSessionUseWeakMatching)
MEDIAREMOTE_STUB_FN(MRAVReconnaissanceSessionWaitForCompleteClusters)
MEDIAREMOTE_STUB_FN(MRAVRouteQueryCreate)
MEDIAREMOTE_STUB_FN(MRAVRouteQueryCreateExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRAVRouteQueryCreateFromExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRAVRouteQueryGetRouteUID)
MEDIAREMOTE_STUB_FN(MRAVRouteQuerySetRouteUID)
MEDIAREMOTE_STUB_FN(MRAVRoutingDiscoverySessionAddEndpointsChangedCallback)
MEDIAREMOTE_STUB_FN(MRAVRoutingDiscoverySessionAddOutputDevicesChangedCallback)
MEDIAREMOTE_STUB_FN(MRAVRoutingDiscoverySessionAlwaysAllowUpdates)
MEDIAREMOTE_STUB_FN(MRAVRoutingDiscoverySessionCopyAvailableEndpoints)
MEDIAREMOTE_STUB_FN(MRAVRoutingDiscoverySessionCopyAvailableOutputDevices)
MEDIAREMOTE_STUB_FN(MRAVRoutingDiscoverySessionCopyRoutingContextUID)
MEDIAREMOTE_STUB_FN(MRAVRoutingDiscoverySessionCreate)
MEDIAREMOTE_STUB_FN(MRAVRoutingDiscoverySessionCreateRemoteControlThrottled)
MEDIAREMOTE_STUB_FN(MRAVRoutingDiscoverySessionDevicePresenceDetected)
MEDIAREMOTE_STUB_FN(MRAVRoutingDiscoverySessionGetDiscoveryMode)
MEDIAREMOTE_STUB_FN(MRAVRoutingDiscoverySessionGetEndpointFeatures)
MEDIAREMOTE_STUB_FN(MRAVRoutingDiscoverySessionGetTargetAudioSessionID)
MEDIAREMOTE_STUB_FN(MRAVRoutingDiscoverySessionHasAvailableEndpoints)
MEDIAREMOTE_STUB_FN(MRAVRoutingDiscoverySessionRemoveEndpointsChangedCallback)
MEDIAREMOTE_STUB_FN(MRAVRoutingDiscoverySessionRemoveOutputDevicesChangedCallback)
MEDIAREMOTE_STUB_FN(MRAVRoutingDiscoverySessionSetAlwaysAllowUpdates)
MEDIAREMOTE_STUB_FN(MRAVRoutingDiscoverySessionSetDiscoveryMode)
MEDIAREMOTE_STUB_FN(MRAVRoutingDiscoverySessionSetRoutingContextUID)
MEDIAREMOTE_STUB_FN(MRAVRoutingDiscoverySessionSetTargetAudioSessionID)
MEDIAREMOTE_STUB_FN(MRActiveEndpointTypeForBundleIdentifier)
MEDIAREMOTE_STUB_FN(MRActiveEndpointTypeForCurrentApplication)
MEDIAREMOTE_STUB_FN(MRAddApplicationActivityToXPCMessage)
MEDIAREMOTE_STUB_FN(MRAddArrayToXPCMessage)
MEDIAREMOTE_STUB_FN(MRAddClientErrorToXPCMessage)
MEDIAREMOTE_STUB_FN(MRAddClientToXPCMessage)
MEDIAREMOTE_STUB_FN(MRAddCommandResultToXPCMessage)
MEDIAREMOTE_STUB_FN(MRAddContentItemsToUserInfo)
MEDIAREMOTE_STUB_FN(MRAddContentItemsToXPCMessage)
MEDIAREMOTE_STUB_FN(MRAddDataToXPCMessage)
MEDIAREMOTE_STUB_FN(MRAddDeviceInfoToUserInfo)
MEDIAREMOTE_STUB_FN(MRAddDeviceInfoToXPCMessage)
MEDIAREMOTE_STUB_FN(MRAddDiagnosticToXPCMessage)
MEDIAREMOTE_STUB_FN(MRAddDistantEndpointToXPCMessage)
MEDIAREMOTE_STUB_FN(MRAddEndpointUIDToXPCMessage)
MEDIAREMOTE_STUB_FN(MRAddErrorToXPCMessage)
MEDIAREMOTE_STUB_FN(MRAddNowPlayingStateToXPCMessage)
MEDIAREMOTE_STUB_FN(MRAddOriginToXPCMessage)
MEDIAREMOTE_STUB_FN(MRAddOriginsToXPCMessage)
MEDIAREMOTE_STUB_FN(MRAddPlaybackQueueCapabilitiesToXPCMessage)
MEDIAREMOTE_STUB_FN(MRAddPlaybackQueueRequestToXPCMessage)
MEDIAREMOTE_STUB_FN(MRAddPlaybackQueueToXPCMessage)
MEDIAREMOTE_STUB_FN(MRAddPlaybackSessionToXPCMessage)
MEDIAREMOTE_STUB_FN(MRAddPlayerPathToUserInfo)
MEDIAREMOTE_STUB_FN(MRAddPlayerPathToXPCMessage)
MEDIAREMOTE_STUB_FN(MRAddPlayerToXPCMessage)
MEDIAREMOTE_STUB_FN(MRAddPropertyListToXPCMessage)
MEDIAREMOTE_STUB_FN(MRAddProtobufToXPCMessage)
MEDIAREMOTE_STUB_FN(MRAddRequestDetailsToXPCMessage)
MEDIAREMOTE_STUB_FN(MRAddSendCommandToXPCMessage)
MEDIAREMOTE_STUB_FN(MRAddStringToXPCMessage)
MEDIAREMOTE_STUB_FN(MRAddSupportedCommandsDataToXPCMessage)
MEDIAREMOTE_STUB_FN(MRAddSupportedCommandsToXPCMessage)
MEDIAREMOTE_STUB_FN(MRAddVideoThumbnailRequestToXPCMessage)
MEDIAREMOTE_STUB_FN(MRAddVideoThumbnailsToXPCMessage)
MEDIAREMOTE_STUB_FN(MRAnalyticsAppBundleIDStringToInt)
MEDIAREMOTE_STUB_FN(MRAnalyticsCompositionForDeviceClass)
MEDIAREMOTE_STUB_FN(MRAnalyticsCompositionForDeviceInfo)
MEDIAREMOTE_STUB_FN(MRAnalyticsCompositionForEndpoint)
MEDIAREMOTE_STUB_FN(MRAnalyticsCompositionForLocalDevice)
MEDIAREMOTE_STUB_FN(MRAnalyticsCompositionForOutputDevice)
MEDIAREMOTE_STUB_FN(MRAnalyticsCompositionForOutputDevices)
MEDIAREMOTE_STUB_FN(MRAnalyticsDeviceCompositionDescription)
MEDIAREMOTE_STUB_FN(MRAnalyticsSendEvent)
MEDIAREMOTE_STUB_FN(MRAnalyticsTrackTopologyChangeEvent)
MEDIAREMOTE_STUB_FN(MRApplicationActivityBegin)
MEDIAREMOTE_STUB_FN(MRApplicationActivityCopyPrimaryAppDisplayID)
MEDIAREMOTE_STUB_FN(MRApplicationActivityCopySecondaryAppDisplayID)
MEDIAREMOTE_STUB_FN(MRApplicationActivityCopyUniqueIdentifier)
MEDIAREMOTE_STUB_FN(MRApplicationActivityCreate)
MEDIAREMOTE_STUB_FN(MRApplicationActivityEnd)
MEDIAREMOTE_STUB_FN(MRApplicationActivityGetCreatorProcessID)
MEDIAREMOTE_STUB_FN(MRApplicationActivityGetCurrentActivity)
MEDIAREMOTE_STUB_FN(MRApplicationActivityGetStatus)
MEDIAREMOTE_STUB_FN(MRApplicationActivitySetShouldPrepareAppPlaybackQueue)
MEDIAREMOTE_STUB_FN(MRApplicationActivityShouldPrepareAppPlaybackQueue)
MEDIAREMOTE_STUB_FN(MRApplicationActivityStatusCopyDescription)
MEDIAREMOTE_STUB_FN(MRApplicationConnectionGetQueue)
MEDIAREMOTE_STUB_FN(MRArrayCopySingleLineDescription)
MEDIAREMOTE_STUB_FN(MRAudioBufferCreate)
MEDIAREMOTE_STUB_FN(MRAudioBufferGetFormatSettings)
MEDIAREMOTE_STUB_FN(MRAudioBufferGetMutableContentsPtr)
MEDIAREMOTE_STUB_FN(MRAudioBufferGetMutablePacketDescriptionsArrayPtr)
MEDIAREMOTE_STUB_FN(MRAudioBufferGetPacketCapacity)
MEDIAREMOTE_STUB_FN(MRAudioBufferGetPacketCount)
MEDIAREMOTE_STUB_FN(MRAudioBufferSetPacketCount)
MEDIAREMOTE_STUB_FN(MRAudioDataBlockCreate)
MEDIAREMOTE_STUB_FN(MRAudioDataBlockCreateExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRAudioDataBlockCreateFromExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRAudioDataBlockGetBuffer)
MEDIAREMOTE_STUB_FN(MRAudioDataBlockGetGain)
MEDIAREMOTE_STUB_FN(MRAudioDataBlockGetTimestamp)
MEDIAREMOTE_STUB_FN(MRAudioDataBlockSetBuffer)
MEDIAREMOTE_STUB_FN(MRAudioDataBlockSetGain)
MEDIAREMOTE_STUB_FN(MRAudioDataBlockSetTimestamp)
MEDIAREMOTE_STUB_FN(MRBannerEventDescription)
MEDIAREMOTE_STUB_FN(MRBroadcastCommandResponseGetBundleIdentifier)
MEDIAREMOTE_STUB_FN(MRBroadcastCommandResponseGetPID)
MEDIAREMOTE_STUB_FN(MRBundlePermittedForGroupSessions)
MEDIAREMOTE_STUB_FN(MRBundlePermittedForJoiningGroupSessions)
MEDIAREMOTE_STUB_FN(MRCFErrorCreateExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRClassSwizzleMethod)
MEDIAREMOTE_STUB_FN(MRColorCopyDescription)
MEDIAREMOTE_STUB_FN(MRColorFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRColorIsEqual)
MEDIAREMOTE_STUB_FN(MRColorIsNull)
MEDIAREMOTE_STUB_FN(MRColorNull)
MEDIAREMOTE_STUB_FN(MRComputeBaseGroupID)
MEDIAREMOTE_STUB_FN(MRComputeBaseRouteUID)
MEDIAREMOTE_STUB_FN(MRComputeBaseRouteUIDWithDefaultSuffixes)
MEDIAREMOTE_STUB_FN(MRComputeBaseRouteUIDWithSuffixes)
MEDIAREMOTE_STUB_FN(MRComputeClusterMemberID)
MEDIAREMOTE_STUB_FN(MRComputeGroupContextID)
MEDIAREMOTE_STUB_FN(MRComputeGroupID)
MEDIAREMOTE_STUB_FN(MRComputeGroupIDWithDeviceInfo)
MEDIAREMOTE_STUB_FN(MRConnectionStateFromProtobuf)
MEDIAREMOTE_STUB_FN(MRContentItemCalculatedPlaybackPositionIsEqual)
MEDIAREMOTE_STUB_FN(MRContentItemCopy)
MEDIAREMOTE_STUB_FN(MRContentItemCopyAlbumYear)
MEDIAREMOTE_STUB_FN(MRContentItemCopyAppMetrics)
MEDIAREMOTE_STUB_FN(MRContentItemCopyAuxiliaryNowPlayingInfo)
MEDIAREMOTE_STUB_FN(MRContentItemCopyCollectionInfo)
MEDIAREMOTE_STUB_FN(MRContentItemCopyDeviceSpecificUserInfo)
MEDIAREMOTE_STUB_FN(MRContentItemCopyExtractedIdentifierFromNowPlayingInfo)
MEDIAREMOTE_STUB_FN(MRContentItemCopyMinimalReadableDescription)
MEDIAREMOTE_STUB_FN(MRContentItemCopyNowPlayingInfo)
MEDIAREMOTE_STUB_FN(MRContentItemCopyReadableDescription)
MEDIAREMOTE_STUB_FN(MRContentItemCopyTransitionInfo)
MEDIAREMOTE_STUB_FN(MRContentItemCopyUserInfo)
MEDIAREMOTE_STUB_FN(MRContentItemCopyWithIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemCreate)
MEDIAREMOTE_STUB_FN(MRContentItemCreateExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRContentItemCreateFromExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRContentItemCreateFromNowPlayingInfo)
MEDIAREMOTE_STUB_FN(MRContentItemCreateFromRequest)
MEDIAREMOTE_STUB_FN(MRContentItemCreateMergedItem)
MEDIAREMOTE_STUB_FN(MRContentItemCreateSkeletonFrom)
MEDIAREMOTE_STUB_FN(MRContentItemEqualToItem)
MEDIAREMOTE_STUB_FN(MRContentItemGetAlbumArtistName)
MEDIAREMOTE_STUB_FN(MRContentItemGetAlbumName)
MEDIAREMOTE_STUB_FN(MRContentItemGetAncestorIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemGetAppMetrics)
MEDIAREMOTE_STUB_FN(MRContentItemGetArtworkData)
MEDIAREMOTE_STUB_FN(MRContentItemGetArtworkDataHeight)
MEDIAREMOTE_STUB_FN(MRContentItemGetArtworkDataWidth)
MEDIAREMOTE_STUB_FN(MRContentItemGetArtworkIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemGetArtworkMIMEType)
MEDIAREMOTE_STUB_FN(MRContentItemGetArtworkURL)
MEDIAREMOTE_STUB_FN(MRContentItemGetArtworkURLTemplates)
MEDIAREMOTE_STUB_FN(MRContentItemGetAssetURL)
MEDIAREMOTE_STUB_FN(MRContentItemGetAvailableLanguageOptions)
MEDIAREMOTE_STUB_FN(MRContentItemGetBrandIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemGetCalculatedPlaybackPosition)
MEDIAREMOTE_STUB_FN(MRContentItemGetClassicalWork)
MEDIAREMOTE_STUB_FN(MRContentItemGetCollectionIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemGetCollectionInfo)
MEDIAREMOTE_STUB_FN(MRContentItemGetComposer)
MEDIAREMOTE_STUB_FN(MRContentItemGetContentIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemGetCurrentLanguageOptions)
MEDIAREMOTE_STUB_FN(MRContentItemGetCurrentPlaybackDate)
MEDIAREMOTE_STUB_FN(MRContentItemGetDefaultPlaybackRate)
MEDIAREMOTE_STUB_FN(MRContentItemGetDeviceSpecificUserInfo)
MEDIAREMOTE_STUB_FN(MRContentItemGetDirectorName)
MEDIAREMOTE_STUB_FN(MRContentItemGetDiscNumber)
MEDIAREMOTE_STUB_FN(MRContentItemGetDownloadProgress)
MEDIAREMOTE_STUB_FN(MRContentItemGetDownloadState)
MEDIAREMOTE_STUB_FN(MRContentItemGetDuration)
MEDIAREMOTE_STUB_FN(MRContentItemGetDurationStringLocalizationKey)
MEDIAREMOTE_STUB_FN(MRContentItemGetEditingStyleFlags)
MEDIAREMOTE_STUB_FN(MRContentItemGetElapsedTime)
MEDIAREMOTE_STUB_FN(MRContentItemGetElapsedTimeTimestamp)
MEDIAREMOTE_STUB_FN(MRContentItemGetEpisodeNumber)
MEDIAREMOTE_STUB_FN(MRContentItemGetEpisodeType)
MEDIAREMOTE_STUB_FN(MRContentItemGetGenre)
MEDIAREMOTE_STUB_FN(MRContentItemGetHasArtworkData)
MEDIAREMOTE_STUB_FN(MRContentItemGetHasDuration)
MEDIAREMOTE_STUB_FN(MRContentItemGetHasElapsedTime)
MEDIAREMOTE_STUB_FN(MRContentItemGetHasInfo)
MEDIAREMOTE_STUB_FN(MRContentItemGetHasLanguageOptions)
MEDIAREMOTE_STUB_FN(MRContentItemGetHasLyrics)
MEDIAREMOTE_STUB_FN(MRContentItemGetHasMetadata)
MEDIAREMOTE_STUB_FN(MRContentItemGetHasTranscriptAlignments)
MEDIAREMOTE_STUB_FN(MRContentItemGetITunesStoreAlbumArtistIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemGetITunesStoreAlbumIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemGetITunesStoreArtistIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemGetITunesStoreIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemGetITunesStoreSubscriptionIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemGetIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemGetInferredTimestamp)
MEDIAREMOTE_STUB_FN(MRContentItemGetInfo)
MEDIAREMOTE_STUB_FN(MRContentItemGetIsAdvertisement)
MEDIAREMOTE_STUB_FN(MRContentItemGetIsAlwaysLive)
MEDIAREMOTE_STUB_FN(MRContentItemGetIsContainer)
MEDIAREMOTE_STUB_FN(MRContentItemGetIsCurrentlyPlaying)
MEDIAREMOTE_STUB_FN(MRContentItemGetIsExplicitItem)
MEDIAREMOTE_STUB_FN(MRContentItemGetIsInTransition)
MEDIAREMOTE_STUB_FN(MRContentItemGetIsInWishList)
MEDIAREMOTE_STUB_FN(MRContentItemGetIsLiked)
MEDIAREMOTE_STUB_FN(MRContentItemGetIsLoading)
MEDIAREMOTE_STUB_FN(MRContentItemGetIsPlayable)
MEDIAREMOTE_STUB_FN(MRContentItemGetIsSharable)
MEDIAREMOTE_STUB_FN(MRContentItemGetIsSteerable)
MEDIAREMOTE_STUB_FN(MRContentItemGetIsStreamingContent)
MEDIAREMOTE_STUB_FN(MRContentItemGetLegacyUniqueIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemGetLocalizedContentRating)
MEDIAREMOTE_STUB_FN(MRContentItemGetLocalizedDurationString)
MEDIAREMOTE_STUB_FN(MRContentItemGetLyrics)
MEDIAREMOTE_STUB_FN(MRContentItemGetLyricsAdamID)
MEDIAREMOTE_STUB_FN(MRContentItemGetLyricsURL)
MEDIAREMOTE_STUB_FN(MRContentItemGetMediaSubType)
MEDIAREMOTE_STUB_FN(MRContentItemGetMediaType)
MEDIAREMOTE_STUB_FN(MRContentItemGetNowPlayingInfo)
MEDIAREMOTE_STUB_FN(MRContentItemGetNumberOfSections)
MEDIAREMOTE_STUB_FN(MRContentItemGetParentIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemGetPlayCount)
MEDIAREMOTE_STUB_FN(MRContentItemGetPlaybackProgress)
MEDIAREMOTE_STUB_FN(MRContentItemGetPlaybackRate)
MEDIAREMOTE_STUB_FN(MRContentItemGetPlaylistType)
MEDIAREMOTE_STUB_FN(MRContentItemGetProfileIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemGetPurchaseInfoData)
MEDIAREMOTE_STUB_FN(MRContentItemGetRadioStationIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemGetRadioStationName)
MEDIAREMOTE_STUB_FN(MRContentItemGetRadioStationString)
MEDIAREMOTE_STUB_FN(MRContentItemGetRadioStationType)
MEDIAREMOTE_STUB_FN(MRContentItemGetReleaseDate)
MEDIAREMOTE_STUB_FN(MRContentItemGetReportingAdamID)
MEDIAREMOTE_STUB_FN(MRContentItemGetRequestIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemGetSeasonNumber)
MEDIAREMOTE_STUB_FN(MRContentItemGetSections)
MEDIAREMOTE_STUB_FN(MRContentItemGetSeriesName)
MEDIAREMOTE_STUB_FN(MRContentItemGetServiceIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemGetStartTime)
MEDIAREMOTE_STUB_FN(MRContentItemGetSubtitle)
MEDIAREMOTE_STUB_FN(MRContentItemGetTitle)
MEDIAREMOTE_STUB_FN(MRContentItemGetTotalDiscCount)
MEDIAREMOTE_STUB_FN(MRContentItemGetTotalTrackCount)
MEDIAREMOTE_STUB_FN(MRContentItemGetTrackArtistName)
MEDIAREMOTE_STUB_FN(MRContentItemGetTrackNumber)
MEDIAREMOTE_STUB_FN(MRContentItemGetTranscriptAlignments)
MEDIAREMOTE_STUB_FN(MRContentItemGetTransitionInfo)
MEDIAREMOTE_STUB_FN(MRContentItemGetUserInfo)
MEDIAREMOTE_STUB_FN(MRContentItemHasPlaybackRate)
MEDIAREMOTE_STUB_FN(MRContentItemIdentifierIsEqual)
MEDIAREMOTE_STUB_FN(MRContentItemIsEmpty)
MEDIAREMOTE_STUB_FN(MRContentItemMerge)
MEDIAREMOTE_STUB_FN(MRContentItemRepresentationForIdentity)
MEDIAREMOTE_STUB_FN(MRContentItemSetAlbumArtistName)
MEDIAREMOTE_STUB_FN(MRContentItemSetAlbumName)
MEDIAREMOTE_STUB_FN(MRContentItemSetAlbumYear)
MEDIAREMOTE_STUB_FN(MRContentItemSetAncestorIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemSetAppMetrics)
MEDIAREMOTE_STUB_FN(MRContentItemSetArtworkData)
MEDIAREMOTE_STUB_FN(MRContentItemSetArtworkDataSize)
MEDIAREMOTE_STUB_FN(MRContentItemSetArtworkFileURL)
MEDIAREMOTE_STUB_FN(MRContentItemSetArtworkIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemSetArtworkMIMEType)
MEDIAREMOTE_STUB_FN(MRContentItemSetArtworkURL)
MEDIAREMOTE_STUB_FN(MRContentItemSetArtworkURLTemplates)
MEDIAREMOTE_STUB_FN(MRContentItemSetAssetURL)
MEDIAREMOTE_STUB_FN(MRContentItemSetAvailableLanguageOptions)
MEDIAREMOTE_STUB_FN(MRContentItemSetBrandIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemSetClassicalWork)
MEDIAREMOTE_STUB_FN(MRContentItemSetCollectionIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemSetCollectionInfo)
MEDIAREMOTE_STUB_FN(MRContentItemSetComposer)
MEDIAREMOTE_STUB_FN(MRContentItemSetContentIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemSetCurrentLanguageOptions)
MEDIAREMOTE_STUB_FN(MRContentItemSetCurrentPlaybackDate)
MEDIAREMOTE_STUB_FN(MRContentItemSetDefaultPlaybackRate)
MEDIAREMOTE_STUB_FN(MRContentItemSetDeviceSpecificUserInfo)
MEDIAREMOTE_STUB_FN(MRContentItemSetDirectorName)
MEDIAREMOTE_STUB_FN(MRContentItemSetDiscNumber)
MEDIAREMOTE_STUB_FN(MRContentItemSetDownloadProgress)
MEDIAREMOTE_STUB_FN(MRContentItemSetDownloadState)
MEDIAREMOTE_STUB_FN(MRContentItemSetDuration)
MEDIAREMOTE_STUB_FN(MRContentItemSetDurationStringLocalizationKey)
MEDIAREMOTE_STUB_FN(MRContentItemSetEditingStyleFlags)
MEDIAREMOTE_STUB_FN(MRContentItemSetElapsedTime)
MEDIAREMOTE_STUB_FN(MRContentItemSetElapsedTimeTimestamp)
MEDIAREMOTE_STUB_FN(MRContentItemSetEpisodeNumber)
MEDIAREMOTE_STUB_FN(MRContentItemSetEpisodeType)
MEDIAREMOTE_STUB_FN(MRContentItemSetExplicitItem)
MEDIAREMOTE_STUB_FN(MRContentItemSetGenre)
MEDIAREMOTE_STUB_FN(MRContentItemSetHasArtworkData)
MEDIAREMOTE_STUB_FN(MRContentItemSetHasInfo)
MEDIAREMOTE_STUB_FN(MRContentItemSetHasLanguageOptions)
MEDIAREMOTE_STUB_FN(MRContentItemSetHasLyrics)
MEDIAREMOTE_STUB_FN(MRContentItemSetHasTranscriptAlignments)
MEDIAREMOTE_STUB_FN(MRContentItemSetITunesStoreAlbumArtistIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemSetITunesStoreAlbumIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemSetITunesStoreArtistIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemSetITunesStoreIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemSetITunesStoreSubscriptionIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemSetInferredTimestamp)
MEDIAREMOTE_STUB_FN(MRContentItemSetInfo)
MEDIAREMOTE_STUB_FN(MRContentItemSetIsAdvertisement)
MEDIAREMOTE_STUB_FN(MRContentItemSetIsAlwaysLive)
MEDIAREMOTE_STUB_FN(MRContentItemSetIsContainer)
MEDIAREMOTE_STUB_FN(MRContentItemSetIsCurrentlyPlaying)
MEDIAREMOTE_STUB_FN(MRContentItemSetIsInTransition)
MEDIAREMOTE_STUB_FN(MRContentItemSetIsInWishList)
MEDIAREMOTE_STUB_FN(MRContentItemSetIsLiked)
MEDIAREMOTE_STUB_FN(MRContentItemSetIsLoading)
MEDIAREMOTE_STUB_FN(MRContentItemSetIsSharable)
MEDIAREMOTE_STUB_FN(MRContentItemSetIsSteerable)
MEDIAREMOTE_STUB_FN(MRContentItemSetIsStreamingContent)
MEDIAREMOTE_STUB_FN(MRContentItemSetLegacyUniqueIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemSetLocalizedContentRating)
MEDIAREMOTE_STUB_FN(MRContentItemSetLocalizedDurationString)
MEDIAREMOTE_STUB_FN(MRContentItemSetLyrics)
MEDIAREMOTE_STUB_FN(MRContentItemSetLyricsAdamID)
MEDIAREMOTE_STUB_FN(MRContentItemSetLyricsURL)
MEDIAREMOTE_STUB_FN(MRContentItemSetMediaSubType)
MEDIAREMOTE_STUB_FN(MRContentItemSetMediaType)
MEDIAREMOTE_STUB_FN(MRContentItemSetNowPlayingInfo)
MEDIAREMOTE_STUB_FN(MRContentItemSetNumberOfSections)
MEDIAREMOTE_STUB_FN(MRContentItemSetParentIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemSetPlayCount)
MEDIAREMOTE_STUB_FN(MRContentItemSetPlayable)
MEDIAREMOTE_STUB_FN(MRContentItemSetPlaybackProgress)
MEDIAREMOTE_STUB_FN(MRContentItemSetPlaybackRate)
MEDIAREMOTE_STUB_FN(MRContentItemSetPlaylistType)
MEDIAREMOTE_STUB_FN(MRContentItemSetProfileIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemSetPurchaseInfoData)
MEDIAREMOTE_STUB_FN(MRContentItemSetRadioStationIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemSetRadioStationName)
MEDIAREMOTE_STUB_FN(MRContentItemSetRadioStationString)
MEDIAREMOTE_STUB_FN(MRContentItemSetRadioStationType)
MEDIAREMOTE_STUB_FN(MRContentItemSetReleaseDate)
MEDIAREMOTE_STUB_FN(MRContentItemSetReportingAdamID)
MEDIAREMOTE_STUB_FN(MRContentItemSetRequestIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemSetSeasonNumber)
MEDIAREMOTE_STUB_FN(MRContentItemSetSections)
MEDIAREMOTE_STUB_FN(MRContentItemSetSeriesName)
MEDIAREMOTE_STUB_FN(MRContentItemSetServiceIdentifier)
MEDIAREMOTE_STUB_FN(MRContentItemSetStartTime)
MEDIAREMOTE_STUB_FN(MRContentItemSetSubtitle)
MEDIAREMOTE_STUB_FN(MRContentItemSetTitle)
MEDIAREMOTE_STUB_FN(MRContentItemSetTotalDiscCount)
MEDIAREMOTE_STUB_FN(MRContentItemSetTotalTrackCount)
MEDIAREMOTE_STUB_FN(MRContentItemSetTrackArtistName)
MEDIAREMOTE_STUB_FN(MRContentItemSetTrackNumber)
MEDIAREMOTE_STUB_FN(MRContentItemSetTranscriptAlignments)
MEDIAREMOTE_STUB_FN(MRContentItemSetTransitionInfo)
MEDIAREMOTE_STUB_FN(MRContentItemSetUserInfo)
MEDIAREMOTE_STUB_FN(MRContentItemsCopyIdentifiers)
MEDIAREMOTE_STUB_FN(MRContentItemsCopyMinimalReadableDescription)
MEDIAREMOTE_STUB_FN(MRContentItemsCopyReadableDescription)
MEDIAREMOTE_STUB_FN(MRContentItemsCreateExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRContentItemsCreateFromExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRContentItemsCreateFromRequest)
MEDIAREMOTE_STUB_FN(MRCopyDeviceInfoPath)
MEDIAREMOTE_STUB_FN(MRCopyDeviceName)
MEDIAREMOTE_STUB_FN(MRCopyMediaRemoteLibraryDirectory)
MEDIAREMOTE_STUB_FN(MRCopyPossibleRouteUIDSuffixes)
MEDIAREMOTE_STUB_FN(MRCopyRegisteredTransactionDescriptions)
MEDIAREMOTE_STUB_FN(MRCreateASCIIRepresentationFromImageData)
MEDIAREMOTE_STUB_FN(MRCreateAllowedNowPlayingInfo)
MEDIAREMOTE_STUB_FN(MRCreateAppActivityFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRCreateArrayFomXPCMessage)
MEDIAREMOTE_STUB_FN(MRCreateArrayFromData)
MEDIAREMOTE_STUB_FN(MRCreateClientArrayFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRCreateClientErrorFromExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRCreateClientErrorFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRCreateClientFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRCreateCommandResultFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRCreateContentItemsFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRCreateCryptoError)
MEDIAREMOTE_STUB_FN(MRCreateDataFromArray)
MEDIAREMOTE_STUB_FN(MRCreateDataFromObject)
MEDIAREMOTE_STUB_FN(MRCreateDataFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRCreateDecodedUserInfo)
MEDIAREMOTE_STUB_FN(MRCreateDeviceInfoFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRCreateDiagnosticFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRCreateDistantExternalDeviceFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRCreateDonatedQosBlock)
MEDIAREMOTE_STUB_FN(MRCreateDurationStringRepresentation)
MEDIAREMOTE_STUB_FN(MRCreateEncodedUserInfo)
MEDIAREMOTE_STUB_FN(MRCreateEndpointFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRCreateFormattedDebugDescriptionFromClass)
MEDIAREMOTE_STUB_FN(MRCreateFromData)
MEDIAREMOTE_STUB_FN(MRCreateIndentedDebugDescriptionFromArray)
MEDIAREMOTE_STUB_FN(MRCreateIndentedDebugDescriptionFromDictionary)
MEDIAREMOTE_STUB_FN(MRCreateIndentedDebugDescriptionFromObject)
MEDIAREMOTE_STUB_FN(MRCreateNowPlayingInfoFromProtobuf)
MEDIAREMOTE_STUB_FN(MRCreateNowPlayingStateFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRCreateOriginArrayFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRCreateOriginFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRCreatePlaybackQueueCapabilitiesFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRCreatePlaybackQueueFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRCreatePlaybackQueueRequestFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRCreatePlaybackSessionFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRCreatePlayerArrayFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRCreatePlayerFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRCreatePlayerPathArrayFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRCreatePlayerPathFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRCreatePropertyListFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRCreateProtobufFromNowPlayingInfo)
MEDIAREMOTE_STUB_FN(MRCreateProtobufFromSupportedCommands)
MEDIAREMOTE_STUB_FN(MRCreateProtobufFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRCreateRequestDetailsFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRCreateStringFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRCreateSupportedCommandsDataFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRCreateSupportedCommandsFromProtobuf)
MEDIAREMOTE_STUB_FN(MRCreateSupportedCommandsFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRCreateUserInfoFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRCreateVideoThumbnailsFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRCreateXPCMessage)
MEDIAREMOTE_STUB_FN(MRDataCreateStringRepresentation)
MEDIAREMOTE_STUB_FN(MRDecodeObjectWithEncoding)
MEDIAREMOTE_STUB_FN(MRDeviceClassFromProtobuf)
MEDIAREMOTE_STUB_FN(MRDeviceSupportsExternalTouchBarUI)
MEDIAREMOTE_STUB_FN(MRDeviceSupportsSystemAperture)
MEDIAREMOTE_STUB_FN(MRDiagnosticCopyDateCreated)
MEDIAREMOTE_STUB_FN(MRDiagnosticCopyInfo)
MEDIAREMOTE_STUB_FN(MRDiagnosticCreate)
MEDIAREMOTE_STUB_FN(MRDiagnosticCreateExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRDiagnosticCreateFromExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRDictionaryCalculateDeltas)
MEDIAREMOTE_STUB_FN(MREncodeObjectWithEncoding)
MEDIAREMOTE_STUB_FN(MREndpointFromXPCMessage)
MEDIAREMOTE_STUB_FN(MREqualPlayerPaths)
MEDIAREMOTE_STUB_FN(MRErrorCopyDescription)
MEDIAREMOTE_STUB_FN(MRErrorFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRExternalDeviceConnect)
MEDIAREMOTE_STUB_FN(MRExternalDeviceConnectEx)
MEDIAREMOTE_STUB_FN(MRExternalDeviceConnectOptionsCopyDescription)
MEDIAREMOTE_STUB_FN(MRExternalDeviceConnectionStateCopyDescription)
MEDIAREMOTE_STUB_FN(MRExternalDeviceCopyCustomOrigin)
MEDIAREMOTE_STUB_FN(MRExternalDeviceCopyDeviceInfo)
MEDIAREMOTE_STUB_FN(MRExternalDeviceCopyHostName)
MEDIAREMOTE_STUB_FN(MRExternalDeviceCopyName)
MEDIAREMOTE_STUB_FN(MRExternalDeviceCopySystemBuildVersion)
MEDIAREMOTE_STUB_FN(MRExternalDeviceCopyUniqueIdentifier)
MEDIAREMOTE_STUB_FN(MRExternalDeviceDeletePairedDevice)
MEDIAREMOTE_STUB_FN(MRExternalDeviceDisconnect)
MEDIAREMOTE_STUB_FN(MRExternalDeviceGetConnectionState)
MEDIAREMOTE_STUB_FN(MRExternalDeviceGetNetworkPort)
MEDIAREMOTE_STUB_FN(MRExternalDeviceGetOutputDeviceUIDVolume)
MEDIAREMOTE_STUB_FN(MRExternalDeviceGetOutputDeviceVolume)
MEDIAREMOTE_STUB_FN(MRExternalDeviceGetPairedDevices)
MEDIAREMOTE_STUB_FN(MRExternalDeviceGetVolume)
MEDIAREMOTE_STUB_FN(MRExternalDeviceIsConnected)
MEDIAREMOTE_STUB_FN(MRExternalDeviceIsPaired)
MEDIAREMOTE_STUB_FN(MRExternalDeviceIsPairingAllowed)
MEDIAREMOTE_STUB_FN(MRExternalDeviceIsValid)
MEDIAREMOTE_STUB_FN(MRExternalDevicePing)
MEDIAREMOTE_STUB_FN(MRExternalDeviceRequestOutputContextModification)
MEDIAREMOTE_STUB_FN(MRExternalDeviceSendButtonEvent)
MEDIAREMOTE_STUB_FN(MRExternalDeviceSendCustomData)
MEDIAREMOTE_STUB_FN(MRExternalDeviceSetConnectionStateCallback)
MEDIAREMOTE_STUB_FN(MRExternalDeviceSetCustomDataCallback)
MEDIAREMOTE_STUB_FN(MRExternalDeviceSetName)
MEDIAREMOTE_STUB_FN(MRExternalDeviceSetNameCallback)
MEDIAREMOTE_STUB_FN(MRExternalDeviceSetOutputDeviceUIDVolume)
MEDIAREMOTE_STUB_FN(MRExternalDeviceSetOutputDeviceVolume)
MEDIAREMOTE_STUB_FN(MRExternalDeviceSetPairingAllowedCallback)
MEDIAREMOTE_STUB_FN(MRExternalDeviceSetPairingCallback)
MEDIAREMOTE_STUB_FN(MRExternalDeviceSetVolume)
MEDIAREMOTE_STUB_FN(MRExternalDeviceSetVolumeChangedCallback)
MEDIAREMOTE_STUB_FN(MRExternalDeviceSetWantsNowPlayingArtworkUpdates)
MEDIAREMOTE_STUB_FN(MRExternalDeviceSetWantsNowPlayingUpdates)
MEDIAREMOTE_STUB_FN(MRExternalDeviceSetWantsOutputDeviceUpdates)
MEDIAREMOTE_STUB_FN(MRExternalDeviceSetWantsVolumeUpdates)
MEDIAREMOTE_STUB_FN(MRExternalDeviceUnpair)
MEDIAREMOTE_STUB_FN(MRGameControllerAccelerationCopy)
MEDIAREMOTE_STUB_FN(MRGameControllerAccelerationCopyF)
MEDIAREMOTE_STUB_FN(MRGameControllerAccelerationCreate)
MEDIAREMOTE_STUB_FN(MRGameControllerAccelerationCreate4)
MEDIAREMOTE_STUB_FN(MRGameControllerAccelerationCreate4F)
MEDIAREMOTE_STUB_FN(MRGameControllerAccelerationCreateDescription)
MEDIAREMOTE_STUB_FN(MRGameControllerAccelerationCreateF)
MEDIAREMOTE_STUB_FN(MRGameControllerAccelerationCreateWithLegacyAcceleration)
MEDIAREMOTE_STUB_FN(MRGameControllerAccelerationGetW)
MEDIAREMOTE_STUB_FN(MRGameControllerAccelerationGetX)
MEDIAREMOTE_STUB_FN(MRGameControllerAccelerationGetY)
MEDIAREMOTE_STUB_FN(MRGameControllerAccelerationGetZ)
MEDIAREMOTE_STUB_FN(MRGameControllerAccelerationMake)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsCreate)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsCreateDescription)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsCreateWithLegacyButtons)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsExtendedCreateDescription)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsExtendedMake)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsGetA)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsGetB)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsGetDPadX)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsGetDPadY)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsGetLeftShoulder)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsGetLeftThumbstickX)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsGetLeftThumbstickY)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsGetLeftTrigger)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsGetPause)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsGetRightShoulder)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsGetRightThumbstickX)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsGetRightThumbstickY)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsGetRightTrigger)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsGetX)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsGetY)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsMake)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsSetA)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsSetB)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsSetDPadX)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsSetDPadY)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsSetLeftShoulder)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsSetLeftThumbstickX)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsSetLeftThumbstickY)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsSetLeftTrigger)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsSetPause)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsSetRightShoulder)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsSetRightThumbstickX)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsSetRightThumbstickY)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsSetRightTrigger)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsSetX)
MEDIAREMOTE_STUB_FN(MRGameControllerButtonsSetY)
MEDIAREMOTE_STUB_FN(MRGameControllerDigitizerCreate)
MEDIAREMOTE_STUB_FN(MRGameControllerDigitizerCreateDescription)
MEDIAREMOTE_STUB_FN(MRGameControllerDigitizerCreateWithHIDTouchEvent)
MEDIAREMOTE_STUB_FN(MRGameControllerDigitizerCreateWithLegacyDigitizer)
MEDIAREMOTE_STUB_FN(MRGameControllerDigitizerGetTimestamp)
MEDIAREMOTE_STUB_FN(MRGameControllerDigitizerGetTouchDown)
MEDIAREMOTE_STUB_FN(MRGameControllerDigitizerGetX)
MEDIAREMOTE_STUB_FN(MRGameControllerDigitizerGetY)
MEDIAREMOTE_STUB_FN(MRGameControllerDigitizerMake)
MEDIAREMOTE_STUB_FN(MRGameControllerDigitizerSetTimestamp)
MEDIAREMOTE_STUB_FN(MRGameControllerDigitizerSetTouchDown)
MEDIAREMOTE_STUB_FN(MRGameControllerDigitizerSetX)
MEDIAREMOTE_STUB_FN(MRGameControllerDigitizerSetY)
MEDIAREMOTE_STUB_FN(MRGameControllerEventCreateDescription)
MEDIAREMOTE_STUB_FN(MRGameControllerEventCreateWithButtons)
MEDIAREMOTE_STUB_FN(MRGameControllerEventCreateWithDigitizer)
MEDIAREMOTE_STUB_FN(MRGameControllerEventCreateWithLegacyEvent)
MEDIAREMOTE_STUB_FN(MRGameControllerEventCreateWithMotion)
MEDIAREMOTE_STUB_FN(MRGameControllerEventMake)
MEDIAREMOTE_STUB_FN(MRGameControllerEventTypeCreateDescription)
MEDIAREMOTE_STUB_FN(MRGameControllerInputModeCreateDescription)
MEDIAREMOTE_STUB_FN(MRGameControllerInputModeFromProtobuf)
MEDIAREMOTE_STUB_FN(MRGameControllerMotionCopy)
MEDIAREMOTE_STUB_FN(MRGameControllerMotionCopyF)
MEDIAREMOTE_STUB_FN(MRGameControllerMotionCreate)
MEDIAREMOTE_STUB_FN(MRGameControllerMotionCreateDescription)
MEDIAREMOTE_STUB_FN(MRGameControllerMotionCreateWithLegacyMotion)
MEDIAREMOTE_STUB_FN(MRGameControllerMotionGetAttitude)
MEDIAREMOTE_STUB_FN(MRGameControllerMotionGetGravity)
MEDIAREMOTE_STUB_FN(MRGameControllerMotionGetRotation)
MEDIAREMOTE_STUB_FN(MRGameControllerMotionGetUserAcceleration)
MEDIAREMOTE_STUB_FN(MRGameControllerMotionMake)
MEDIAREMOTE_STUB_FN(MRGameControllerMotionSetAttitude)
MEDIAREMOTE_STUB_FN(MRGameControllerMotionSetGravity)
MEDIAREMOTE_STUB_FN(MRGameControllerMotionSetRotation)
MEDIAREMOTE_STUB_FN(MRGameControllerMotionSetUserAcceleration)
MEDIAREMOTE_STUB_FN(MRGameControllerPlayerIndexCreateDescription)
MEDIAREMOTE_STUB_FN(MRGameControllerProfileFromProtobuf)
MEDIAREMOTE_STUB_FN(MRGameControllerPropertiesCopyVendorName)
MEDIAREMOTE_STUB_FN(MRGameControllerPropertiesCreate)
MEDIAREMOTE_STUB_FN(MRGameControllerPropertiesGetButtonAUpDelay)
MEDIAREMOTE_STUB_FN(MRGameControllerPropertiesGetPlayerIndex)
MEDIAREMOTE_STUB_FN(MRGameControllerPropertiesGetProfile)
MEDIAREMOTE_STUB_FN(MRGameControllerPropertiesGetSupportsExtendedMotion)
MEDIAREMOTE_STUB_FN(MRGameControllerPropertiesSetButtonAUpDelay)
MEDIAREMOTE_STUB_FN(MRGameControllerPropertiesSetPlayerIndex)
MEDIAREMOTE_STUB_FN(MRGameControllerPropertiesSetProfile)
MEDIAREMOTE_STUB_FN(MRGameControllerPropertiesSetSupportsExtendedMotion)
MEDIAREMOTE_STUB_FN(MRGameControllerPropertiesSetVendorName)
MEDIAREMOTE_STUB_FN(MRGameControllerServerGetRemoteInputMode)
MEDIAREMOTE_STUB_FN(MRGameControllerServerSetRemoteInputMode)
MEDIAREMOTE_STUB_FN(MRGetClientFromUserInfo)
MEDIAREMOTE_STUB_FN(MRGetContentItemsFromUserInfo)
MEDIAREMOTE_STUB_FN(MRGetDeviceInfoFromUserInfo)
MEDIAREMOTE_STUB_FN(MRGetDiscoveryDebugEnabled)
MEDIAREMOTE_STUB_FN(MRGetOriginFromUserInfo)
MEDIAREMOTE_STUB_FN(MRGetPlayerFromUserInfo)
MEDIAREMOTE_STUB_FN(MRGetPlayerPathFromUserInfo)
MEDIAREMOTE_STUB_FN(MRGetSharedService)
MEDIAREMOTE_STUB_FN(MRGroupCompositionForMRGroupSessionRouteType)
MEDIAREMOTE_STUB_FN(MRGroupSessionAllowsMigrationForEndpoint)
MEDIAREMOTE_STUB_FN(MRGroupSessionContactAutoApprovalEnabled)
MEDIAREMOTE_STUB_FN(MRGroupSessionNearbyContactDiscoveryEnabled)
MEDIAREMOTE_STUB_FN(MRGroupSessionRouteMakeName)
MEDIAREMOTE_STUB_FN(MRGroupSessionRouteTypeDescription)
MEDIAREMOTE_STUB_FN(MRGroupSessionRouteTypeForOutputDevices)
MEDIAREMOTE_STUB_FN(MRGroupSessionRouteTypeFromModelIdentifier)
MEDIAREMOTE_STUB_FN(MRGroupSessionRouteTypeLocalizedString)
MEDIAREMOTE_STUB_FN(MRGroupSessionRouteTypeToModelIdentifier)
MEDIAREMOTE_STUB_FN(MRGroupSessionSendEvent)
MEDIAREMOTE_STUB_FN(MRGroupSessionSubsystemGetNotificationQueue)
MEDIAREMOTE_STUB_FN(MRGroupSessionSubsystemGetQueue)
MEDIAREMOTE_STUB_FN(MRGroupSessionTokenCreateWithInvitationData)
MEDIAREMOTE_STUB_FN(MRGroupSessionTokenVersion)
MEDIAREMOTE_STUB_FN(MRGroupTopologyModificationRequestTypeDescription)
MEDIAREMOTE_STUB_FN(MRHIDButtonEventCopyDescription)
MEDIAREMOTE_STUB_FN(MRHIDTouchEventCopyDescription)
MEDIAREMOTE_STUB_FN(MRHIDTouchPhaseCopyDescription)
MEDIAREMOTE_STUB_FN(MRIRRouteBuiltInSpeakerIdentifier)
MEDIAREMOTE_STUB_FN(MRIdentityRepresentationForParticipantItem)
MEDIAREMOTE_STUB_FN(MRInvalidateTransactions)
MEDIAREMOTE_STUB_FN(MRIsObjectOfClass)
MEDIAREMOTE_STUB_FN(MRLanguageOptionCopyCharacteristics)
MEDIAREMOTE_STUB_FN(MRLanguageOptionCopyDisplayName)
MEDIAREMOTE_STUB_FN(MRLanguageOptionCopyIdentifier)
MEDIAREMOTE_STUB_FN(MRLanguageOptionCopyLanguageTag)
MEDIAREMOTE_STUB_FN(MRLanguageOptionCreate)
MEDIAREMOTE_STUB_FN(MRLanguageOptionCreateAutomaticLanguageOptionForType)
MEDIAREMOTE_STUB_FN(MRLanguageOptionCreateExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRLanguageOptionCreateFromExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRLanguageOptionGetType)
MEDIAREMOTE_STUB_FN(MRLanguageOptionGroupCopyLanguageOptions)
MEDIAREMOTE_STUB_FN(MRLanguageOptionGroupCreate)
MEDIAREMOTE_STUB_FN(MRLanguageOptionGroupCreateExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRLanguageOptionGroupCreateFromExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRLanguageOptionGroupGetAllowEmptySelection)
MEDIAREMOTE_STUB_FN(MRLanguageOptionGroupGetDefaultLanguageOption)
MEDIAREMOTE_STUB_FN(MRLanguageOptionGroupsCreateExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRLanguageOptionGroupsCreateFromExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRLanguageOptionIsAutomaticLanguageOptionForType)
MEDIAREMOTE_STUB_FN(MRLanguageOptionIsEqualToLanguageOption)
MEDIAREMOTE_STUB_FN(MRLanguageOptionTypeCopyDescription)
MEDIAREMOTE_STUB_FN(MRLanguageOptionsCreateExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRLanguageOptionsCreateFromExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRLocalizedString)
MEDIAREMOTE_STUB_FN(MRLocalizedStringFromTable)
MEDIAREMOTE_STUB_FN(MRLocalizedStringWithFormat)
MEDIAREMOTE_STUB_FN(MRLogCategoryConnections)
MEDIAREMOTE_STUB_FN(MRLogCategoryDiscovery)
MEDIAREMOTE_STUB_FN(MRLogCategoryDiscoveryOversize)
MEDIAREMOTE_STUB_FN(MRLogCategoryDiscoveryUpdates)
MEDIAREMOTE_STUB_FN(MRLogCategoryMediaControl)
MEDIAREMOTE_STUB_FN(MRLogCategoryMigrationOversize)
MEDIAREMOTE_STUB_FN(MRLogCategoryOutputContextUpdates)
MEDIAREMOTE_STUB_FN(MRLyricsEventCreateBegin)
MEDIAREMOTE_STUB_FN(MRLyricsEventCreateEnd)
MEDIAREMOTE_STUB_FN(MRLyricsEventCreateExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRLyricsEventCreateFromExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRLyricsEventGetEndDate)
MEDIAREMOTE_STUB_FN(MRLyricsEventGetStartDate)
MEDIAREMOTE_STUB_FN(MRLyricsEventGetToken)
MEDIAREMOTE_STUB_FN(MRLyricsItemCreate)
MEDIAREMOTE_STUB_FN(MRLyricsItemGetLyrics)
MEDIAREMOTE_STUB_FN(MRLyricsItemGetToken)
MEDIAREMOTE_STUB_FN(MRLyricsItemIsUserProvided)
MEDIAREMOTE_STUB_FN(MRLyricsItemTokenCreate)
MEDIAREMOTE_STUB_FN(MRLyricsItemTokenCreateExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRLyricsItemTokenCreateFromExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRLyricsItemTokenCreateWithData)
MEDIAREMOTE_STUB_FN(MRLyricsItemTokenGetIdentifier)
MEDIAREMOTE_STUB_FN(MRLyricsItemTokenGetUserInfo)
MEDIAREMOTE_STUB_FN(MRMediaRemoteAVOutputDeviceIsLocalForAirPlay)
MEDIAREMOTE_STUB_FN(MRMediaRemoteActiveEndpointChangeTypeCopyDescription)
MEDIAREMOTE_STUB_FN(MRMediaRemoteActiveEndpointOperationCopyDescription)
MEDIAREMOTE_STUB_FN(MRMediaRemoteActiveEndpointTypeCopyDescription)
MEDIAREMOTE_STUB_FN(MRMediaRemoteAddAsyncCommandHandlerBlock)
MEDIAREMOTE_STUB_FN(MRMediaRemoteAddAsyncCommandHandlerBlockForOrigin)
MEDIAREMOTE_STUB_FN(MRMediaRemoteAddAsyncCommandHandlerBlockForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteAddCommandHandlerBlock)
MEDIAREMOTE_STUB_FN(MRMediaRemoteAddCommandHandlerBlockForOrigin)
MEDIAREMOTE_STUB_FN(MRMediaRemoteAddCommandHandlerBlockForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteAddCommandHandlerForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteAddPlayerPathInvalidationHandler)
MEDIAREMOTE_STUB_FN(MRMediaRemoteAddVirtualOutputDevice)
MEDIAREMOTE_STUB_FN(MRMediaRemoteAdjustMediaPlaybackVolume)
MEDIAREMOTE_STUB_FN(MRMediaRemoteAdjustMediaPlaybackVolumeWithAdjustment)
MEDIAREMOTE_STUB_FN(MRMediaRemoteAirPlayReceiverCopyAirPlayGroupIdentity)
MEDIAREMOTE_STUB_FN(MRMediaRemoteAirPlayReceiverCopyAirPlayLeaderInfoData)
MEDIAREMOTE_STUB_FN(MRMediaRemoteAirPlayReceiverCopyAuthorizationString)
MEDIAREMOTE_STUB_FN(MRMediaRemoteAirPlayReceiverCopyGroupIdentity)
MEDIAREMOTE_STUB_FN(MRMediaRemoteAirPlayReceiverCopyPairingIdentity)
MEDIAREMOTE_STUB_FN(MRMediaRemoteAirPlayReceiverGetIsGroupLeader)
MEDIAREMOTE_STUB_FN(MRMediaRemoteApplicationIsAirPlayReceiver)
MEDIAREMOTE_STUB_FN(MRMediaRemoteApplicationIsSystemAppleTVApplication)
MEDIAREMOTE_STUB_FN(MRMediaRemoteApplicationIsSystemApplication)
MEDIAREMOTE_STUB_FN(MRMediaRemoteApplicationIsSystemBooksApplication)
MEDIAREMOTE_STUB_FN(MRMediaRemoteApplicationIsSystemClassicalRoomApplication)
MEDIAREMOTE_STUB_FN(MRMediaRemoteApplicationIsSystemMediaApplication)
MEDIAREMOTE_STUB_FN(MRMediaRemoteApplicationIsSystemPodcastApplication)
MEDIAREMOTE_STUB_FN(MRMediaRemoteApplicationSupportsBrowsableContent)
MEDIAREMOTE_STUB_FN(MRMediaRemoteApplicationSupportsImmediatePlayback)
MEDIAREMOTE_STUB_FN(MRMediaRemoteApplicationSupportsSectionedBrowsing)
MEDIAREMOTE_STUB_FN(MRMediaRemoteBeginLoadingBrowsableContent)
MEDIAREMOTE_STUB_FN(MRMediaRemoteBroadcastCommand)
MEDIAREMOTE_STUB_FN(MRMediaRemoteBrowsableContentGetNowPlayingContentIdentifiers)
MEDIAREMOTE_STUB_FN(MRMediaRemoteBrowsableContentSupportsPlaybackProgress)
MEDIAREMOTE_STUB_FN(MRMediaRemoteBundle)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCanBecomeActivePlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteClearAllAVRoutePasswords)
MEDIAREMOTE_STUB_FN(MRMediaRemoteClearDefaultSupportedCommandsForApp)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCollectClientDiagnostics)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCollectDiagnostic)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCommandCreateDescription)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCommandCreateExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCommandFromExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCommandFromProtobuf)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCommandInfoCopyOptions)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCommandInfoCopySupportedCommandsWithPredicate)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCommandInfoCopyValueForKey)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCommandInfoCreate)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCommandInfoCreateExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCommandInfoCreateFromExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCommandInfoEnumerateSupportedCommandsWithHandler)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCommandInfoGetBooleanValueForKey)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCommandInfoGetCommand)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCommandInfoGetEnabled)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCommandInfoGetIntegerValueForKey)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCommandInfoSetCommand)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCommandInfoSetEnabled)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCommandInfoSetOptions)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCommandInfoSupportedCommandIsEnabled)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCommandIsContextual)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCommandIsLegacy)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCommandIsNavigational)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCommandOptionsFromProtobuf)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCommandOptionsToProtobuf)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCommandRequiresDestinationPositionOption)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCommandRequiresNowPlayingItemValidation)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCommandRequiresOptions)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCommandRequiresSourcePositionOption)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCommandSupportsAttribution)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCommandToProtobuf)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCompletePairingHandler)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyAirPlayGroupUID)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyApplicationEntitlements)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyBrowsableContentAPIMaskDescription)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyCachedDeviceInfo)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyClientVisibilityDescription)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyCommandDescription)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyCommandHandlerStatusDescription)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyCommandHandlerStatusesDescription)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyCommandsDescription)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyDeviceInfo)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyDeviceUID)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyEntitlements)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyGroupUID)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyHardwareRemoteBehaviorDescription)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyLocalAirPlayGroupName)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyLocalAirPlayReceiverClusterType)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyLocalAirPlayReceiverTightSyncIdentity)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyLocalAirPlaySenderDefaultGroupIdentity)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyLocalClusterID)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyLocalClusterLeaderIdentity)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyLocalDeviceAirPlayReceiverBundleID)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyLocalDeviceAirPlayReceiverDisplayID)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyLocalDeviceSystemAppleTVApplicationDisplayID)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyLocalDeviceSystemBooksApplicationDisplayID)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyLocalDeviceSystemClassicalRoomApplicationDisplayID)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyLocalDeviceSystemMediaApplicationDisplayID)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyLocalDeviceSystemPodcastApplicationDisplayID)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyLocalizedDisplayID)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyNowPlayingNotifications)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyNowPlayingVisibilityDescription)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyPendingCommands)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyPickableRoutes)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyPickableRoutesForCategory)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyPickableRoutesForCategory_Async)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyPickableRoutes_Async)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyPlaybackQueueInsertionPositionDescription)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyPlaybackStateDescription)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyReadableDictionaryDescription)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyRepeatModeDescription)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyRouteDiscoveryModeDescription)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopySendCommandErrorDescription)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopySenderDefaultGroupUID)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopySetPickedRouteOptionsDescription)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyShuffleModeDescription)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopySupportedCommands)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopySupportedCommandsForOrigin)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopySystemMediaApplicationDefaultSetPlaybackQueueCommandOptions)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopySystemMediaApplicationDefaultSupportedCommands)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCopyVirtualOutputDevices)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCreateError)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCreateErrorExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCreateErrorFromExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCreateErrorWithDescription)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCreateErrorWithUserInfo)
MEDIAREMOTE_STUB_FN(MRMediaRemoteCurrentApplicationIsAirPlayReceiver)
MEDIAREMOTE_STUB_FN(MRMediaRemoteDismissMediaControlsCommand)
MEDIAREMOTE_STUB_FN(MRMediaRemoteEndpointFeaturesDescription)
MEDIAREMOTE_STUB_FN(MRMediaRemoteErrorCodeIsInformational)
MEDIAREMOTE_STUB_FN(MRMediaRemoteErrorCopyDescription)
MEDIAREMOTE_STUB_FN(MRMediaRemoteErrorFromCommandStatuses)
MEDIAREMOTE_STUB_FN(MRMediaRemoteErrorIsInformational)
MEDIAREMOTE_STUB_FN(MRMediaRemoteFindAndPickRoute)
MEDIAREMOTE_STUB_FN(MRMediaRemoteFinishedPlaybackInitialization)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetActiveOrigin)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetActivePlayerPathsForOrigin)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetAnyApplicationIsPlaying)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetAnyApplicationIsPlayingForOrigin)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetAppsSupportingBrowsableContentAPIs)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetAvailableOrigins)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetBrowsableContentChildItems)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetClientProperties)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetContentItemsForIdentifiers)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetCountOfBrowsableContentChildItems)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetDefaultNowPlayingPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetDeviceInfo)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetDeviceUIDWithRetryIntervals)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetElectedPlayerPath)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetExternalScreenType)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetIsAirPlayActive)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetIsGroupLeader)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetLocalClusterSize)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetLocalDeviceIsGroupLeader)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetLocalGroupContainsDiscoverableGroupLeader)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetLocalIsProxyGroupPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetLocalNowPlayingClient)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetLocalNowPlayingPlayerPath)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetLocalOrigin)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetLocalReceiverGroupingIdentity)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetLocalReceiverPairingIdentity)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetLocalVolumeControlCapabilities)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetMediaAppIsInstalled)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetMediaPlaybackVolume)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetNowPlayingApplicationDisplayID)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetNowPlayingApplicationDisplayIDForOrigin)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetNowPlayingApplicationDisplayName)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetNowPlayingApplicationIsPlaying)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetNowPlayingApplicationPID)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetNowPlayingApplicationPlaybackState)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetNowPlayingApplicationPlaybackStateForOrigin)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetNowPlayingArtwork)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetNowPlayingClient)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetNowPlayingClientForOrigin)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetNowPlayingClients)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetNowPlayingClientsForOrigin)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetNowPlayingInfo)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetNowPlayingInfoForApp)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetNowPlayingInfoForClient)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetNowPlayingInfoForOrigin)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetNowPlayingInfoForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetNowPlayingInfoWithOptionalArtwork)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetNowPlayingPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetNowPlayingPlayerForClient)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetParentGroupContainsDiscoverableGroupLeader)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetPickedRouteHasVolumeControl)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetPickedRouteHasVolumeControlForOrigin)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetPickedRoutedVolumeControlCapabilities)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetPictureInPictureStatusForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetPlaybackStateForClient)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetPlaybackStateForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetPlayerPathForMXSessionIDFromLocalClient)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetPlayerProperties)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetPlayers)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetPlayersForClient)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetProactiveRecommendedPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetProxiableSupportedCommandsForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetReceiverAirPlaySecuritySettings)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetSavedAVRoutePassword)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetSupportedBrowsableContentAPIs)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetSupportedCommands)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetSupportedCommandsForApp)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetSupportedCommandsForClient)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetSupportedCommandsForOrigin)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetSupportedCommandsForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetSyncableSupportedCommandsForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteGetSystemVolumeMuted)
MEDIAREMOTE_STUB_FN(MRMediaRemoteIndexPathCopyDescription)
MEDIAREMOTE_STUB_FN(MRMediaRemoteInsertSystemAppPlaybackQueue)
MEDIAREMOTE_STUB_FN(MRMediaRemoteInsertSystemAppPlaybackQueueForApp)
MEDIAREMOTE_STUB_FN(MRMediaRemoteInsertSystemAppPlaybackQueueForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteInsertSystemAppPlaybackQueueWithOptions)
MEDIAREMOTE_STUB_FN(MRMediaRemoteInvalidateBrowsableContent)
MEDIAREMOTE_STUB_FN(MRMediaRemoteIsBooksAppInstalled)
MEDIAREMOTE_STUB_FN(MRMediaRemoteIsClusterLeader)
MEDIAREMOTE_STUB_FN(MRMediaRemoteIsMediaAppInstalled)
MEDIAREMOTE_STUB_FN(MRMediaRemoteIsMusicAppInstalled)
MEDIAREMOTE_STUB_FN(MRMediaRemoteMuteSystemVolume)
MEDIAREMOTE_STUB_FN(MRMediaRemoteNowPlayingBless)
MEDIAREMOTE_STUB_FN(MRMediaRemoteNowPlayingCopyResolvedPlayerPath)
MEDIAREMOTE_STUB_FN(MRMediaRemoteNowPlayingGetResolvedPlayerPathIsLocal)
MEDIAREMOTE_STUB_FN(MRMediaRemoteNowPlayingGetResolvedPlayerPathIsLocalSync)
MEDIAREMOTE_STUB_FN(MRMediaRemoteNowPlayingInfoIsEmpty)
MEDIAREMOTE_STUB_FN(MRMediaRemoteNowPlayingInfoIsEqual)
MEDIAREMOTE_STUB_FN(MRMediaRemoteNowPlayingPing)
MEDIAREMOTE_STUB_FN(MRMediaRemoteNowPlayingPlaybackQueueContentItemsChanged)
MEDIAREMOTE_STUB_FN(MRMediaRemoteNowPlayingPlayerPathCreateError)
MEDIAREMOTE_STUB_FN(MRMediaRemoteNowPlayingResolvePlayerPath)
MEDIAREMOTE_STUB_FN(MRMediaRemoteNowPlayingResolvePlayerPathWithID)
MEDIAREMOTE_STUB_FN(MRMediaRemoteNowPlayingWakePlayerServiceProcess)
MEDIAREMOTE_STUB_FN(MRMediaRemoteParentGroupSupportsGroupCohesion)
MEDIAREMOTE_STUB_FN(MRMediaRemotePickedRouteVolumeControlCapabilitiesCopyDescription)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceAddContentItemArtworkCallback)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceAddContentItemArtworkCallbackForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceAddContentItemAvailableArtworkFormatsCallback)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceAddContentItemAvailableArtworkFormatsCallbackForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceAddContentItemFormattedArtworkCallback)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceAddContentItemFormattedArtworkCallbackForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceAddContentItemInfoCallback)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceAddContentItemInfoCallbackForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceAddContentItemLanguageOptionsCallback)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceAddContentItemLanguageOptionsCallbackForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceAddContentItemLyricsCallback)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceAddContentItemLyricsCallbackForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceAddContentItemMetadataCallback)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceAddContentItemMetadataCallbackForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceAddContentItemTranscriptAlignmentsCallback)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceAddContentItemTranscriptAlignmentsCallbackForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceAddCreateChildContentItemCallback)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceAddCreateChildContentItemCallbackForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceAddCreateContentItemCallback)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceAddCreateContentItemCallbackForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceAddCreateContentItemForIdentifierCallbackForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceAddCreateParticipantsCallback)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceAddCreateParticipantsCallbackForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceAddCreatePlaybackQueueForRequestCallback)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceAddCreatePlaybackQueueForRequestCallbackForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceContentItemChanged)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceContentItemChangedForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceContentItemChangedWithRequest)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceContentItemChangedWithRequestForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceContentItemsChanged)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceContentItemsChangedForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceContentItemsChangedWithRequest)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceContentItemsChangedWithRequestForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceInvalidate)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceInvalidateForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceInvalidateWithNowPlayingContentItemForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceInvalidateWithPlaybackQueueForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceRemoveCallback)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceRemoveCallbackForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceSendContentItemsChangedForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceSetRequestCallback)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueDataSourceSourceAddCallbackToList)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueResetRequestsWithDataForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueTypeFromProtobuf)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackQueueTypeToProtobuf)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackSessionIsMigrationPossible)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackSessionIsMigrationPossibleForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackSessionMigrateEndpointOptionsCopyDescription)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackSessionMigrateEndpointOptionsGetDefault)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackSessionMigrateForDevice)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackSessionMigrateForOriginWithRequest)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackSessionMigrateFromOriginToOrigin)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackSessionMigratePlayerOptionsCopyDescription)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackSessionMigratePlayerOptionsGetDefault)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackSessionRequest)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackSessionRequestWithResponse)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackSessionSetMigrateBeginCallback)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackSessionSetMigrateBeginCallbackForOrigin)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackSessionSetMigrateEndCallback)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackSessionSetMigrateEndCallbackForOrigin)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackSessionSetMigrateFinalizeCallback)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackSessionSetMigrateFinalizeCallbackForOrigin)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackSessionSetMigratePostCallback)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackSessionSetMigratePostCallbackForOrigin)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackSessionSetRequestCallback)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackSessionSetRequestCallbackForOrigin)
MEDIAREMOTE_STUB_FN(MRMediaRemotePlaybackStateIsAdvancing)
MEDIAREMOTE_STUB_FN(MRMediaRemotePostBrowsableContentNotification)
MEDIAREMOTE_STUB_FN(MRMediaRemotePostClientNotification)
MEDIAREMOTE_STUB_FN(MRMediaRemotePostDelayedNotification)
MEDIAREMOTE_STUB_FN(MRMediaRemotePostOriginClientNotification)
MEDIAREMOTE_STUB_FN(MRMediaRemotePostPlayerClientNotification)
MEDIAREMOTE_STUB_FN(MRMediaRemotePresentMediaControlsCommand)
MEDIAREMOTE_STUB_FN(MRMediaRemotePrewarmMediaControlsCommand)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRegisterForElapsedTimeChangesWithHandler)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRegisterForNowPlayingNotifications)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRegisterForPlaybackSpeedChangesWithHandler)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRegisterForRepeatModeChangesWithHandler)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRegisterForShuffleModeChangesWithHandler)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRegisterPairingHandler)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRegisterWantsSystemAppDidSkipTrackNotifications)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRemoteSendLyricsEvent)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRemoteSendLyricsEventForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRemoveClientForOrigin)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRemoveCommandHandlerBlock)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRemoveCommandHandlerBlockForOrigin)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRemoveCommandHandlerBlockForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRemovePlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRemovePlayerPathInvalidationHandler)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRepeatModeFromProtobuf)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRepeatModeToProtobuf)
MEDIAREMOTE_STUB_FN(MRMediaRemoteReplaceIntentFromProtobuf)
MEDIAREMOTE_STUB_FN(MRMediaRemoteReplaceIntentToProtobuf)
MEDIAREMOTE_STUB_FN(MRMediaRemoteReportPlaybackError)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRequestAirPlayGroupUID)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRequestAudioAmplitudeSamples)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRequestAudioAmplitudeSamplesForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRequestDeviceUID)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRequestGroupUID)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRequestIsGroupLeader)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRequestNowPlayingPlaybackQueue)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRequestNowPlayingPlaybackQueueCapabilities)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRequestNowPlayingPlaybackQueueCapabilitiesForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRequestNowPlayingPlaybackQueueForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRequestNowPlayingPlaybackQueueForPlayerSync)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRequestNowPlayingPlaybackQueueSync)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRequestPendingCommands)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRequestPlaybackInitialization)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRequestSenderDefaultGroupUID)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRequestVideoThumbnails)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRequestVideoThumbnailsForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteResolveCommandOptions)
MEDIAREMOTE_STUB_FN(MRMediaRemoteRestrictCommandClients)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSelectSourceWithID)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSendCommand)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSendCommandErrorDescription)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSendCommandForOrigin)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSendCommandForOriginWithReply)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSendCommandToApp)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSendCommandToClient)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSendCommandToPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSendCommandToPlayerWithResult)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSendCommandWithReply)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSendErrorFromError)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSendImplicitCommandsForOptions)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSendPlaybackSession)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSendPlaybackSessionMigrateBegin)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSendPlaybackSessionMigrateEnd)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSendPlaybackSessionMigrateFinalize)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSendPlaybackSessionMigratePost)
MEDIAREMOTE_STUB_FN(MRMediaRemoteServicePresentRouteAuthorizationStatus)
MEDIAREMOTE_STUB_FN(MRMediaRemoteServicePromptRouteAuthorization)
MEDIAREMOTE_STUB_FN(MRMediaRemoteServiceSetOriginClientProperties)
MEDIAREMOTE_STUB_FN(MRMediaRemoteServiceSetPlayerClientProperties)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetAVAudioSessionOpaqueSessionIDForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetActiveOrigin)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetAppPlaybackQueue)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetAppPlaybackQueueForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetAppPlaybackQueueWithContext)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetApplicationPickedRoutes)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetAudioAmplitudeSamplesRequestCallback)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetAudioAmplitudeSamplesRequestCallbackForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetBeginLyricsEventCallback)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetBeginLyricsEventCallbackForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetBrowsableContentEndpoint)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetCanBeNowPlayingApplication)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetCanBeNowPlayingForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetClientProperties)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetClusterLeader)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetCommandHandler)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetCommandHandlerBlock)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetCommandHandlerBlockForOrigin)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetCommandHandlerBlockForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetCommandHandlerCallback)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetCommandHandlerCallbackForOrigin)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetDefaultSupportedCommands)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetDefaultSupportedCommandsForClient)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetDisplayNameForClient)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetElapsedTime)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetEndLyricsEventCallback)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetEndLyricsEventCallbackForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetHardwareRemoteBehavior)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetMXSessionIDForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetMediaPlaybackVolume)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetNearbyDevice)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetNowPlayingApplicationOverrideEnabled)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetNowPlayingApplicationPlaybackStateForOrigin)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetNowPlayingClientForOrigin)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetNowPlayingInfo)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetNowPlayingInfoForOrigin)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetNowPlayingInfoForOriginWithMergePolicy)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetNowPlayingInfoForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetNowPlayingInfoWithMergePolicy)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetNowPlayingPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetNowPlayingPlayerIfPossible)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetNowPlayingTintColor)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetNowPlayingVisibility)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetOverriddenNowPlayingApplication)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetParentApplication)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetPickedRouteHasVolumeControlForOrigin)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetPickedRouteVolumeControlCapabilities)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetPickedRouteWithPassword)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetPickedRouteWithPasswordAndOptions)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetPictureInPictureStatusForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetPlaybackQueue)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetPlaybackQueueCapabilities)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetPlaybackSpeed)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetPlaybackStateForClient)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetPlaybackStateForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetPlaybackStateForPlayerWithTimestamp)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetPlayerProperties)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetRepeatMode)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetRouteDiscoveryMode)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetSavedAVRoutePassword)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetShuffleMode)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetSupportedBrowsableContentAPIs)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetSupportedCommands)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetSupportedCommandsForClient)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetSupportedCommandsForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetSystemAppPlaybackQueue)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetSystemAppPlaybackQueueWithContext)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetVideoThumbnailsRequestCallback)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetVideoThumbnailsRequestCallbackForPlayer)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetWantsExternalScreenTypeChangeNotifications)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetWantsNowPlayingNotifications)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetWantsOriginChangeNotifications)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetWantsPlaybackErrorNotifications)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetWantsRouteChangeNotifications)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetWantsSupportedCommandsChangedNotifications)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetWantsVolumeControlNotifications)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSetWantsWakingNowPlayingNotifications)
MEDIAREMOTE_STUB_FN(MRMediaRemoteShouldWakeSystemForCommand)
MEDIAREMOTE_STUB_FN(MRMediaRemoteShuffleModeFromProtobuf)
MEDIAREMOTE_STUB_FN(MRMediaRemoteShuffleModeToProtobuf)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSupportedCommandsCreateExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSupportedCommandsCreateFromExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSupportedCommandsHaveChanged)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSupportedCommandsHaveChangedForOrigin)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSupportsCommand)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSyncClientProperties)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSystemMediaApplicationIsRunning)
MEDIAREMOTE_STUB_FN(MRMediaRemoteSystemMediaApplicationWake)
MEDIAREMOTE_STUB_FN(MRMediaRemoteUnpickAirPlayAVRoutes)
MEDIAREMOTE_STUB_FN(MRMediaRemoteUnregisterForElapsedTimeChanges)
MEDIAREMOTE_STUB_FN(MRMediaRemoteUnregisterForNowPlayingNotifications)
MEDIAREMOTE_STUB_FN(MRMediaRemoteUnregisterForPlaybackSpeedChanges)
MEDIAREMOTE_STUB_FN(MRMediaRemoteUnregisterForRepeatModeChanges)
MEDIAREMOTE_STUB_FN(MRMediaRemoteUnregisterForShuffleModeChanges)
MEDIAREMOTE_STUB_FN(MRMediaRemoteUnregisterPairingHandler)
MEDIAREMOTE_STUB_FN(MRMediaRemoteUpdateBrowsableContentItems)
MEDIAREMOTE_STUB_FN(MRMediaRemoteUpdateClientProperties)
MEDIAREMOTE_STUB_FN(MRMediaRemoteUpdateNowPlayingIdentifiers)
MEDIAREMOTE_STUB_FN(MRMediaRemoteUpdatePlayerProperties)
MEDIAREMOTE_STUB_FN(MRMediaRemoteValidateIncomingCommandOptions)
MEDIAREMOTE_STUB_FN(MRMediaRemoteValidateOutgoingCommandOptions)
MEDIAREMOTE_STUB_FN(MRMediaRemoteVolumeControlAdjustmentDescription)
MEDIAREMOTE_STUB_FN(MRMediaRemoteVolumeControlCapabilitiesDescription)
MEDIAREMOTE_STUB_FN(MRMusicHandoffSessionGetQueue)
MEDIAREMOTE_STUB_FN(MRNotificationServiceClientPostNotificationCallback)
MEDIAREMOTE_STUB_FN(MRNowPlayingArtworkCopyImageData)
MEDIAREMOTE_STUB_FN(MRNowPlayingArtworkCreateWithImageData)
MEDIAREMOTE_STUB_FN(MRNowPlayingArtworkGetType)
MEDIAREMOTE_STUB_FN(MRNowPlayingBestAvailableAudioFormatDescription)
MEDIAREMOTE_STUB_FN(MRNowPlayingClientAppendBundleIdentifier)
MEDIAREMOTE_STUB_FN(MRNowPlayingClientCopy)
MEDIAREMOTE_STUB_FN(MRNowPlayingClientCopyAppIconURL)
MEDIAREMOTE_STUB_FN(MRNowPlayingClientCopyBundleIdentifierExtendedHierarchy)
MEDIAREMOTE_STUB_FN(MRNowPlayingClientCopyBundleIdentifierHierarchy)
MEDIAREMOTE_STUB_FN(MRNowPlayingClientCreate)
MEDIAREMOTE_STUB_FN(MRNowPlayingClientCreateExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRNowPlayingClientCreateFromExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRNowPlayingClientCreateSkeletonFrom)
MEDIAREMOTE_STUB_FN(MRNowPlayingClientEqualToClient)
MEDIAREMOTE_STUB_FN(MRNowPlayingClientGetBundleIdentifier)
MEDIAREMOTE_STUB_FN(MRNowPlayingClientGetDisplayName)
MEDIAREMOTE_STUB_FN(MRNowPlayingClientGetHasAuxillaryProperties)
MEDIAREMOTE_STUB_FN(MRNowPlayingClientGetNowPlayingVisibility)
MEDIAREMOTE_STUB_FN(MRNowPlayingClientGetParentAppBundleIdentifier)
MEDIAREMOTE_STUB_FN(MRNowPlayingClientGetProcessIdentifier)
MEDIAREMOTE_STUB_FN(MRNowPlayingClientGetTintColor)
MEDIAREMOTE_STUB_FN(MRNowPlayingClientGetUserIdentifier)
MEDIAREMOTE_STUB_FN(MRNowPlayingClientHasPlaceholder)
MEDIAREMOTE_STUB_FN(MRNowPlayingClientMerge)
MEDIAREMOTE_STUB_FN(MRNowPlayingClientSetAppIconURL)
MEDIAREMOTE_STUB_FN(MRNowPlayingClientSetBundleIdentifier)
MEDIAREMOTE_STUB_FN(MRNowPlayingClientSetDisplayName)
MEDIAREMOTE_STUB_FN(MRNowPlayingClientSetNowPlayingVisibility)
MEDIAREMOTE_STUB_FN(MRNowPlayingClientSetParentAppBundleIdentifier)
MEDIAREMOTE_STUB_FN(MRNowPlayingClientSetProcessIdentifier)
MEDIAREMOTE_STUB_FN(MRNowPlayingClientSetTintColor)
MEDIAREMOTE_STUB_FN(MRNowPlayingClientSetUserIdentifier)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerAudioSessionTypeCopyDescription)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerCopy)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerCreate)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerCreateExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerCreateFromExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerCreateSkeletonFrom)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerEqualToPlayer)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerGetAudioSessionType)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerGetDisplayName)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerGetHasAuxillaryProperties)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerGetIdentifier)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerMerge)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerPathClientEqualToPlayerPathClient)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerPathCopy)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerPathCopyStringRepresentation)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerPathCreate)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerPathCreateExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerPathCreateFromExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerPathCreateSkeletonFrom)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerPathEqualToPlayerPath)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerPathGetClient)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerPathGetIsResolved)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerPathGetIsSystemMediaApplication)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerPathGetOrigin)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerPathGetPlayer)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerPathIsLocal)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerPathResolveExternalDevicePlayerPath)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerPathSetClient)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerPathSetOrigin)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerPathSetPlayer)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerSetAudioSessionType)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerSetDisplayName)
MEDIAREMOTE_STUB_FN(MRNowPlayingPlayerSetIdentifier)
MEDIAREMOTE_STUB_FN(MRNowPlayingSessionManagerDataSourceGenerateSetGeneratePlayerIDCallback)
MEDIAREMOTE_STUB_FN(MRNowPlayingSessionManagerDataSourceSetCreatePlayerCallback)
MEDIAREMOTE_STUB_FN(MRNowPlayingSessionManagerDataSourceSetDestroyPlayerCallback)
MEDIAREMOTE_STUB_FN(MRNowPlayingSessionManagerIsSilentPrimary)
MEDIAREMOTE_STUB_FN(MRNowPlayingSessionManagerLocalDeviceRoutingContextID)
MEDIAREMOTE_STUB_FN(MRNowPlayingSessionManagerStartSession)
MEDIAREMOTE_STUB_FN(MRNowPlayingSessionManagerStopSession)
MEDIAREMOTE_STUB_FN(MROriginCopy)
MEDIAREMOTE_STUB_FN(MROriginCreateSkeletonFrom)
MEDIAREMOTE_STUB_FN(MROriginEqualToOrigin)
MEDIAREMOTE_STUB_FN(MROriginGetDisplayName)
MEDIAREMOTE_STUB_FN(MROriginGetOriginType)
MEDIAREMOTE_STUB_FN(MROriginGetUniqueIdentifier)
MEDIAREMOTE_STUB_FN(MROriginIsLocalOrigin)
MEDIAREMOTE_STUB_FN(MROutputDeviceIsAVOutputDeviceLocal)
MEDIAREMOTE_STUB_FN(MROutputDeviceIsAVOutputDeviceLocalWithDeviceInfo)
MEDIAREMOTE_STUB_FN(MROutputDeviceSubtypeFromGroupSessionRoute)
MEDIAREMOTE_STUB_FN(MROutputDeviceTypeFromGroupSessionRoute)
MEDIAREMOTE_STUB_FN(MRPairedDeviceCopyAirPlayReceivers)
MEDIAREMOTE_STUB_FN(MRPairedDeviceCopyBluetoothAddress)
MEDIAREMOTE_STUB_FN(MRPairedDeviceCopyBuildVersion)
MEDIAREMOTE_STUB_FN(MRPairedDeviceCopyBundleIdentifier)
MEDIAREMOTE_STUB_FN(MRPairedDeviceCopyBundleVersion)
MEDIAREMOTE_STUB_FN(MRPairedDeviceCopyDeltaDescription)
MEDIAREMOTE_STUB_FN(MRPairedDeviceCopyDeltaMinimalDescription)
MEDIAREMOTE_STUB_FN(MRPairedDeviceCopyDescription)
MEDIAREMOTE_STUB_FN(MRPairedDeviceCopyDeviceUID)
MEDIAREMOTE_STUB_FN(MRPairedDeviceCopyGroupName)
MEDIAREMOTE_STUB_FN(MRPairedDeviceCopyGroupUID)
MEDIAREMOTE_STUB_FN(MRPairedDeviceCopyGroupedDevices)
MEDIAREMOTE_STUB_FN(MRPairedDeviceCopyIdentifier)
MEDIAREMOTE_STUB_FN(MRPairedDeviceCopyLinkAgent)
MEDIAREMOTE_STUB_FN(MRPairedDeviceCopyLocalReceiverPairingIdentity)
MEDIAREMOTE_STUB_FN(MRPairedDeviceCopyLocalizedModelName)
MEDIAREMOTE_STUB_FN(MRPairedDeviceCopyManagedConfigDeviceID)
MEDIAREMOTE_STUB_FN(MRPairedDeviceCopyMinimalDescription)
MEDIAREMOTE_STUB_FN(MRPairedDeviceCopyName)
MEDIAREMOTE_STUB_FN(MRPairedDeviceCopySenderDefaultGroupUID)
MEDIAREMOTE_STUB_FN(MRPairedDeviceCopySystemMediaApplication)
MEDIAREMOTE_STUB_FN(MRPairedDeviceCopyTightSyncUID)
MEDIAREMOTE_STUB_FN(MRPairedDeviceCreate)
MEDIAREMOTE_STUB_FN(MRPairedDeviceCreateCopy)
MEDIAREMOTE_STUB_FN(MRPairedDeviceCreateExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRPairedDeviceCreateFromExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRPairedDeviceCreateSkeletonFrom)
MEDIAREMOTE_STUB_FN(MRPairedDeviceEqualToPairedDevice)
MEDIAREMOTE_STUB_FN(MRPairedDeviceGetDeviceClass)
MEDIAREMOTE_STUB_FN(MRPairedDeviceGetGroupLogicalDeviceCount)
MEDIAREMOTE_STUB_FN(MRPairedDeviceGetIsAirPlayActive)
MEDIAREMOTE_STUB_FN(MRPairedDeviceGetIsGroupLeader)
MEDIAREMOTE_STUB_FN(MRPairedDeviceGetProtocolVersion)
MEDIAREMOTE_STUB_FN(MRPairedDeviceGetSharedQueueVersion)
MEDIAREMOTE_STUB_FN(MRPairedDeviceIsConnected)
MEDIAREMOTE_STUB_FN(MRPairedDeviceIsPairingAllowed)
MEDIAREMOTE_STUB_FN(MRPairedDeviceIsProxyGroupPlayer)
MEDIAREMOTE_STUB_FN(MRPairedDeviceIsTightlySyncedGroup)
MEDIAREMOTE_STUB_FN(MRPairedDeviceMerge)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSetAirPlayReceivers)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSetBluetoothAddress)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSetBuildVersion)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSetBundleIdentifier)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSetBundleVersion)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSetDeviceClass)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSetDeviceUID)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSetGroupLogicalDeviceCount)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSetGroupName)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSetGroupUID)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSetGroupedDevices)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSetIdentifier)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSetIsAirPlayActive)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSetIsConnected)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSetIsGroupLeader)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSetIsPairingAllowed)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSetIsProxyGroupPlayer)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSetLocalizedModelName)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSetManagedConfigDeviceID)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSetName)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSetProtocolVersion)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSetSenderDefaultGroupUID)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSetSharedQueueVersion)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSetSupportsACL)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSetSupportsExtendedMotion)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSetSupportsSharedQueue)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSetSupportsSystemPairing)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSetSystemMediaApplication)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSetSystemPodcastApplication)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSetTightSyncUID)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSupportsACL)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSupportsExtendedMotion)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSupportsSharedQueue)
MEDIAREMOTE_STUB_FN(MRPairedDeviceSupportsSystemPairing)
MEDIAREMOTE_STUB_FN(MRPairedDevicesCopyDescription)
MEDIAREMOTE_STUB_FN(MRPairedDevicesCopyMinimalDescription)
MEDIAREMOTE_STUB_FN(MRPairedDevicesCreateExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRPairedDevicesCreateFromExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRPerformAsyncOperationsUntilError)
MEDIAREMOTE_STUB_FN(MRPerformAsyncOperationsUntilSuccess)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueCapabilitiesCopyDescription)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueCapabilitiesCreateExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueCapabilitiesFromExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueCopy)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueCopyContentItemIdentifiers)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueCopyContentItems)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueCopyMinimalReadableDescription)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueCopyReadableDescription)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueCreate)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueCreateEmpty)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueCreateExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueCreateFromCache)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueCreateFromExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueCreateFromNowPlayingInfo)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueCreateFromRequest)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueCreateWithContentItem)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueCreateWithContentItems)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueCreateWithNowPlayingContentItem)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueDataSourceSetMaxConcurrentRequestCount)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueGetContentItemAtOffset)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueGetContentItemForIdentifier)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueGetContentItemsCount)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueGetQueueID)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueGetRange)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueGetRequestID)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueGetResolvedPlayerPath)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueHasRange)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueQueueIsEqualToPlaybackQueue)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestContainsNonDefaultAssets)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestCopy)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestCopyDescription)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestCopyWithCurrentState)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestCopyWithRange)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestCreate)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestCreateAssetsFrom)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestCreateDefault)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestCreateDefaultWithRange)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestCreateExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestCreateFromExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestCreateFromTransactionName)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestCreateMergedRequest)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestCreateSkeletonFrom)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestCreateWithCurrentState)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestCreateWithIdentifiers)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestGetArtworkHeight)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestGetArtworkWidth)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestGetIncludeArtwork)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestGetIncludeInfo)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestGetIncludeLanguageOptions)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestGetIncludeLyrics)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestGetIncludeMetadata)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestGetIncludeSections)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestGetIsLegacyNowPlayingInfoRequest)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestGetLabel)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestGetRange)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestGetRequestID)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestGetRequestedIdentifiers)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestGetReturnContentItemAssetsInUserCompletion)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestHasRange)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestIsExactMatch)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestMatch)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestMerge)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestRangeContainsNowPlayingItem)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestSetIdentifiers)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestSetIncludeAlignments)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestSetIncludeArtwork)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestSetIncludeInfo)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestSetIncludeLanguageOptions)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestSetIncludeLyrics)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestSetIncludeMetadata)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestSetIncludeSections)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestSetIsLegacyNowPlayingInfoRequest)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestSetLabel)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestSetRequestID)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestSetReturnContentItemAssetsInUserCompletion)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestShouldRequestItem)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueRequestShouldRequestItemNotConsideringMetadata)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueSetQueueID)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueSetRequestID)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueSetResolvedPlayerPath)
MEDIAREMOTE_STUB_FN(MRPlaybackQueueToUserInfo)
MEDIAREMOTE_STUB_FN(MRPlaybackSessionCopyIdentifier)
MEDIAREMOTE_STUB_FN(MRPlaybackSessionCopyPlaybackSessionData)
MEDIAREMOTE_STUB_FN(MRPlaybackSessionCopyType)
MEDIAREMOTE_STUB_FN(MRPlaybackSessionCreate)
MEDIAREMOTE_STUB_FN(MRPlaybackSessionCreateExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRPlaybackSessionCreateFromExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRPlaybackSessionMigrateFallbackReasonFromMRMediaRemoteError)
MEDIAREMOTE_STUB_FN(MRPlaybackSessionRequestCopyIdentifier)
MEDIAREMOTE_STUB_FN(MRPlaybackSessionRequestCopyRequestID)
MEDIAREMOTE_STUB_FN(MRPlaybackSessionRequestCopyType)
MEDIAREMOTE_STUB_FN(MRPowerLogConnectionTransportTypeFromTransport)
MEDIAREMOTE_STUB_FN(MRPowerLogDeviceTypeFromDeviceInfo)
MEDIAREMOTE_STUB_FN(MRPrefersExpandedLockScreenPlatter)
MEDIAREMOTE_STUB_FN(MRProcessIDForApplication)
MEDIAREMOTE_STUB_FN(MRProcessIsAirPlayDaemon)
MEDIAREMOTE_STUB_FN(MRProcessIsHomePodCannedDemo)
MEDIAREMOTE_STUB_FN(MRProcessIsMediaRemoteDaemon)
MEDIAREMOTE_STUB_FN(MRProcessIsMediaServerDaemon)
MEDIAREMOTE_STUB_FN(MRProcessIsUIService)
MEDIAREMOTE_STUB_FN(MRProtobufFromConnectionState)
MEDIAREMOTE_STUB_FN(MRProtobufFromGameControllerInputMode)
MEDIAREMOTE_STUB_FN(MRProtobufFromGameControllerProfile)
MEDIAREMOTE_STUB_FN(MRProtobufFromSendCommandAppOptions)
MEDIAREMOTE_STUB_FN(MRRegisterTransaction)
MEDIAREMOTE_STUB_FN(MRSendCommandAppOptionsFromProtobuf)
MEDIAREMOTE_STUB_FN(MRServiceClientRemoteCommandCallback)
MEDIAREMOTE_STUB_FN(MRServiceClientRemotePlayerPathCommandCallback)
MEDIAREMOTE_STUB_FN(MRSetApplicationUserIdentity)
MEDIAREMOTE_STUB_FN(MRSetGroupSessionContactAutoApprovalEnabled)
MEDIAREMOTE_STUB_FN(MRSetGroupSessionNearbyContactDiscoveryEnabled)
MEDIAREMOTE_STUB_FN(MRSetPrefersExpandedLockScreenPlatter)
MEDIAREMOTE_STUB_FN(MRSetUIServiceRelayEndpoint)
MEDIAREMOTE_STUB_FN(MRShouldUseLegacyMusicApplicationAsSystemMediaApp)
MEDIAREMOTE_STUB_FN(MRSupportedCommandsCalculateDeltas)
MEDIAREMOTE_STUB_FN(MRSupportedCommandsIsEqual)
MEDIAREMOTE_STUB_FN(MRSupportsMediaControlReceiver)
MEDIAREMOTE_STUB_FN(MRSupportsSystemUIActivities)
MEDIAREMOTE_STUB_FN(MRSwizzleClassMethod)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueCopy)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueCopyCustomData)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueCopyCustomDataIdentifier)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueCopyDescription)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueCopyFeatureName)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueCopyGenericTrackIdentifiers)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueCopyGeniusSeedTrack)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueCopyRadioStationStringIdentifier)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueCopyTracklistStoreIDs)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueCopyTypeDescription)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueCreate)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueCreateExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueCreateFromExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueCreateFromProtobuf)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueDestroy)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueGetFirstItemGenericTrackIdentifier)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueGetLocalQueryData)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueGetLocalQueryEncodingType)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueGetLocalQueryFirstItemMultiverseIDData)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueGetLocalQueryFirstItemPID)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueGetLocalQueryRepeatMode)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueGetLocalQueryShuffleMode)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueGetRadioStationIDType)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueGetRadioStationIntegerPID)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueGetReplaceIntent)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueGetSiriAssetInfo)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueGetSiriRecommendationIdentifier)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueGetSiriWHAMetricsInfo)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueGetTracklistCollectionIdentifierSetData)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueGetTracklistRepeatMode)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueGetTracklistShuffleMode)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueGetType)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueGetUserInfo)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueInternalPrepareBundleIDForPlayback)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueIsRequestingImmediatePlayback)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueSetCustomData)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueSetCustomDataIdentifier)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueSetFeatureName)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueSetFirstItemGenericTrackIdentifier)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueSetGenericTrackIdentifiers)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueSetGeniusSeedTrack)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueSetIsRequestingImmediatePlayback)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueSetLocalQueryData)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueSetLocalQueryFirstItemMultiverseIDData)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueSetLocalQueryFirstItemPID)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueSetLocalQueryRepeatMode)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueSetLocalQueryShuffleMode)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueSetRadioStationIDType)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueSetRadioStationIntegerPID)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueSetRadioStationStringIdentifier)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueSetReplaceIntent)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueSetShouldOverrideManuallyCuratedQueue)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueSetSiriAssetInfo)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueSetSiriRecommendationIdentifier)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueSetSiriWHAMetricsInfo)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueSetTracklistCollectionIdentifierSetData)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueSetTracklistRepeatMode)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueSetTracklistShuffleMode)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueSetTracklistStoreIDs)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueSetUserInfo)
MEDIAREMOTE_STUB_FN(MRSystemAppPlaybackQueueShouldOverrideManuallyCuratedQueue)
MEDIAREMOTE_STUB_FN(MRTelevisionConnect)
MEDIAREMOTE_STUB_FN(MRTelevisionControllerBeginDiscovery)
MEDIAREMOTE_STUB_FN(MRTelevisionControllerCreate)
MEDIAREMOTE_STUB_FN(MRTelevisionControllerEndDiscovery)
MEDIAREMOTE_STUB_FN(MRTelevisionControllerIsDiscoveringDevices)
MEDIAREMOTE_STUB_FN(MRTelevisionControllerSetDiscoveryCallback)
MEDIAREMOTE_STUB_FN(MRTelevisionControllerSetRemovalCallback)
MEDIAREMOTE_STUB_FN(MRTelevisionCopyCustomOrigin)
MEDIAREMOTE_STUB_FN(MRTelevisionCopyHostName)
MEDIAREMOTE_STUB_FN(MRTelevisionCopyName)
MEDIAREMOTE_STUB_FN(MRTelevisionCopySystemBuildVersion)
MEDIAREMOTE_STUB_FN(MRTelevisionCopyUniqueIdentifier)
MEDIAREMOTE_STUB_FN(MRTelevisionDeletePairedDevice)
MEDIAREMOTE_STUB_FN(MRTelevisionDisconnect)
MEDIAREMOTE_STUB_FN(MRTelevisionGetConnectionState)
MEDIAREMOTE_STUB_FN(MRTelevisionGetCurrentRTISourceSession)
MEDIAREMOTE_STUB_FN(MRTelevisionGetCurrentTextEditingSession)
MEDIAREMOTE_STUB_FN(MRTelevisionGetGameControllerInputMode)
MEDIAREMOTE_STUB_FN(MRTelevisionGetHiliteMode)
MEDIAREMOTE_STUB_FN(MRTelevisionGetNetworkPort)
MEDIAREMOTE_STUB_FN(MRTelevisionGetPairedTelevisions)
MEDIAREMOTE_STUB_FN(MRTelevisionGetVoiceRecordingState)
MEDIAREMOTE_STUB_FN(MRTelevisionIsConnected)
MEDIAREMOTE_STUB_FN(MRTelevisionIsPaired)
MEDIAREMOTE_STUB_FN(MRTelevisionIsPairingAllowed)
MEDIAREMOTE_STUB_FN(MRTelevisionPing)
MEDIAREMOTE_STUB_FN(MRTelevisionProcessVirtualVoiceInputAudioData)
MEDIAREMOTE_STUB_FN(MRTelevisionRegisterGameController)
MEDIAREMOTE_STUB_FN(MRTelevisionRegisterGameControllerWithProperties)
MEDIAREMOTE_STUB_FN(MRTelevisionRegisterVirtualTouchDevice)
MEDIAREMOTE_STUB_FN(MRTelevisionRegisterVirtualVoiceInputDevice)
MEDIAREMOTE_STUB_FN(MRTelevisionRequestHiliteModeExit)
MEDIAREMOTE_STUB_FN(MRTelevisionSendButtonEvent)
MEDIAREMOTE_STUB_FN(MRTelevisionSendCustomData)
MEDIAREMOTE_STUB_FN(MRTelevisionSendGameControllerEvent)
MEDIAREMOTE_STUB_FN(MRTelevisionSendGameControllerEventV2)
MEDIAREMOTE_STUB_FN(MRTelevisionSendHIDEvent)
MEDIAREMOTE_STUB_FN(MRTelevisionSendVirtualTouchEvent)
MEDIAREMOTE_STUB_FN(MRTelevisionServiceDeletePairedDevice)
MEDIAREMOTE_STUB_FN(MRTelevisionServiceDeletePairingIdentity)
MEDIAREMOTE_STUB_FN(MRTelevisionServiceGetEndpoint)
MEDIAREMOTE_STUB_FN(MRTelevisionServiceGetPairedDevices)
MEDIAREMOTE_STUB_FN(MRTelevisionServiceSendCustomData)
MEDIAREMOTE_STUB_FN(MRTelevisionServiceSetCustomDataCallback)
MEDIAREMOTE_STUB_FN(MRTelevisionServiceSetEndpoint)
MEDIAREMOTE_STUB_FN(MRTelevisionServiceSetMessageLogging)
MEDIAREMOTE_STUB_FN(MRTelevisionSetConnectionStateCallback)
MEDIAREMOTE_STUB_FN(MRTelevisionSetCustomDataCallback)
MEDIAREMOTE_STUB_FN(MRTelevisionSetGameControllerInputModeCallback)
MEDIAREMOTE_STUB_FN(MRTelevisionSetGameControllerPropertiesCallback)
MEDIAREMOTE_STUB_FN(MRTelevisionSetHiliteModeCallback)
MEDIAREMOTE_STUB_FN(MRTelevisionSetName)
MEDIAREMOTE_STUB_FN(MRTelevisionSetNameCallback)
MEDIAREMOTE_STUB_FN(MRTelevisionSetPairingAllowedCallback)
MEDIAREMOTE_STUB_FN(MRTelevisionSetPairingCallback)
MEDIAREMOTE_STUB_FN(MRTelevisionSetPinPairingCallback)
MEDIAREMOTE_STUB_FN(MRTelevisionSetRTICallback)
MEDIAREMOTE_STUB_FN(MRTelevisionSetTextEditingCallback)
MEDIAREMOTE_STUB_FN(MRTelevisionSetVoiceRecordingStateCallback)
MEDIAREMOTE_STUB_FN(MRTelevisionSetWantsNowPlayingArtworkUpdates)
MEDIAREMOTE_STUB_FN(MRTelevisionSetWantsNowPlayingUpdates)
MEDIAREMOTE_STUB_FN(MRTelevisionSetWantsVolumeControlAvailabilityUpdates)
MEDIAREMOTE_STUB_FN(MRTelevisionTextEditingClearText)
MEDIAREMOTE_STUB_FN(MRTelevisionTextEditingDeleteBackward)
MEDIAREMOTE_STUB_FN(MRTelevisionTextEditingInsert)
MEDIAREMOTE_STUB_FN(MRTelevisionTextEditingSetText)
MEDIAREMOTE_STUB_FN(MRTelevisionUnpair)
MEDIAREMOTE_STUB_FN(MRTelevisionUnregisterGameController)
MEDIAREMOTE_STUB_FN(MRTelevisionWake)
MEDIAREMOTE_STUB_FN(MRTextEditingAttributesCreate)
MEDIAREMOTE_STUB_FN(MRTextEditingAttributesGetInputTraits)
MEDIAREMOTE_STUB_FN(MRTextEditingAttributesGetPrompt)
MEDIAREMOTE_STUB_FN(MRTextEditingAttributesGetTitle)
MEDIAREMOTE_STUB_FN(MRTextEditingAttributesSetInputTraits)
MEDIAREMOTE_STUB_FN(MRTextEditingSessionCreate)
MEDIAREMOTE_STUB_FN(MRTextEditingSessionGetAttributes)
MEDIAREMOTE_STUB_FN(MRTextEditingSessionGetText)
MEDIAREMOTE_STUB_FN(MRTextEditingSessionGetUniqueIdentifier)
MEDIAREMOTE_STUB_FN(MRTextEditingSessionIsEditing)
MEDIAREMOTE_STUB_FN(MRTimeUtilitiesGetProcessorTimeScale)
MEDIAREMOTE_STUB_FN(MRTimeUtilsGetCurrentMilliseconds)
MEDIAREMOTE_STUB_FN(MRTimeUtilsGetCurrentNanoseconds)
MEDIAREMOTE_STUB_FN(MRTimeUtilsGetCurrentSeconds)
MEDIAREMOTE_STUB_FN(MRTransactionNameGetDescription)
MEDIAREMOTE_STUB_FN(MRTransactionPacketsCreateExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRTransactionPacketsCreateFromExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRTransactionPacketsGetKeys)
MEDIAREMOTE_STUB_FN(MRTransactionPacketsGetShallowCopy)
MEDIAREMOTE_STUB_FN(MRTypeAuditNowPlayingInfoDictionary)
MEDIAREMOTE_STUB_FN(MRUniversalTrackIdentifierBaseIDIntegerFromURL)
MEDIAREMOTE_STUB_FN(MRUniversalTrackIdentifierCopyBaseIDFromURL)
MEDIAREMOTE_STUB_FN(MRUniversalTrackIdentifierCopyTypeDescription)
MEDIAREMOTE_STUB_FN(MRUniversalTrackIdentifierCreateURL)
MEDIAREMOTE_STUB_FN(MRUniversalTrackIdentifierCreateURLWithIntegerBaseID)
MEDIAREMOTE_STUB_FN(MRUniversalTrackIdentifierTypeFromURL)
MEDIAREMOTE_STUB_FN(MRUseInternalUI)
MEDIAREMOTE_STUB_FN(MRVideoThumbnailCreate)
MEDIAREMOTE_STUB_FN(MRVideoThumbnailCreateExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRVideoThumbnailCreateFromExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRVideoThumbnailGetImageData)
MEDIAREMOTE_STUB_FN(MRVideoThumbnailGetTime)
MEDIAREMOTE_STUB_FN(MRVideoThumbnailRequestFromXPCMessage)
MEDIAREMOTE_STUB_FN(MRVirtualTouchDeviceDescriptorCreate)
MEDIAREMOTE_STUB_FN(MRVirtualTouchDeviceDescriptorGetScreenSize)
MEDIAREMOTE_STUB_FN(MRVirtualTouchDeviceDescriptorIsAbsolute)
MEDIAREMOTE_STUB_FN(MRVirtualTouchDeviceDescriptorIsDisplayIntegrated)
MEDIAREMOTE_STUB_FN(MRVirtualTouchDeviceDescriptorSetDisplayIntegrated)
MEDIAREMOTE_STUB_FN(MRVirtualTouchDeviceDescriptorSetIsAbsolute)
MEDIAREMOTE_STUB_FN(MRVirtualTouchDeviceDescriptorSetScreenSize)
MEDIAREMOTE_STUB_FN(MRVirtualVoiceInputDeviceCreate)
MEDIAREMOTE_STUB_FN(MRVirtualVoiceInputDeviceCreateExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRVirtualVoiceInputDeviceCreateWithExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRVirtualVoiceInputDeviceDescriptorCopyDefaultFormat)
MEDIAREMOTE_STUB_FN(MRVirtualVoiceInputDeviceDescriptorCopySupportedFormats)
MEDIAREMOTE_STUB_FN(MRVirtualVoiceInputDeviceDescriptorCreate)
MEDIAREMOTE_STUB_FN(MRVirtualVoiceInputDeviceDescriptorCreateExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRVirtualVoiceInputDeviceDescriptorCreateFromExternalRepresentation)
MEDIAREMOTE_STUB_FN(MRVirtualVoiceInputDeviceDescriptorSetDefaultAudioFormat)
MEDIAREMOTE_STUB_FN(MRVirtualVoiceInputDeviceDescriptorSetSupportedFormats)
MEDIAREMOTE_STUB_FN(MRVirtualVoiceInputDeviceGetDescriptor)
MEDIAREMOTE_STUB_FN(MRVirtualVoiceInputDeviceGetRecordingState)
MEDIAREMOTE_STUB_FN(MRVirtualVoiceInputDeviceGetUniqueIdentifier)
MEDIAREMOTE_STUB_FN(MRVirtualVoiceInputGetDevices)
MEDIAREMOTE_STUB_FN(MRVirtualVoiceInputProcessAudioData)
MEDIAREMOTE_STUB_FN(MRVirtualVoiceInputRegisterDevice)
MEDIAREMOTE_STUB_FN(MRVirtualVoiceInputSetRecordingEndpoint)
MEDIAREMOTE_STUB_FN(MRVirtualVoiceInputSetRecordingState)
MEDIAREMOTE_STUB_FN(MRVirtualVoiceInputSetRecordingStateCallback)
MEDIAREMOTE_STUB_FN(MRVirtualVoiceInputUnregisterDevice)
MEDIAREMOTE_STUB_FN(MRVoiceRecordingStateCopyDescription)
MEDIAREMOTE_STUB_FN(NSStringFromMRAVDistantExternalDeviceCallbackFlags)
MEDIAREMOTE_STUB_FN(NSStringFromMRAVDistantExternalDeviceNotificationFlags)
MEDIAREMOTE_STUB_FN(NSStringFromMRAVEndpointConnectionType)
MEDIAREMOTE_STUB_FN(NSStringFromMRClientVisibility)
MEDIAREMOTE_STUB_FN(NSStringFromMROriginType)
MEDIAREMOTE_STUB_FN(NSStringFromMRPlayerAudioSessionType)
MEDIAREMOTE_STUB_FN(_MRAVAirPlaySecuritySettingsProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRAVEndpointDescriptorProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRAVModifyOutputContextRequestProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRAVOutputDeviceDescriptorProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRAVOutputDeviceSourceInfoProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRAVRouteQueryProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRAdjustVolumeMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRAirPlayLeaderInfoProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRAnimatedArtworkProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRApplicationActivityCreateExternalRepresentation)
MEDIAREMOTE_STUB_FN(_MRApplicationActivityCreateWithExternalRepresentation)
MEDIAREMOTE_STUB_FN(_MRApplicationActivitySetStatus)
MEDIAREMOTE_STUB_FN(_MRApplicationConnectionContextProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRApplicationConnectionMessageHeaderProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRApplicationConnectionMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRApplicationConnectionProtocolMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRApplicationConnectionRequestInfoProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRAudioBufferProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRAudioDataBlockProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRAudioFadeMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRAudioFadeResponseMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRAudioFormatProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRAudioFormatSettingsProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRAudioRouteProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRAudioStreamPacketDescriptionProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRAudioTimeProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRClientUpdatesConfigurationProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRColorProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRCommandInfoProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRCommandOptionsProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRConfigureConnectionMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRContentItemMetadataProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRContentItemProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRCreateApplicationConnectionMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRCreateHostedEndpointRequestProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRCreateHostedEndpointResponseProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRCryptoPairingMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRDataArtworkProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRDestinationProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRDeviceInfoMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRDeviceInfoMessageProtobuf_DeviceClassFromModel)
MEDIAREMOTE_STUB_FN(_MRDiagnosticProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRDictionaryProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRDiscoverySessionConfigurationProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRDiscoveryUpdateEndpointsProtobufMessageReadFrom)
MEDIAREMOTE_STUB_FN(_MRDiscoveryUpdateOutputDevicesProtobufMessageReadFrom)
MEDIAREMOTE_STUB_FN(_MRErrorProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGameControllerAccelerationProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGameControllerButtonsProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGameControllerDigitizerProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGameControllerMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGameControllerMotionProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGameControllerPropertiesMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGameControllerPropertiesProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGenericMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGetKeyboardSessionProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGetRemoteTextInputSessionProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGetStateMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGetVoiceInputDevicesMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGetVoiceInputDevicesResponseMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGetVolumeControlCapabilitiesMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGetVolumeControlCapabilitiesResultMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGetVolumeMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGetVolumeMutedMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGetVolumeMutedResultMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGetVolumeResultMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGroupSessionErrorReplyMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGroupSessionFastSyncMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGroupSessionIdentityShareMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGroupSessionIdentityShareReplyMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGroupSessionInfoProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGroupSessionJoinRequestProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGroupSessionJoinResponseMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGroupSessionJoinResponseProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGroupSessionLeaderDiscoveryMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGroupSessionMemberSyncMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGroupSessionParticipantProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGroupSessionRemoveRequestProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGroupSessionTokenProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRGroupTopologyModificationRequestProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRKeyValuePairProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRKeyboardMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRLanguageOptionGroupProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRLanguageOptionProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRLogCategoryDefault)
MEDIAREMOTE_STUB_FN(_MRLogCategoryMirroringView)
MEDIAREMOTE_STUB_FN(_MRLogForCategory)
MEDIAREMOTE_STUB_FN(_MRLyricsEventProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRLyricsItemProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRLyricsTokenProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRMRNowPlayingAudioFormatContentInfoProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRMediaRemoteMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRMediaRemotePlaybackQueueDataSourceSetRequestCallback)
MEDIAREMOTE_STUB_FN(_MRMediaRemoteRegisterForNowPlayingNotificationsEx)
MEDIAREMOTE_STUB_FN(_MRMicrophoneConnectionRequestMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRMicrophoneConnectionResponseMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRMusicHandoffEventProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRMusicHandoffSessionProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRNotificationMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRNowPlayingClientProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRNowPlayingInfoProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRNowPlayingPlayerPathProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRNowPlayingPlayerProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MROriginClientPropertiesMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MROriginProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRPlaybackQueueCapabilitiesCreateProtobuf)
MEDIAREMOTE_STUB_FN(_MRPlaybackQueueCapabilitiesFromProto)
MEDIAREMOTE_STUB_FN(_MRPlaybackQueueCapabilitiesProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRPlaybackQueueContextProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRPlaybackQueueParticipantProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRPlaybackQueueProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRPlaybackQueueRequestProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRPlaybackSessionMigrateBeginMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRPlaybackSessionMigrateEndMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRPlaybackSessionMigratePostMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRPlaybackSessionMigrateRequestEventProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRPlaybackSessionMigrateRequestMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRPlaybackSessionMigrateRequestProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRPlaybackSessionMigrateResponseMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRPlaybackSessionProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRPlaybackSessionRequestMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRPlaybackSessionRequestProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRPlaybackSessionResponseMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRPlayerClientParticipantsUpdateMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRPlayerClientPropertiesMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRPreloadedPlaybackSessionInfoReadFrom)
MEDIAREMOTE_STUB_FN(_MRPresentRouteAuthorizationStatusMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRPromptForRouteAuthorizationMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRPromptForRouteAuthorizationResponseMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRReceivedCommandAppOptionsProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRReceivedCommandProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRRegisterForGameControllerEventsMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRRegisterGameControllerMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRRegisterGameControllerResponseMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRRegisterHIDDeviceMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRRegisterHIDDeviceResultMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRRegisterVoiceInputDeviceMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRRegisterVoiceInputDeviceResponseMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRRemoteArtworkProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRRemoteTextInputMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRRemoveClientMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRRemoveEndpointsMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRRemoveOutputDevicesMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRRemovePlayerMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRRequestDetailsProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRRequestGroupSessionMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRSendButtonEventMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRSendCommandMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRSendCommandResultHandlerDialogActionProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRSendCommandResultHandlerDialogProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRSendCommandResultMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRSendCommandResultProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRSendCommandResultStatusProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRSendHIDEventMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRSendHIDReportMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRSendLyricsEventMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRSendPackedVirtualTouchEventMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRSendVirtualTouchEventMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRSendVoiceInputMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRSetArtworkMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRSetConnectionStateMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRSetConversationDetectionEnabledMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRSetDiscoveryModeProtobufMessageReadFrom)
MEDIAREMOTE_STUB_FN(_MRSetHiliteModeMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRSetListeningModeMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRSetNowPlayingClientMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRSetNowPlayingPlayerMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRSetReadyStateMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRSetRecordingStateMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRSetStateMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRSetVolumeMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRSetVolumeMutedMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRSupportedCommandsProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRSystemPlaybackCustomDataQueueProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRSystemPlaybackGenericTracklistQueueProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRSystemPlaybackQueueProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRTextEditingAttributesProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRTextInputMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRTextInputTraitsProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRTransactionKeyProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRTransactionMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRTransactionPacketProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRTransactionPacketsProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRTranscriptAlignmentProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRUnregisterGameControllerMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRUpdateActiveSystemEndpointMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRUpdateActiveSystemEndpointRequestProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRUpdateClientMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRUpdateContentItemArtworkMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRUpdateContentItemMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRUpdateEndpointsMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRUpdateOutputDevicesMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRUpdatePlayerMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRUserIdentityProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRValueProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRVideoThumbnailProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRVideoThumbnailRequestProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRVirtualTouchDeviceDescriptorProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRVirtualTouchEventProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRVoiceInputDeviceDescriptorProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRVoiceInputDeviceReadFrom)
MEDIAREMOTE_STUB_FN(_MRVolumeControlAvailabilityProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRVolumeControlCapabilitiesDidChangeMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRVolumeDidChangeMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRVolumeMutedDidChangeMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_MRWakeDeviceMessageProtobufReadFrom)
MEDIAREMOTE_STUB_FN(_onQueue_MRMediaRemotePlaybackQueueDataSourceContentItemsChangedForPlayer)
#undef MEDIAREMOTE_STUB_FN

/* GUESS: data by the page the probe saw or by the name (see PROVENANCE.md); type and value. */
MEDIAREMOTE_EXPORT const void *MRExternalDeviceAuthenticatedConnectionTimeout = NULL;
MEDIAREMOTE_EXPORT const void *MRSupportsSystemUIActivitiesBlock = NULL;
MEDIAREMOTE_EXPORT NSNumber *kMREventGroupSessionAutoApproveReasonAppleTV = nil;
MEDIAREMOTE_EXPORT NSNumber *kMREventGroupSessionAutoApproveReasonBiome = nil;
MEDIAREMOTE_EXPORT NSNumber *kMREventGroupSessionAutoApproveReasonDisabled = nil;
MEDIAREMOTE_EXPORT NSNumber *kMREventGroupSessionAutoApproveReasonHomeUser = nil;
MEDIAREMOTE_EXPORT NSNumber *kMREventGroupSessionAutoApproveReasonNone = nil;
MEDIAREMOTE_EXPORT NSNumber *kMREventGroupSessionAutoApproveReasonSharedSecret = nil;
MEDIAREMOTE_EXPORT NSNumber *kMREventJoinSessionModeBoop = nil;
MEDIAREMOTE_EXPORT NSNumber *kMREventJoinSessionModeProximity = nil;
MEDIAREMOTE_EXPORT NSNumber *kMREventJoinSessionModeQRCode = nil;
MEDIAREMOTE_EXPORT NSNumber *kMREventJoinSessionModeWHAAutoJoin = nil;
MEDIAREMOTE_EXPORT NSNumber *kMREventNearbyNotificationTypeInAppBanner = nil;
MEDIAREMOTE_EXPORT NSNumber *kMREventNearbyNotificationTypeLockScreen = nil;
MEDIAREMOTE_EXPORT NSNumber *kMREventNearbyNotificationTypeProximityCard = nil;
MEDIAREMOTE_EXPORT const char *const kMRMediaRemoteProactiveSystemEndpointDidStartPlayingNotifyName = "com.apple.mediaremote.proactiveSystemEndpointDidStartPlaying";
MEDIAREMOTE_EXPORT const char *const kMRMediaRemoteServiceDidResetDistributedNotification = "com.apple.MRMediaRemote.didLaunch";

static inline void MediaRemoteForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

// -[NSProxy methodSignatureForSelector:] raises. NSProxy also asks for the signatures of NSObject methods that return BOOL.
#define MEDIAREMOTE_PROXY_CLASS(Cls) \
	MEDIAREMOTE_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { MediaRemoteForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [NSObject instanceMethodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { MediaRemoteForwardInvocation(self, inv); } \
	@end

#define MEDIAREMOTE_FWD_CLASS(Cls) \
	MEDIAREMOTE_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { MediaRemoteForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { MediaRemoteForwardInvocation(self, inv); } \
	@end

MEDIAREMOTE_FWD_CLASS(MRAVClusterController)
MEDIAREMOTE_FWD_CLASS(MRAVConcreteOutputDeviceDescriptionImpl)
MEDIAREMOTE_FWD_CLASS(MRAVDiscoverySessionHelper)
MEDIAREMOTE_FWD_CLASS(MRAVDistantExternalDeviceFactory)
MEDIAREMOTE_FWD_CLASS(MRAVDistantOutputDeviceDescriptionImpl)
MEDIAREMOTE_FWD_CLASS(MRAVEndpoint)
MEDIAREMOTE_FWD_CLASS(MRAVEndpointObserver)
MEDIAREMOTE_FWD_CLASS(MRAVLightweightReconnaissanceSession)
MEDIAREMOTE_FWD_CLASS(MRAVOutputContext)
MEDIAREMOTE_FWD_CLASS(MRAVOutputContextModification)
MEDIAREMOTE_FWD_CLASS(MRAVOutputDevice)
MEDIAREMOTE_FWD_CLASS(MRAVOutputDeviceDescription)
MEDIAREMOTE_FWD_CLASS(MRAVOutputDeviceSourceInfo)
MEDIAREMOTE_FWD_CLASS(MRAVOutputDeviceSymbolProvider)
MEDIAREMOTE_FWD_CLASS(MRAVReconnaissanceSession)
MEDIAREMOTE_FWD_CLASS(MRAVRoutingDiscoverySession)
MEDIAREMOTE_FWD_CLASS(MRAVRoutingDiscoverySessionConfiguration)
MEDIAREMOTE_FWD_CLASS(MRAVRoutingDiscoverySessionOperation)
MEDIAREMOTE_FWD_CLASS(MRAVRoutingDiscoverySessionOperationReport)
MEDIAREMOTE_FWD_CLASS(MRActiveRoutesObserver)
MEDIAREMOTE_FWD_CLASS(MRActiveSystemEndpointAssertion)
MEDIAREMOTE_FWD_CLASS(MRAnimatedArtwork)
MEDIAREMOTE_FWD_CLASS(MRApplicationActivity)
MEDIAREMOTE_FWD_CLASS(MRApplicationConnection)
MEDIAREMOTE_FWD_CLASS(MRApplicationConnectionContext)
MEDIAREMOTE_FWD_CLASS(MRApplicationConnectionListener)
MEDIAREMOTE_FWD_CLASS(MRApplicationConnectionMessage)
MEDIAREMOTE_FWD_CLASS(MRApplicationConnectionMessageHeader)
MEDIAREMOTE_FWD_CLASS(MRApplicationConnectionRequestInfo)
MEDIAREMOTE_FWD_CLASS(MRArtwork)
MEDIAREMOTE_FWD_CLASS(MRAudioBuffer)
MEDIAREMOTE_FWD_CLASS(MRBannerCenter)
MEDIAREMOTE_FWD_CLASS(MRBaseBannerRequest)
MEDIAREMOTE_FWD_CLASS(MRCBProductInfo)
MEDIAREMOTE_FWD_CLASS(MRClient)
MEDIAREMOTE_FWD_CLASS(MRCodableGroupSessionParticipant)
MEDIAREMOTE_FWD_CLASS(MRColorComponents)
MEDIAREMOTE_FWD_CLASS(MRCommandInfo)
MEDIAREMOTE_FWD_CLASS(MRCommandResult)
MEDIAREMOTE_FWD_CLASS(MRCompanionLinkClient)
MEDIAREMOTE_FWD_CLASS(MRContentItem)
MEDIAREMOTE_FWD_CLASS(MRContentItemMetadata)
MEDIAREMOTE_FWD_CLASS(MRContentItemMetadataAudioFormat)
MEDIAREMOTE_FWD_CLASS(MRContentItemMetadataAudioRoute)
MEDIAREMOTE_FWD_CLASS(MRCriticalSectionCoordinator)
MEDIAREMOTE_FWD_CLASS(MRCriticalSectionMonitor)
MEDIAREMOTE_FWD_CLASS(MRCriticalSectionToken)
MEDIAREMOTE_FWD_CLASS(MRCryptoPairingIdentity)
MEDIAREMOTE_FWD_CLASS(MRCryptoPairingSession)
MEDIAREMOTE_FWD_CLASS(MRCryptoPairingSessionBlockDelegate)
MEDIAREMOTE_FWD_CLASS(MRDataArtwork)
MEDIAREMOTE_FWD_CLASS(MRDestination)
MEDIAREMOTE_FWD_CLASS(MRDestinationResolver)
MEDIAREMOTE_FWD_CLASS(MRDestinationResolverDependencies)
MEDIAREMOTE_FWD_CLASS(MRDeviceIdentifierSymbolProvider)
MEDIAREMOTE_FWD_CLASS(MRDeviceInfo)
MEDIAREMOTE_FWD_CLASS(MRDeviceInfoRequest)
MEDIAREMOTE_FWD_CLASS(MRDiscoveredGroupSession)
MEDIAREMOTE_FWD_CLASS(MREmulatedGameController)
MEDIAREMOTE_FWD_CLASS(MRExpanseManager)
MEDIAREMOTE_FWD_CLASS(MRExternalDevice)
MEDIAREMOTE_FWD_CLASS(MRExternalDeviceConnectionDetails)
MEDIAREMOTE_FWD_CLASS(MRExternalDeviceTransport)
MEDIAREMOTE_FWD_CLASS(MRExternalDeviceTransportConnection)
MEDIAREMOTE_FWD_CLASS(MRExternalDeviceTransportConnectionHandle)
MEDIAREMOTE_FWD_CLASS(MRGroupComposition)
MEDIAREMOTE_FWD_CLASS(MRGroupSessionAssertion)
MEDIAREMOTE_FWD_CLASS(MRGroupSessionDiscovery)
MEDIAREMOTE_FWD_CLASS(MRGroupSessionEligibilityMonitor)
MEDIAREMOTE_FWD_CLASS(MRGroupSessionEligibilityStatus)
MEDIAREMOTE_FWD_CLASS(MRGroupSessionHandoffCoordinator)
MEDIAREMOTE_FWD_CLASS(MRGroupSessionHandoffDevice)
MEDIAREMOTE_FWD_CLASS(MRGroupSessionHostInfo)
MEDIAREMOTE_FWD_CLASS(MRGroupSessionInfo)
MEDIAREMOTE_FWD_CLASS(MRGroupSessionToken)
MEDIAREMOTE_FWD_CLASS(MRGroupSymbolProvider)
MEDIAREMOTE_FWD_CLASS(MRGroupTopologyModificationRequest)
MEDIAREMOTE_FWD_CLASS(MRHeadphonesRouteDetectorDataSource)
MEDIAREMOTE_FWD_CLASS(MRIDSCompanionConnection)
MEDIAREMOTE_FWD_CLASS(MRIDSCompanionMessage)
MEDIAREMOTE_FWD_CLASS(MRIRNode)
MEDIAREMOTE_FWD_CLASS(MRIRRoute)
MEDIAREMOTE_FWD_CLASS(MRImageUtilities)
MEDIAREMOTE_FWD_CLASS(MRLanguageOption)
MEDIAREMOTE_FWD_CLASS(MRLanguageOptionGroup)
MEDIAREMOTE_FWD_CLASS(MRLegacyController)
MEDIAREMOTE_FWD_CLASS(MRLogBuffer)
MEDIAREMOTE_FWD_CLASS(MRMediaControls)
MEDIAREMOTE_FWD_CLASS(MRMediaControlsConfiguration)
MEDIAREMOTE_FWD_CLASS(MRMediaControlsCustomRow)
MEDIAREMOTE_FWD_CLASS(MRMediaRemoteService)
MEDIAREMOTE_FWD_CLASS(MRMediaRemoteServiceClient)
MEDIAREMOTE_FWD_CLASS(MRMediaUserState)
MEDIAREMOTE_FWD_CLASS(MRMusicHandoffEvent)
MEDIAREMOTE_FWD_CLASS(MRMusicHandoffSession)
MEDIAREMOTE_FWD_CLASS(MRNotificationClient)
MEDIAREMOTE_FWD_CLASS(MRNotificationServiceClient)
MEDIAREMOTE_FWD_CLASS(MRNowPlayingAnimatedArtwork)
MEDIAREMOTE_FWD_CLASS(MRNowPlayingArtwork)
MEDIAREMOTE_FWD_CLASS(MRNowPlayingAudioFormatApplication)
MEDIAREMOTE_FWD_CLASS(MRNowPlayingAudioFormatContentInfo)
MEDIAREMOTE_FWD_CLASS(MRNowPlayingAudioFormatController)
MEDIAREMOTE_FWD_CLASS(MRNowPlayingClient)
MEDIAREMOTE_FWD_CLASS(MRNowPlayingClientRequests)
MEDIAREMOTE_FWD_CLASS(MRNowPlayingController)
MEDIAREMOTE_FWD_CLASS(MRNowPlayingControllerConfiguration)
MEDIAREMOTE_FWD_CLASS(MRNowPlayingControllerHelper)
MEDIAREMOTE_FWD_CLASS(MRNowPlayingOriginClient)
MEDIAREMOTE_FWD_CLASS(MRNowPlayingOriginClientManager)
MEDIAREMOTE_FWD_CLASS(MRNowPlayingOriginClientRequests)
MEDIAREMOTE_FWD_CLASS(MRNowPlayingPlayerClient)
MEDIAREMOTE_FWD_CLASS(MRNowPlayingPlayerResponse)
MEDIAREMOTE_FWD_CLASS(MRNowPlayingRequest)
MEDIAREMOTE_FWD_CLASS(MRNowPlayingState)
MEDIAREMOTE_FWD_CLASS(MROSTransaction)
MEDIAREMOTE_FWD_CLASS(MROrigin)
MEDIAREMOTE_FWD_CLASS(MROutputContextDataSource)
MEDIAREMOTE_FWD_CLASS(MRPasscodeCredentials)
MEDIAREMOTE_FWD_CLASS(MRPersistentTimer)
MEDIAREMOTE_FWD_CLASS(MRPlaybackQueue)
MEDIAREMOTE_FWD_CLASS(MRPlaybackQueueClient)
MEDIAREMOTE_FWD_CLASS(MRPlaybackQueueParticipant)
MEDIAREMOTE_FWD_CLASS(MRPlaybackQueueParticipantRequest)
MEDIAREMOTE_FWD_CLASS(MRPlaybackQueueRequest)
MEDIAREMOTE_FWD_CLASS(MRPlaybackQueueSubscriptionController)
MEDIAREMOTE_FWD_CLASS(MRPlaybackSession)
MEDIAREMOTE_FWD_CLASS(MRPlaybackSessionMigrateRequest)
MEDIAREMOTE_FWD_CLASS(MRPlaybackSessionRequest)
MEDIAREMOTE_FWD_CLASS(MRPlayer)
MEDIAREMOTE_FWD_CLASS(MRPlayerPath)
MEDIAREMOTE_FWD_CLASS(MRPowerLogger)
MEDIAREMOTE_FWD_CLASS(MRProtobufSerialization)
MEDIAREMOTE_FWD_CLASS(MRProtocolClientConnection)
MEDIAREMOTE_FWD_CLASS(MRProtocolMessage)
MEDIAREMOTE_FWD_CLASS(MRProtocolMessageLogger)
MEDIAREMOTE_FWD_CLASS(MRProtocolMessageOptions)
MEDIAREMOTE_FWD_CLASS(MRRateLimiter)
MEDIAREMOTE_FWD_CLASS(MRRelevantRouteDetector)
MEDIAREMOTE_FWD_CLASS(MRRemoteArtwork)
MEDIAREMOTE_FWD_CLASS(MRRequestDetails)
MEDIAREMOTE_FWD_CLASS(MRResultReason)
MEDIAREMOTE_FWD_CLASS(MRRollingWindowActivityTracker)
MEDIAREMOTE_FWD_CLASS(MRScreenMirroringObserver)
MEDIAREMOTE_FWD_CLASS(MRSendCommandHandlerDialog)
MEDIAREMOTE_FWD_CLASS(MRSendCommandHandlerDialogAction)
MEDIAREMOTE_FWD_CLASS(MRSendCommandHandlerEvent)
MEDIAREMOTE_FWD_CLASS(MRSendCommandResultStatus)
MEDIAREMOTE_FWD_CLASS(MRSharedSettings)
MEDIAREMOTE_FWD_CLASS(MRStaticRouteBannerRequest)
MEDIAREMOTE_FWD_CLASS(MRSupportedProtocolMessages)
MEDIAREMOTE_FWD_CLASS(MRSuspendDisconnectionPauseConfiguration)
MEDIAREMOTE_FWD_CLASS(MRSystemMediaBundles)
MEDIAREMOTE_FWD_CLASS(MRTextEditingAttributes)
MEDIAREMOTE_FWD_CLASS(MRTextEditingSession)
MEDIAREMOTE_FWD_CLASS(MRTimer)
MEDIAREMOTE_FWD_CLASS(MRTransactionDestination)
MEDIAREMOTE_FWD_CLASS(MRTransactionPacket)
MEDIAREMOTE_FWD_CLASS(MRTransactionPacketizer)
MEDIAREMOTE_FWD_CLASS(MRTransactionSource)
MEDIAREMOTE_FWD_CLASS(MRTranscriptAlignment)
MEDIAREMOTE_FWD_CLASS(MRUIControllerProvider)
MEDIAREMOTE_FWD_CLASS(MRUpdateActiveSystemEndpointRequest)
MEDIAREMOTE_FWD_CLASS(MRUpdateActiveSystemEndpointResponse)
MEDIAREMOTE_FWD_CLASS(MRUserIdentity)
MEDIAREMOTE_FWD_CLASS(MRUserSettings)
MEDIAREMOTE_FWD_CLASS(MRV1NowPlayingController)
MEDIAREMOTE_FWD_CLASS(MRV2NowPlayingController)
MEDIAREMOTE_FWD_CLASS(MRV3NowPlayingController)
MEDIAREMOTE_FWD_CLASS(MRVirtualVoiceInputDevice)
MEDIAREMOTE_FWD_CLASS(MRVirtualVoiceInputDeviceDescriptor)
MEDIAREMOTE_FWD_CLASS(MRVolumeHUDPresentationRequest)
MEDIAREMOTE_FWD_CLASS(MRWeakProxy)
MEDIAREMOTE_FWD_CLASS(MRXPCConnection)
MEDIAREMOTE_FWD_CLASS(MRAVConcreteOutputContext)
MEDIAREMOTE_FWD_CLASS(MRAVConcreteOutputDevice)
MEDIAREMOTE_FWD_CLASS(MRAVConcreteRoutingDiscoverySession)
MEDIAREMOTE_FWD_CLASS(MRAVDistantEndpoint)
MEDIAREMOTE_FWD_CLASS(MRAVDistantOutputDevice)
MEDIAREMOTE_FWD_CLASS(MRAVDistantRoutingDiscoverySession)
MEDIAREMOTE_FWD_CLASS(MRAVOutputContextEndpoint)
MEDIAREMOTE_FWD_CLASS(MRAVOutputDeviceTransport)
MEDIAREMOTE_FWD_CLASS(MRAVRoomOutputDevice)
MEDIAREMOTE_PROXY_CLASS(MRAVRoutingDiscoverySessionWrapper)
MEDIAREMOTE_FWD_CLASS(MRAVVirtualOutputDevice)
MEDIAREMOTE_FWD_CLASS(MRAVXPCPipeTransport)
MEDIAREMOTE_FWD_CLASS(MRAdjustVolumeMessage)
MEDIAREMOTE_FWD_CLASS(MRAirPlayTransportConnection)
MEDIAREMOTE_FWD_CLASS(MRApplicationConnectionProtocolMessage)
MEDIAREMOTE_FWD_CLASS(MRAudioFadeMessage)
MEDIAREMOTE_FWD_CLASS(MRAudioFadeResponseMessage)
MEDIAREMOTE_FWD_CLASS(MRBlockGuard)
MEDIAREMOTE_FWD_CLASS(MRClientUpdatesConfigMessage)
MEDIAREMOTE_FWD_CLASS(MRCompositeMessage)
MEDIAREMOTE_FWD_CLASS(MRConcreteEndpoint)
MEDIAREMOTE_FWD_CLASS(MRConfigureConnectionMessage)
MEDIAREMOTE_FWD_CLASS(MRCoreUtilsPairingSession)
MEDIAREMOTE_FWD_CLASS(MRCreateApplicationConnectionMessage)
MEDIAREMOTE_FWD_CLASS(MRCreateHostedEndpointRequestMessage)
MEDIAREMOTE_FWD_CLASS(MRCreateHostedEndpointResponseMessage)
MEDIAREMOTE_FWD_CLASS(MRCryptoPairingMessage)
MEDIAREMOTE_FWD_CLASS(MRDeviceInfoMessage)
MEDIAREMOTE_FWD_CLASS(MRDiscoveryUpdateEndpointsMessage)
MEDIAREMOTE_FWD_CLASS(MRDiscoveryUpdateOutputDevicesMessage)
MEDIAREMOTE_FWD_CLASS(MRDistantExternalDevice)
MEDIAREMOTE_FWD_CLASS(MRExternalClientConnection)
MEDIAREMOTE_FWD_CLASS(MRExternalDevicePairingSession)
MEDIAREMOTE_FWD_CLASS(MRExternalOutputContextDataSource)
MEDIAREMOTE_FWD_CLASS(MRGameControllerMessage)
MEDIAREMOTE_FWD_CLASS(MRGameControllerPropertiesMessage)
MEDIAREMOTE_FWD_CLASS(MRGenericMessage)
MEDIAREMOTE_FWD_CLASS(MRGetKeyboardSessionMessage)
MEDIAREMOTE_FWD_CLASS(MRGetRemoteTextInputSessionMessage)
MEDIAREMOTE_FWD_CLASS(MRGetVoiceInputDevicesMessage)
MEDIAREMOTE_FWD_CLASS(MRGetVoiceInputDevicesResponseMessage)
MEDIAREMOTE_FWD_CLASS(MRGetVolumeControlCapabilitiesMessage)
MEDIAREMOTE_FWD_CLASS(MRGetVolumeControlCapabilitiesResultMessage)
MEDIAREMOTE_FWD_CLASS(MRGetVolumeMessage)
MEDIAREMOTE_FWD_CLASS(MRGetVolumeMutedMessage)
MEDIAREMOTE_FWD_CLASS(MRGetVolumeMutedResultMessage)
MEDIAREMOTE_FWD_CLASS(MRGetVolumeResultMessage)
MEDIAREMOTE_FWD_CLASS(MRGroupSessionBannerRequest)
MEDIAREMOTE_FWD_CLASS(MRIDSClientConnection)
MEDIAREMOTE_FWD_CLASS(MRIDSCompanionTransport)
MEDIAREMOTE_FWD_CLASS(MRIDSCompanionTransportConnection)
MEDIAREMOTE_FWD_CLASS(MRInvalidateApplicationConnectionMessage)
MEDIAREMOTE_FWD_CLASS(MRKeyboardMessage)
MEDIAREMOTE_PROXY_CLASS(MRLazyProxy)
MEDIAREMOTE_FWD_CLASS(MRLegacySendHIDEventMessage)
MEDIAREMOTE_FWD_CLASS(MRLegacyVolumeControlCapabilitiesDidChangeMessage)
MEDIAREMOTE_FWD_CLASS(MRLocalVolumeHUDPresentationRequest)
MEDIAREMOTE_FWD_CLASS(MRMicrophoneConnectionRequestMessage)
MEDIAREMOTE_FWD_CLASS(MRMicrophoneConnectionResponseMessage)
MEDIAREMOTE_FWD_CLASS(MRModifyOutputContextRequestMessage)
MEDIAREMOTE_FWD_CLASS(MRMutableApplicationActivity)
MEDIAREMOTE_FWD_CLASS(MRMutableTextEditingAttributes)
MEDIAREMOTE_FWD_CLASS(MRMutableTextEditingSession)
MEDIAREMOTE_FWD_CLASS(MRMutableVirtualVoiceInputDeviceDescriptor)
MEDIAREMOTE_FWD_CLASS(MRMuteVolumeMessage)
MEDIAREMOTE_FWD_CLASS(MRNotificationMessage)
MEDIAREMOTE_FWD_CLASS(MRNowPlayingArtworkImage)
MEDIAREMOTE_FWD_CLASS(MRNowPlayingControllerDestination)
MEDIAREMOTE_FWD_CLASS(MROriginClientPropertiesMessage)
MEDIAREMOTE_FWD_CLASS(MROutputContextController)
MEDIAREMOTE_FWD_CLASS(MRPlaybackQueueRequestMessage)
MEDIAREMOTE_FWD_CLASS(MRPlaybackSessionMigrateBeginMessage)
MEDIAREMOTE_FWD_CLASS(MRPlaybackSessionMigrateEndMessage)
MEDIAREMOTE_FWD_CLASS(MRPlaybackSessionMigratePostMessage)
MEDIAREMOTE_FWD_CLASS(MRPlaybackSessionMigrateRequestMessage)
MEDIAREMOTE_FWD_CLASS(MRPlaybackSessionMigrateResponseMessage)
MEDIAREMOTE_FWD_CLASS(MRPlaybackSessionRequestMessage)
MEDIAREMOTE_FWD_CLASS(MRPlaybackSessionResponseMessage)
MEDIAREMOTE_FWD_CLASS(MRPlayerClientParticipantsUpdateMessage)
MEDIAREMOTE_FWD_CLASS(MRPlayerClientPropertiesMessage)
MEDIAREMOTE_FWD_CLASS(MRPresentRouteAuthorizationStatusMessage)
MEDIAREMOTE_FWD_CLASS(MRPromptForRouteAuthorizationMessage)
MEDIAREMOTE_FWD_CLASS(MRPromptForRouteAuthorizationResponseMessage)
MEDIAREMOTE_FWD_CLASS(MRRapportTransport)
MEDIAREMOTE_FWD_CLASS(MRRapportTransportConnection)
MEDIAREMOTE_FWD_CLASS(MRRegisterForGameControllerEventsMessage)
MEDIAREMOTE_FWD_CLASS(MRRegisterGameControllerMessage)
MEDIAREMOTE_FWD_CLASS(MRRegisterGameControllerResponseMessage)
MEDIAREMOTE_FWD_CLASS(MRRegisterHIDDeviceMessage)
MEDIAREMOTE_FWD_CLASS(MRRegisterHIDDeviceResultMessage)
MEDIAREMOTE_FWD_CLASS(MRRegisterVoiceInputDeviceMessage)
MEDIAREMOTE_FWD_CLASS(MRRegisterVoiceInputDeviceResponseMessage)
MEDIAREMOTE_FWD_CLASS(MRRemoteTextInputMessage)
MEDIAREMOTE_FWD_CLASS(MRRemoveClientMessage)
MEDIAREMOTE_FWD_CLASS(MRRemovePlayerMessage)
MEDIAREMOTE_FWD_CLASS(MRRemoveSyncedEndpointsMessage)
MEDIAREMOTE_FWD_CLASS(MRRemoveSyncedOutputDevicesMessage)
MEDIAREMOTE_FWD_CLASS(MRRequestGroupSessionMessage)
MEDIAREMOTE_FWD_CLASS(MRRouteBannerRequest)
MEDIAREMOTE_FWD_CLASS(MRSendButtonEventMessage)
MEDIAREMOTE_FWD_CLASS(MRSendCommandMessage)
MEDIAREMOTE_FWD_CLASS(MRSendCommandResultMessage)
MEDIAREMOTE_FWD_CLASS(MRSendLyricsEventMessage)
MEDIAREMOTE_FWD_CLASS(MRSendPackedVirtualTouchEventMessage)
MEDIAREMOTE_FWD_CLASS(MRSendVirtualTouchEventMessage)
MEDIAREMOTE_FWD_CLASS(MRSendVoiceInputMessage)
MEDIAREMOTE_FWD_CLASS(MRSetArtworkMessage)
MEDIAREMOTE_FWD_CLASS(MRSetConnectionStateMessage)
MEDIAREMOTE_FWD_CLASS(MRSetConversationDetectionEnabledMessage)
MEDIAREMOTE_FWD_CLASS(MRSetDefaultSupportedCommandsMessage)
MEDIAREMOTE_FWD_CLASS(MRSetDiscoveryModeMessage)
MEDIAREMOTE_FWD_CLASS(MRSetHiliteModeMessage)
MEDIAREMOTE_FWD_CLASS(MRSetListeningModeMessage)
MEDIAREMOTE_FWD_CLASS(MRSetNowPlayingClientMessage)
MEDIAREMOTE_FWD_CLASS(MRSetNowPlayingPlayerMessage)
MEDIAREMOTE_FWD_CLASS(MRSetReadyStateMessage)
MEDIAREMOTE_FWD_CLASS(MRSetRecordingStateMessage)
MEDIAREMOTE_FWD_CLASS(MRSetStateMessage)
MEDIAREMOTE_FWD_CLASS(MRSetVolumeMessage)
MEDIAREMOTE_FWD_CLASS(MRStreamTransportConnection)
MEDIAREMOTE_FWD_CLASS(MRSyncOutputDevicesMessage)
MEDIAREMOTE_FWD_CLASS(MRTextInputMessage)
MEDIAREMOTE_FWD_CLASS(MRTransactionMessage)
MEDIAREMOTE_FWD_CLASS(MRUnregisterGameControllerMessage)
MEDIAREMOTE_FWD_CLASS(MRUpdateActiveSystemEndpointMessage)
MEDIAREMOTE_FWD_CLASS(MRUpdateClientMessage)
MEDIAREMOTE_FWD_CLASS(MRUpdateContentItemArtworkMessage)
MEDIAREMOTE_FWD_CLASS(MRUpdateContentItemMessage)
MEDIAREMOTE_FWD_CLASS(MRUpdatePlayerMessage)
MEDIAREMOTE_FWD_CLASS(MRUpdateSyncedEndpointsMessage)
MEDIAREMOTE_FWD_CLASS(MRVirtualOutputContext)
MEDIAREMOTE_FWD_CLASS(MRVolumeControlCapabilitiesDidChangeMessage)
MEDIAREMOTE_FWD_CLASS(MRVolumeDidChangeMessage)
MEDIAREMOTE_FWD_CLASS(MRVolumeMutedDidChangeMessage)
MEDIAREMOTE_FWD_CLASS(MRWakeDeviceMessage)
MEDIAREMOTE_FWD_CLASS(_MRAVAirPlaySecuritySettingsProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRAVEndpointDescriptorProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRAVModifyOutputContextRequestProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRAVOutputDeviceDescriptorProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRAVOutputDeviceSourceInfoProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRAVRouteQueryProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRAdjustVolumeMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRAirPlayLeaderInfoProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRAnimatedArtworkProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRApplicationConnectionContextProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRApplicationConnectionMessageHeaderProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRApplicationConnectionMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRApplicationConnectionProtocolMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRApplicationConnectionRequestInfoProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRAudioBufferProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRAudioDataBlockProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRAudioFadeMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRAudioFadeResponseMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRAudioFormatProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRAudioFormatSettingsProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRAudioRouteProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRAudioStreamPacketDescriptionProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRAudioTimeProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRClientUpdatesConfigurationProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRColorProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRCommandInfoProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRCommandOptionsProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRConfigureConnectionMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRContentItemMetadataProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRContentItemProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRCreateApplicationConnectionMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRCreateHostedEndpointRequestProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRCreateHostedEndpointResponseProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRCryptoPairingMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRDataArtworkProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRDestinationProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRDeviceInfoMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRDiagnosticProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRDictionaryProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRDiscoverySessionConfigurationProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRDiscoveryUpdateEndpointsProtobufMessage)
MEDIAREMOTE_FWD_CLASS(_MRDiscoveryUpdateOutputDevicesProtobufMessage)
MEDIAREMOTE_FWD_CLASS(_MRErrorProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGameControllerAccelerationProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGameControllerButtonsProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGameControllerDigitizerProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGameControllerMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGameControllerMotionProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGameControllerPropertiesMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGameControllerPropertiesProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGenericMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGetKeyboardSessionProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGetRemoteTextInputSessionProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGetStateMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGetVoiceInputDevicesMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGetVoiceInputDevicesResponseMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGetVolumeControlCapabilitiesMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGetVolumeControlCapabilitiesResultMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGetVolumeMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGetVolumeMutedMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGetVolumeMutedResultMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGetVolumeResultMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGroupSessionErrorReplyMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGroupSessionFastSyncMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGroupSessionIdentityShareMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGroupSessionIdentityShareReplyMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGroupSessionInfoProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGroupSessionJoinRequestProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGroupSessionJoinResponseMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGroupSessionJoinResponseProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGroupSessionLeaderDiscoveryMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGroupSessionMemberSyncMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGroupSessionParticipantProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGroupSessionRemoveRequestProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGroupSessionTokenProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRGroupTopologyModificationRequestProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRKeyValuePairProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRKeyboardMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRLanguageOptionGroupProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRLanguageOptionProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRLyricsEventProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRLyricsItemProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRLyricsTokenProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRMRNowPlayingAudioFormatContentInfoProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRMediaRemoteMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRMicrophoneConnectionRequestMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRMicrophoneConnectionResponseMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRMusicHandoffEventProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRMusicHandoffSessionProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRNotificationMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRNowPlayingClientProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRNowPlayingInfoProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRNowPlayingPlayerPathProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRNowPlayingPlayerProtobuf)
MEDIAREMOTE_FWD_CLASS(_MROriginClientPropertiesMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MROriginProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRPlaybackQueueCapabilitiesProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRPlaybackQueueContextProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRPlaybackQueueParticipantProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRPlaybackQueueProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRPlaybackQueueRequestProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRPlaybackSessionMigrateBeginMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRPlaybackSessionMigrateEndMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRPlaybackSessionMigratePostMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRPlaybackSessionMigrateRequestEventProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRPlaybackSessionMigrateRequestMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRPlaybackSessionMigrateRequestProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRPlaybackSessionMigrateResponseMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRPlaybackSessionProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRPlaybackSessionRequestMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRPlaybackSessionRequestProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRPlaybackSessionResponseMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRPlayerClientParticipantsUpdateMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRPlayerClientPropertiesMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRPreloadedPlaybackSessionInfo)
MEDIAREMOTE_FWD_CLASS(_MRPresentRouteAuthorizationStatusMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRPromptForRouteAuthorizationMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRPromptForRouteAuthorizationResponseMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRReceivedCommandAppOptionsProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRReceivedCommandProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRRegisterForGameControllerEventsMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRRegisterGameControllerMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRRegisterGameControllerResponseMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRRegisterHIDDeviceMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRRegisterHIDDeviceResultMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRRegisterVoiceInputDeviceMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRRegisterVoiceInputDeviceResponseMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRRemoteArtworkProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRRemoteTextInputMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRRemoveClientMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRRemoveEndpointsMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRRemoveOutputDevicesMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRRemovePlayerMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRRequestDetailsProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRRequestGroupSessionMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRSendButtonEventMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRSendCommandMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRSendCommandResultHandlerDialogActionProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRSendCommandResultHandlerDialogProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRSendCommandResultMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRSendCommandResultProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRSendCommandResultStatusProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRSendHIDEventMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRSendHIDReportMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRSendLyricsEventMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRSendPackedVirtualTouchEventMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRSendVirtualTouchEventMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRSendVoiceInputMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRSetArtworkMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRSetConnectionStateMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRSetConversationDetectionEnabledMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRSetDiscoveryModeProtobufMessage)
MEDIAREMOTE_FWD_CLASS(_MRSetHiliteModeMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRSetListeningModeMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRSetNowPlayingClientMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRSetNowPlayingPlayerMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRSetReadyStateMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRSetRecordingStateMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRSetStateMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRSetVolumeMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRSetVolumeMutedMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRSupportedCommandsProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRSystemPlaybackCustomDataQueueProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRSystemPlaybackGenericTracklistQueueProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRSystemPlaybackQueueProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRTextEditingAttributesProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRTextInputMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRTextInputTraitsProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRTransactionKeyProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRTransactionMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRTransactionPacketProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRTransactionPacketsProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRTranscriptAlignmentProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRUnregisterGameControllerMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRUpdateActiveSystemEndpointMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRUpdateActiveSystemEndpointRequestProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRUpdateClientMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRUpdateContentItemArtworkMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRUpdateContentItemMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRUpdateEndpointsMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRUpdateOutputDevicesMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRUpdatePlayerMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRUserIdentityProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRValueProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRVideoThumbnailProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRVideoThumbnailRequestProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRVirtualTouchDeviceDescriptorProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRVirtualTouchEventProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRVoiceInputDevice)
MEDIAREMOTE_FWD_CLASS(_MRVoiceInputDeviceDescriptorProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRVolumeControlAvailabilityProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRVolumeControlCapabilitiesDidChangeMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRVolumeDidChangeMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRVolumeMutedDidChangeMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(_MRWakeDeviceMessageProtobuf)
MEDIAREMOTE_FWD_CLASS(MRAVLocalEndpoint)
MEDIAREMOTE_FWD_CLASS(MRConfigureConnectionServiceMessage)
MEDIAREMOTE_FWD_CLASS(MRCoreUtilsSystemPairingSession)
MEDIAREMOTE_FWD_CLASS(MRDeviceInfoOutputDevice)
MEDIAREMOTE_FWD_CLASS(MRDeviceInfoUpdateMessage)
MEDIAREMOTE_FWD_CLASS(MRExternalJSONClientConnection)
MEDIAREMOTE_FWD_CLASS(MRRemoveFromParentGroupMessage)

#undef MEDIAREMOTE_FWD_CLASS
#undef MEDIAREMOTE_PROXY_CLASS

__attribute__((constructor)) static void SetNumbers(void)
{
	kMREventGroupSessionAutoApproveReasonAppleTV = [[NSNumber alloc] initWithInt:6];
	kMREventGroupSessionAutoApproveReasonBiome = [[NSNumber alloc] initWithInt:3];
	kMREventGroupSessionAutoApproveReasonDisabled = [[NSNumber alloc] initWithInt:1];
	kMREventGroupSessionAutoApproveReasonHomeUser = [[NSNumber alloc] initWithInt:4];
	kMREventGroupSessionAutoApproveReasonNone = [[NSNumber alloc] initWithInt:2];
	kMREventGroupSessionAutoApproveReasonSharedSecret = [[NSNumber alloc] initWithInt:5];
	kMREventJoinSessionModeBoop = [[NSNumber alloc] initWithInt:4];
	kMREventJoinSessionModeProximity = [[NSNumber alloc] initWithInt:2];
	kMREventJoinSessionModeQRCode = [[NSNumber alloc] initWithInt:1];
	kMREventJoinSessionModeWHAAutoJoin = [[NSNumber alloc] initWithInt:3];
	kMREventNearbyNotificationTypeInAppBanner = [[NSNumber alloc] initWithInt:2];
	kMREventNearbyNotificationTypeLockScreen = [[NSNumber alloc] initWithInt:1];
	kMREventNearbyNotificationTypeProximityCard = [[NSNumber alloc] initWithInt:3];
}
