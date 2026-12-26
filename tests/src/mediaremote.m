// CFLAGS: -Isrc/private-frameworks/MediaRemote/include -Isrc/private-frameworks/MediaServices/include -Isrc/private-frameworks/ProtocolBuffer/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework MediaRemote -framework MediaServices -framework ProtocolBuffer -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for MediaRemote.framework (MRC). */

#if !defined(__LP64__)
#error "mediaremote.m is LP64-only"
#endif

#import <Foundation/Foundation.h>
#import <MediaRemote/MediaRemote.h>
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
#error "mediaremote.m must be compiled with MRC (-fno-objc-arc)"
#endif

static const char *const kTail = "/MediaRemote.framework/Versions/A/MediaRemote";
static const uint32_t kCompatVer = 0x00010000U, kCurVer = 0x00010000U; /* 1.0.0 / 1.0.0 */

static const char *const kExpectedSyms[] = {
	"_MRAVEndpointCarPlayVideoIsActiveDidChangeNotification", "_MRAVEndpointCarPlayVideoIsAllowedDidChangeNotification",
	"_MRAVEndpointDeviceInfoDidChangeNotification", "_MRAVEndpointDeviceInfoUserInfoKey", "_MRAVEndpointDidAddOutputDeviceNotification",
	"_MRAVEndpointDidChangeOutputDeviceNotification", "_MRAVEndpointDidConnectNotification", "_MRAVEndpointDidDisconnectNotification",
	"_MRAVEndpointDidRemoveOutputDeviceNotification", "_MRAVEndpointGroupSessionHostingEligibilityDidChangeNotification",
	"_MRAVEndpointGroupSessionInfoDidChangeNotification", "_MRAVEndpointGroupSessionInfoUserInfoKey", "_MRAVEndpointOutputDeviceDataUserInfoKey",
	"_MRAVEndpointOutputDeviceUserInfoKey", "_MRAVEndpointOutputDevicesDidChangeNotification", "_MRAVEndpointPreviousDeviceInfoUserInfoKey",
	"_MRAVEndpointVolumeControlCapabilitiesDidChangeNotification", "_MRAVEndpointVolumeControlCapabilitiesUserInfoKey",
	"_MRAVEndpointVolumeDidChangeNotification", "_MRAVEndpointVolumeMutedDidChangeNotification", "_MRAVEndpointVolumeMutedUserInfoKey",
	"_MRAVEndpointVolumeUserInfoKey", "_MRAVOutputContextDidAddLocalDeviceNotification", "_MRAVOutputContextDidAddOutputDeviceNotification",
	"_MRAVOutputContextDidAddPersonalDeviceNotification", "_MRAVOutputContextDidBeginModificationNotification", "_MRAVOutputContextDidChangeNotification",
	"_MRAVOutputContextDidFinishModificationNotification", "_MRAVOutputContextDidRemoveLocalDeviceNotification",
	"_MRAVOutputContextDidRemoveOutputDeviceNotification", "_MRAVOutputContextDidRemovePersonalDeviceNotification",
	"_MRAVOutputContextExistingOutputDeviceIdentifiersUserInfoKey", "_MRAVOutputContextLocalDeviceDidChangeNotification",
	"_MRAVOutputContextManagerLocalDeviceDidChangeOutputContextNotification", "_MRAVOutputContextModificationErrorUserInfoKey",
	"_MRAVOutputContextModificationIdentifierUserInfoKey", "_MRAVOutputContextModificationInitiatorUserInfoKey",
	"_MRAVOutputContextModificationOutputDeviceIdentifiersUserInfoKey", "_MRAVOutputContextModificationRequestToAddLocalDeviceNotification",
	"_MRAVOutputContextModificationRequestToAddOutputDeviceNotification", "_MRAVOutputContextModificationRequestToClearPredictedRoutesNotifications",
	"_MRAVOutputContextModificationRequestToRemoveLocalDeviceNotification", "_MRAVOutputContextModificationRequestToRemoveOutputDeviceNotification",
	"_MRAVOutputContextModificationTypeUserInfoKey", "_MRAVOutputContextModificationWillAddLocalDeviceNotification",
	"_MRAVOutputContextModificationWillAddOutputDeviceNotification", "_MRAVOutputContextModificationWillRemoveLocalDeviceNotification",
	"_MRAVOutputContextModificationWillRemoveOutputDeviceNotification", "_MRAVOutputContextOutputDeviceDidChangeNotification",
	"_MRAVOutputContextOutputDeviceUserInfoKey", "_MRAVOutputContextOutputDevicesDidChangeNotification",
	"_MRAVOutputContextVolumeControlCapabilitiesDidChangeNotification", "_MRAVOutputContextVolumeControlCapabilitiesUserInfoKey",
	"_MRAVOutputContextVolumeDidChangeNotification", "_MRAVOutputContextVolumeMutedDidChangeNotification", "_MRAVOutputContextVolumeMutedUserInfoKey",
	"_MRAVOutputContextVolumeUserInfoKey", "_MRAVOutputDeviceB238ModelIDPrefix", "_MRAVOutputDeviceB515CWiredModelID", "_MRAVOutputDeviceB520ModelID",
	"_MRAVOutputDeviceB520ModelIDPrefix", "_MRAVOutputDeviceB620ModelIDPrefix", "_MRAVOutputDeviceB825ModelID", "_MRAVOutputDeviceBeatsHeadphonesModelID",
	"_MRAVOutputDeviceBeatsPillModelID", "_MRAVOutputDeviceStudioDisplayModelID", "_MRActiveGroupSessionInfoDidChangeNotification",
	"_MRActiveGroupSessionInfoUserInfoKey", "_MRActivityAttributesKeyDiscoveredGroupSessionData", "_MRActivityAttributesKeyGroupSessionIdentifier",
	"_MRActivityAttributesKeyRelevanceScore", "_MRActivityAttributesKeyRouteIdentifier", "_MRActivityAttributesKeyUIContext",
	"_MRActivityDynamicAttributesKeyNowPlayingActivitySuppressedBundleIdentifiers", "_MRActivityDynamicAttributesKeyNowPlayingActivityUIState",
	"_MRActivityDynamicAttributesKeyNowPlayingActivityUIStateLastUpdate", "_MRCSurfaceAmbient", "_MRCSurfaceMirrorModule", "_MRCSurfaceVolumeCC",
	"_MRCSurfaceVolumeLockScreen", "_MRCompanionLinkClientActiveSystemEndpointUIDUserInfoKey", "_MRCompanionLinkClientEventAirplayActiveChanged",
	"_MRCompanionLinkClientEventIsPlaying", "_MRCompanionLinkClientEventOutputContextChanged", "_MRCompanionLinkClientEventPlaybackSessionChanged",
	"_MRCompanionLinkClientEventShouldUpdateActiveSystemEndpoint", "_MRCompanionLinkClientEventUpdateActiveSystemEndpoint",
	"_MRCompanionLinkClientRequestNowPlayingState", "_MRCompanionLinkClientRequestPlaybackSession", "_MRContentItemAnimatedArtworkFormatSquare",
	"_MRContentItemAnimatedArtworkFormatTall", "_MRContentItemArtworkFormatStandard", "_MRCriticalSectionTransitionKey",
	"_MRCriticalSectionTransitionNotification", "_MREndpointConnectionCorrelationIDUserInfoKey", "_MREndpointConnectionReasonUserInfoKey",
	"_MRExternalDeviceConnectionClientBundleIDUserInfoKey", "_MRExternalDeviceConnectionCorrelationIDUserInfoKey",
	"_MRExternalDeviceConnectionReasonUserInfoKey", "_MRExternalDeviceDeviceInfoDidChangeNotification", "_MRExternalDeviceDeviceInfoUserInfoKey",
	"_MRExternalDevicePreviousDeviceInfoUserInfoKey", "_MRExternalDeviceTransportDeviceInfoDidChangeNotification",
	"_MRExternalDeviceTransportNewDeviceInfoUserInfoKey", "_MRExternalDeviceTransportOldDeviceInfoUserInfoKey", "_MRGenericMessageSetNameKey",
	"_MRGroupSessionEligibilityDidChangeNotification", "_MRGroupSessionEligibilityStatusUserInfoKey", "_MRGroupSessionError",
	"_MRGroupSessionEventOptionAssertionIdentifier", "_MRGroupSessionEventOptionDiscoveredSessionIdentifier", "_MRGroupSessionEventOptionEventType",
	"_MRGroupSessionEventOptionLaunchInBackground", "_MRGroupSessionEventOptionSessionIdentifier",
	"_MRGroupSessionNearbyContactDiscoveryPreferenceDidChangeNotification", "_MRIDSCompanionConnectionDeviceDidConnect",
	"_MRIDSCompanionConnectionDeviceDidDisconnect", "_MRIDSServiceMessageExternalDeviceConnectOptionsUserInfoKey",
	"_MRIDSServiceMessageTypeConnectRemoteControl", "_MRIDSServiceMessageTypeDisconnectRemoteControl", "_MRIDSServiceMessageTypeDiscovery",
	"_MRIDSServiceMessageTypeProtobuf", "_MRIDSServiceMessageTypeRemoteControl", "_MRIDSServiceMessageTypeResetConnection", "_MRIRRouteDeviceSpeakerRoute",
	"_MRIRServiceTokenIdentifier", "_MRImageUtilitiesError", "_MRLocalGroupSessionInfoDidChangeNotification", "_MRLocalGroupSessionInfoUserInfoKey",
	"_MRMediaRemoteDidUnregisterForNowPlayingNotification", "_MRMediaRemoteLockScreenControlsDidChangeDistributedNotification",
	"_MRMediaRemoteOptionPrepareForSetQueueProactiveReasonType", "_MRMediaRemoteOptionSystemAppPlaybackQueue",
	"_MRMediaRemotePickedRouteVolumeMutedDidChangeNotification", "_MRMediaRemoteProactiveRecommendedPlayerDidChangeNotification",
	"_MRMediaRemoteProactiveRecommendedPlayerReasonUserInfoKey", "_MRMediaRemoteServiceDidInvalidateNotification",
	"_MRNowPlayingActivityActiveRouteIdentifier", "_MRNowPlayingActivityLocalRouteIdentifier",
	"_MRNowPlayingPlaybackQueueNowPlayingItemChangedNotification", "_MRNowPlayingRequestLocalRouteIdentifier",
	"_MRNowPlayingSessionManagerActiveSessionWillBeHijackedByNativePlayback", "_MRNowPlayingSessionManagerIsSilentPrimaryDidChange",
	"_MRNowPlayingSessionManagerLocalDeviceRoutingContextIDDidChange", "_MROriginNowPlayingPlaybackQueueNowPlayingItemChangedNotification",
	"_MROutputContextDataSourceDidAddOutputDeviceNotification", "_MROutputContextDataSourceDidChangeOutputDeviceNotification",
	"_MROutputContextDataSourceDidChangePredictedOutputDeviceNotification", "_MROutputContextDataSourceDidReloadNotification",
	"_MROutputContextDataSourceDidRemoveOutputDeviceNotification", "_MROutputContextDataSourceOutputDeviceDidChangeVolumeControlCapabilitiesNotification",
	"_MROutputContextDataSourceOutputDeviceDidChangeVolumeMutedNotification", "_MROutputContextDataSourceOutputDeviceDidChangeVolumeNotification",
	"_MROutputContextDataSourceOutputDeviceUserInfoKey", "_MROutputContextDataSourceVolumeCapabilitiesUserInfoKey",
	"_MROutputContextDataSourceVolumeMutedUserInfoKey", "_MROutputContextDataSourceVolumeUserInfoKey",
	"_MRPlaybackQueueParticipantsDidChangeForPlayerNotification", "_MRPlayerPlaybackQueueNowPlayingItemChangedNotification",
	"_MRPowerLogEventRemoteControlSession", "_MRPowerLogInfoKeyClientBundleID", "_MRPowerLogInfoKeyDeviceType", "_MRPowerLogInfoKeyReason",
	"_MRPowerLogInfoKeyRemoteControlConnectionID", "_MRPowerLogInfoKeyRemoteControlConnectionIsActive",
	"_MRPowerLogInfoKeyRemoteControlConnectionTransportType", "_MRRequestDetailsInitiatorAccessory", "_MRRequestDetailsInitiatorAirPlay",
	"_MRRequestDetailsInitiatorAirPlaySessionController", "_MRRequestDetailsInitiatorAlarm", "_MRRequestDetailsInitiatorAutomation",
	"_MRRequestDetailsInitiatorBanner", "_MRRequestDetailsInitiatorCLI", "_MRRequestDetailsInitiatorInfer", "_MRRequestDetailsInitiatorIntent",
	"_MRRequestDetailsInitiatorPrewarming", "_MRRequestDetailsInitiatorProximity", "_MRRequestDetailsInitiatorRoutePicker",
	"_MRRequestDetailsInitiatorShortcut", "_MRRequestDetailsInitiatorSiri", "_MRRequestDetailsInitiatorStateRestoration",
	"_MRRequestDetailsInitiatorSystemEndpointHelper", "_MRRequestDetailsInitiatorUnknownAPIUsage", "_MRRequestDetailsInitiatorVolumeSlider",
	"_MRRequestDetailsInitiatorWorkout", "_MRUIContextGroupSession", "_MRUIContextGroupSessionNearby", "_MRUIContextNowPlaying",
	"_MRUIContextRouteRecommendation", "_MRUIContextScreenMirroring", "_MRUIContextUnknown", "_MRUpdateActiveSystemEndpointRequestUserInfoKey",
	"_MRUserSettingsSystemVolumeCapabilitiesOverrideDidChange", "_MRUserSettingsSystemVolumeOverrideDidChange", "_OBJC_CLASS_$_MRAVClusterController",
	"_OBJC_CLASS_$_MRAVConcreteOutputContext", "_OBJC_CLASS_$_MRAVConcreteOutputDevice", "_OBJC_CLASS_$_MRAVConcreteOutputDeviceDescriptionImpl",
	"_OBJC_CLASS_$_MRAVConcreteRoutingDiscoverySession", "_OBJC_CLASS_$_MRAVDiscoverySessionHelper", "_OBJC_CLASS_$_MRAVDistantEndpoint",
	"_OBJC_CLASS_$_MRAVDistantExternalDeviceFactory", "_OBJC_CLASS_$_MRAVDistantOutputDevice", "_OBJC_CLASS_$_MRAVDistantOutputDeviceDescriptionImpl",
	"_OBJC_CLASS_$_MRAVDistantRoutingDiscoverySession", "_OBJC_CLASS_$_MRAVEndpoint", "_OBJC_CLASS_$_MRAVEndpointObserver",
	"_OBJC_CLASS_$_MRAVLightweightReconnaissanceSession", "_OBJC_CLASS_$_MRAVLocalEndpoint", "_OBJC_CLASS_$_MRAVOutputContext",
	"_OBJC_CLASS_$_MRAVOutputContextEndpoint", "_OBJC_CLASS_$_MRAVOutputContextModification", "_OBJC_CLASS_$_MRAVOutputDevice",
	"_OBJC_CLASS_$_MRAVOutputDeviceDescription", "_OBJC_CLASS_$_MRAVOutputDeviceSourceInfo", "_OBJC_CLASS_$_MRAVOutputDeviceSymbolProvider",
	"_OBJC_CLASS_$_MRAVOutputDeviceTransport", "_OBJC_CLASS_$_MRAVReconnaissanceSession", "_OBJC_CLASS_$_MRAVRoomOutputDevice",
	"_OBJC_CLASS_$_MRAVRoutingDiscoverySession", "_OBJC_CLASS_$_MRAVRoutingDiscoverySessionConfiguration",
	"_OBJC_CLASS_$_MRAVRoutingDiscoverySessionOperation", "_OBJC_CLASS_$_MRAVRoutingDiscoverySessionOperationReport",
	"_OBJC_CLASS_$_MRAVRoutingDiscoverySessionWrapper", "_OBJC_CLASS_$_MRAVVirtualOutputDevice", "_OBJC_CLASS_$_MRAVXPCPipeTransport",
	"_OBJC_CLASS_$_MRActiveRoutesObserver", "_OBJC_CLASS_$_MRActiveSystemEndpointAssertion", "_OBJC_CLASS_$_MRAdjustVolumeMessage",
	"_OBJC_CLASS_$_MRAirPlayTransportConnection", "_OBJC_CLASS_$_MRAnimatedArtwork", "_OBJC_CLASS_$_MRApplicationActivity",
	"_OBJC_CLASS_$_MRApplicationConnection", "_OBJC_CLASS_$_MRApplicationConnectionContext", "_OBJC_CLASS_$_MRApplicationConnectionListener",
	"_OBJC_CLASS_$_MRApplicationConnectionMessage", "_OBJC_CLASS_$_MRApplicationConnectionMessageHeader",
	"_OBJC_CLASS_$_MRApplicationConnectionProtocolMessage", "_OBJC_CLASS_$_MRApplicationConnectionRequestInfo", "_OBJC_CLASS_$_MRArtwork",
	"_OBJC_CLASS_$_MRAudioBuffer", "_OBJC_CLASS_$_MRAudioFadeMessage", "_OBJC_CLASS_$_MRAudioFadeResponseMessage", "_OBJC_CLASS_$_MRBannerCenter",
	"_OBJC_CLASS_$_MRBaseBannerRequest", "_OBJC_CLASS_$_MRBlockGuard", "_OBJC_CLASS_$_MRCBProductInfo", "_OBJC_CLASS_$_MRClient",
	"_OBJC_CLASS_$_MRClientUpdatesConfigMessage", "_OBJC_CLASS_$_MRCodableGroupSessionParticipant", "_OBJC_CLASS_$_MRColorComponents",
	"_OBJC_CLASS_$_MRCommandInfo", "_OBJC_CLASS_$_MRCommandResult", "_OBJC_CLASS_$_MRCompanionLinkClient", "_OBJC_CLASS_$_MRCompositeMessage",
	"_OBJC_CLASS_$_MRConcreteEndpoint", "_OBJC_CLASS_$_MRConfigureConnectionMessage", "_OBJC_CLASS_$_MRConfigureConnectionServiceMessage",
	"_OBJC_CLASS_$_MRContentItem", "_OBJC_CLASS_$_MRContentItemMetadata", "_OBJC_CLASS_$_MRContentItemMetadataAudioFormat",
	"_OBJC_CLASS_$_MRContentItemMetadataAudioRoute", "_OBJC_CLASS_$_MRCoreUtilsPairingSession", "_OBJC_CLASS_$_MRCoreUtilsSystemPairingSession",
	"_OBJC_CLASS_$_MRCreateApplicationConnectionMessage", "_OBJC_CLASS_$_MRCreateHostedEndpointRequestMessage",
	"_OBJC_CLASS_$_MRCreateHostedEndpointResponseMessage", "_OBJC_CLASS_$_MRCriticalSectionCoordinator", "_OBJC_CLASS_$_MRCriticalSectionMonitor",
	"_OBJC_CLASS_$_MRCriticalSectionToken", "_OBJC_CLASS_$_MRCryptoPairingIdentity", "_OBJC_CLASS_$_MRCryptoPairingMessage",
	"_OBJC_CLASS_$_MRCryptoPairingSession", "_OBJC_CLASS_$_MRCryptoPairingSessionBlockDelegate", "_OBJC_CLASS_$_MRDataArtwork",
	"_OBJC_CLASS_$_MRDestination", "_OBJC_CLASS_$_MRDestinationResolver", "_OBJC_CLASS_$_MRDestinationResolverDependencies",
	"_OBJC_CLASS_$_MRDeviceIdentifierSymbolProvider", "_OBJC_CLASS_$_MRDeviceInfo", "_OBJC_CLASS_$_MRDeviceInfoMessage",
	"_OBJC_CLASS_$_MRDeviceInfoOutputDevice", "_OBJC_CLASS_$_MRDeviceInfoRequest", "_OBJC_CLASS_$_MRDeviceInfoUpdateMessage",
	"_OBJC_CLASS_$_MRDiscoveredGroupSession", "_OBJC_CLASS_$_MRDiscoveryUpdateEndpointsMessage", "_OBJC_CLASS_$_MRDiscoveryUpdateOutputDevicesMessage",
	"_OBJC_CLASS_$_MRDistantExternalDevice", "_OBJC_CLASS_$_MREmulatedGameController", "_OBJC_CLASS_$_MRExpanseManager",
	"_OBJC_CLASS_$_MRExternalClientConnection", "_OBJC_CLASS_$_MRExternalDevice", "_OBJC_CLASS_$_MRExternalDeviceConnectionDetails",
	"_OBJC_CLASS_$_MRExternalDevicePairingSession", "_OBJC_CLASS_$_MRExternalDeviceTransport", "_OBJC_CLASS_$_MRExternalDeviceTransportConnection",
	"_OBJC_CLASS_$_MRExternalDeviceTransportConnectionHandle", "_OBJC_CLASS_$_MRExternalJSONClientConnection",
	"_OBJC_CLASS_$_MRExternalOutputContextDataSource", "_OBJC_CLASS_$_MRGameControllerMessage", "_OBJC_CLASS_$_MRGameControllerPropertiesMessage",
	"_OBJC_CLASS_$_MRGenericMessage", "_OBJC_CLASS_$_MRGetKeyboardSessionMessage", "_OBJC_CLASS_$_MRGetRemoteTextInputSessionMessage",
	"_OBJC_CLASS_$_MRGetVoiceInputDevicesMessage", "_OBJC_CLASS_$_MRGetVoiceInputDevicesResponseMessage",
	"_OBJC_CLASS_$_MRGetVolumeControlCapabilitiesMessage", "_OBJC_CLASS_$_MRGetVolumeControlCapabilitiesResultMessage", "_OBJC_CLASS_$_MRGetVolumeMessage",
	"_OBJC_CLASS_$_MRGetVolumeMutedMessage", "_OBJC_CLASS_$_MRGetVolumeMutedResultMessage", "_OBJC_CLASS_$_MRGetVolumeResultMessage",
	"_OBJC_CLASS_$_MRGroupComposition", "_OBJC_CLASS_$_MRGroupSessionAssertion", "_OBJC_CLASS_$_MRGroupSessionBannerRequest",
	"_OBJC_CLASS_$_MRGroupSessionDiscovery", "_OBJC_CLASS_$_MRGroupSessionEligibilityMonitor", "_OBJC_CLASS_$_MRGroupSessionEligibilityStatus",
	"_OBJC_CLASS_$_MRGroupSessionHandoffCoordinator", "_OBJC_CLASS_$_MRGroupSessionHandoffDevice", "_OBJC_CLASS_$_MRGroupSessionHostInfo",
	"_OBJC_CLASS_$_MRGroupSessionInfo", "_OBJC_CLASS_$_MRGroupSessionToken", "_OBJC_CLASS_$_MRGroupSymbolProvider",
	"_OBJC_CLASS_$_MRGroupTopologyModificationRequest", "_OBJC_CLASS_$_MRHeadphonesRouteDetectorDataSource", "_OBJC_CLASS_$_MRIDSClientConnection",
	"_OBJC_CLASS_$_MRIDSCompanionConnection", "_OBJC_CLASS_$_MRIDSCompanionMessage", "_OBJC_CLASS_$_MRIDSCompanionTransport",
	"_OBJC_CLASS_$_MRIDSCompanionTransportConnection", "_OBJC_CLASS_$_MRIRNode", "_OBJC_CLASS_$_MRIRRoute", "_OBJC_CLASS_$_MRImageUtilities",
	"_OBJC_CLASS_$_MRInvalidateApplicationConnectionMessage", "_OBJC_CLASS_$_MRKeyboardMessage", "_OBJC_CLASS_$_MRLanguageOption",
	"_OBJC_CLASS_$_MRLanguageOptionGroup", "_OBJC_CLASS_$_MRLazyProxy", "_OBJC_CLASS_$_MRLegacyController", "_OBJC_CLASS_$_MRLegacySendHIDEventMessage",
	"_OBJC_CLASS_$_MRLegacyVolumeControlCapabilitiesDidChangeMessage", "_OBJC_CLASS_$_MRLocalVolumeHUDPresentationRequest", "_OBJC_CLASS_$_MRLogBuffer",
	"_OBJC_CLASS_$_MRMediaControls", "_OBJC_CLASS_$_MRMediaControlsConfiguration", "_OBJC_CLASS_$_MRMediaControlsCustomRow",
	"_OBJC_CLASS_$_MRMediaRemoteService", "_OBJC_CLASS_$_MRMediaRemoteServiceClient", "_OBJC_CLASS_$_MRMediaUserState",
	"_OBJC_CLASS_$_MRMicrophoneConnectionRequestMessage", "_OBJC_CLASS_$_MRMicrophoneConnectionResponseMessage",
	"_OBJC_CLASS_$_MRModifyOutputContextRequestMessage", "_OBJC_CLASS_$_MRMusicHandoffEvent", "_OBJC_CLASS_$_MRMusicHandoffSession",
	"_OBJC_CLASS_$_MRMutableApplicationActivity", "_OBJC_CLASS_$_MRMutableTextEditingAttributes", "_OBJC_CLASS_$_MRMutableTextEditingSession",
	"_OBJC_CLASS_$_MRMutableVirtualVoiceInputDeviceDescriptor", "_OBJC_CLASS_$_MRMuteVolumeMessage", "_OBJC_CLASS_$_MRNotificationClient",
	"_OBJC_CLASS_$_MRNotificationMessage", "_OBJC_CLASS_$_MRNotificationServiceClient", "_OBJC_CLASS_$_MRNowPlayingAnimatedArtwork",
	"_OBJC_CLASS_$_MRNowPlayingArtwork", "_OBJC_CLASS_$_MRNowPlayingArtworkImage", "_OBJC_CLASS_$_MRNowPlayingAudioFormatApplication",
	"_OBJC_CLASS_$_MRNowPlayingAudioFormatContentInfo", "_OBJC_CLASS_$_MRNowPlayingAudioFormatController", "_OBJC_CLASS_$_MRNowPlayingClient",
	"_OBJC_CLASS_$_MRNowPlayingClientRequests", "_OBJC_CLASS_$_MRNowPlayingController", "_OBJC_CLASS_$_MRNowPlayingControllerConfiguration",
	"_OBJC_CLASS_$_MRNowPlayingControllerDestination", "_OBJC_CLASS_$_MRNowPlayingControllerHelper", "_OBJC_CLASS_$_MRNowPlayingOriginClient",
	"_OBJC_CLASS_$_MRNowPlayingOriginClientManager", "_OBJC_CLASS_$_MRNowPlayingOriginClientRequests", "_OBJC_CLASS_$_MRNowPlayingPlayerClient",
	"_OBJC_CLASS_$_MRNowPlayingPlayerResponse", "_OBJC_CLASS_$_MRNowPlayingRequest", "_OBJC_CLASS_$_MRNowPlayingState", "_OBJC_CLASS_$_MROSTransaction",
	"_OBJC_CLASS_$_MROrigin", "_OBJC_CLASS_$_MROriginClientPropertiesMessage", "_OBJC_CLASS_$_MROutputContextController",
	"_OBJC_CLASS_$_MROutputContextDataSource", "_OBJC_CLASS_$_MRPasscodeCredentials", "_OBJC_CLASS_$_MRPersistentTimer", "_OBJC_CLASS_$_MRPlaybackQueue",
	"_OBJC_CLASS_$_MRPlaybackQueueClient", "_OBJC_CLASS_$_MRPlaybackQueueParticipant", "_OBJC_CLASS_$_MRPlaybackQueueParticipantRequest",
	"_OBJC_CLASS_$_MRPlaybackQueueRequest", "_OBJC_CLASS_$_MRPlaybackQueueRequestMessage", "_OBJC_CLASS_$_MRPlaybackQueueSubscriptionController",
	"_OBJC_CLASS_$_MRPlaybackSession", "_OBJC_CLASS_$_MRPlaybackSessionMigrateBeginMessage", "_OBJC_CLASS_$_MRPlaybackSessionMigrateEndMessage",
	"_OBJC_CLASS_$_MRPlaybackSessionMigratePostMessage", "_OBJC_CLASS_$_MRPlaybackSessionMigrateRequest",
	"_OBJC_CLASS_$_MRPlaybackSessionMigrateRequestMessage", "_OBJC_CLASS_$_MRPlaybackSessionMigrateResponseMessage",
	"_OBJC_CLASS_$_MRPlaybackSessionRequest", "_OBJC_CLASS_$_MRPlaybackSessionRequestMessage", "_OBJC_CLASS_$_MRPlaybackSessionResponseMessage",
	"_OBJC_CLASS_$_MRPlayer", "_OBJC_CLASS_$_MRPlayerClientParticipantsUpdateMessage", "_OBJC_CLASS_$_MRPlayerClientPropertiesMessage",
	"_OBJC_CLASS_$_MRPlayerPath", "_OBJC_CLASS_$_MRPowerLogger", "_OBJC_CLASS_$_MRPresentRouteAuthorizationStatusMessage",
	"_OBJC_CLASS_$_MRPromptForRouteAuthorizationMessage", "_OBJC_CLASS_$_MRPromptForRouteAuthorizationResponseMessage",
	"_OBJC_CLASS_$_MRProtobufSerialization", "_OBJC_CLASS_$_MRProtocolClientConnection", "_OBJC_CLASS_$_MRProtocolMessage",
	"_OBJC_CLASS_$_MRProtocolMessageLogger", "_OBJC_CLASS_$_MRProtocolMessageOptions", "_OBJC_CLASS_$_MRRapportTransport",
	"_OBJC_CLASS_$_MRRapportTransportConnection", "_OBJC_CLASS_$_MRRateLimiter", "_OBJC_CLASS_$_MRRegisterForGameControllerEventsMessage",
	"_OBJC_CLASS_$_MRRegisterGameControllerMessage", "_OBJC_CLASS_$_MRRegisterGameControllerResponseMessage", "_OBJC_CLASS_$_MRRegisterHIDDeviceMessage",
	"_OBJC_CLASS_$_MRRegisterHIDDeviceResultMessage", "_OBJC_CLASS_$_MRRegisterVoiceInputDeviceMessage",
	"_OBJC_CLASS_$_MRRegisterVoiceInputDeviceResponseMessage", "_OBJC_CLASS_$_MRRelevantRouteDetector", "_OBJC_CLASS_$_MRRemoteArtwork",
	"_OBJC_CLASS_$_MRRemoteTextInputMessage", "_OBJC_CLASS_$_MRRemoveClientMessage", "_OBJC_CLASS_$_MRRemoveFromParentGroupMessage",
	"_OBJC_CLASS_$_MRRemovePlayerMessage", "_OBJC_CLASS_$_MRRemoveSyncedEndpointsMessage", "_OBJC_CLASS_$_MRRemoveSyncedOutputDevicesMessage",
	"_OBJC_CLASS_$_MRRequestDetails", "_OBJC_CLASS_$_MRRequestGroupSessionMessage", "_OBJC_CLASS_$_MRResultReason",
	"_OBJC_CLASS_$_MRRollingWindowActivityTracker", "_OBJC_CLASS_$_MRRouteBannerRequest", "_OBJC_CLASS_$_MRScreenMirroringObserver",
	"_OBJC_CLASS_$_MRSendButtonEventMessage", "_OBJC_CLASS_$_MRSendCommandHandlerDialog", "_OBJC_CLASS_$_MRSendCommandHandlerDialogAction",
	"_OBJC_CLASS_$_MRSendCommandHandlerEvent", "_OBJC_CLASS_$_MRSendCommandMessage", "_OBJC_CLASS_$_MRSendCommandResultMessage",
	"_OBJC_CLASS_$_MRSendCommandResultStatus", "_OBJC_CLASS_$_MRSendLyricsEventMessage", "_OBJC_CLASS_$_MRSendPackedVirtualTouchEventMessage",
	"_OBJC_CLASS_$_MRSendVirtualTouchEventMessage", "_OBJC_CLASS_$_MRSendVoiceInputMessage", "_OBJC_CLASS_$_MRSetArtworkMessage",
	"_OBJC_CLASS_$_MRSetConnectionStateMessage", "_OBJC_CLASS_$_MRSetConversationDetectionEnabledMessage",
	"_OBJC_CLASS_$_MRSetDefaultSupportedCommandsMessage", "_OBJC_CLASS_$_MRSetDiscoveryModeMessage", "_OBJC_CLASS_$_MRSetHiliteModeMessage",
	"_OBJC_CLASS_$_MRSetListeningModeMessage", "_OBJC_CLASS_$_MRSetNowPlayingClientMessage", "_OBJC_CLASS_$_MRSetNowPlayingPlayerMessage",
	"_OBJC_CLASS_$_MRSetReadyStateMessage", "_OBJC_CLASS_$_MRSetRecordingStateMessage", "_OBJC_CLASS_$_MRSetStateMessage",
	"_OBJC_CLASS_$_MRSetVolumeMessage", "_OBJC_CLASS_$_MRSharedSettings", "_OBJC_CLASS_$_MRStaticRouteBannerRequest",
	"_OBJC_CLASS_$_MRStreamTransportConnection", "_OBJC_CLASS_$_MRSupportedProtocolMessages", "_OBJC_CLASS_$_MRSuspendDisconnectionPauseConfiguration",
	"_OBJC_CLASS_$_MRSyncOutputDevicesMessage", "_OBJC_CLASS_$_MRSystemMediaBundles", "_OBJC_CLASS_$_MRTextEditingAttributes",
	"_OBJC_CLASS_$_MRTextEditingSession", "_OBJC_CLASS_$_MRTextInputMessage", "_OBJC_CLASS_$_MRTimer", "_OBJC_CLASS_$_MRTransactionDestination",
	"_OBJC_CLASS_$_MRTransactionMessage", "_OBJC_CLASS_$_MRTransactionPacket", "_OBJC_CLASS_$_MRTransactionPacketizer",
	"_OBJC_CLASS_$_MRTransactionSource", "_OBJC_CLASS_$_MRTranscriptAlignment", "_OBJC_CLASS_$_MRUIControllerProvider",
	"_OBJC_CLASS_$_MRUnregisterGameControllerMessage", "_OBJC_CLASS_$_MRUpdateActiveSystemEndpointMessage",
	"_OBJC_CLASS_$_MRUpdateActiveSystemEndpointRequest", "_OBJC_CLASS_$_MRUpdateActiveSystemEndpointResponse", "_OBJC_CLASS_$_MRUpdateClientMessage",
	"_OBJC_CLASS_$_MRUpdateContentItemArtworkMessage", "_OBJC_CLASS_$_MRUpdateContentItemMessage", "_OBJC_CLASS_$_MRUpdatePlayerMessage",
	"_OBJC_CLASS_$_MRUpdateSyncedEndpointsMessage", "_OBJC_CLASS_$_MRUserIdentity", "_OBJC_CLASS_$_MRUserSettings",
	"_OBJC_CLASS_$_MRV1NowPlayingController", "_OBJC_CLASS_$_MRV2NowPlayingController", "_OBJC_CLASS_$_MRV3NowPlayingController",
	"_OBJC_CLASS_$_MRVirtualOutputContext", "_OBJC_CLASS_$_MRVirtualVoiceInputDevice", "_OBJC_CLASS_$_MRVirtualVoiceInputDeviceDescriptor",
	"_OBJC_CLASS_$_MRVolumeControlCapabilitiesDidChangeMessage", "_OBJC_CLASS_$_MRVolumeDidChangeMessage", "_OBJC_CLASS_$_MRVolumeHUDPresentationRequest",
	"_OBJC_CLASS_$_MRVolumeMutedDidChangeMessage", "_OBJC_CLASS_$_MRWakeDeviceMessage", "_OBJC_CLASS_$_MRWeakProxy", "_OBJC_CLASS_$_MRXPCConnection",
	"_OBJC_CLASS_$__MRAVAirPlaySecuritySettingsProtobuf", "_OBJC_CLASS_$__MRAVEndpointDescriptorProtobuf",
	"_OBJC_CLASS_$__MRAVModifyOutputContextRequestProtobuf", "_OBJC_CLASS_$__MRAVOutputDeviceDescriptorProtobuf",
	"_OBJC_CLASS_$__MRAVOutputDeviceSourceInfoProtobuf", "_OBJC_CLASS_$__MRAVRouteQueryProtobuf", "_OBJC_CLASS_$__MRAdjustVolumeMessageProtobuf",
	"_OBJC_CLASS_$__MRAirPlayLeaderInfoProtobuf", "_OBJC_CLASS_$__MRAnimatedArtworkProtobuf", "_OBJC_CLASS_$__MRApplicationConnectionContextProtobuf",
	"_OBJC_CLASS_$__MRApplicationConnectionMessageHeaderProtobuf", "_OBJC_CLASS_$__MRApplicationConnectionMessageProtobuf",
	"_OBJC_CLASS_$__MRApplicationConnectionProtocolMessageProtobuf", "_OBJC_CLASS_$__MRApplicationConnectionRequestInfoProtobuf",
	"_OBJC_CLASS_$__MRAudioBufferProtobuf", "_OBJC_CLASS_$__MRAudioDataBlockProtobuf", "_OBJC_CLASS_$__MRAudioFadeMessageProtobuf",
	"_OBJC_CLASS_$__MRAudioFadeResponseMessageProtobuf", "_OBJC_CLASS_$__MRAudioFormatProtobuf", "_OBJC_CLASS_$__MRAudioFormatSettingsProtobuf",
	"_OBJC_CLASS_$__MRAudioRouteProtobuf", "_OBJC_CLASS_$__MRAudioStreamPacketDescriptionProtobuf", "_OBJC_CLASS_$__MRAudioTimeProtobuf",
	"_OBJC_CLASS_$__MRClientUpdatesConfigurationProtobuf", "_OBJC_CLASS_$__MRColorProtobuf", "_OBJC_CLASS_$__MRCommandInfoProtobuf",
	"_OBJC_CLASS_$__MRCommandOptionsProtobuf", "_OBJC_CLASS_$__MRConfigureConnectionMessageProtobuf", "_OBJC_CLASS_$__MRContentItemMetadataProtobuf",
	"_OBJC_CLASS_$__MRContentItemProtobuf", "_OBJC_CLASS_$__MRCreateApplicationConnectionMessageProtobuf",
	"_OBJC_CLASS_$__MRCreateHostedEndpointRequestProtobuf", "_OBJC_CLASS_$__MRCreateHostedEndpointResponseProtobuf",
	"_OBJC_CLASS_$__MRCryptoPairingMessageProtobuf", "_OBJC_CLASS_$__MRDataArtworkProtobuf", "_OBJC_CLASS_$__MRDestinationProtobuf",
	"_OBJC_CLASS_$__MRDeviceInfoMessageProtobuf", "_OBJC_CLASS_$__MRDiagnosticProtobuf", "_OBJC_CLASS_$__MRDictionaryProtobuf",
	"_OBJC_CLASS_$__MRDiscoverySessionConfigurationProtobuf", "_OBJC_CLASS_$__MRDiscoveryUpdateEndpointsProtobufMessage",
	"_OBJC_CLASS_$__MRDiscoveryUpdateOutputDevicesProtobufMessage", "_OBJC_CLASS_$__MRErrorProtobuf",
	"_OBJC_CLASS_$__MRGameControllerAccelerationProtobuf", "_OBJC_CLASS_$__MRGameControllerButtonsProtobuf",
	"_OBJC_CLASS_$__MRGameControllerDigitizerProtobuf", "_OBJC_CLASS_$__MRGameControllerMessageProtobuf", "_OBJC_CLASS_$__MRGameControllerMotionProtobuf",
	"_OBJC_CLASS_$__MRGameControllerPropertiesMessageProtobuf", "_OBJC_CLASS_$__MRGameControllerPropertiesProtobuf",
	"_OBJC_CLASS_$__MRGenericMessageProtobuf", "_OBJC_CLASS_$__MRGetKeyboardSessionProtobuf", "_OBJC_CLASS_$__MRGetRemoteTextInputSessionProtobuf",
	"_OBJC_CLASS_$__MRGetStateMessageProtobuf", "_OBJC_CLASS_$__MRGetVoiceInputDevicesMessageProtobuf",
	"_OBJC_CLASS_$__MRGetVoiceInputDevicesResponseMessageProtobuf", "_OBJC_CLASS_$__MRGetVolumeControlCapabilitiesMessageProtobuf",
	"_OBJC_CLASS_$__MRGetVolumeControlCapabilitiesResultMessageProtobuf", "_OBJC_CLASS_$__MRGetVolumeMessageProtobuf",
	"_OBJC_CLASS_$__MRGetVolumeMutedMessageProtobuf", "_OBJC_CLASS_$__MRGetVolumeMutedResultMessageProtobuf",
	"_OBJC_CLASS_$__MRGetVolumeResultMessageProtobuf", "_OBJC_CLASS_$__MRGroupSessionErrorReplyMessageProtobuf",
	"_OBJC_CLASS_$__MRGroupSessionFastSyncMessageProtobuf", "_OBJC_CLASS_$__MRGroupSessionIdentityShareMessageProtobuf",
	"_OBJC_CLASS_$__MRGroupSessionIdentityShareReplyMessageProtobuf", "_OBJC_CLASS_$__MRGroupSessionInfoProtobuf",
	"_OBJC_CLASS_$__MRGroupSessionJoinRequestProtobuf", "_OBJC_CLASS_$__MRGroupSessionJoinResponseMessageProtobuf",
	"_OBJC_CLASS_$__MRGroupSessionJoinResponseProtobuf", "_OBJC_CLASS_$__MRGroupSessionLeaderDiscoveryMessageProtobuf",
	"_OBJC_CLASS_$__MRGroupSessionMemberSyncMessageProtobuf", "_OBJC_CLASS_$__MRGroupSessionParticipantProtobuf",
	"_OBJC_CLASS_$__MRGroupSessionRemoveRequestProtobuf", "_OBJC_CLASS_$__MRGroupSessionTokenProtobuf",
	"_OBJC_CLASS_$__MRGroupTopologyModificationRequestProtobuf", "_OBJC_CLASS_$__MRKeyValuePairProtobuf", "_OBJC_CLASS_$__MRKeyboardMessageProtobuf",
	"_OBJC_CLASS_$__MRLanguageOptionGroupProtobuf", "_OBJC_CLASS_$__MRLanguageOptionProtobuf", "_OBJC_CLASS_$__MRLyricsEventProtobuf",
	"_OBJC_CLASS_$__MRLyricsItemProtobuf", "_OBJC_CLASS_$__MRLyricsTokenProtobuf", "_OBJC_CLASS_$__MRMRNowPlayingAudioFormatContentInfoProtobuf",
	"_OBJC_CLASS_$__MRMediaRemoteMessageProtobuf", "_OBJC_CLASS_$__MRMicrophoneConnectionRequestMessageProtobuf",
	"_OBJC_CLASS_$__MRMicrophoneConnectionResponseMessageProtobuf", "_OBJC_CLASS_$__MRMusicHandoffEventProtobuf",
	"_OBJC_CLASS_$__MRMusicHandoffSessionProtobuf", "_OBJC_CLASS_$__MRNotificationMessageProtobuf", "_OBJC_CLASS_$__MRNowPlayingClientProtobuf",
	"_OBJC_CLASS_$__MRNowPlayingInfoProtobuf", "_OBJC_CLASS_$__MRNowPlayingPlayerPathProtobuf", "_OBJC_CLASS_$__MRNowPlayingPlayerProtobuf",
	"_OBJC_CLASS_$__MROriginClientPropertiesMessageProtobuf", "_OBJC_CLASS_$__MROriginProtobuf", "_OBJC_CLASS_$__MRPlaybackQueueCapabilitiesProtobuf",
	"_OBJC_CLASS_$__MRPlaybackQueueContextProtobuf", "_OBJC_CLASS_$__MRPlaybackQueueParticipantProtobuf", "_OBJC_CLASS_$__MRPlaybackQueueProtobuf",
	"_OBJC_CLASS_$__MRPlaybackQueueRequestProtobuf", "_OBJC_CLASS_$__MRPlaybackSessionMigrateBeginMessageProtobuf",
	"_OBJC_CLASS_$__MRPlaybackSessionMigrateEndMessageProtobuf", "_OBJC_CLASS_$__MRPlaybackSessionMigratePostMessageProtobuf",
	"_OBJC_CLASS_$__MRPlaybackSessionMigrateRequestEventProtobuf", "_OBJC_CLASS_$__MRPlaybackSessionMigrateRequestMessageProtobuf",
	"_OBJC_CLASS_$__MRPlaybackSessionMigrateRequestProtobuf", "_OBJC_CLASS_$__MRPlaybackSessionMigrateResponseMessageProtobuf",
	"_OBJC_CLASS_$__MRPlaybackSessionProtobuf", "_OBJC_CLASS_$__MRPlaybackSessionRequestMessageProtobuf",
	"_OBJC_CLASS_$__MRPlaybackSessionRequestProtobuf", "_OBJC_CLASS_$__MRPlaybackSessionResponseMessageProtobuf",
	"_OBJC_CLASS_$__MRPlayerClientParticipantsUpdateMessageProtobuf", "_OBJC_CLASS_$__MRPlayerClientPropertiesMessageProtobuf",
	"_OBJC_CLASS_$__MRPreloadedPlaybackSessionInfo", "_OBJC_CLASS_$__MRPresentRouteAuthorizationStatusMessageProtobuf",
	"_OBJC_CLASS_$__MRPromptForRouteAuthorizationMessageProtobuf", "_OBJC_CLASS_$__MRPromptForRouteAuthorizationResponseMessageProtobuf",
	"_OBJC_CLASS_$__MRReceivedCommandAppOptionsProtobuf", "_OBJC_CLASS_$__MRReceivedCommandProtobuf",
	"_OBJC_CLASS_$__MRRegisterForGameControllerEventsMessageProtobuf", "_OBJC_CLASS_$__MRRegisterGameControllerMessageProtobuf",
	"_OBJC_CLASS_$__MRRegisterGameControllerResponseMessageProtobuf", "_OBJC_CLASS_$__MRRegisterHIDDeviceMessageProtobuf",
	"_OBJC_CLASS_$__MRRegisterHIDDeviceResultMessageProtobuf", "_OBJC_CLASS_$__MRRegisterVoiceInputDeviceMessageProtobuf",
	"_OBJC_CLASS_$__MRRegisterVoiceInputDeviceResponseMessageProtobuf", "_OBJC_CLASS_$__MRRemoteArtworkProtobuf",
	"_OBJC_CLASS_$__MRRemoteTextInputMessageProtobuf", "_OBJC_CLASS_$__MRRemoveClientMessageProtobuf", "_OBJC_CLASS_$__MRRemoveEndpointsMessageProtobuf",
	"_OBJC_CLASS_$__MRRemoveOutputDevicesMessageProtobuf", "_OBJC_CLASS_$__MRRemovePlayerMessageProtobuf", "_OBJC_CLASS_$__MRRequestDetailsProtobuf",
	"_OBJC_CLASS_$__MRRequestGroupSessionMessageProtobuf", "_OBJC_CLASS_$__MRSendButtonEventMessageProtobuf",
	"_OBJC_CLASS_$__MRSendCommandMessageProtobuf", "_OBJC_CLASS_$__MRSendCommandResultHandlerDialogActionProtobuf",
	"_OBJC_CLASS_$__MRSendCommandResultHandlerDialogProtobuf", "_OBJC_CLASS_$__MRSendCommandResultMessageProtobuf",
	"_OBJC_CLASS_$__MRSendCommandResultProtobuf", "_OBJC_CLASS_$__MRSendCommandResultStatusProtobuf", "_OBJC_CLASS_$__MRSendHIDEventMessageProtobuf",
	"_OBJC_CLASS_$__MRSendHIDReportMessageProtobuf", "_OBJC_CLASS_$__MRSendLyricsEventMessageProtobuf",
	"_OBJC_CLASS_$__MRSendPackedVirtualTouchEventMessageProtobuf", "_OBJC_CLASS_$__MRSendVirtualTouchEventMessageProtobuf",
	"_OBJC_CLASS_$__MRSendVoiceInputMessageProtobuf", "_OBJC_CLASS_$__MRSetArtworkMessageProtobuf", "_OBJC_CLASS_$__MRSetConnectionStateMessageProtobuf",
	"_OBJC_CLASS_$__MRSetConversationDetectionEnabledMessageProtobuf", "_OBJC_CLASS_$__MRSetDiscoveryModeProtobufMessage",
	"_OBJC_CLASS_$__MRSetHiliteModeMessageProtobuf", "_OBJC_CLASS_$__MRSetListeningModeMessageProtobuf",
	"_OBJC_CLASS_$__MRSetNowPlayingClientMessageProtobuf", "_OBJC_CLASS_$__MRSetNowPlayingPlayerMessageProtobuf",
	"_OBJC_CLASS_$__MRSetReadyStateMessageProtobuf", "_OBJC_CLASS_$__MRSetRecordingStateMessageProtobuf", "_OBJC_CLASS_$__MRSetStateMessageProtobuf",
	"_OBJC_CLASS_$__MRSetVolumeMessageProtobuf", "_OBJC_CLASS_$__MRSetVolumeMutedMessageProtobuf", "_OBJC_CLASS_$__MRSupportedCommandsProtobuf",
	"_OBJC_CLASS_$__MRSystemPlaybackCustomDataQueueProtobuf", "_OBJC_CLASS_$__MRSystemPlaybackGenericTracklistQueueProtobuf",
	"_OBJC_CLASS_$__MRSystemPlaybackQueueProtobuf", "_OBJC_CLASS_$__MRTextEditingAttributesProtobuf", "_OBJC_CLASS_$__MRTextInputMessageProtobuf",
	"_OBJC_CLASS_$__MRTextInputTraitsProtobuf", "_OBJC_CLASS_$__MRTransactionKeyProtobuf", "_OBJC_CLASS_$__MRTransactionMessageProtobuf",
	"_OBJC_CLASS_$__MRTransactionPacketProtobuf", "_OBJC_CLASS_$__MRTransactionPacketsProtobuf", "_OBJC_CLASS_$__MRTranscriptAlignmentProtobuf",
	"_OBJC_CLASS_$__MRUnregisterGameControllerMessageProtobuf", "_OBJC_CLASS_$__MRUpdateActiveSystemEndpointMessageProtobuf",
	"_OBJC_CLASS_$__MRUpdateActiveSystemEndpointRequestProtobuf", "_OBJC_CLASS_$__MRUpdateClientMessageProtobuf",
	"_OBJC_CLASS_$__MRUpdateContentItemArtworkMessageProtobuf", "_OBJC_CLASS_$__MRUpdateContentItemMessageProtobuf",
	"_OBJC_CLASS_$__MRUpdateEndpointsMessageProtobuf", "_OBJC_CLASS_$__MRUpdateOutputDevicesMessageProtobuf",
	"_OBJC_CLASS_$__MRUpdatePlayerMessageProtobuf", "_OBJC_CLASS_$__MRUserIdentityProtobuf", "_OBJC_CLASS_$__MRValueProtobuf",
	"_OBJC_CLASS_$__MRVideoThumbnailProtobuf", "_OBJC_CLASS_$__MRVideoThumbnailRequestProtobuf", "_OBJC_CLASS_$__MRVirtualTouchDeviceDescriptorProtobuf",
	"_OBJC_CLASS_$__MRVirtualTouchEventProtobuf", "_OBJC_CLASS_$__MRVoiceInputDevice", "_OBJC_CLASS_$__MRVoiceInputDeviceDescriptorProtobuf",
	"_OBJC_CLASS_$__MRVolumeControlAvailabilityProtobuf", "_OBJC_CLASS_$__MRVolumeControlCapabilitiesDidChangeMessageProtobuf",
	"_OBJC_CLASS_$__MRVolumeDidChangeMessageProtobuf", "_OBJC_CLASS_$__MRVolumeMutedDidChangeMessageProtobuf",
	"_OBJC_CLASS_$__MRWakeDeviceMessageProtobuf", "_OBJC_METACLASS_$_MRAVClusterController", "_OBJC_METACLASS_$_MRAVConcreteOutputContext",
	"_OBJC_METACLASS_$_MRAVConcreteOutputDevice", "_OBJC_METACLASS_$_MRAVConcreteOutputDeviceDescriptionImpl",
	"_OBJC_METACLASS_$_MRAVConcreteRoutingDiscoverySession", "_OBJC_METACLASS_$_MRAVDiscoverySessionHelper", "_OBJC_METACLASS_$_MRAVDistantEndpoint",
	"_OBJC_METACLASS_$_MRAVDistantExternalDeviceFactory", "_OBJC_METACLASS_$_MRAVDistantOutputDevice",
	"_OBJC_METACLASS_$_MRAVDistantOutputDeviceDescriptionImpl", "_OBJC_METACLASS_$_MRAVDistantRoutingDiscoverySession", "_OBJC_METACLASS_$_MRAVEndpoint",
	"_OBJC_METACLASS_$_MRAVEndpointObserver", "_OBJC_METACLASS_$_MRAVLightweightReconnaissanceSession", "_OBJC_METACLASS_$_MRAVLocalEndpoint",
	"_OBJC_METACLASS_$_MRAVOutputContext", "_OBJC_METACLASS_$_MRAVOutputContextEndpoint", "_OBJC_METACLASS_$_MRAVOutputContextModification",
	"_OBJC_METACLASS_$_MRAVOutputDevice", "_OBJC_METACLASS_$_MRAVOutputDeviceDescription", "_OBJC_METACLASS_$_MRAVOutputDeviceSourceInfo",
	"_OBJC_METACLASS_$_MRAVOutputDeviceSymbolProvider", "_OBJC_METACLASS_$_MRAVOutputDeviceTransport", "_OBJC_METACLASS_$_MRAVReconnaissanceSession",
	"_OBJC_METACLASS_$_MRAVRoomOutputDevice", "_OBJC_METACLASS_$_MRAVRoutingDiscoverySession",
	"_OBJC_METACLASS_$_MRAVRoutingDiscoverySessionConfiguration", "_OBJC_METACLASS_$_MRAVRoutingDiscoverySessionOperation",
	"_OBJC_METACLASS_$_MRAVRoutingDiscoverySessionOperationReport", "_OBJC_METACLASS_$_MRAVRoutingDiscoverySessionWrapper",
	"_OBJC_METACLASS_$_MRAVVirtualOutputDevice", "_OBJC_METACLASS_$_MRAVXPCPipeTransport", "_OBJC_METACLASS_$_MRActiveRoutesObserver",
	"_OBJC_METACLASS_$_MRActiveSystemEndpointAssertion", "_OBJC_METACLASS_$_MRAdjustVolumeMessage", "_OBJC_METACLASS_$_MRAirPlayTransportConnection",
	"_OBJC_METACLASS_$_MRAnimatedArtwork", "_OBJC_METACLASS_$_MRApplicationActivity", "_OBJC_METACLASS_$_MRApplicationConnection",
	"_OBJC_METACLASS_$_MRApplicationConnectionContext", "_OBJC_METACLASS_$_MRApplicationConnectionListener",
	"_OBJC_METACLASS_$_MRApplicationConnectionMessage", "_OBJC_METACLASS_$_MRApplicationConnectionMessageHeader",
	"_OBJC_METACLASS_$_MRApplicationConnectionProtocolMessage", "_OBJC_METACLASS_$_MRApplicationConnectionRequestInfo", "_OBJC_METACLASS_$_MRArtwork",
	"_OBJC_METACLASS_$_MRAudioBuffer", "_OBJC_METACLASS_$_MRAudioFadeMessage", "_OBJC_METACLASS_$_MRAudioFadeResponseMessage",
	"_OBJC_METACLASS_$_MRBannerCenter", "_OBJC_METACLASS_$_MRBaseBannerRequest", "_OBJC_METACLASS_$_MRBlockGuard", "_OBJC_METACLASS_$_MRCBProductInfo",
	"_OBJC_METACLASS_$_MRClient", "_OBJC_METACLASS_$_MRClientUpdatesConfigMessage", "_OBJC_METACLASS_$_MRCodableGroupSessionParticipant",
	"_OBJC_METACLASS_$_MRColorComponents", "_OBJC_METACLASS_$_MRCommandInfo", "_OBJC_METACLASS_$_MRCommandResult",
	"_OBJC_METACLASS_$_MRCompanionLinkClient", "_OBJC_METACLASS_$_MRCompositeMessage", "_OBJC_METACLASS_$_MRConcreteEndpoint",
	"_OBJC_METACLASS_$_MRConfigureConnectionMessage", "_OBJC_METACLASS_$_MRConfigureConnectionServiceMessage", "_OBJC_METACLASS_$_MRContentItem",
	"_OBJC_METACLASS_$_MRContentItemMetadata", "_OBJC_METACLASS_$_MRContentItemMetadataAudioFormat", "_OBJC_METACLASS_$_MRContentItemMetadataAudioRoute",
	"_OBJC_METACLASS_$_MRCoreUtilsPairingSession", "_OBJC_METACLASS_$_MRCoreUtilsSystemPairingSession",
	"_OBJC_METACLASS_$_MRCreateApplicationConnectionMessage", "_OBJC_METACLASS_$_MRCreateHostedEndpointRequestMessage",
	"_OBJC_METACLASS_$_MRCreateHostedEndpointResponseMessage", "_OBJC_METACLASS_$_MRCriticalSectionCoordinator",
	"_OBJC_METACLASS_$_MRCriticalSectionMonitor", "_OBJC_METACLASS_$_MRCriticalSectionToken", "_OBJC_METACLASS_$_MRCryptoPairingIdentity",
	"_OBJC_METACLASS_$_MRCryptoPairingMessage", "_OBJC_METACLASS_$_MRCryptoPairingSession", "_OBJC_METACLASS_$_MRCryptoPairingSessionBlockDelegate",
	"_OBJC_METACLASS_$_MRDataArtwork", "_OBJC_METACLASS_$_MRDestination", "_OBJC_METACLASS_$_MRDestinationResolver",
	"_OBJC_METACLASS_$_MRDestinationResolverDependencies", "_OBJC_METACLASS_$_MRDeviceIdentifierSymbolProvider", "_OBJC_METACLASS_$_MRDeviceInfo",
	"_OBJC_METACLASS_$_MRDeviceInfoMessage", "_OBJC_METACLASS_$_MRDeviceInfoOutputDevice", "_OBJC_METACLASS_$_MRDeviceInfoRequest",
	"_OBJC_METACLASS_$_MRDeviceInfoUpdateMessage", "_OBJC_METACLASS_$_MRDiscoveredGroupSession", "_OBJC_METACLASS_$_MRDiscoveryUpdateEndpointsMessage",
	"_OBJC_METACLASS_$_MRDiscoveryUpdateOutputDevicesMessage", "_OBJC_METACLASS_$_MRDistantExternalDevice", "_OBJC_METACLASS_$_MREmulatedGameController",
	"_OBJC_METACLASS_$_MRExpanseManager", "_OBJC_METACLASS_$_MRExternalClientConnection", "_OBJC_METACLASS_$_MRExternalDevice",
	"_OBJC_METACLASS_$_MRExternalDeviceConnectionDetails", "_OBJC_METACLASS_$_MRExternalDevicePairingSession",
	"_OBJC_METACLASS_$_MRExternalDeviceTransport", "_OBJC_METACLASS_$_MRExternalDeviceTransportConnection",
	"_OBJC_METACLASS_$_MRExternalDeviceTransportConnectionHandle", "_OBJC_METACLASS_$_MRExternalJSONClientConnection",
	"_OBJC_METACLASS_$_MRExternalOutputContextDataSource", "_OBJC_METACLASS_$_MRGameControllerMessage",
	"_OBJC_METACLASS_$_MRGameControllerPropertiesMessage", "_OBJC_METACLASS_$_MRGenericMessage", "_OBJC_METACLASS_$_MRGetKeyboardSessionMessage",
	"_OBJC_METACLASS_$_MRGetRemoteTextInputSessionMessage", "_OBJC_METACLASS_$_MRGetVoiceInputDevicesMessage",
	"_OBJC_METACLASS_$_MRGetVoiceInputDevicesResponseMessage", "_OBJC_METACLASS_$_MRGetVolumeControlCapabilitiesMessage",
	"_OBJC_METACLASS_$_MRGetVolumeControlCapabilitiesResultMessage", "_OBJC_METACLASS_$_MRGetVolumeMessage", "_OBJC_METACLASS_$_MRGetVolumeMutedMessage",
	"_OBJC_METACLASS_$_MRGetVolumeMutedResultMessage", "_OBJC_METACLASS_$_MRGetVolumeResultMessage", "_OBJC_METACLASS_$_MRGroupComposition",
	"_OBJC_METACLASS_$_MRGroupSessionAssertion", "_OBJC_METACLASS_$_MRGroupSessionBannerRequest", "_OBJC_METACLASS_$_MRGroupSessionDiscovery",
	"_OBJC_METACLASS_$_MRGroupSessionEligibilityMonitor", "_OBJC_METACLASS_$_MRGroupSessionEligibilityStatus",
	"_OBJC_METACLASS_$_MRGroupSessionHandoffCoordinator", "_OBJC_METACLASS_$_MRGroupSessionHandoffDevice", "_OBJC_METACLASS_$_MRGroupSessionHostInfo",
	"_OBJC_METACLASS_$_MRGroupSessionInfo", "_OBJC_METACLASS_$_MRGroupSessionToken", "_OBJC_METACLASS_$_MRGroupSymbolProvider",
	"_OBJC_METACLASS_$_MRGroupTopologyModificationRequest", "_OBJC_METACLASS_$_MRHeadphonesRouteDetectorDataSource",
	"_OBJC_METACLASS_$_MRIDSClientConnection", "_OBJC_METACLASS_$_MRIDSCompanionConnection", "_OBJC_METACLASS_$_MRIDSCompanionMessage",
	"_OBJC_METACLASS_$_MRIDSCompanionTransport", "_OBJC_METACLASS_$_MRIDSCompanionTransportConnection", "_OBJC_METACLASS_$_MRIRNode",
	"_OBJC_METACLASS_$_MRIRRoute", "_OBJC_METACLASS_$_MRImageUtilities", "_OBJC_METACLASS_$_MRInvalidateApplicationConnectionMessage",
	"_OBJC_METACLASS_$_MRKeyboardMessage", "_OBJC_METACLASS_$_MRLanguageOption", "_OBJC_METACLASS_$_MRLanguageOptionGroup",
	"_OBJC_METACLASS_$_MRLazyProxy", "_OBJC_METACLASS_$_MRLegacyController", "_OBJC_METACLASS_$_MRLegacySendHIDEventMessage",
	"_OBJC_METACLASS_$_MRLegacyVolumeControlCapabilitiesDidChangeMessage", "_OBJC_METACLASS_$_MRLocalVolumeHUDPresentationRequest",
	"_OBJC_METACLASS_$_MRLogBuffer", "_OBJC_METACLASS_$_MRMediaControls", "_OBJC_METACLASS_$_MRMediaControlsConfiguration",
	"_OBJC_METACLASS_$_MRMediaControlsCustomRow", "_OBJC_METACLASS_$_MRMediaRemoteService", "_OBJC_METACLASS_$_MRMediaRemoteServiceClient",
	"_OBJC_METACLASS_$_MRMediaUserState", "_OBJC_METACLASS_$_MRMicrophoneConnectionRequestMessage",
	"_OBJC_METACLASS_$_MRMicrophoneConnectionResponseMessage", "_OBJC_METACLASS_$_MRModifyOutputContextRequestMessage",
	"_OBJC_METACLASS_$_MRMusicHandoffEvent", "_OBJC_METACLASS_$_MRMusicHandoffSession", "_OBJC_METACLASS_$_MRMutableApplicationActivity",
	"_OBJC_METACLASS_$_MRMutableTextEditingAttributes", "_OBJC_METACLASS_$_MRMutableTextEditingSession",
	"_OBJC_METACLASS_$_MRMutableVirtualVoiceInputDeviceDescriptor", "_OBJC_METACLASS_$_MRMuteVolumeMessage", "_OBJC_METACLASS_$_MRNotificationClient",
	"_OBJC_METACLASS_$_MRNotificationMessage", "_OBJC_METACLASS_$_MRNotificationServiceClient", "_OBJC_METACLASS_$_MRNowPlayingAnimatedArtwork",
	"_OBJC_METACLASS_$_MRNowPlayingArtwork", "_OBJC_METACLASS_$_MRNowPlayingArtworkImage", "_OBJC_METACLASS_$_MRNowPlayingAudioFormatApplication",
	"_OBJC_METACLASS_$_MRNowPlayingAudioFormatContentInfo", "_OBJC_METACLASS_$_MRNowPlayingAudioFormatController", "_OBJC_METACLASS_$_MRNowPlayingClient",
	"_OBJC_METACLASS_$_MRNowPlayingClientRequests", "_OBJC_METACLASS_$_MRNowPlayingController", "_OBJC_METACLASS_$_MRNowPlayingControllerConfiguration",
	"_OBJC_METACLASS_$_MRNowPlayingControllerDestination", "_OBJC_METACLASS_$_MRNowPlayingControllerHelper", "_OBJC_METACLASS_$_MRNowPlayingOriginClient",
	"_OBJC_METACLASS_$_MRNowPlayingOriginClientManager", "_OBJC_METACLASS_$_MRNowPlayingOriginClientRequests",
	"_OBJC_METACLASS_$_MRNowPlayingPlayerClient", "_OBJC_METACLASS_$_MRNowPlayingPlayerResponse", "_OBJC_METACLASS_$_MRNowPlayingRequest",
	"_OBJC_METACLASS_$_MRNowPlayingState", "_OBJC_METACLASS_$_MROSTransaction", "_OBJC_METACLASS_$_MROrigin",
	"_OBJC_METACLASS_$_MROriginClientPropertiesMessage", "_OBJC_METACLASS_$_MROutputContextController", "_OBJC_METACLASS_$_MROutputContextDataSource",
	"_OBJC_METACLASS_$_MRPasscodeCredentials", "_OBJC_METACLASS_$_MRPersistentTimer", "_OBJC_METACLASS_$_MRPlaybackQueue",
	"_OBJC_METACLASS_$_MRPlaybackQueueClient", "_OBJC_METACLASS_$_MRPlaybackQueueParticipant", "_OBJC_METACLASS_$_MRPlaybackQueueParticipantRequest",
	"_OBJC_METACLASS_$_MRPlaybackQueueRequest", "_OBJC_METACLASS_$_MRPlaybackQueueRequestMessage",
	"_OBJC_METACLASS_$_MRPlaybackQueueSubscriptionController", "_OBJC_METACLASS_$_MRPlaybackSession",
	"_OBJC_METACLASS_$_MRPlaybackSessionMigrateBeginMessage", "_OBJC_METACLASS_$_MRPlaybackSessionMigrateEndMessage",
	"_OBJC_METACLASS_$_MRPlaybackSessionMigratePostMessage", "_OBJC_METACLASS_$_MRPlaybackSessionMigrateRequest",
	"_OBJC_METACLASS_$_MRPlaybackSessionMigrateRequestMessage", "_OBJC_METACLASS_$_MRPlaybackSessionMigrateResponseMessage",
	"_OBJC_METACLASS_$_MRPlaybackSessionRequest", "_OBJC_METACLASS_$_MRPlaybackSessionRequestMessage",
	"_OBJC_METACLASS_$_MRPlaybackSessionResponseMessage", "_OBJC_METACLASS_$_MRPlayer", "_OBJC_METACLASS_$_MRPlayerClientParticipantsUpdateMessage",
	"_OBJC_METACLASS_$_MRPlayerClientPropertiesMessage", "_OBJC_METACLASS_$_MRPlayerPath", "_OBJC_METACLASS_$_MRPowerLogger",
	"_OBJC_METACLASS_$_MRPresentRouteAuthorizationStatusMessage", "_OBJC_METACLASS_$_MRPromptForRouteAuthorizationMessage",
	"_OBJC_METACLASS_$_MRPromptForRouteAuthorizationResponseMessage", "_OBJC_METACLASS_$_MRProtobufSerialization",
	"_OBJC_METACLASS_$_MRProtocolClientConnection", "_OBJC_METACLASS_$_MRProtocolMessage", "_OBJC_METACLASS_$_MRProtocolMessageLogger",
	"_OBJC_METACLASS_$_MRProtocolMessageOptions", "_OBJC_METACLASS_$_MRRapportTransport", "_OBJC_METACLASS_$_MRRapportTransportConnection",
	"_OBJC_METACLASS_$_MRRateLimiter", "_OBJC_METACLASS_$_MRRegisterForGameControllerEventsMessage", "_OBJC_METACLASS_$_MRRegisterGameControllerMessage",
	"_OBJC_METACLASS_$_MRRegisterGameControllerResponseMessage", "_OBJC_METACLASS_$_MRRegisterHIDDeviceMessage",
	"_OBJC_METACLASS_$_MRRegisterHIDDeviceResultMessage", "_OBJC_METACLASS_$_MRRegisterVoiceInputDeviceMessage",
	"_OBJC_METACLASS_$_MRRegisterVoiceInputDeviceResponseMessage", "_OBJC_METACLASS_$_MRRelevantRouteDetector", "_OBJC_METACLASS_$_MRRemoteArtwork",
	"_OBJC_METACLASS_$_MRRemoteTextInputMessage", "_OBJC_METACLASS_$_MRRemoveClientMessage", "_OBJC_METACLASS_$_MRRemoveFromParentGroupMessage",
	"_OBJC_METACLASS_$_MRRemovePlayerMessage", "_OBJC_METACLASS_$_MRRemoveSyncedEndpointsMessage", "_OBJC_METACLASS_$_MRRemoveSyncedOutputDevicesMessage",
	"_OBJC_METACLASS_$_MRRequestDetails", "_OBJC_METACLASS_$_MRRequestGroupSessionMessage", "_OBJC_METACLASS_$_MRResultReason",
	"_OBJC_METACLASS_$_MRRollingWindowActivityTracker", "_OBJC_METACLASS_$_MRRouteBannerRequest", "_OBJC_METACLASS_$_MRScreenMirroringObserver",
	"_OBJC_METACLASS_$_MRSendButtonEventMessage", "_OBJC_METACLASS_$_MRSendCommandHandlerDialog", "_OBJC_METACLASS_$_MRSendCommandHandlerDialogAction",
	"_OBJC_METACLASS_$_MRSendCommandHandlerEvent", "_OBJC_METACLASS_$_MRSendCommandMessage", "_OBJC_METACLASS_$_MRSendCommandResultMessage",
	"_OBJC_METACLASS_$_MRSendCommandResultStatus", "_OBJC_METACLASS_$_MRSendLyricsEventMessage", "_OBJC_METACLASS_$_MRSendPackedVirtualTouchEventMessage",
	"_OBJC_METACLASS_$_MRSendVirtualTouchEventMessage", "_OBJC_METACLASS_$_MRSendVoiceInputMessage", "_OBJC_METACLASS_$_MRSetArtworkMessage",
	"_OBJC_METACLASS_$_MRSetConnectionStateMessage", "_OBJC_METACLASS_$_MRSetConversationDetectionEnabledMessage",
	"_OBJC_METACLASS_$_MRSetDefaultSupportedCommandsMessage", "_OBJC_METACLASS_$_MRSetDiscoveryModeMessage", "_OBJC_METACLASS_$_MRSetHiliteModeMessage",
	"_OBJC_METACLASS_$_MRSetListeningModeMessage", "_OBJC_METACLASS_$_MRSetNowPlayingClientMessage", "_OBJC_METACLASS_$_MRSetNowPlayingPlayerMessage",
	"_OBJC_METACLASS_$_MRSetReadyStateMessage", "_OBJC_METACLASS_$_MRSetRecordingStateMessage", "_OBJC_METACLASS_$_MRSetStateMessage",
	"_OBJC_METACLASS_$_MRSetVolumeMessage", "_OBJC_METACLASS_$_MRSharedSettings", "_OBJC_METACLASS_$_MRStaticRouteBannerRequest",
	"_OBJC_METACLASS_$_MRStreamTransportConnection", "_OBJC_METACLASS_$_MRSupportedProtocolMessages",
	"_OBJC_METACLASS_$_MRSuspendDisconnectionPauseConfiguration", "_OBJC_METACLASS_$_MRSyncOutputDevicesMessage", "_OBJC_METACLASS_$_MRSystemMediaBundles",
	"_OBJC_METACLASS_$_MRTextEditingAttributes", "_OBJC_METACLASS_$_MRTextEditingSession", "_OBJC_METACLASS_$_MRTextInputMessage",
	"_OBJC_METACLASS_$_MRTimer", "_OBJC_METACLASS_$_MRTransactionDestination", "_OBJC_METACLASS_$_MRTransactionMessage",
	"_OBJC_METACLASS_$_MRTransactionPacket", "_OBJC_METACLASS_$_MRTransactionPacketizer", "_OBJC_METACLASS_$_MRTransactionSource",
	"_OBJC_METACLASS_$_MRTranscriptAlignment", "_OBJC_METACLASS_$_MRUIControllerProvider", "_OBJC_METACLASS_$_MRUnregisterGameControllerMessage",
	"_OBJC_METACLASS_$_MRUpdateActiveSystemEndpointMessage", "_OBJC_METACLASS_$_MRUpdateActiveSystemEndpointRequest",
	"_OBJC_METACLASS_$_MRUpdateActiveSystemEndpointResponse", "_OBJC_METACLASS_$_MRUpdateClientMessage",
	"_OBJC_METACLASS_$_MRUpdateContentItemArtworkMessage", "_OBJC_METACLASS_$_MRUpdateContentItemMessage", "_OBJC_METACLASS_$_MRUpdatePlayerMessage",
	"_OBJC_METACLASS_$_MRUpdateSyncedEndpointsMessage", "_OBJC_METACLASS_$_MRUserIdentity", "_OBJC_METACLASS_$_MRUserSettings",
	"_OBJC_METACLASS_$_MRV1NowPlayingController", "_OBJC_METACLASS_$_MRV2NowPlayingController", "_OBJC_METACLASS_$_MRV3NowPlayingController",
	"_OBJC_METACLASS_$_MRVirtualOutputContext", "_OBJC_METACLASS_$_MRVirtualVoiceInputDevice", "_OBJC_METACLASS_$_MRVirtualVoiceInputDeviceDescriptor",
	"_OBJC_METACLASS_$_MRVolumeControlCapabilitiesDidChangeMessage", "_OBJC_METACLASS_$_MRVolumeDidChangeMessage",
	"_OBJC_METACLASS_$_MRVolumeHUDPresentationRequest", "_OBJC_METACLASS_$_MRVolumeMutedDidChangeMessage", "_OBJC_METACLASS_$_MRWakeDeviceMessage",
	"_OBJC_METACLASS_$_MRWeakProxy", "_OBJC_METACLASS_$_MRXPCConnection", "_OBJC_METACLASS_$__MRAVAirPlaySecuritySettingsProtobuf",
	"_OBJC_METACLASS_$__MRAVEndpointDescriptorProtobuf", "_OBJC_METACLASS_$__MRAVModifyOutputContextRequestProtobuf",
	"_OBJC_METACLASS_$__MRAVOutputDeviceDescriptorProtobuf", "_OBJC_METACLASS_$__MRAVOutputDeviceSourceInfoProtobuf",
	"_OBJC_METACLASS_$__MRAVRouteQueryProtobuf", "_OBJC_METACLASS_$__MRAdjustVolumeMessageProtobuf", "_OBJC_METACLASS_$__MRAirPlayLeaderInfoProtobuf",
	"_OBJC_METACLASS_$__MRAnimatedArtworkProtobuf", "_OBJC_METACLASS_$__MRApplicationConnectionContextProtobuf",
	"_OBJC_METACLASS_$__MRApplicationConnectionMessageHeaderProtobuf", "_OBJC_METACLASS_$__MRApplicationConnectionMessageProtobuf",
	"_OBJC_METACLASS_$__MRApplicationConnectionProtocolMessageProtobuf", "_OBJC_METACLASS_$__MRApplicationConnectionRequestInfoProtobuf",
	"_OBJC_METACLASS_$__MRAudioBufferProtobuf", "_OBJC_METACLASS_$__MRAudioDataBlockProtobuf", "_OBJC_METACLASS_$__MRAudioFadeMessageProtobuf",
	"_OBJC_METACLASS_$__MRAudioFadeResponseMessageProtobuf", "_OBJC_METACLASS_$__MRAudioFormatProtobuf",
	"_OBJC_METACLASS_$__MRAudioFormatSettingsProtobuf", "_OBJC_METACLASS_$__MRAudioRouteProtobuf",
	"_OBJC_METACLASS_$__MRAudioStreamPacketDescriptionProtobuf", "_OBJC_METACLASS_$__MRAudioTimeProtobuf",
	"_OBJC_METACLASS_$__MRClientUpdatesConfigurationProtobuf", "_OBJC_METACLASS_$__MRColorProtobuf", "_OBJC_METACLASS_$__MRCommandInfoProtobuf",
	"_OBJC_METACLASS_$__MRCommandOptionsProtobuf", "_OBJC_METACLASS_$__MRConfigureConnectionMessageProtobuf",
	"_OBJC_METACLASS_$__MRContentItemMetadataProtobuf", "_OBJC_METACLASS_$__MRContentItemProtobuf",
	"_OBJC_METACLASS_$__MRCreateApplicationConnectionMessageProtobuf", "_OBJC_METACLASS_$__MRCreateHostedEndpointRequestProtobuf",
	"_OBJC_METACLASS_$__MRCreateHostedEndpointResponseProtobuf", "_OBJC_METACLASS_$__MRCryptoPairingMessageProtobuf",
	"_OBJC_METACLASS_$__MRDataArtworkProtobuf", "_OBJC_METACLASS_$__MRDestinationProtobuf", "_OBJC_METACLASS_$__MRDeviceInfoMessageProtobuf",
	"_OBJC_METACLASS_$__MRDiagnosticProtobuf", "_OBJC_METACLASS_$__MRDictionaryProtobuf", "_OBJC_METACLASS_$__MRDiscoverySessionConfigurationProtobuf",
	"_OBJC_METACLASS_$__MRDiscoveryUpdateEndpointsProtobufMessage", "_OBJC_METACLASS_$__MRDiscoveryUpdateOutputDevicesProtobufMessage",
	"_OBJC_METACLASS_$__MRErrorProtobuf", "_OBJC_METACLASS_$__MRGameControllerAccelerationProtobuf", "_OBJC_METACLASS_$__MRGameControllerButtonsProtobuf",
	"_OBJC_METACLASS_$__MRGameControllerDigitizerProtobuf", "_OBJC_METACLASS_$__MRGameControllerMessageProtobuf",
	"_OBJC_METACLASS_$__MRGameControllerMotionProtobuf", "_OBJC_METACLASS_$__MRGameControllerPropertiesMessageProtobuf",
	"_OBJC_METACLASS_$__MRGameControllerPropertiesProtobuf", "_OBJC_METACLASS_$__MRGenericMessageProtobuf",
	"_OBJC_METACLASS_$__MRGetKeyboardSessionProtobuf", "_OBJC_METACLASS_$__MRGetRemoteTextInputSessionProtobuf",
	"_OBJC_METACLASS_$__MRGetStateMessageProtobuf", "_OBJC_METACLASS_$__MRGetVoiceInputDevicesMessageProtobuf",
	"_OBJC_METACLASS_$__MRGetVoiceInputDevicesResponseMessageProtobuf", "_OBJC_METACLASS_$__MRGetVolumeControlCapabilitiesMessageProtobuf",
	"_OBJC_METACLASS_$__MRGetVolumeControlCapabilitiesResultMessageProtobuf", "_OBJC_METACLASS_$__MRGetVolumeMessageProtobuf",
	"_OBJC_METACLASS_$__MRGetVolumeMutedMessageProtobuf", "_OBJC_METACLASS_$__MRGetVolumeMutedResultMessageProtobuf",
	"_OBJC_METACLASS_$__MRGetVolumeResultMessageProtobuf", "_OBJC_METACLASS_$__MRGroupSessionErrorReplyMessageProtobuf",
	"_OBJC_METACLASS_$__MRGroupSessionFastSyncMessageProtobuf", "_OBJC_METACLASS_$__MRGroupSessionIdentityShareMessageProtobuf",
	"_OBJC_METACLASS_$__MRGroupSessionIdentityShareReplyMessageProtobuf", "_OBJC_METACLASS_$__MRGroupSessionInfoProtobuf",
	"_OBJC_METACLASS_$__MRGroupSessionJoinRequestProtobuf", "_OBJC_METACLASS_$__MRGroupSessionJoinResponseMessageProtobuf",
	"_OBJC_METACLASS_$__MRGroupSessionJoinResponseProtobuf", "_OBJC_METACLASS_$__MRGroupSessionLeaderDiscoveryMessageProtobuf",
	"_OBJC_METACLASS_$__MRGroupSessionMemberSyncMessageProtobuf", "_OBJC_METACLASS_$__MRGroupSessionParticipantProtobuf",
	"_OBJC_METACLASS_$__MRGroupSessionRemoveRequestProtobuf", "_OBJC_METACLASS_$__MRGroupSessionTokenProtobuf",
	"_OBJC_METACLASS_$__MRGroupTopologyModificationRequestProtobuf", "_OBJC_METACLASS_$__MRKeyValuePairProtobuf",
	"_OBJC_METACLASS_$__MRKeyboardMessageProtobuf", "_OBJC_METACLASS_$__MRLanguageOptionGroupProtobuf", "_OBJC_METACLASS_$__MRLanguageOptionProtobuf",
	"_OBJC_METACLASS_$__MRLyricsEventProtobuf", "_OBJC_METACLASS_$__MRLyricsItemProtobuf", "_OBJC_METACLASS_$__MRLyricsTokenProtobuf",
	"_OBJC_METACLASS_$__MRMRNowPlayingAudioFormatContentInfoProtobuf", "_OBJC_METACLASS_$__MRMediaRemoteMessageProtobuf",
	"_OBJC_METACLASS_$__MRMicrophoneConnectionRequestMessageProtobuf", "_OBJC_METACLASS_$__MRMicrophoneConnectionResponseMessageProtobuf",
	"_OBJC_METACLASS_$__MRMusicHandoffEventProtobuf", "_OBJC_METACLASS_$__MRMusicHandoffSessionProtobuf",
	"_OBJC_METACLASS_$__MRNotificationMessageProtobuf", "_OBJC_METACLASS_$__MRNowPlayingClientProtobuf", "_OBJC_METACLASS_$__MRNowPlayingInfoProtobuf",
	"_OBJC_METACLASS_$__MRNowPlayingPlayerPathProtobuf", "_OBJC_METACLASS_$__MRNowPlayingPlayerProtobuf",
	"_OBJC_METACLASS_$__MROriginClientPropertiesMessageProtobuf", "_OBJC_METACLASS_$__MROriginProtobuf",
	"_OBJC_METACLASS_$__MRPlaybackQueueCapabilitiesProtobuf", "_OBJC_METACLASS_$__MRPlaybackQueueContextProtobuf",
	"_OBJC_METACLASS_$__MRPlaybackQueueParticipantProtobuf", "_OBJC_METACLASS_$__MRPlaybackQueueProtobuf",
	"_OBJC_METACLASS_$__MRPlaybackQueueRequestProtobuf", "_OBJC_METACLASS_$__MRPlaybackSessionMigrateBeginMessageProtobuf",
	"_OBJC_METACLASS_$__MRPlaybackSessionMigrateEndMessageProtobuf", "_OBJC_METACLASS_$__MRPlaybackSessionMigratePostMessageProtobuf",
	"_OBJC_METACLASS_$__MRPlaybackSessionMigrateRequestEventProtobuf", "_OBJC_METACLASS_$__MRPlaybackSessionMigrateRequestMessageProtobuf",
	"_OBJC_METACLASS_$__MRPlaybackSessionMigrateRequestProtobuf", "_OBJC_METACLASS_$__MRPlaybackSessionMigrateResponseMessageProtobuf",
	"_OBJC_METACLASS_$__MRPlaybackSessionProtobuf", "_OBJC_METACLASS_$__MRPlaybackSessionRequestMessageProtobuf",
	"_OBJC_METACLASS_$__MRPlaybackSessionRequestProtobuf", "_OBJC_METACLASS_$__MRPlaybackSessionResponseMessageProtobuf",
	"_OBJC_METACLASS_$__MRPlayerClientParticipantsUpdateMessageProtobuf", "_OBJC_METACLASS_$__MRPlayerClientPropertiesMessageProtobuf",
	"_OBJC_METACLASS_$__MRPreloadedPlaybackSessionInfo", "_OBJC_METACLASS_$__MRPresentRouteAuthorizationStatusMessageProtobuf",
	"_OBJC_METACLASS_$__MRPromptForRouteAuthorizationMessageProtobuf", "_OBJC_METACLASS_$__MRPromptForRouteAuthorizationResponseMessageProtobuf",
	"_OBJC_METACLASS_$__MRReceivedCommandAppOptionsProtobuf", "_OBJC_METACLASS_$__MRReceivedCommandProtobuf",
	"_OBJC_METACLASS_$__MRRegisterForGameControllerEventsMessageProtobuf", "_OBJC_METACLASS_$__MRRegisterGameControllerMessageProtobuf",
	"_OBJC_METACLASS_$__MRRegisterGameControllerResponseMessageProtobuf", "_OBJC_METACLASS_$__MRRegisterHIDDeviceMessageProtobuf",
	"_OBJC_METACLASS_$__MRRegisterHIDDeviceResultMessageProtobuf", "_OBJC_METACLASS_$__MRRegisterVoiceInputDeviceMessageProtobuf",
	"_OBJC_METACLASS_$__MRRegisterVoiceInputDeviceResponseMessageProtobuf", "_OBJC_METACLASS_$__MRRemoteArtworkProtobuf",
	"_OBJC_METACLASS_$__MRRemoteTextInputMessageProtobuf", "_OBJC_METACLASS_$__MRRemoveClientMessageProtobuf",
	"_OBJC_METACLASS_$__MRRemoveEndpointsMessageProtobuf", "_OBJC_METACLASS_$__MRRemoveOutputDevicesMessageProtobuf",
	"_OBJC_METACLASS_$__MRRemovePlayerMessageProtobuf", "_OBJC_METACLASS_$__MRRequestDetailsProtobuf",
	"_OBJC_METACLASS_$__MRRequestGroupSessionMessageProtobuf", "_OBJC_METACLASS_$__MRSendButtonEventMessageProtobuf",
	"_OBJC_METACLASS_$__MRSendCommandMessageProtobuf", "_OBJC_METACLASS_$__MRSendCommandResultHandlerDialogActionProtobuf",
	"_OBJC_METACLASS_$__MRSendCommandResultHandlerDialogProtobuf", "_OBJC_METACLASS_$__MRSendCommandResultMessageProtobuf",
	"_OBJC_METACLASS_$__MRSendCommandResultProtobuf", "_OBJC_METACLASS_$__MRSendCommandResultStatusProtobuf",
	"_OBJC_METACLASS_$__MRSendHIDEventMessageProtobuf", "_OBJC_METACLASS_$__MRSendHIDReportMessageProtobuf",
	"_OBJC_METACLASS_$__MRSendLyricsEventMessageProtobuf", "_OBJC_METACLASS_$__MRSendPackedVirtualTouchEventMessageProtobuf",
	"_OBJC_METACLASS_$__MRSendVirtualTouchEventMessageProtobuf", "_OBJC_METACLASS_$__MRSendVoiceInputMessageProtobuf",
	"_OBJC_METACLASS_$__MRSetArtworkMessageProtobuf", "_OBJC_METACLASS_$__MRSetConnectionStateMessageProtobuf",
	"_OBJC_METACLASS_$__MRSetConversationDetectionEnabledMessageProtobuf", "_OBJC_METACLASS_$__MRSetDiscoveryModeProtobufMessage",
	"_OBJC_METACLASS_$__MRSetHiliteModeMessageProtobuf", "_OBJC_METACLASS_$__MRSetListeningModeMessageProtobuf",
	"_OBJC_METACLASS_$__MRSetNowPlayingClientMessageProtobuf", "_OBJC_METACLASS_$__MRSetNowPlayingPlayerMessageProtobuf",
	"_OBJC_METACLASS_$__MRSetReadyStateMessageProtobuf", "_OBJC_METACLASS_$__MRSetRecordingStateMessageProtobuf",
	"_OBJC_METACLASS_$__MRSetStateMessageProtobuf", "_OBJC_METACLASS_$__MRSetVolumeMessageProtobuf", "_OBJC_METACLASS_$__MRSetVolumeMutedMessageProtobuf",
	"_OBJC_METACLASS_$__MRSupportedCommandsProtobuf", "_OBJC_METACLASS_$__MRSystemPlaybackCustomDataQueueProtobuf",
	"_OBJC_METACLASS_$__MRSystemPlaybackGenericTracklistQueueProtobuf", "_OBJC_METACLASS_$__MRSystemPlaybackQueueProtobuf",
	"_OBJC_METACLASS_$__MRTextEditingAttributesProtobuf", "_OBJC_METACLASS_$__MRTextInputMessageProtobuf", "_OBJC_METACLASS_$__MRTextInputTraitsProtobuf",
	"_OBJC_METACLASS_$__MRTransactionKeyProtobuf", "_OBJC_METACLASS_$__MRTransactionMessageProtobuf", "_OBJC_METACLASS_$__MRTransactionPacketProtobuf",
	"_OBJC_METACLASS_$__MRTransactionPacketsProtobuf", "_OBJC_METACLASS_$__MRTranscriptAlignmentProtobuf",
	"_OBJC_METACLASS_$__MRUnregisterGameControllerMessageProtobuf", "_OBJC_METACLASS_$__MRUpdateActiveSystemEndpointMessageProtobuf",
	"_OBJC_METACLASS_$__MRUpdateActiveSystemEndpointRequestProtobuf", "_OBJC_METACLASS_$__MRUpdateClientMessageProtobuf",
	"_OBJC_METACLASS_$__MRUpdateContentItemArtworkMessageProtobuf", "_OBJC_METACLASS_$__MRUpdateContentItemMessageProtobuf",
	"_OBJC_METACLASS_$__MRUpdateEndpointsMessageProtobuf", "_OBJC_METACLASS_$__MRUpdateOutputDevicesMessageProtobuf",
	"_OBJC_METACLASS_$__MRUpdatePlayerMessageProtobuf", "_OBJC_METACLASS_$__MRUserIdentityProtobuf", "_OBJC_METACLASS_$__MRValueProtobuf",
	"_OBJC_METACLASS_$__MRVideoThumbnailProtobuf", "_OBJC_METACLASS_$__MRVideoThumbnailRequestProtobuf",
	"_OBJC_METACLASS_$__MRVirtualTouchDeviceDescriptorProtobuf", "_OBJC_METACLASS_$__MRVirtualTouchEventProtobuf", "_OBJC_METACLASS_$__MRVoiceInputDevice",
	"_OBJC_METACLASS_$__MRVoiceInputDeviceDescriptorProtobuf", "_OBJC_METACLASS_$__MRVolumeControlAvailabilityProtobuf",
	"_OBJC_METACLASS_$__MRVolumeControlCapabilitiesDidChangeMessageProtobuf", "_OBJC_METACLASS_$__MRVolumeDidChangeMessageProtobuf",
	"_OBJC_METACLASS_$__MRVolumeMutedDidChangeMessageProtobuf", "_OBJC_METACLASS_$__MRWakeDeviceMessageProtobuf",
	"__MRCriticalSectionMonitorDidBecomeCriticalNotification", "__MRCriticalSectionMonitorDidStopBeingCriticalNotification",
	"__MRDeviceInfoDidChangeNotification", "__MRGroupSessionEligibilityDidChangeNotification", "__MRGroupSessionEligibilityStatusDataUserInfoKey",
	"__MRGroupSessionInfoDataUserInfoKey", "__MRGroupSessionInfoDidChangeNotification", "__MRGroupSessionMembersInitialSyncKey",
	"__MRGroupSessionParticipantsInitialSyncKey", "__MRGroupSessionPendingParticipantsInitialSyncKey", "__MRGroupSessionPlaceholderInitialSyncKey",
	"__MRGroupSessionStateInitialSyncKey", "__MRGroupSessionTokenInitialSyncKey", "__MRMediaRemoteActiveOriginDidChangeNotification",
	"__MRMediaRemoteActivePlayerDidChange", "__MRMediaRemoteActiveSystemEndpointDidChangeNotification", "__MRMediaRemoteApplicationClientStateDidChange",
	"__MRMediaRemoteApplicationDidForegroundNotification", "__MRMediaRemoteApplicationDisplayNameDidChangeNotification",
	"__MRMediaRemoteApplicationHasDefaultSupportedCommandsUserInfoKey", "__MRMediaRemoteDefaultSupportedCommandsDidChangeNotification",
	"__MRMediaRemoteDeviceAvailableForMediaSuggestionsNotification", "__MRMediaRemoteIsImplicitNowPlayingNotificationUserInfoKey",
	"__MRMediaRemoteIsImplicitPlayerNotificationUserInfoKey", "__MRMediaRemoteIsRestoringClientStateUserInfoKey",
	"__MRMediaRemoteNowPlayingApplicationDidRegister", "__MRMediaRemoteNowPlayingApplicationDidUnregister", "__MRMediaRemoteNowPlayingPlayerDidRegister",
	"__MRMediaRemoteNowPlayingPlayerDidUnregister", "__MRMediaRemoteOriginDidRegisterNotification", "__MRMediaRemoteOriginDidUnregisterNotification",
	"__MRMediaRemoteOriginLastPlayingTimestampUserInfoKey", "__MRMediaRemoteOriginNowPlayingApplicationDidChangeNotification",
	"__MRMediaRemotePickedRouteIsMutedUserInfoKey", "__MRMediaRemotePickedRouteVolumeControlAvailabilityDidChangeNotification",
	"__MRMediaRemotePickedRouteVolumeDidChangeNotification", "__MRMediaRemotePlaybackDidTimeoutNotification",
	"__MRMediaRemotePlayerIsPlayingDidChangeNotification", "__MRMediaRemotePlayerNowPlayingInfoDidChangeNotification",
	"__MRMediaRemotePlayerPlaybackStateDidChangeNotification", "__MRMediaRemotePlayerStateDidChange",
	"__MRMediaRemotePlayerSupportedCommandsDidChangeNotification", "__MRMediaRemoteWillSendCommandToPlayerNotification",
	"__MRNowPlayingPlaybackQueueChangedNotification", "__MRPlayerPlaybackQueueContentItemArtworkChangedNotification",
	"__MRPlayerPlaybackQueueContentItemsChangedNotification", "__MRPlayerPlaybackQueueNowPlayingItemDidChangeUserInfoKey",
	"__MRUserIdentityDataUserInfoKey", "__MRUserIdentityDidChangeNotification", "__kMRMediaRemotePlaybackErrorDataUserInfoKey",
	"__kMRPlaybackQueueRequestIDUserInfoKey", "_kMRAVEndpointExternalDeviceInvalidatedNotification", "_kMRAVEndpointIdentifierUserInfoKey",
	"_kMRAVEndpointOutputDeviceIdentifierUserInfoKey", "_kMRAVEndpointOutputDevicesDidChangeNotification",
	"_kMRAVEndpointPredictedOutputDeviceDidChangeNotification", "_kMRAVEndpointTopologyModificationFailureReasonUserInfoKey",
	"_kMRAVEndpointVolumeControlCapabilitiesDidChangeNotification", "_kMRAVEndpointVolumeControlCapabilitiesUserInfoKey",
	"_kMRAVEndpointVolumeDidChangeNotification", "_kMRAVEndpointVolumeUserInfoKey", "_kMRAVOutputContextDevicesDidChangeNotification",
	"_kMRAVOutputContextIdentifierUserInfoKey", "_kMRAVOutputContextOutputDeviceIdentifierUserInfoKey",
	"_kMRAVOutputContextPredictedOutputDeviceDidChangeNotification", "_kMRActiveDeviceInfoDidChangeNotification",
	"_kMRActiveNowPlayingPlayerPathDataUserInfoKey", "_kMRActiveNowPlayingPlayerPathUserInfoKey", "_kMRApplicationActivityHasBegunNotification",
	"_kMRApplicationActivityHasEndedNotification", "_kMRApplicationActivityStatusDidChangeNotification", "_kMRApplicationActivityUserInfoDataKey",
	"_kMRApplicationActivityUserInfoKey", "_kMRChangeActiveSystemEndpointChangeTypeKey", "_kMRChangeActiveSystemEndpointClientKey",
	"_kMRChangeActiveSystemEndpointIsLocalKey", "_kMRChangeActiveSystemEndpointReasonKey", "_kMRChangeActiveSystemEndpointTimeSinceLastChangeKey",
	"_kMRChangeActiveSystemEndpointTypeKey", "_kMRChangeActiveSystemReasonExternalDevice", "_kMRChangeActiveSystemReasonFallbackCouldNotResolve",
	"_kMRChangeActiveSystemReasonInvalidRoute", "_kMRChangeActiveSystemReasonMigrate", "_kMRConnectionAllowAuthenticationPromptKey",
	"_kMRConnectionCreateIOStreamsDurationKey", "_kMRConnectionFailureReasonKey", "_kMRConnectionIsRetryKey", "_kMRConnectionLoadDeviceInfoDurationKey",
	"_kMRConnectionOpenSecuritySessionDurationKey", "_kMRConnectionReasonKey", "_kMRConnectionRegisterCustomOriginDurationKey",
	"_kMRConnectionSyncClientStateDurationKey", "_kMRCredentialRequirementCharacterCountUserInfoKey", "_kMRCredentialRequirementTypeUserInfoKey",
	"_kMRDeviceInfoDidChangeNotification", "_kMRDisconnectionRetryCount", "_kMRDisconnectionWillAttemptReconnection", "_kMREventAppBundleIntKey",
	"_kMREventAppBundleKey", "_kMREventChangeActiveSystemEndpoint", "_kMREventConnection", "_kMREventDestinationCountKey", "_kMREventDestinationKey",
	"_kMREventDisconnection", "_kMREventDurationKey", "_kMREventErrorCodeKey", "_kMREventErrorDescriptionKey", "_kMREventErrorDomainKey",
	"_kMREventGroupSessionCreate", "_kMREventGroupSessionEnd", "_kMREventGroupSessionIsHostKey", "_kMREventGroupSessionJoin",
	"_kMREventGroupSessionJoinAttempt", "_kMREventGroupSessionJoinAttemptWHAConnectionDurationKey", "_kMREventGroupSessionJoinAttemptWHAReconDurationKey",
	"_kMREventGroupSessionJoinPresenceAssertionDurationKey", "_kMREventGroupSessionJoinProviderJoinDurationKey",
	"_kMREventGroupSessionJoinRequestAutoApprovedReasonKey", "_kMREventGroupSessionJoinRequestHasOOBKeysKey", "_kMREventGroupSessionJoinRequestIsProxy",
	"_kMREventGroupSessionJoinRequestReceived", "_kMREventGroupSessionJoinRequestSent", "_kMREventGroupSessionJoinResponseApprovedKey",
	"_kMREventGroupSessionJoinResponseReceived", "_kMREventGroupSessionJoinResponseSent", "_kMREventGroupSessionJoinResponseSentByHostKey",
	"_kMREventGroupSessionJoinSessionYieldDurationKey", "_kMREventGroupSessionJoinStateConnectedDurationKey",
	"_kMREventGroupSessionJoinStateJoinedDurationKey", "_kMREventGroupSessionLeaderLost", "_kMREventGroupSessionNearbyNotificationDisplayed",
	"_kMREventGroupSessionPreLMIRequestReceived", "_kMREventGroupSessionPreLMIResponseSent", "_kMREventInformationalErrorCodeKey",
	"_kMREventJoinSessionModeKey", "_kMREventNearbyNotificationTypeKey", "_kMREventOriginatorKey", "_kMREventQueueMigrate", "_kMREventSendMRCommand",
	"_kMREventSessionCreatedNearbyGroupDurationKey", "_kMREventSessionCreatedNearbyInvitationDurationKey", "_kMREventSessionCreatedRouteKey",
	"_kMREventTopologyModification", "_kMREventVolumeModuleANCValueChanged", "_kMREventVolumeModuleExpand", "_kMREventVolumeModuleNewValueKey",
	"_kMREventVolumeModuleOutputContextDescriptionKey", "_kMREventVolumeModulePreviousValueKey", "_kMREventVolumeModuleSpatialValueChanged",
	"_kMRExternalDeviceAllowPairingTXTRecordKey", "_kMRExternalDeviceBluetoothAddressTXTRecordKey", "_kMRExternalDeviceBonjourTypeGeneric",
	"_kMRExternalDeviceBonjourTypeTelevision", "_kMRExternalDeviceConnectionStateDidChangeNotification", "_kMRExternalDeviceConnectionStateUserInfoKey",
	"_kMRExternalDeviceEndpointDidChangeNotification", "_kMRExternalDeviceEndpointUserInfoKeyEndpoint",
	"_kMRExternalDeviceLocalAirPlayReceiverPairingIdentityKey", "_kMRExternalDeviceModelNameTXTRecordKey", "_kMRExternalDeviceNameTXTRecordKey",
	"_kMRExternalDeviceRemoteNowPlayingArtworkChanged", "_kMRExternalDeviceSystemBuildVersionTXTRecordKey",
	"_kMRExternalDeviceUniqueIdentifierTXTRecordKey", "_kMRExternalManagedConfigDeviceIDKey",
	"_kMRLanguageOptionCharacteristicContainsOnlyForcedSubtitles", "_kMRLanguageOptionCharacteristicDescribesMusicAndSound",
	"_kMRLanguageOptionCharacteristicDescribesVideo", "_kMRLanguageOptionCharacteristicDubbedTranslation", "_kMRLanguageOptionCharacteristicEasyToRead",
	"_kMRLanguageOptionCharacteristicIsAuxiliaryContent", "_kMRLanguageOptionCharacteristicIsMainProgramContent",
	"_kMRLanguageOptionCharacteristicLanguageTranslation", "_kMRLanguageOptionCharacteristicTranscribesSpokenDialog",
	"_kMRLanguageOptionCharacteristicVoiceOverTranslation", "_kMRMediaRemoteActiveEndpointChangeTypeUserInfoKey",
	"_kMRMediaRemoteActiveEndpointReasonUserInfoKey", "_kMRMediaRemoteActiveEndpointTypeUserInfoKey", "_kMRMediaRemoteActiveOriginDidChangeNotification",
	"_kMRMediaRemoteActivePlayerDidChange", "_kMRMediaRemoteActivePlayerPathsDidChange", "_kMRMediaRemoteActiveSystemEndpointDidChangeNotification",
	"_kMRMediaRemoteApplicationClientStateDidChange", "_kMRMediaRemoteApplicationDidForegroundNotification",
	"_kMRMediaRemoteApplicationDidReportPlaybackErrorNotification", "_kMRMediaRemoteApplicationDisplayNameDidChangeNotification",
	"_kMRMediaRemoteApplicationFinishedLoadingContentNotification", "_kMRMediaRemoteApplicationForegroundUserInfoKey",
	"_kMRMediaRemoteApplicationInitiatedPlaybackOfContentItemNotification", "_kMRMediaRemoteApplicationInvalidatedBrowsableContentDataSourceNotification",
	"_kMRMediaRemoteAudioFormatContentInfoDidChange", "_kMRMediaRemoteAvailableOriginsDidChangeNotification",
	"_kMRMediaRemoteBrowsableContentAPIChangedNotification", "_kMRMediaRemoteBrowsableContentBundleIdentifierUserInfoKey",
	"_kMRMediaRemoteBrowsableContentEndpointChangedNotification", "_kMRMediaRemoteBrowsableContentErrorCodeKey",
	"_kMRMediaRemoteBrowsableContentErrorDomainKey", "_kMRMediaRemoteBrowsableContentErrorLocalizedDescriptionKey",
	"_kMRMediaRemoteBrowsableContentNowPlayingIdentifiersUpdatedNotification", "_kMRMediaRemoteCommandBundleIdentifierUserInfoKey",
	"_kMRMediaRemoteCommandInfoCanBeControlledByScrubbingKey", "_kMRMediaRemoteCommandInfoCurrentPlaybackSessionTypes",
	"_kMRMediaRemoteCommandInfoCurrentQueueEndAction", "_kMRMediaRemoteCommandInfoDialogOptions", "_kMRMediaRemoteCommandInfoDisabledReason",
	"_kMRMediaRemoteCommandInfoDoNotProxy", "_kMRMediaRemoteCommandInfoDoNotSync", "_kMRMediaRemoteCommandInfoExtendedSupportedPlaybackRates",
	"_kMRMediaRemoteCommandInfoIsActiveKey", "_kMRMediaRemoteCommandInfoLastSectionContentItemID", "_kMRMediaRemoteCommandInfoLocalizedShortTitleKey",
	"_kMRMediaRemoteCommandInfoLocalizedTitleKey", "_kMRMediaRemoteCommandInfoMaximumRatingKey", "_kMRMediaRemoteCommandInfoMinimumRatingKey",
	"_kMRMediaRemoteCommandInfoNumberOfAvailableSkips", "_kMRMediaRemoteCommandInfoPlaybackQueueType",
	"_kMRMediaRemoteCommandInfoPlaybackSessionIdentifier", "_kMRMediaRemoteCommandInfoPlaybackSessionPriority",
	"_kMRMediaRemoteCommandInfoPlaybackSessionRequirements", "_kMRMediaRemoteCommandInfoPlaybackSessionRevision",
	"_kMRMediaRemoteCommandInfoPreferredIntervalsKey", "_kMRMediaRemoteCommandInfoPreferredPlaybackRate", "_kMRMediaRemoteCommandInfoPresentationStyleKey",
	"_kMRMediaRemoteCommandInfoPreservesQueueEndActionKey", "_kMRMediaRemoteCommandInfoPreservesRepeatModeKey",
	"_kMRMediaRemoteCommandInfoPreservesShuffleModeKey", "_kMRMediaRemoteCommandInfoProactiveCommandOptions",
	"_kMRMediaRemoteCommandInfoPurchaseCommandState", "_kMRMediaRemoteCommandInfoRepeatMode", "_kMRMediaRemoteCommandInfoShuffleMode",
	"_kMRMediaRemoteCommandInfoSkipFrequency", "_kMRMediaRemoteCommandInfoSkipInterval", "_kMRMediaRemoteCommandInfoSleepTimerFireDate",
	"_kMRMediaRemoteCommandInfoSleepTimerStopMode", "_kMRMediaRemoteCommandInfoSleepTimerTime", "_kMRMediaRemoteCommandInfoSpecializedQueues",
	"_kMRMediaRemoteCommandInfoSupportedCustomPlaybackQueueIdentifiers", "_kMRMediaRemoteCommandInfoSupportedInsertionPositions",
	"_kMRMediaRemoteCommandInfoSupportedPlaybackQueueTypes", "_kMRMediaRemoteCommandInfoSupportedPlaybackRates",
	"_kMRMediaRemoteCommandInfoSupportedPlaybackSessionIdentifiers", "_kMRMediaRemoteCommandInfoSupportedPlaybackSessionTypes",
	"_kMRMediaRemoteCommandInfoSupportedQueueEndActions", "_kMRMediaRemoteCommandInfoSupportedRepeatModes",
	"_kMRMediaRemoteCommandInfoSupportedShuffleModes", "_kMRMediaRemoteCommandInfoSupportsReferencePosition",
	"_kMRMediaRemoteCommandInfoTailInsertionContentItemID", "_kMRMediaRemoteCommandInfoTransitionStyle", "_kMRMediaRemoteCommandInfoUpNextItemCount",
	"_kMRMediaRemoteCommandInfoVocalsControlActive", "_kMRMediaRemoteCommandInfoVocalsControlContinuous", "_kMRMediaRemoteCommandInfoVocalsControlLevel",
	"_kMRMediaRemoteCommandInfoVocalsControlMaxLevel", "_kMRMediaRemoteCommandInfoVocalsControlMinLevel", "_kMRMediaRemoteCommandPIDUserInfoKey",
	"_kMRMediaRemoteCommandResponseUserInfoKey", "_kMRMediaRemoteContentItemsUpdatedNotification", "_kMRMediaRemoteElectedPlayerDidChangeNotification",
	"_kMRMediaRemoteElectedPlayerReasonUserInfoKey", "_kMRMediaRemoteErrorExternalDevicePairingLockOutDelayUserInfoKey",
	"_kMRMediaRemoteErrorTelevisionPairingLockOutDelayUserInfoKey", "_kMRMediaRemoteExternalScreenTypeDidChangeNotification",
	"_kMRMediaRemoteExternalScreenTypeUserInfoKey", "_kMRMediaRemoteFrameworkBundleIdentifier", "_kMRMediaRemoteFrameworkErrorDomain",
	"_kMRMediaRemoteIndexPathDataUserInfoKey", "_kMRMediaRemoteLockScreenControlsDidActivateNotification",
	"_kMRMediaRemoteLockScreenControlsDidAppearNotification", "_kMRMediaRemoteLockScreenControlsDidDeactivateNotification",
	"_kMRMediaRemoteLockScreenControlsDidDisappearNotification", "_kMRMediaRemoteLockScreenControlsPlayerPathDidChangeNotification",
	"_kMRMediaRemoteMediaControlsConfigurationKey", "_kMRMediaRemoteMediaControlsLanguageOptionsCenterKey",
	"_kMRMediaRemoteMediaControlsLanguageOptionsRouteUIDKey", "_kMRMediaRemoteMediaTypeAudio", "_kMRMediaRemoteMediaTypeAudioBook",
	"_kMRMediaRemoteMediaTypeITunesRadio", "_kMRMediaRemoteMediaTypeITunesU", "_kMRMediaRemoteMediaTypeImage", "_kMRMediaRemoteMediaTypeMusic",
	"_kMRMediaRemoteMediaTypePodcast", "_kMRMediaRemoteMediaTypeVideo", "_kMRMediaRemoteNowPlayingApplicationClientStateDidChange",
	"_kMRMediaRemoteNowPlayingApplicationDidChangeNotification", "_kMRMediaRemoteNowPlayingApplicationDidForegroundNotification",
	"_kMRMediaRemoteNowPlayingApplicationDidRegister", "_kMRMediaRemoteNowPlayingApplicationDidRegisterCanBeNowPlaying",
	"_kMRMediaRemoteNowPlayingApplicationDidUnregister", "_kMRMediaRemoteNowPlayingApplicationDidUnregisterCanBeNowPlaying",
	"_kMRMediaRemoteNowPlayingApplicationDisplayNameDidChangeNotification", "_kMRMediaRemoteNowPlayingApplicationDisplayNameUserInfoKey",
	"_kMRMediaRemoteNowPlayingApplicationIsPlayingDidChangeNotification", "_kMRMediaRemoteNowPlayingApplicationIsPlayingUserInfoKey",
	"_kMRMediaRemoteNowPlayingApplicationPIDUserInfoKey", "_kMRMediaRemoteNowPlayingApplicationPlaybackStateDidChangeNotification",
	"_kMRMediaRemoteNowPlayingCollectionInfoCollectionTypeAlbum", "_kMRMediaRemoteNowPlayingCollectionInfoCollectionTypePlaylist",
	"_kMRMediaRemoteNowPlayingCollectionInfoCollectionTypeRadio", "_kMRMediaRemoteNowPlayingCollectionInfoKeyCollectionType",
};

static const struct { const char *sym; const char *val; } kExpectedStrings[] = {
	{"MRAVEndpointCarPlayVideoIsActiveDidChangeNotification", "MRAVEndpointCarPlayVideoIsActiveDidChangeNotification"},
	{"MRAVEndpointCarPlayVideoIsAllowedDidChangeNotification", "MRAVEndpointCarPlayVideoIsAllowedDidChangeNotification"},
	{"MRAVEndpointDeviceInfoDidChangeNotification", "MRAVEndpointDeviceInfoDidChangeNotification"},
	{"MRAVEndpointDeviceInfoUserInfoKey", "MRAVEndpointDeviceInfoUserInfoKey"},
	{"MRAVEndpointDidAddOutputDeviceNotification", "MRAVEndpointDidAddOutputDeviceNotification"},
	{"MRAVEndpointDidChangeOutputDeviceNotification", "MRAVEndpointDidChangeOutputDeviceNotification"},
	{"MRAVEndpointDidConnectNotification", "MRAVEndpointDidConnectNotification"},
	{"MRAVEndpointDidDisconnectNotification", "MRAVEndpointDidDisconnectNotification"},
	{"MRAVEndpointDidRemoveOutputDeviceNotification", "MRAVEndpointDidRemoveOutputDeviceNotification"},
	{"MRAVEndpointGroupSessionHostingEligibilityDidChangeNotification", "MRAVEndpointGroupSessionHostingEligibilityDidChangeNotification"},
	{"MRAVEndpointGroupSessionInfoDidChangeNotification", "MRAVEndpointGroupSessionInfoDidChangeNotification"},
	{"MRAVEndpointGroupSessionInfoUserInfoKey", "MRAVEndpointGroupSessionInfoUserInfoKey"},
	{"MRAVEndpointOutputDeviceDataUserInfoKey", "MRAVEndpointOutputDeviceDataUserInfoKey"},
	{"MRAVEndpointOutputDeviceUserInfoKey", "MRAVEndpointOutputDeviceUserInfoKey"},
	{"MRAVEndpointOutputDevicesDidChangeNotification", "kMRAVEndpointOutputDevicesDidChangeNotification"},
	{"MRAVEndpointPreviousDeviceInfoUserInfoKey", "MRAVEndpointPreviousDeviceInfoUserInfoKey"},
	{"MRAVEndpointVolumeControlCapabilitiesDidChangeNotification", "kMRAVEndpointVolumeControlCapabilitiesDidChangeNotification"},
	{"MRAVEndpointVolumeControlCapabilitiesUserInfoKey", "kMRAVEndpointVolumeControlCapabilitiesUserInfoKey"},
	{"MRAVEndpointVolumeDidChangeNotification", "kMRAVEndpointVolumeDidChangeNotification"},
	{"MRAVEndpointVolumeMutedDidChangeNotification", "MRAVEndpointVolumeMutedDidChangeNotification"},
	{"MRAVEndpointVolumeMutedUserInfoKey", "MRAVEndpointVolumeMutedUserInfoKey"}, {"MRAVEndpointVolumeUserInfoKey", "kMRAVEndpointVolumeUserInfoKey"},
	{"MRAVOutputContextDidAddLocalDeviceNotification", "MRAVOutputContextDidAddLocalDeviceNotification"},
	{"MRAVOutputContextDidAddOutputDeviceNotification", "MRAVOutputContextDidAddOutputDeviceNotification"},
	{"MRAVOutputContextDidAddPersonalDeviceNotification", "MRAVOutputContextDidAddPersonalDeviceNotification"},
	{"MRAVOutputContextDidBeginModificationNotification", "MRAVOutputContextDidBeginModificationNotification"},
	{"MRAVOutputContextDidChangeNotification", "MRAVOutputContextDidChangeNotification"},
	{"MRAVOutputContextDidFinishModificationNotification", "MRAVOutputContextDidFinishModificationNotification"},
	{"MRAVOutputContextDidRemoveLocalDeviceNotification", "MRAVOutputContextDidRemoveLocalDeviceNotification"},
	{"MRAVOutputContextDidRemoveOutputDeviceNotification", "MRAVOutputContextDidRemoveOutputDeviceNotification"},
	{"MRAVOutputContextDidRemovePersonalDeviceNotification", "MRAVOutputContextDidRemovePersonalDeviceNotification"},
	{"MRAVOutputContextExistingOutputDeviceIdentifiersUserInfoKey", "MRAVOutputContextExistingOutputDeviceIdentifiersUserInfoKey"},
	{"MRAVOutputContextLocalDeviceDidChangeNotification", "MRAVOutputContextLocalDeviceDidChangeNotification"},
	{"MRAVOutputContextManagerLocalDeviceDidChangeOutputContextNotification", "MRAVOutputContextManagerLocalDeviceDidChangeOutputContextNotification"},
	{"MRAVOutputContextModificationErrorUserInfoKey", "kMRAVOutputContextModificationErrorUserInfoKey"},
	{"MRAVOutputContextModificationIdentifierUserInfoKey", "MRAVOutputContextModificationIdentifierUserInfoKey"},
	{"MRAVOutputContextModificationInitiatorUserInfoKey", "MRAVOutputContextModificationInitiatorUserInfoKey"},
	{"MRAVOutputContextModificationOutputDeviceIdentifiersUserInfoKey", "MRAVOutputContextModificationOutputDeviceIdentifiersUserInfoKey"},
	{"MRAVOutputContextModificationRequestToAddLocalDeviceNotification", "MRAVOutputContextModificationRequestToAddLocalDeviceNotification"},
	{"MRAVOutputContextModificationRequestToAddOutputDeviceNotification", "MRAVOutputContextModificationRequestToAddOutputDeviceNotification"},
	{"MRAVOutputContextModificationRequestToClearPredictedRoutesNotifications", "MRAVOutputContextModificationRequestToClearPredictedRoutesNotifications"},
	{"MRAVOutputContextModificationRequestToRemoveLocalDeviceNotification", "MRAVOutputContextModificationRequestToRemoveLocalDeviceNotification"},
	{"MRAVOutputContextModificationRequestToRemoveOutputDeviceNotification", "MRAVOutputContextModificationRequestToRemoveOutputDeviceNotification"},
	{"MRAVOutputContextModificationTypeUserInfoKey", "kMRAVOutputContextModificationTypeUserInfoKey"},
	{"MRAVOutputContextModificationWillAddLocalDeviceNotification", "MRAVOutputContextModificationWillAddLocalDeviceNotification"},
	{"MRAVOutputContextModificationWillAddOutputDeviceNotification", "MRAVOutputContextModificationWillAddOutputDeviceNotification"},
	{"MRAVOutputContextModificationWillRemoveLocalDeviceNotification", "MRAVOutputContextModificationWillRemoveLocalDeviceNotification"},
	{"MRAVOutputContextModificationWillRemoveOutputDeviceNotification", "MRAVOutputContextModificationWillRemoveOutputDeviceNotification"},
	{"MRAVOutputContextOutputDeviceDidChangeNotification", "MRAVOutputContextOutputDeviceDidChangeNotification"},
	{"MRAVOutputContextOutputDeviceUserInfoKey", "MRAVOutputContextOutputDeviceUserInfoKey"},
	{"MRAVOutputContextOutputDevicesDidChangeNotification", "MRAVOutputContextOutputDevicesDidChangeNotification"},
	{"MRAVOutputContextVolumeControlCapabilitiesDidChangeNotification", "MRAVOutputContextVolumeControlCapabilitiesDidChangeNotification"},
	{"MRAVOutputContextVolumeControlCapabilitiesUserInfoKey", "MRAVOutputContextVolumeControlCapabilitiesUserInfoKey"},
	{"MRAVOutputContextVolumeDidChangeNotification", "MRAVOutputContextVolumeDidChangeNotification"},
	{"MRAVOutputContextVolumeMutedDidChangeNotification", "MRAVOutputContextVolumeMutedDidChangeNotification"},
	{"MRAVOutputContextVolumeMutedUserInfoKey", "MRAVOutputContextVolumeMutedUserInfoKey"},
	{"MRAVOutputContextVolumeUserInfoKey", "MRAVOutputContextVolumeUserInfoKey"}, {"MRAVOutputDeviceB238ModelIDPrefix", "AudioAccessory1,"},
	{"MRAVOutputDeviceB515CWiredModelID", "05AC:110C"}, {"MRAVOutputDeviceB520ModelID", "AudioAccessory5,1"},
	{"MRAVOutputDeviceB520ModelIDPrefix", "AudioAccessory5,"}, {"MRAVOutputDeviceB620ModelIDPrefix", "AudioAccessory6,"},
	{"MRAVOutputDeviceB825ModelID", "76,4363"}, {"MRAVOutputDeviceBeatsHeadphonesModelID", "10507"}, {"MRAVOutputDeviceBeatsPillModelID", "204"},
	{"MRAVOutputDeviceStudioDisplayModelID", "Studio Display Audio Control"},
	{"MRActiveGroupSessionInfoDidChangeNotification", "MRActiveGroupSessionInfoDidChangeNotification"},
	{"MRActiveGroupSessionInfoUserInfoKey", "MRActiveGroupSessionInfoUserInfoKey"},
	{"MRActivityAttributesKeyDiscoveredGroupSessionData", "MRActivityAttributesKeyDiscoveredGroupSessionData"},
	{"MRActivityAttributesKeyGroupSessionIdentifier", "MRActivityAttributesKeyGroupSessionIdentifier"},
	{"MRActivityAttributesKeyRelevanceScore", "MRActivityAttributesKeyRelevanceScore"},
	{"MRActivityAttributesKeyRouteIdentifier", "MRActivityAttributesKeyRouteIdentifier"},
	{"MRActivityAttributesKeyUIContext", "MRActivityAttributesKeyUIContext"},
	{"MRActivityDynamicAttributesKeyNowPlayingActivitySuppressedBundleIdentifiers", "MRActivityDynamicAttributesKeyNowPlayingActivitySuppressedBundleIdentifiers"},
	{"MRActivityDynamicAttributesKeyNowPlayingActivityUIState", "MRActivityDynamicAttributesKeyNowPlayingActivityUIState"},
	{"MRActivityDynamicAttributesKeyNowPlayingActivityUIStateLastUpdate", "MRActivityDynamicAttributesKeyNowPlayingActivityUIStateLastUpdate"},
	{"MRCSurfaceAmbient", "Ambient"}, {"MRCSurfaceMirrorModule", "MirrorModule"}, {"MRCSurfaceVolumeCC", "VolumeCC"},
	{"MRCSurfaceVolumeLockScreen", "VolumeLockScreen"}, {"MRCompanionLinkClientActiveSystemEndpointUIDUserInfoKey", "activeSystemEndpointUID"},
	{"MRCompanionLinkClientEventAirplayActiveChanged", "isAirplayActiveChangedEvent"}, {"MRCompanionLinkClientEventIsPlaying", "isPlayingEvent"},
	{"MRCompanionLinkClientEventOutputContextChanged", "outputContextChangedEvent"},
	{"MRCompanionLinkClientEventPlaybackSessionChanged", "playbackSessionChanged"},
	{"MRCompanionLinkClientEventShouldUpdateActiveSystemEndpoint", "shouldUpdateActiveSystemEndpoint"},
	{"MRCompanionLinkClientEventUpdateActiveSystemEndpoint", "updateActiveSystemEndpoint"},
	{"MRCompanionLinkClientRequestNowPlayingState", "requestNowPlayingState"}, {"MRCompanionLinkClientRequestPlaybackSession", "requestPlaybackSession"},
	{"MRContentItemAnimatedArtworkFormatSquare", "MRContentItemAnimatedArtworkFormatSquare"},
	{"MRContentItemAnimatedArtworkFormatTall", "MRContentItemAnimatedArtworkFormatTall"},
	{"MRContentItemArtworkFormatStandard", "MRContentItemArtworkFormatStandard"}, {"MRCriticalSectionTransitionKey", "transition"},
	{"MRCriticalSectionTransitionNotification", "MRCriticalSectionTransitionNotification"},
	{"MREndpointConnectionCorrelationIDUserInfoKey", "MREndpointConnectionCorrelationIDUserInfoKey"},
	{"MREndpointConnectionReasonUserInfoKey", "MREndpointConnectionReasonUserInfoKey"},
	{"MRExternalDeviceConnectionClientBundleIDUserInfoKey", "MRExternalDeviceConnectionClientBundleIDUserInfoKey"},
	{"MRExternalDeviceConnectionCorrelationIDUserInfoKey", "MRExternalDeviceConnectionCorrelationIDUserInfoKey"},
	{"MRExternalDeviceConnectionReasonUserInfoKey", "MRExternalDeviceConnectionReasonUserInfoKey"},
	{"MRExternalDeviceDeviceInfoDidChangeNotification", "MRExternalDeviceDeviceInfoDidChangeNotification"},
	{"MRExternalDeviceDeviceInfoUserInfoKey", "MRExternalDeviceDeviceInfoUserInfoKey"},
	{"MRExternalDevicePreviousDeviceInfoUserInfoKey", "MRExternalDevicePreviousDeviceInfoUserInfoKey"},
	{"MRExternalDeviceTransportDeviceInfoDidChangeNotification", "MRExternalDeviceTransportDeviceInfoDidChangeNotification"},
	{"MRExternalDeviceTransportNewDeviceInfoUserInfoKey", "NewDeviceInfo"}, {"MRExternalDeviceTransportOldDeviceInfoUserInfoKey", "OldDeviceInfo"},
	{"MRGenericMessageSetNameKey", "MRGenericMessageSetNameKey"},
	{"MRGroupSessionEligibilityDidChangeNotification", "MRGroupSessionEligibilityDidChangeNotification"},
	{"MRGroupSessionEligibilityStatusUserInfoKey", "MRGroupSessionEligibilityStatusUserInfoKey"}, {"MRGroupSessionError", "MRGroupSessionError"},
	{"MRGroupSessionEventOptionAssertionIdentifier", "MRGroupSessionEventOptionAssertionIdentifier"},
	{"MRGroupSessionEventOptionDiscoveredSessionIdentifier", "MRGroupSessionEventOptionDiscoveredSessionIdentifier"},
	{"MRGroupSessionEventOptionEventType", "MRGroupSessionEventOptionEventType"},
	{"MRGroupSessionEventOptionLaunchInBackground", "MRGroupSessionEventOptionLaunchInBackground"},
	{"MRGroupSessionEventOptionSessionIdentifier", "MRGroupSessionEventOptionSessionIdentifier"},
	{"MRGroupSessionNearbyContactDiscoveryPreferenceDidChangeNotification", "MRGroupSessionNearbyContactDiscoveryPreferenceDidChangeNotification"},
	{"MRIDSCompanionConnectionDeviceDidConnect", "MRIDSCompanionConnectionDeviceDidConnect"},
	{"MRIDSCompanionConnectionDeviceDidDisconnect", "MRIDSCompanionConnectionDeviceDidDisconnect"},
	{"MRIDSServiceMessageExternalDeviceConnectOptionsUserInfoKey", "MRIDSServiceMessageExternalDeviceConnectOptionsUserInfoKey"},
	{"MRIDSServiceMessageTypeConnectRemoteControl", "ConnectRemoteControl"}, {"MRIDSServiceMessageTypeDisconnectRemoteControl", "DisconnectRemoteControl"},
	{"MRIDSServiceMessageTypeDiscovery", "Discovery"}, {"MRIDSServiceMessageTypeProtobuf", "Protobuf"},
	{"MRIDSServiceMessageTypeRemoteControl", "RemoteControl"}, {"MRIDSServiceMessageTypeResetConnection", "Reset"},
	{"MRIRRouteDeviceSpeakerRoute", "Speaker"}, {"MRIRServiceTokenIdentifier", "com.apple.mediaremoted"},
	{"MRImageUtilitiesError", "MRImageUtilitiesError"}, {"MRLocalGroupSessionInfoDidChangeNotification", "MRActiveGroupSessionInfoDidChangeNotification"},
	{"MRLocalGroupSessionInfoUserInfoKey", "MRActiveGroupSessionInfoUserInfoKey"},
	{"MRMediaRemoteDidUnregisterForNowPlayingNotification", "MRMediaRemoteUnregisterForNowPlayingNotifications"},
	{"MRMediaRemoteLockScreenControlsDidChangeDistributedNotification", "com.apple.MediaRemote.lockScreenControlsDidChange"},
	{"MRMediaRemoteOptionPrepareForSetQueueProactiveReasonType", "MRMediaRemoteOptionPrepareForSetQueueProactiveReasonType"},
	{"MRMediaRemoteOptionSystemAppPlaybackQueue", "MRMediaRemoteOptionSystemAppPlaybackQueue"},
	{"MRMediaRemotePickedRouteVolumeMutedDidChangeNotification", "MRMediaRemotePickedRouteVolumeMutedDidChangeNotification"},
	{"MRMediaRemoteProactiveRecommendedPlayerDidChangeNotification", "MRMediaRemoteProactiveRecommendedPlayerDidChangeNotification"},
	{"MRMediaRemoteProactiveRecommendedPlayerReasonUserInfoKey", "MRMediaRemoteProactiveRecommendedPlayerReasonUserInfoKey"},
	{"MRMediaRemoteServiceDidInvalidateNotification", "MRMediaRemoteServiceDidInvalidateNotification"},
	{"MRNowPlayingActivityActiveRouteIdentifier", "ACTIVE"}, {"MRNowPlayingActivityLocalRouteIdentifier", "LOCAL"},
	{"MRNowPlayingPlaybackQueueNowPlayingItemChangedNotification", "MRNowPlayingPlaybackQueueNowPlayingItemChangedNotification"},
	{"MRNowPlayingRequestLocalRouteIdentifier", "MRNowPlayingRequestLocalRouteIdentifier"},
	{"MRNowPlayingSessionManagerActiveSessionWillBeHijackedByNativePlayback", "MRNowPlayingSessionManagerActiveSessionWillBeHijackedByNativePlayback"},
	{"MRNowPlayingSessionManagerIsSilentPrimaryDidChange", "MRNowPlayingSessionManagerIsSilentPrimaryDidChange"},
	{"MRNowPlayingSessionManagerLocalDeviceRoutingContextIDDidChange", "MRNowPlayingSessionManagerLocalDeviceRoutingContextIDDidChange"},
	{"MROriginNowPlayingPlaybackQueueNowPlayingItemChangedNotification", "MROriginNowPlayingPlaybackQueueNowPlayingItemChangedNotification"},
	{"MROutputContextDataSourceDidAddOutputDeviceNotification", "MROutputContextDataSourceDidAddOutputDeviceNotification"},
	{"MROutputContextDataSourceDidChangeOutputDeviceNotification", "MROutputContextDataSourceDidChangeOutputDeviceNotification"},
	{"MROutputContextDataSourceDidChangePredictedOutputDeviceNotification", "MROutputContextDataSourceDidChangePredictedOutputDeviceNotification"},
	{"MROutputContextDataSourceDidReloadNotification", "MROutputContextDataSourceDidReloadNotification"},
	{"MROutputContextDataSourceDidRemoveOutputDeviceNotification", "MROutputContextDataSourceDidRemoveOutputDeviceNotification"},
	{"MROutputContextDataSourceOutputDeviceDidChangeVolumeControlCapabilitiesNotification", "MROutputContextDataSourceOutputDeviceDidChangeVolumeControlCapabilitiesNotification"},
	{"MROutputContextDataSourceOutputDeviceDidChangeVolumeMutedNotification", "MROutputContextDataSourceOutputDeviceDidChangeVolumeMutedNotification"},
	{"MROutputContextDataSourceOutputDeviceDidChangeVolumeNotification", "MROutputContextDataSourceOutputDeviceDidChangeVolumeNotification"},
	{"MROutputContextDataSourceOutputDeviceUserInfoKey", "MROutputContextDataSourceOutputDeviceUserInfoKey"},
	{"MROutputContextDataSourceVolumeCapabilitiesUserInfoKey", "MROutputContextDataSourceVolumeCapabilitiesUserInfoKey"},
	{"MROutputContextDataSourceVolumeMutedUserInfoKey", "MROutputContextDataSourceVolumeMutedUserInfoKey"},
	{"MROutputContextDataSourceVolumeUserInfoKey", "MROutputContextDataSourceVolumeUserInfoKey"},
	{"MRPlaybackQueueParticipantsDidChangeForPlayerNotification", "MRPlaybackQueueParticipantsDidChangeForPlayerNotification"},
	{"MRPlayerPlaybackQueueNowPlayingItemChangedNotification", "MRPlayerPlaybackQueueNowPlayingItemChangedNotification"},
	{"MRPowerLogEventRemoteControlSession", "RemoteControlSession"}, {"MRPowerLogInfoKeyClientBundleID", "BundleID"},
	{"MRPowerLogInfoKeyDeviceType", "DeviceType"}, {"MRPowerLogInfoKeyReason", "Reason"}, {"MRPowerLogInfoKeyRemoteControlConnectionID", "ConnectionID"},
	{"MRPowerLogInfoKeyRemoteControlConnectionIsActive", "Active"}, {"MRPowerLogInfoKeyRemoteControlConnectionTransportType", "TransportType"},
	{"MRRequestDetailsInitiatorAccessory", "Accessory"}, {"MRRequestDetailsInitiatorAirPlay", "AirPlay"},
	{"MRRequestDetailsInitiatorAirPlaySessionController", "AirPlaySessionController"}, {"MRRequestDetailsInitiatorAlarm", "Alarm"},
	{"MRRequestDetailsInitiatorAutomation", "Automation"}, {"MRRequestDetailsInitiatorBanner", "Banner"}, {"MRRequestDetailsInitiatorCLI", "CLI"},
	{"MRRequestDetailsInitiatorInfer", "Infer"}, {"MRRequestDetailsInitiatorIntent", "Intent"}, {"MRRequestDetailsInitiatorPrewarming", "Prewarming"},
	{"MRRequestDetailsInitiatorProximity", "Proximity"}, {"MRRequestDetailsInitiatorRoutePicker", "RoutePicker"},
	{"MRRequestDetailsInitiatorShortcut", "Shortcut"}, {"MRRequestDetailsInitiatorSiri", "Siri"},
	{"MRRequestDetailsInitiatorStateRestoration", "StateRestoration"}, {"MRRequestDetailsInitiatorSystemEndpointHelper", "SystemEndpointHelper"},
	{"MRRequestDetailsInitiatorUnknownAPIUsage", "API"}, {"MRRequestDetailsInitiatorVolumeSlider", "VolumeSlider"},
	{"MRRequestDetailsInitiatorWorkout", "Workout"}, {"MRUIContextGroupSession", "MRUIContextGroupSession"},
	{"MRUIContextGroupSessionNearby", "MRUIContextGroupSessionNearby"}, {"MRUIContextNowPlaying", "MRUIContextNowPlaying"},
	{"MRUIContextRouteRecommendation", "MRUIContextRouteRecommendation"}, {"MRUIContextScreenMirroring", "MRUIContextScreenMirroring"},
	{"MRUIContextUnknown", "MRUIContextUnknown"}, {"MRUpdateActiveSystemEndpointRequestUserInfoKey", "MRUpdateActiveSystemEndpointRequestUserInfoKey"},
	{"MRUserSettingsSystemVolumeCapabilitiesOverrideDidChange", "MRUserSettingsSystemVolumeCapabilitiesOverrideDidChange"},
	{"MRUserSettingsSystemVolumeOverrideDidChange", "MRUserSettingsSystemVolumeOverrideDidChange"},
	{"_MRCriticalSectionMonitorDidBecomeCriticalNotification", "_MRCriticalSectionMonitorDidBecomeCriticalNotification"},
	{"_MRCriticalSectionMonitorDidStopBeingCriticalNotification", "_MRCriticalSectionMonitorDidStopBeingCriticalNotification"},
	{"_MRDeviceInfoDidChangeNotification", "_MRDeviceInfoDidChangeNotification"},
	{"_MRGroupSessionEligibilityDidChangeNotification", "_MRGroupSessionEligibilityDidChangeNotification"},
	{"_MRGroupSessionEligibilityStatusDataUserInfoKey", "_MRGroupSessionEligibilityStatusDataUserInfoKey"},
	{"_MRGroupSessionInfoDataUserInfoKey", "_MRGroupSessionInfoDataUserInfoKey"},
	{"_MRGroupSessionInfoDidChangeNotification", "_MRGroupSessionInfoDidChangeNotification"},
	{"_MRGroupSessionMembersInitialSyncKey", "_MRGroupSessionMembersInitialSyncKey"},
	{"_MRGroupSessionParticipantsInitialSyncKey", "_MRGroupSessionParticipantsInitialSyncKey"},
	{"_MRGroupSessionPendingParticipantsInitialSyncKey", "_MRGroupSessionPendingParticipantsInitialSyncKey"},
	{"_MRGroupSessionPlaceholderInitialSyncKey", "_MRGroupSessionPlaceholderInitialSyncKey"},
	{"_MRGroupSessionStateInitialSyncKey", "_MRGroupSessionStateInitialSyncKey"},
	{"_MRGroupSessionTokenInitialSyncKey", "_MRGroupSessionTokenInitialSyncKey"},
	{"_MRMediaRemoteActiveOriginDidChangeNotification", "_MRMediaRemoteActiveOriginDidChangeNotification"},
	{"_MRMediaRemoteActivePlayerDidChange", "_MRMediaRemoteActivePlayerDidChange"},
	{"_MRMediaRemoteActiveSystemEndpointDidChangeNotification", "_kMRMediaRemoteActiveSystemEndpointDidChangeNotification"},
	{"_MRMediaRemoteApplicationClientStateDidChange", "_MRMediaRemoteApplicationClientStateDidChange"},
	{"_MRMediaRemoteApplicationDidForegroundNotification", "_MRMediaRemoteApplicationDidForegroundNotification"},
	{"_MRMediaRemoteApplicationDisplayNameDidChangeNotification", "_MRMediaRemoteApplicationDisplayNameDidChangeNotification"},
	{"_MRMediaRemoteApplicationHasDefaultSupportedCommandsUserInfoKey", "_MRMediaRemoteApplicationHasSupportedCommandsUserInfoKey"},
	{"_MRMediaRemoteDefaultSupportedCommandsDidChangeNotification", "_MRMediaRemoteDefaultSupportedCommandsDidChangeNotification"},
	{"_MRMediaRemoteDeviceAvailableForMediaSuggestionsNotification", "_MRMediaRemoteDeviceAvailableForMediaSuggestionsNotification"},
	{"_MRMediaRemoteIsImplicitNowPlayingNotificationUserInfoKey", "_MRMediaRemoteIsImplicitNowPlayingNotificationUserInfoKey"},
	{"_MRMediaRemoteIsImplicitPlayerNotificationUserInfoKey", "_MRMediaRemoteIsImplicitPlayerNotificationUserInfoKey"},
	{"_MRMediaRemoteIsRestoringClientStateUserInfoKey", "_MRMediaRemoteIsRestoringClientStateUserInfoKey"},
	{"_MRMediaRemoteNowPlayingApplicationDidRegister", "_MRMediaRemoteNowPlayingApplicationDidRegister"},
	{"_MRMediaRemoteNowPlayingApplicationDidUnregister", "_MRMediaRemoteNowPlayingApplicationDidUnregister"},
	{"_MRMediaRemoteNowPlayingPlayerDidRegister", "_MRMediaRemoteNowPlayingPlayerDidRegister"},
	{"_MRMediaRemoteNowPlayingPlayerDidUnregister", "_MRMediaRemoteNowPlayingPlayerDidUnregister"},
	{"_MRMediaRemoteOriginDidRegisterNotification", "_MRMediaRemoteOriginDidRegisterNotification"},
	{"_MRMediaRemoteOriginDidUnregisterNotification", "_MRMediaRemoteOriginDidUnregisterNotification"},
	{"_MRMediaRemoteOriginLastPlayingTimestampUserInfoKey", "_MRMediaRemoteOriginLastPlayingTimestampUserInfoKey"},
	{"_MRMediaRemoteOriginNowPlayingApplicationDidChangeNotification", "_MRMediaRemoteOriginNowPlayingApplicationDidChangeNotification"},
	{"_MRMediaRemotePickedRouteIsMutedUserInfoKey", "_MRMediaRemotePickedRouteIsMutedUserInfoKey"},
	{"_MRMediaRemotePickedRouteVolumeControlAvailabilityDidChangeNotification", "_MPMediaRemotePickedRouteVolumeControlAvailabilityDidChangeNotification"},
	{"_MRMediaRemotePickedRouteVolumeDidChangeNotification", "_MPMediaRemotePickedRouteVolumeDidChangeNotification"},
	{"_MRMediaRemotePlaybackDidTimeoutNotification", "_MRMediaRemotePlaybackDidTimeoutNotification"},
	{"_MRMediaRemotePlayerIsPlayingDidChangeNotification", "_MRMediaRemotePlayerIsPlayingDidChangeNotification"},
	{"_MRMediaRemotePlayerNowPlayingInfoDidChangeNotification", "_MRMediaRemotePlayerNowPlayingInfoDidChangeNotification"},
	{"_MRMediaRemotePlayerPlaybackStateDidChangeNotification", "_MRMediaRemotePlayerPlaybackStateDidChangeNotification"},
	{"_MRMediaRemotePlayerStateDidChange", "_MRMediaRemotePlayerStateDidChange"},
	{"_MRMediaRemotePlayerSupportedCommandsDidChangeNotification", "_MRMediaRemotePlayerSupportedCommandsDidChangeNotification"},
	{"_MRMediaRemoteWillSendCommandToPlayerNotification", "_MRMediaRemoteWillSendCommandToPlayerNotification"},
	{"_MRNowPlayingPlaybackQueueChangedNotification", "_kMRNowPlayingPlaybackQueueChangedNotification"},
	{"_MRPlayerPlaybackQueueContentItemArtworkChangedNotification", "_MRPlayerPlaybackQueueContentItemArtworkChangedNotification"},
	{"_MRPlayerPlaybackQueueContentItemsChangedNotification", "_MRPlayerPlaybackQueueContentItemsChangedNotification"},
	{"_MRPlayerPlaybackQueueNowPlayingItemDidChangeUserInfoKey", "_MRPlayerPlaybackQueueNowPlayingItemDidChangeUserInfoKey"},
	{"_MRUserIdentityDataUserInfoKey", "_MRUserIdentityDataUserInfoKey"}, {"_MRUserIdentityDidChangeNotification", "_MRUserIdentityDidChangeNotification"},
	{"_kMRMediaRemotePlaybackErrorDataUserInfoKey", "_kMRMediaRemotePlaybackErrorDataUserInfoKey"},
	{"_kMRPlaybackQueueRequestIDUserInfoKey", "_kMRPlaybackQueueRequestIDUserInfoKey"},
	{"kMRAVEndpointExternalDeviceInvalidatedNotification", "kMRAVEndpointExternalDeviceInvalidatedNotification"},
	{"kMRAVEndpointIdentifierUserInfoKey", "kMRAVEndpointIdentifierUserInfoKey"},
	{"kMRAVEndpointOutputDeviceIdentifierUserInfoKey", "kMRAVEndpointOutputDeviceIdentifierUserInfoKey"},
	{"kMRAVEndpointOutputDevicesDidChangeNotification", "kMRAVEndpointOutputDevicesDidChangeNotification"},
	{"kMRAVEndpointPredictedOutputDeviceDidChangeNotification", "kMRAVEndpointPredictedOutputDeviceDidChangeNotification"},
	{"kMRAVEndpointTopologyModificationFailureReasonUserInfoKey", "kMRAVEndpointTopologyModificationFailureReasonUserInfoKey"},
	{"kMRAVEndpointVolumeControlCapabilitiesDidChangeNotification", "kMRAVEndpointVolumeControlCapabilitiesDidChangeNotification"},
	{"kMRAVEndpointVolumeControlCapabilitiesUserInfoKey", "kMRAVEndpointVolumeControlCapabilitiesUserInfoKey"},
	{"kMRAVEndpointVolumeDidChangeNotification", "kMRAVEndpointVolumeDidChangeNotification"},
	{"kMRAVEndpointVolumeUserInfoKey", "kMRAVEndpointVolumeUserInfoKey"},
	{"kMRAVOutputContextDevicesDidChangeNotification", "kMRAVOutputContextDevicesDidChangeNotification"},
	{"kMRAVOutputContextIdentifierUserInfoKey", "kMRAVOutputContextIdentifierUserInfoKey"},
	{"kMRAVOutputContextOutputDeviceIdentifierUserInfoKey", "kMRAVOutputContextOutputDeviceIdentifierUserInfoKey"},
	{"kMRAVOutputContextPredictedOutputDeviceDidChangeNotification", "kMRAVOutputContextPredictedOutputDeviceDidChangeNotification"},
	{"kMRActiveDeviceInfoDidChangeNotification", "kMRActiveDeviceInfoDidChangeNotification"},
	{"kMRActiveNowPlayingPlayerPathDataUserInfoKey", "kMRActiveNowPlayingPlayerPathDataUserInfoKey"},
	{"kMRActiveNowPlayingPlayerPathUserInfoKey", "kMRActiveNowPlayingPlayerPathUserInfoKey"},
	{"kMRApplicationActivityHasBegunNotification", "kMRApplicationActivityHasBegunNotification"},
	{"kMRApplicationActivityHasEndedNotification", "kMRApplicationActivityHasEndedNotification"},
	{"kMRApplicationActivityStatusDidChangeNotification", "kMRApplicationActivityStatusDidChangeNotification"},
	{"kMRApplicationActivityUserInfoDataKey", "kMRApplicationActivityUserInfoDataKey"},
	{"kMRApplicationActivityUserInfoKey", "kMRApplicationActivityUserInfoKey"}, {"kMRChangeActiveSystemEndpointChangeTypeKey", "changeType"},
	{"kMRChangeActiveSystemEndpointClientKey", "client"}, {"kMRChangeActiveSystemEndpointIsLocalKey", "isLocal"},
	{"kMRChangeActiveSystemEndpointReasonKey", "reason"}, {"kMRChangeActiveSystemEndpointTimeSinceLastChangeKey", "timeSinceLastChange"},
	{"kMRChangeActiveSystemEndpointTypeKey", "endpointType"}, {"kMRChangeActiveSystemReasonExternalDevice", "External device change request"},
	{"kMRChangeActiveSystemReasonFallbackCouldNotResolve", "Fallback to local: could not resolve UID"},
	{"kMRChangeActiveSystemReasonInvalidRoute", "Fallback to local: Invalid route connection"}, {"kMRChangeActiveSystemReasonMigrate", "Queue handoff"},
	{"kMRConnectionAllowAuthenticationPromptKey", "allowsAuthenticationPrompt"}, {"kMRConnectionCreateIOStreamsDurationKey", "createIOStreamsDuration"},
	{"kMRConnectionFailureReasonKey", "connectionFailureReason"}, {"kMRConnectionIsRetryKey", "isRetry"},
	{"kMRConnectionLoadDeviceInfoDurationKey", "loadDeviceInfoDuration"}, {"kMRConnectionOpenSecuritySessionDurationKey", "openSecuritySessionDuration"},
	{"kMRConnectionReasonKey", "reason"}, {"kMRConnectionRegisterCustomOriginDurationKey", "registerCustomOriginDuration"},
	{"kMRConnectionSyncClientStateDurationKey", "syncClientStateDuration"},
	{"kMRCredentialRequirementCharacterCountUserInfoKey", "kMRCredentialRequirementCharacterCountUserInfoKey"},
	{"kMRCredentialRequirementTypeUserInfoKey", "kMRCredentialRequirementTypeUserInfoKey"},
	{"kMRDeviceInfoDidChangeNotification", "kMRDeviceInfoDidChangeNotification"}, {"kMRDisconnectionRetryCount", "retryCount"},
	{"kMRDisconnectionWillAttemptReconnection", "willAttemptReconnection"}, {"kMREventAppBundleIntKey", "appBundleInt"},
	{"kMREventAppBundleKey", "appBundle"}, {"kMREventChangeActiveSystemEndpoint", "com.apple.mediaremote.change-active-system-endpoint"},
	{"kMREventConnection", "com.apple.mediaremote.connection"}, {"kMREventDestinationCountKey", "destinationCount"},
	{"kMREventDestinationKey", "destination"}, {"kMREventDisconnection", "com.apple.mediaremote.disconnection"}, {"kMREventDurationKey", "duration"},
	{"kMREventErrorCodeKey", "errorCode"}, {"kMREventErrorDescriptionKey", "errorDescription"}, {"kMREventErrorDomainKey", "errorDomain"},
	{"kMREventGroupSessionCreate", "com.apple.mediaremote.group-session.create"}, {"kMREventGroupSessionEnd", "com.apple.mediaremote.group-session.end"},
	{"kMREventGroupSessionIsHostKey", "isHost"}, {"kMREventGroupSessionJoin", "com.apple.mediaremote.group-session.join"},
	{"kMREventGroupSessionJoinAttempt", "com.apple.mediaremote.group-session.join-attempt"},
	{"kMREventGroupSessionJoinAttemptWHAConnectionDurationKey", "whaConnectionDuration"},
	{"kMREventGroupSessionJoinAttemptWHAReconDurationKey", "whaReconDuration"},
	{"kMREventGroupSessionJoinPresenceAssertionDurationKey", "presenceAssertionDuration"},
	{"kMREventGroupSessionJoinProviderJoinDurationKey", "providerJoinDuration"},
	{"kMREventGroupSessionJoinRequestAutoApprovedReasonKey", "autoApproveReasonEnum"}, {"kMREventGroupSessionJoinRequestHasOOBKeysKey", "hasOobKeys"},
	{"kMREventGroupSessionJoinRequestIsProxy", "proxy"},
	{"kMREventGroupSessionJoinRequestReceived", "com.apple.mediaremote.group-session.join-request-received"},
	{"kMREventGroupSessionJoinRequestSent", "com.apple.mediaremote.group-session.join-request-sent"},
	{"kMREventGroupSessionJoinResponseApprovedKey", "approved"},
	{"kMREventGroupSessionJoinResponseReceived", "com.apple.mediaremote.group-session.join-response-received"},
	{"kMREventGroupSessionJoinResponseSent", "com.apple.mediaremote.group-session.join-response-sent"},
	{"kMREventGroupSessionJoinResponseSentByHostKey", "sentByHost"}, {"kMREventGroupSessionJoinSessionYieldDurationKey", "sessionYieldDuration"},
	{"kMREventGroupSessionJoinStateConnectedDurationKey", "stateConnectedDuration"},
	{"kMREventGroupSessionJoinStateJoinedDurationKey", "stateJoinedDuration"},
	{"kMREventGroupSessionLeaderLost", "com.apple.mediaremote.group-session.leader-lost"},
	{"kMREventGroupSessionNearbyNotificationDisplayed", "com.apple.mediaremote.group-session.nearby-notification-displayed"},
	{"kMREventGroupSessionPreLMIRequestReceived", "com.apple.mediaremote.group-session.pre-lmi-request"},
	{"kMREventGroupSessionPreLMIResponseSent", "com.apple.mediaremote.group-session.pre-lmi-response"},
	{"kMREventInformationalErrorCodeKey", "informationalErrorCode"}, {"kMREventJoinSessionModeKey", "joinModeEnum"},
	{"kMREventNearbyNotificationTypeKey", "notificationType"}, {"kMREventOriginatorKey", "originator"},
	{"kMREventQueueMigrate", "com.apple.mediaremote.qhop"}, {"kMREventSendMRCommand", "com.apple.mediaremote.send-mr-command"},
	{"kMREventSessionCreatedNearbyGroupDurationKey", "nearbyGroupDuration"},
	{"kMREventSessionCreatedNearbyInvitationDurationKey", "nearbyInvitationDuration"}, {"kMREventSessionCreatedRouteKey", "routeEnum"},
	{"kMREventTopologyModification", "com.apple.mediaremote.topology-modification"},
	{"kMREventVolumeModuleANCValueChanged", "com.apple.mediaremote.volume-module.anc-value-changed"},
	{"kMREventVolumeModuleExpand", "com.apple.mediaremote.volume-module-expand"}, {"kMREventVolumeModuleNewValueKey", "newValue"},
	{"kMREventVolumeModuleOutputContextDescriptionKey", "outputContextDescription"}, {"kMREventVolumeModulePreviousValueKey", "previousValue"},
	{"kMREventVolumeModuleSpatialValueChanged", "com.apple.mediaremote.volume-module.spatial-value-changed"},
	{"kMRExternalDeviceAllowPairingTXTRecordKey", "AllowPairing"}, {"kMRExternalDeviceBluetoothAddressTXTRecordKey", "BluetoothAddress"},
	{"kMRExternalDeviceBonjourTypeGeneric", "_mediaremote._tcp."}, {"kMRExternalDeviceBonjourTypeTelevision", "_mediaremotetv._tcp."},
	{"kMRExternalDeviceConnectionStateDidChangeNotification", "kMRExternalDeviceConnectionStateDidChangeNotification"},
	{"kMRExternalDeviceConnectionStateUserInfoKey", "kMRExternalDeviceConnectionStateUserInfoKey"},
	{"kMRExternalDeviceEndpointDidChangeNotification", "kMRExternalDeviceEndpointDidChangeNotification"},
	{"kMRExternalDeviceEndpointUserInfoKeyEndpoint", "kMRExternalDeviceEndpointUserInfoKeyEndpoint"},
	{"kMRExternalDeviceLocalAirPlayReceiverPairingIdentityKey", "LocalAirPlayReceiverPairingIdentity"},
	{"kMRExternalDeviceModelNameTXTRecordKey", "ModelName"}, {"kMRExternalDeviceNameTXTRecordKey", "Name"},
	{"kMRExternalDeviceRemoteNowPlayingArtworkChanged", "kMRTelevisionRemoteNowPlayingArtworkChanged"},
	{"kMRExternalDeviceSystemBuildVersionTXTRecordKey", "SystemBuildVersion"}, {"kMRExternalDeviceUniqueIdentifierTXTRecordKey", "UniqueIdentifier"},
	{"kMRExternalManagedConfigDeviceIDKey", "macAddress"}, {"kMRLanguageOptionCharacteristicContainsOnlyForcedSubtitles", "public.subtitles.forced-only"},
	{"kMRLanguageOptionCharacteristicDescribesMusicAndSound", "public.accessibility.describes-music-and-sound"},
	{"kMRLanguageOptionCharacteristicDescribesVideo", "public.accessibility.describes-video"},
	{"kMRLanguageOptionCharacteristicDubbedTranslation", "public.translation.dubbed"},
	{"kMRLanguageOptionCharacteristicEasyToRead", "public.easy-to-read"},
	{"kMRLanguageOptionCharacteristicIsAuxiliaryContent", "public.auxiliary-content"},
	{"kMRLanguageOptionCharacteristicIsMainProgramContent", "public.main-program-content"},
	{"kMRLanguageOptionCharacteristicLanguageTranslation", "public.translation"},
	{"kMRLanguageOptionCharacteristicTranscribesSpokenDialog", "public.accessibility.transcribes-spoken-dialog"},
	{"kMRLanguageOptionCharacteristicVoiceOverTranslation", "public.translation.voice-over"},
	{"kMRMediaRemoteActiveEndpointChangeTypeUserInfoKey", "kMRMediaRemoteActiveEndpointChangeTypeUserInfoKey"},
	{"kMRMediaRemoteActiveEndpointReasonUserInfoKey", "kMRMediaRemoteActiveEndpointReasonUserInfoKey"},
	{"kMRMediaRemoteActiveEndpointTypeUserInfoKey", "kMRMediaRemoteActiveEndpointTypeUserInfoKey"},
	{"kMRMediaRemoteActiveOriginDidChangeNotification", "kMRMediaRemoteActiveOriginDidChangeNotification"},
	{"kMRMediaRemoteActivePlayerDidChange", "kMRMediaRemoteActivePlayerDidChange"},
	{"kMRMediaRemoteActivePlayerPathsDidChange", "kMRMediaRemoteActivePlayerPathsDidChange"},
	{"kMRMediaRemoteActiveSystemEndpointDidChangeNotification", "kMRMediaRemoteActiveSystemEndpointDidChangeNotification"},
	{"kMRMediaRemoteApplicationClientStateDidChange", "kMRMediaRemoteApplicationClientStateDidChange"},
	{"kMRMediaRemoteApplicationDidForegroundNotification", "kMRMediaRemoteApplicationDidForeground"},
	{"kMRMediaRemoteApplicationDidReportPlaybackErrorNotification", "kMRMediaRemoteApplicationDidReportPlaybackErrorNotification"},
	{"kMRMediaRemoteApplicationDisplayNameDidChangeNotification", "kMRMediaRemoteApplicationDisplayNameDidChangeNotification"},
	{"kMRMediaRemoteApplicationFinishedLoadingContentNotification", "kMRMediaRemoteApplicationFinishedLoadingContentNotification"},
	{"kMRMediaRemoteApplicationForegroundUserInfoKey", "kMRMediaRemoteApplicationForegroundUserInfoKey"},
	{"kMRMediaRemoteApplicationInitiatedPlaybackOfContentItemNotification", "kMRMediaRemoteApplicationInitiatedPlaybackOfContentItemNotification"},
	{"kMRMediaRemoteApplicationInvalidatedBrowsableContentDataSourceNotification", "kMRMediaRemoteApplicationInvalidatedBrowsableContentDataSourceNotification"},
	{"kMRMediaRemoteAudioFormatContentInfoDidChange", "kMRMediaRemoteAudioFormatContentInfoDidChange"},
	{"kMRMediaRemoteAvailableOriginsDidChangeNotification", "kMRMediaRemoteAvailableOriginsDidChangeNotification"},
	{"kMRMediaRemoteBrowsableContentAPIChangedNotification", "kMRMediaRemoteBrowsableContentAPIChangedNotification"},
	{"kMRMediaRemoteBrowsableContentBundleIdentifierUserInfoKey", "kMRMediaRemoteBrowsableContentBundleIdentifierUserInfoKey"},
	{"kMRMediaRemoteBrowsableContentEndpointChangedNotification", "kMRMediaRemoteBrowsableContentEndpointChangedNotification"},
	{"kMRMediaRemoteBrowsableContentErrorCodeKey", "kMRMediaRemoteBrowsableContentErrorCodeKey"},
	{"kMRMediaRemoteBrowsableContentErrorDomainKey", "kMRMediaRemoteBrowsableContentErrorDomainKey"},
	{"kMRMediaRemoteBrowsableContentErrorLocalizedDescriptionKey", "kMRMediaRemoteBrowsableContentErrorLocalizedDescriptionKey"},
	{"kMRMediaRemoteBrowsableContentNowPlayingIdentifiersUpdatedNotification", "kMRMediaRemoteBrowsableContentNowPlayingIdentifiersUpdatedNotification"},
	{"kMRMediaRemoteCommandBundleIdentifierUserInfoKey", "kMRMediaRemoteCommandBundleIdentifierUserInfoKey"},
	{"kMRMediaRemoteCommandInfoCanBeControlledByScrubbingKey", "kMRMediaRemoteCommandInfoCanBeControlledByScrubbingKey"},
	{"kMRMediaRemoteCommandInfoCurrentPlaybackSessionTypes", "kMRMediaRemoteCommandInfoCurrentPlaybackSessionTypes"},
	{"kMRMediaRemoteCommandInfoCurrentQueueEndAction", "kMRMediaRemoteCommandInfoCurrentQueueEndAction"},
	{"kMRMediaRemoteCommandInfoDialogOptions", "kMRMediaRemoteCommandInfoDialogOptions"},
	{"kMRMediaRemoteCommandInfoDisabledReason", "kMRMediaRemoteCommandInfoDisabledReason"},
	{"kMRMediaRemoteCommandInfoDoNotProxy", "kMRMediaRemoteCommandInfoDoNotProxy"},
	{"kMRMediaRemoteCommandInfoDoNotSync", "kMRMediaRemoteCommandInfoDoNotSync"},
	{"kMRMediaRemoteCommandInfoExtendedSupportedPlaybackRates", "kMRMediaRemoteCommandInfoExtendedSupportedPlaybackRates"},
	{"kMRMediaRemoteCommandInfoIsActiveKey", "kMRMediaRemoteCommandInfoIsActiveKey"},
	{"kMRMediaRemoteCommandInfoLastSectionContentItemID", "kMRMediaRemoteCommandInfoLastSectionContentItemID"},
	{"kMRMediaRemoteCommandInfoLocalizedShortTitleKey", "kMRMediaRemoteCommandInfoLocalizedShortTitleKey"},
	{"kMRMediaRemoteCommandInfoLocalizedTitleKey", "kMRMediaRemoteCommandInfoLocalizedTitleKey"},
	{"kMRMediaRemoteCommandInfoMaximumRatingKey", "kMRMediaRemoteCommandInfoMaximumRatingKey"},
	{"kMRMediaRemoteCommandInfoMinimumRatingKey", "kMRMediaRemoteCommandInfoMinimumRatingKey"},
	{"kMRMediaRemoteCommandInfoNumberOfAvailableSkips", "kMRMediaRemoteCommandInfoNumberOfAvailableSkips"},
	{"kMRMediaRemoteCommandInfoPlaybackQueueType", "kMRMediaRemoteCommandInfoPlaybackQueueType"},
	{"kMRMediaRemoteCommandInfoPlaybackSessionIdentifier", "kMRMediaRemoteCommandInfoPlaybackSessionIdentifier"},
	{"kMRMediaRemoteCommandInfoPlaybackSessionPriority", "kMRMediaRemoteCommandInfoPlaybackSessionPriority"},
	{"kMRMediaRemoteCommandInfoPlaybackSessionRequirements", "kMRMediaRemoteCommandInfoPlaybackSessionRequirements"},
	{"kMRMediaRemoteCommandInfoPlaybackSessionRevision", "kMRMediaRemoteCommandInfoPlaybackSessionRevision"},
	{"kMRMediaRemoteCommandInfoPreferredIntervalsKey", "kMRMediaRemoteCommandInfoPreferredIntervalsKey"},
	{"kMRMediaRemoteCommandInfoPreferredPlaybackRate", "kMRMediaRemoteCommandInfoPreferredPlaybackRate"},
	{"kMRMediaRemoteCommandInfoPresentationStyleKey", "kMRMediaRemoteCommandInfoPresentationStyleKey"},
	{"kMRMediaRemoteCommandInfoPreservesQueueEndActionKey", "kMRMediaRemoteCommandInfoPreservesQueueEndActionKey"},
	{"kMRMediaRemoteCommandInfoPreservesRepeatModeKey", "kMRMediaRemoteCommandInfoPreservesRepeatModeKey"},
	{"kMRMediaRemoteCommandInfoPreservesShuffleModeKey", "kMRMediaRemoteCommandInfoPreservesShuffleModeKey"},
	{"kMRMediaRemoteCommandInfoProactiveCommandOptions", "kMRMediaRemoteCommandInfoProactiveCommandOptions"},
	{"kMRMediaRemoteCommandInfoPurchaseCommandState", "kMRMediaRemoteCommandInfoPurchaseCommandState"},
	{"kMRMediaRemoteCommandInfoRepeatMode", "kMRMediaRemoteCommandInfoRepeatMode"},
	{"kMRMediaRemoteCommandInfoShuffleMode", "kMRMediaRemoteCommandInfoShuffleMode"},
	{"kMRMediaRemoteCommandInfoSkipFrequency", "kMRMediaRemoteCommandInfoSkipFrequency"},
	{"kMRMediaRemoteCommandInfoSkipInterval", "kMRMediaRemoteCommandInfoSkipInterval"},
	{"kMRMediaRemoteCommandInfoSleepTimerFireDate", "kMRMediaRemoteCommandInfoSleepTimerFireDate"},
	{"kMRMediaRemoteCommandInfoSleepTimerStopMode", "kMRMediaRemoteCommandInfoSleepTimerStopMode"},
	{"kMRMediaRemoteCommandInfoSleepTimerTime", "kMRMediaRemoteCommandInfoSleepTimerTime"},
	{"kMRMediaRemoteCommandInfoSpecializedQueues", "kMRMediaRemoteCommandInfoSpecializedQueues"},
	{"kMRMediaRemoteCommandInfoSupportedCustomPlaybackQueueIdentifiers", "kMRMediaRemoteCommandInfoSupportedCustomPlaybackQueueIdentifiers"},
	{"kMRMediaRemoteCommandInfoSupportedInsertionPositions", "kMRMediaRemoteCommandInfoSupportedInsertionPositions"},
	{"kMRMediaRemoteCommandInfoSupportedPlaybackQueueTypes", "kMRMediaRemoteCommandInfoSupportedPlaybackQueueTypes"},
	{"kMRMediaRemoteCommandInfoSupportedPlaybackRates", "kMRMediaRemoteCommandInfoSupportedPlaybackRates"},
	{"kMRMediaRemoteCommandInfoSupportedPlaybackSessionIdentifiers", "kMRMediaRemoteCommandInfoSupportedPlaybackSessionIdentifiers"},
	{"kMRMediaRemoteCommandInfoSupportedPlaybackSessionTypes", "kMRMediaRemoteCommandInfoSupportedPlaybackSessionTypes"},
	{"kMRMediaRemoteCommandInfoSupportedQueueEndActions", "kMRMediaRemoteCommandInfoSupportedQueueEndActions"},
	{"kMRMediaRemoteCommandInfoSupportedRepeatModes", "kMRMediaRemoteCommandInfoSupportedRepeatModes"},
	{"kMRMediaRemoteCommandInfoSupportedShuffleModes", "kMRMediaRemoteCommandInfoSupportedShuffleModes"},
	{"kMRMediaRemoteCommandInfoSupportsReferencePosition", "kMRMediaRemoteCommandInfoSupportsReferencePosition"},
	{"kMRMediaRemoteCommandInfoTailInsertionContentItemID", "kMRMediaRemoteCommandInfoTailInsertionContentItemID"},
	{"kMRMediaRemoteCommandInfoTransitionStyle", "kMRMediaRemoteCommandInfoTransitionStyle"},
	{"kMRMediaRemoteCommandInfoUpNextItemCount", "kMRMediaRemoteCommandInfoUpNextItemCount"},
	{"kMRMediaRemoteCommandInfoVocalsControlActive", "kMRMediaRemoteCommandInfoVocalsControlActive"},
	{"kMRMediaRemoteCommandInfoVocalsControlContinuous", "kMRMediaRemoteCommandInfoVocalsControlContinuous"},
	{"kMRMediaRemoteCommandInfoVocalsControlLevel", "kMRMediaRemoteCommandInfoVocalsControlLevel"},
	{"kMRMediaRemoteCommandInfoVocalsControlMaxLevel", "kMRMediaRemoteCommandInfoVocalsControlMaxLevel"},
	{"kMRMediaRemoteCommandInfoVocalsControlMinLevel", "kMRMediaRemoteCommandInfoVocalsControlMinLevel"},
	{"kMRMediaRemoteCommandPIDUserInfoKey", "kMRMediaRemoteCommandPIDUserInfoKey"},
	{"kMRMediaRemoteCommandResponseUserInfoKey", "kMRMediaRemoteCommandResponseUserInfoKey"},
	{"kMRMediaRemoteContentItemsUpdatedNotification", "kMRMediaRemoteContentItemsUpdatedNotification"},
	{"kMRMediaRemoteElectedPlayerDidChangeNotification", "kMRMediaRemoteElectedPlayerDidChangeNotification"},
	{"kMRMediaRemoteElectedPlayerReasonUserInfoKey", "kMRMediaRemoteElectedPlayerReasonUserInfoKey"},
	{"kMRMediaRemoteErrorExternalDevicePairingLockOutDelayUserInfoKey", "kMRMediaRemoteErrorExternalDevicePairingLockOutDelayUserInfoKey"},
	{"kMRMediaRemoteErrorTelevisionPairingLockOutDelayUserInfoKey", "kMRMediaRemoteErrorTelevisionPairingLockOutDelayUserInfoKey"},
	{"kMRMediaRemoteExternalScreenTypeDidChangeNotification", "kMRMediaRemoteExternalScreenTypeDidChangeNotification"},
	{"kMRMediaRemoteExternalScreenTypeUserInfoKey", "kMRMediaRemoteExternalScreenTypeUserInfoKey"},
	{"kMRMediaRemoteFrameworkBundleIdentifier", "com.apple.MediaRemote"}, {"kMRMediaRemoteFrameworkErrorDomain", "kMRMediaRemoteFrameworkErrorDomain"},
	{"kMRMediaRemoteIndexPathDataUserInfoKey", "kMRMediaRemoteIndexPathDataUserInfoKey"},
	{"kMRMediaRemoteLockScreenControlsDidActivateNotification", "kMRMediaRemoteLockScreenControlsDidActivateNotification"},
	{"kMRMediaRemoteLockScreenControlsDidAppearNotification", "kMRMediaRemoteLockScreenControlsDidAppearNotification"},
	{"kMRMediaRemoteLockScreenControlsDidDeactivateNotification", "kMRMediaRemoteLockScreenControlsDidDeactivateNotification"},
	{"kMRMediaRemoteLockScreenControlsDidDisappearNotification", "kMRMediaRemoteLockScreenControlsDidDisappearNotification"},
	{"kMRMediaRemoteLockScreenControlsPlayerPathDidChangeNotification", "kMRMediaRemoteLockScreenControlsPlayerPathDidChangeNotification"},
	{"kMRMediaRemoteMediaControlsConfigurationKey", "kMRMediaRemoteMediaControlsConfigurationKey"},
	{"kMRMediaRemoteMediaControlsLanguageOptionsCenterKey", "kMRMediaRemoteMediaControlsLanguageOptionsCenterKey"},
	{"kMRMediaRemoteMediaControlsLanguageOptionsRouteUIDKey", "kMRMediaRemoteMediaControlsLanguageOptionsRouteUIDKey"},
	{"kMRMediaRemoteMediaTypeAudio", "kMRMediaRemoteNowPlayingInfoTypeAudio"}, {"kMRMediaRemoteMediaTypeAudioBook", "MRMediaRemoteMediaTypeAudioBook"},
	{"kMRMediaRemoteMediaTypeITunesRadio", "kMRMediaRemoteMediaTypeITunesRadio"}, {"kMRMediaRemoteMediaTypeITunesU", "MRMediaRemoteMediaTypeITunesU"},
	{"kMRMediaRemoteMediaTypeImage", "kMRMediaRemoteMediaTypeImage"}, {"kMRMediaRemoteMediaTypeMusic", "MRMediaRemoteMediaTypeMusic"},
	{"kMRMediaRemoteMediaTypePodcast", "MRMediaRemoteMediaTypePodcast"}, {"kMRMediaRemoteMediaTypeVideo", "kMRMediaRemoteNowPlayingInfoTypeVideo"},
	{"kMRMediaRemoteNowPlayingApplicationClientStateDidChange", "kMRMediaRemoteNowPlayingApplicationClientStateDidChange"},
	{"kMRMediaRemoteNowPlayingApplicationDidChangeNotification", "kMRMediaRemoteNowPlayingApplicationDidChangeNotification"},
	{"kMRMediaRemoteNowPlayingApplicationDidForegroundNotification", "kMRMediaRemoteNowPlayingApplicationDidForegroundNotification"},
	{"kMRMediaRemoteNowPlayingApplicationDidRegister", "kMRMediaRemoteNowPlayingApplicationDidRegister"},
	{"kMRMediaRemoteNowPlayingApplicationDidRegisterCanBeNowPlaying", "kMRMediaRemoteNowPlayingApplicationDidRegisterCanBeNowPlaying"},
	{"kMRMediaRemoteNowPlayingApplicationDidUnregister", "kMRMediaRemoteNowPlayingApplicationDidUnregister"},
	{"kMRMediaRemoteNowPlayingApplicationDidUnregisterCanBeNowPlaying", "kMRMediaRemoteNowPlayingApplicationDidUnregisterCanBeNowPlaying"},
	{"kMRMediaRemoteNowPlayingApplicationDisplayNameDidChangeNotification", "kMRMediaRemoteNowPlayingApplicationDisplayNameDidChangeNotification"},
	{"kMRMediaRemoteNowPlayingApplicationDisplayNameUserInfoKey", "kMRMediaRemoteNowPlayingApplicationDisplayNameUserInfoKey"},
	{"kMRMediaRemoteNowPlayingApplicationIsPlayingDidChangeNotification", "kMRMediaRemoteNowPlayingApplicationIsPlayingDidChangeNotification"},
	{"kMRMediaRemoteNowPlayingApplicationIsPlayingUserInfoKey", "kMRMediaRemoteNowPlayingApplicationIsPlayingUserInfoKey"},
	{"kMRMediaRemoteNowPlayingApplicationPIDUserInfoKey", "kMRMediaRemoteNowPlayingApplicationPIDUserInfoKey"},
	{"kMRMediaRemoteNowPlayingApplicationPlaybackStateDidChangeNotification", "kMRMediaRemoteNowPlayingApplicationPlaybackStateDidChangeNotification"},
	{"kMRMediaRemoteNowPlayingCollectionInfoCollectionTypeAlbum", "kMRMediaRemoteNowPlayingCollectionInfoCollectionTypeAlbum"},
	{"kMRMediaRemoteNowPlayingCollectionInfoCollectionTypePlaylist", "kMRMediaRemoteNowPlayingCollectionInfoCollectionTypePlaylist"},
	{"kMRMediaRemoteNowPlayingCollectionInfoCollectionTypeRadio", "kMRMediaRemoteNowPlayingCollectionInfoCollectionTypeRadio"},
	{"kMRMediaRemoteNowPlayingCollectionInfoKeyCollectionType", "kMRMediaRemoteNowPlayingCollectionInfoKeyCollectionType"},
};

enum {
	kExpectedCount = (int)(sizeof(kExpectedSyms) / sizeof(kExpectedSyms[0])),
	kStringCount = (int)(sizeof(kExpectedStrings) / sizeof(kExpectedStrings[0])),
	kClassCount = 510,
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
				else if (strstr(nm, "/MediaServices.framework/") && ends_with(nm, "/MediaServices")) ++has_ext;
				else if (strstr(nm, "/ProtocolBuffer.framework/") && ends_with(nm, "/ProtocolBuffer")) ++has_ext;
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
	{"MRAVConcreteOutputContext", "MRAVOutputContext"},
	{"MRAVConcreteOutputDevice", "MRAVOutputDevice"},
	{"MRAVConcreteRoutingDiscoverySession", "MRAVRoutingDiscoverySession"},
	{"MRAVDistantEndpoint", "MRAVEndpoint"},
	{"MRAVDistantOutputDevice", "MRAVOutputDevice"},
	{"MRAVDistantRoutingDiscoverySession", "MRAVRoutingDiscoverySession"},
	{"MRAVLocalEndpoint", "MRAVOutputContextEndpoint"},
	{"MRAVOutputContextEndpoint", "MRAVEndpoint"},
	{"MRAVOutputDeviceTransport", "MRExternalDeviceTransport"},
	{"MRAVRoomOutputDevice", "MRAVOutputDevice"},
	{"MRAVRoutingDiscoverySessionWrapper", "NSProxy"},
	{"MRAVVirtualOutputDevice", "MRAVOutputDevice"},
	{"MRAVXPCPipeTransport", "MRExternalDeviceTransport"},
	{"MRAdjustVolumeMessage", "MRProtocolMessage"},
	{"MRAirPlayTransportConnection", "MRExternalDeviceTransportConnection"},
	{"MRApplicationConnectionProtocolMessage", "MRProtocolMessage"},
	{"MRAudioFadeMessage", "MRProtocolMessage"},
	{"MRAudioFadeResponseMessage", "MRProtocolMessage"},
	{"MRBlockGuard", "MSVBlockGuard"},
	{"MRClientUpdatesConfigMessage", "MRProtocolMessage"},
	{"MRCompositeMessage", "MRProtocolMessage"},
	{"MRConcreteEndpoint", "MRAVEndpoint"},
	{"MRConfigureConnectionMessage", "MRProtocolMessage"},
	{"MRConfigureConnectionServiceMessage", "MRConfigureConnectionMessage"},
	{"MRCoreUtilsPairingSession", "MRCryptoPairingSession"},
	{"MRCoreUtilsSystemPairingSession", "MRCoreUtilsPairingSession"},
	{"MRCreateApplicationConnectionMessage", "MRProtocolMessage"},
	{"MRCreateHostedEndpointRequestMessage", "MRProtocolMessage"},
	{"MRCreateHostedEndpointResponseMessage", "MRProtocolMessage"},
	{"MRCryptoPairingMessage", "MRProtocolMessage"},
	{"MRDeviceInfoMessage", "MRProtocolMessage"},
	{"MRDeviceInfoOutputDevice", "MRAVDistantOutputDevice"},
	{"MRDeviceInfoUpdateMessage", "MRDeviceInfoMessage"},
	{"MRDiscoveryUpdateEndpointsMessage", "MRProtocolMessage"},
	{"MRDiscoveryUpdateOutputDevicesMessage", "MRProtocolMessage"},
	{"MRDistantExternalDevice", "MRExternalDevice"},
	{"MRExternalClientConnection", "MRProtocolClientConnection"},
	{"MRExternalDevicePairingSession", "MRCryptoPairingSession"},
	{"MRExternalJSONClientConnection", "MRExternalClientConnection"},
	{"MRExternalOutputContextDataSource", "MROutputContextDataSource"},
	{"MRGameControllerMessage", "MRProtocolMessage"},
	{"MRGameControllerPropertiesMessage", "MRProtocolMessage"},
	{"MRGenericMessage", "MRProtocolMessage"},
	{"MRGetKeyboardSessionMessage", "MRProtocolMessage"},
	{"MRGetRemoteTextInputSessionMessage", "MRProtocolMessage"},
	{"MRGetVoiceInputDevicesMessage", "MRProtocolMessage"},
	{"MRGetVoiceInputDevicesResponseMessage", "MRProtocolMessage"},
	{"MRGetVolumeControlCapabilitiesMessage", "MRProtocolMessage"},
	{"MRGetVolumeControlCapabilitiesResultMessage", "MRProtocolMessage"},
	{"MRGetVolumeMessage", "MRProtocolMessage"},
	{"MRGetVolumeMutedMessage", "MRProtocolMessage"},
	{"MRGetVolumeMutedResultMessage", "MRProtocolMessage"},
	{"MRGetVolumeResultMessage", "MRProtocolMessage"},
	{"MRGroupSessionBannerRequest", "MRBaseBannerRequest"},
	{"MRIDSClientConnection", "MRProtocolClientConnection"},
	{"MRIDSCompanionTransport", "MRExternalDeviceTransport"},
	{"MRIDSCompanionTransportConnection", "MRExternalDeviceTransportConnection"},
	{"MRInvalidateApplicationConnectionMessage", "MRProtocolMessage"},
	{"MRKeyboardMessage", "MRProtocolMessage"},
	{"MRLazyProxy", "NSProxy"},
	{"MRLegacySendHIDEventMessage", "MRProtocolMessage"},
	{"MRLegacyVolumeControlCapabilitiesDidChangeMessage", "MRProtocolMessage"},
	{"MRLocalVolumeHUDPresentationRequest", "MRVolumeHUDPresentationRequest"},
	{"MRMicrophoneConnectionRequestMessage", "MRProtocolMessage"},
	{"MRMicrophoneConnectionResponseMessage", "MRProtocolMessage"},
	{"MRModifyOutputContextRequestMessage", "MRProtocolMessage"},
	{"MRMutableApplicationActivity", "MRApplicationActivity"},
	{"MRMutableTextEditingAttributes", "MRTextEditingAttributes"},
	{"MRMutableTextEditingSession", "MRTextEditingSession"},
	{"MRMutableVirtualVoiceInputDeviceDescriptor", "MRVirtualVoiceInputDeviceDescriptor"},
	{"MRMuteVolumeMessage", "MRProtocolMessage"},
	{"MRNotificationMessage", "MRProtocolMessage"},
	{"MRNowPlayingArtworkImage", "MRNowPlayingArtwork"},
	{"MRNowPlayingControllerDestination", "MRDestination"},
	{"MROriginClientPropertiesMessage", "MRProtocolMessage"},
	{"MROutputContextController", "MROutputContextDataSource"},
	{"MRPlaybackQueueRequestMessage", "MRProtocolMessage"},
	{"MRPlaybackSessionMigrateBeginMessage", "MRProtocolMessage"},
	{"MRPlaybackSessionMigrateEndMessage", "MRProtocolMessage"},
	{"MRPlaybackSessionMigratePostMessage", "MRProtocolMessage"},
	{"MRPlaybackSessionMigrateRequestMessage", "MRProtocolMessage"},
	{"MRPlaybackSessionMigrateResponseMessage", "MRProtocolMessage"},
	{"MRPlaybackSessionRequestMessage", "MRProtocolMessage"},
	{"MRPlaybackSessionResponseMessage", "MRProtocolMessage"},
	{"MRPlayerClientParticipantsUpdateMessage", "MRProtocolMessage"},
	{"MRPlayerClientPropertiesMessage", "MRProtocolMessage"},
	{"MRPresentRouteAuthorizationStatusMessage", "MRProtocolMessage"},
	{"MRPromptForRouteAuthorizationMessage", "MRProtocolMessage"},
	{"MRPromptForRouteAuthorizationResponseMessage", "MRProtocolMessage"},
	{"MRRapportTransport", "MRExternalDeviceTransport"},
	{"MRRapportTransportConnection", "MRExternalDeviceTransportConnection"},
	{"MRRegisterForGameControllerEventsMessage", "MRProtocolMessage"},
	{"MRRegisterGameControllerMessage", "MRProtocolMessage"},
	{"MRRegisterGameControllerResponseMessage", "MRProtocolMessage"},
	{"MRRegisterHIDDeviceMessage", "MRProtocolMessage"},
	{"MRRegisterHIDDeviceResultMessage", "MRProtocolMessage"},
	{"MRRegisterVoiceInputDeviceMessage", "MRProtocolMessage"},
	{"MRRegisterVoiceInputDeviceResponseMessage", "MRProtocolMessage"},
	{"MRRemoteTextInputMessage", "MRProtocolMessage"},
	{"MRRemoveClientMessage", "MRProtocolMessage"},
	{"MRRemoveFromParentGroupMessage", "MRRemoveSyncedOutputDevicesMessage"},
	{"MRRemovePlayerMessage", "MRProtocolMessage"},
	{"MRRemoveSyncedEndpointsMessage", "MRProtocolMessage"},
	{"MRRemoveSyncedOutputDevicesMessage", "MRProtocolMessage"},
	{"MRRequestGroupSessionMessage", "MRProtocolMessage"},
	{"MRRouteBannerRequest", "MRBaseBannerRequest"},
	{"MRSendButtonEventMessage", "MRProtocolMessage"},
	{"MRSendCommandMessage", "MRProtocolMessage"},
	{"MRSendCommandResultMessage", "MRProtocolMessage"},
	{"MRSendLyricsEventMessage", "MRProtocolMessage"},
	{"MRSendPackedVirtualTouchEventMessage", "MRProtocolMessage"},
	{"MRSendVirtualTouchEventMessage", "MRProtocolMessage"},
	{"MRSendVoiceInputMessage", "MRProtocolMessage"},
	{"MRSetArtworkMessage", "MRProtocolMessage"},
	{"MRSetConnectionStateMessage", "MRProtocolMessage"},
	{"MRSetConversationDetectionEnabledMessage", "MRProtocolMessage"},
	{"MRSetDefaultSupportedCommandsMessage", "MRProtocolMessage"},
	{"MRSetDiscoveryModeMessage", "MRProtocolMessage"},
	{"MRSetHiliteModeMessage", "MRProtocolMessage"},
	{"MRSetListeningModeMessage", "MRProtocolMessage"},
	{"MRSetNowPlayingClientMessage", "MRProtocolMessage"},
	{"MRSetNowPlayingPlayerMessage", "MRProtocolMessage"},
	{"MRSetReadyStateMessage", "MRProtocolMessage"},
	{"MRSetRecordingStateMessage", "MRProtocolMessage"},
	{"MRSetStateMessage", "MRProtocolMessage"},
	{"MRSetVolumeMessage", "MRProtocolMessage"},
	{"MRStreamTransportConnection", "MRExternalDeviceTransportConnection"},
	{"MRSyncOutputDevicesMessage", "MRProtocolMessage"},
	{"MRTextInputMessage", "MRProtocolMessage"},
	{"MRTransactionMessage", "MRProtocolMessage"},
	{"MRUnregisterGameControllerMessage", "MRProtocolMessage"},
	{"MRUpdateActiveSystemEndpointMessage", "MRProtocolMessage"},
	{"MRUpdateClientMessage", "MRProtocolMessage"},
	{"MRUpdateContentItemArtworkMessage", "MRProtocolMessage"},
	{"MRUpdateContentItemMessage", "MRProtocolMessage"},
	{"MRUpdatePlayerMessage", "MRProtocolMessage"},
	{"MRUpdateSyncedEndpointsMessage", "MRProtocolMessage"},
	{"MRVirtualOutputContext", "MRAVOutputContext"},
	{"MRVolumeControlCapabilitiesDidChangeMessage", "MRProtocolMessage"},
	{"MRVolumeDidChangeMessage", "MRProtocolMessage"},
	{"MRVolumeMutedDidChangeMessage", "MRProtocolMessage"},
	{"MRWakeDeviceMessage", "MRProtocolMessage"},
	{"_MRAVAirPlaySecuritySettingsProtobuf", "PBCodable"},
	{"_MRAVEndpointDescriptorProtobuf", "PBCodable"},
	{"_MRAVModifyOutputContextRequestProtobuf", "PBCodable"},
	{"_MRAVOutputDeviceDescriptorProtobuf", "PBCodable"},
	{"_MRAVOutputDeviceSourceInfoProtobuf", "PBCodable"},
	{"_MRAVRouteQueryProtobuf", "PBCodable"},
	{"_MRAdjustVolumeMessageProtobuf", "PBCodable"},
	{"_MRAirPlayLeaderInfoProtobuf", "PBCodable"},
	{"_MRAnimatedArtworkProtobuf", "PBCodable"},
	{"_MRApplicationConnectionContextProtobuf", "PBCodable"},
	{"_MRApplicationConnectionMessageHeaderProtobuf", "PBCodable"},
	{"_MRApplicationConnectionMessageProtobuf", "PBCodable"},
	{"_MRApplicationConnectionProtocolMessageProtobuf", "PBCodable"},
	{"_MRApplicationConnectionRequestInfoProtobuf", "PBCodable"},
	{"_MRAudioBufferProtobuf", "PBCodable"},
	{"_MRAudioDataBlockProtobuf", "PBCodable"},
	{"_MRAudioFadeMessageProtobuf", "PBCodable"},
	{"_MRAudioFadeResponseMessageProtobuf", "PBCodable"},
	{"_MRAudioFormatProtobuf", "PBCodable"},
	{"_MRAudioFormatSettingsProtobuf", "PBCodable"},
	{"_MRAudioRouteProtobuf", "PBCodable"},
	{"_MRAudioStreamPacketDescriptionProtobuf", "PBCodable"},
	{"_MRAudioTimeProtobuf", "PBCodable"},
	{"_MRClientUpdatesConfigurationProtobuf", "PBCodable"},
	{"_MRColorProtobuf", "PBCodable"},
	{"_MRCommandInfoProtobuf", "PBCodable"},
	{"_MRCommandOptionsProtobuf", "PBCodable"},
	{"_MRConfigureConnectionMessageProtobuf", "PBCodable"},
	{"_MRContentItemMetadataProtobuf", "PBCodable"},
	{"_MRContentItemProtobuf", "PBCodable"},
	{"_MRCreateApplicationConnectionMessageProtobuf", "PBCodable"},
	{"_MRCreateHostedEndpointRequestProtobuf", "PBCodable"},
	{"_MRCreateHostedEndpointResponseProtobuf", "PBCodable"},
	{"_MRCryptoPairingMessageProtobuf", "PBCodable"},
	{"_MRDataArtworkProtobuf", "PBCodable"},
	{"_MRDestinationProtobuf", "PBCodable"},
	{"_MRDeviceInfoMessageProtobuf", "PBCodable"},
	{"_MRDiagnosticProtobuf", "PBCodable"},
	{"_MRDictionaryProtobuf", "PBCodable"},
	{"_MRDiscoverySessionConfigurationProtobuf", "PBCodable"},
	{"_MRDiscoveryUpdateEndpointsProtobufMessage", "PBCodable"},
	{"_MRDiscoveryUpdateOutputDevicesProtobufMessage", "PBCodable"},
	{"_MRErrorProtobuf", "PBCodable"},
	{"_MRGameControllerAccelerationProtobuf", "PBCodable"},
	{"_MRGameControllerButtonsProtobuf", "PBCodable"},
	{"_MRGameControllerDigitizerProtobuf", "PBCodable"},
	{"_MRGameControllerMessageProtobuf", "PBCodable"},
	{"_MRGameControllerMotionProtobuf", "PBCodable"},
	{"_MRGameControllerPropertiesMessageProtobuf", "PBCodable"},
	{"_MRGameControllerPropertiesProtobuf", "PBCodable"},
	{"_MRGenericMessageProtobuf", "PBCodable"},
	{"_MRGetKeyboardSessionProtobuf", "PBCodable"},
	{"_MRGetRemoteTextInputSessionProtobuf", "PBCodable"},
	{"_MRGetStateMessageProtobuf", "PBCodable"},
	{"_MRGetVoiceInputDevicesMessageProtobuf", "PBCodable"},
	{"_MRGetVoiceInputDevicesResponseMessageProtobuf", "PBCodable"},
	{"_MRGetVolumeControlCapabilitiesMessageProtobuf", "PBCodable"},
	{"_MRGetVolumeControlCapabilitiesResultMessageProtobuf", "PBCodable"},
	{"_MRGetVolumeMessageProtobuf", "PBCodable"},
	{"_MRGetVolumeMutedMessageProtobuf", "PBCodable"},
	{"_MRGetVolumeMutedResultMessageProtobuf", "PBCodable"},
	{"_MRGetVolumeResultMessageProtobuf", "PBCodable"},
	{"_MRGroupSessionErrorReplyMessageProtobuf", "PBCodable"},
	{"_MRGroupSessionFastSyncMessageProtobuf", "PBCodable"},
	{"_MRGroupSessionIdentityShareMessageProtobuf", "PBCodable"},
	{"_MRGroupSessionIdentityShareReplyMessageProtobuf", "PBCodable"},
	{"_MRGroupSessionInfoProtobuf", "PBCodable"},
	{"_MRGroupSessionJoinRequestProtobuf", "PBCodable"},
	{"_MRGroupSessionJoinResponseMessageProtobuf", "PBCodable"},
	{"_MRGroupSessionJoinResponseProtobuf", "PBCodable"},
	{"_MRGroupSessionLeaderDiscoveryMessageProtobuf", "PBCodable"},
	{"_MRGroupSessionMemberSyncMessageProtobuf", "PBCodable"},
	{"_MRGroupSessionParticipantProtobuf", "PBCodable"},
	{"_MRGroupSessionRemoveRequestProtobuf", "PBCodable"},
	{"_MRGroupSessionTokenProtobuf", "PBCodable"},
	{"_MRGroupTopologyModificationRequestProtobuf", "PBCodable"},
	{"_MRKeyValuePairProtobuf", "PBCodable"},
	{"_MRKeyboardMessageProtobuf", "PBCodable"},
	{"_MRLanguageOptionGroupProtobuf", "PBCodable"},
	{"_MRLanguageOptionProtobuf", "PBCodable"},
	{"_MRLyricsEventProtobuf", "PBCodable"},
	{"_MRLyricsItemProtobuf", "PBCodable"},
	{"_MRLyricsTokenProtobuf", "PBCodable"},
	{"_MRMRNowPlayingAudioFormatContentInfoProtobuf", "PBCodable"},
	{"_MRMediaRemoteMessageProtobuf", "PBCodable"},
	{"_MRMicrophoneConnectionRequestMessageProtobuf", "PBCodable"},
	{"_MRMicrophoneConnectionResponseMessageProtobuf", "PBCodable"},
	{"_MRMusicHandoffEventProtobuf", "PBCodable"},
	{"_MRMusicHandoffSessionProtobuf", "PBCodable"},
	{"_MRNotificationMessageProtobuf", "PBCodable"},
	{"_MRNowPlayingClientProtobuf", "PBCodable"},
	{"_MRNowPlayingInfoProtobuf", "PBCodable"},
	{"_MRNowPlayingPlayerPathProtobuf", "PBCodable"},
	{"_MRNowPlayingPlayerProtobuf", "PBCodable"},
	{"_MROriginClientPropertiesMessageProtobuf", "PBCodable"},
	{"_MROriginProtobuf", "PBCodable"},
	{"_MRPlaybackQueueCapabilitiesProtobuf", "PBCodable"},
	{"_MRPlaybackQueueContextProtobuf", "PBCodable"},
	{"_MRPlaybackQueueParticipantProtobuf", "PBCodable"},
	{"_MRPlaybackQueueProtobuf", "PBCodable"},
	{"_MRPlaybackQueueRequestProtobuf", "PBCodable"},
	{"_MRPlaybackSessionMigrateBeginMessageProtobuf", "PBCodable"},
	{"_MRPlaybackSessionMigrateEndMessageProtobuf", "PBCodable"},
	{"_MRPlaybackSessionMigratePostMessageProtobuf", "PBCodable"},
	{"_MRPlaybackSessionMigrateRequestEventProtobuf", "PBCodable"},
	{"_MRPlaybackSessionMigrateRequestMessageProtobuf", "PBCodable"},
	{"_MRPlaybackSessionMigrateRequestProtobuf", "PBCodable"},
	{"_MRPlaybackSessionMigrateResponseMessageProtobuf", "PBCodable"},
	{"_MRPlaybackSessionProtobuf", "PBCodable"},
	{"_MRPlaybackSessionRequestMessageProtobuf", "PBCodable"},
	{"_MRPlaybackSessionRequestProtobuf", "PBCodable"},
	{"_MRPlaybackSessionResponseMessageProtobuf", "PBCodable"},
	{"_MRPlayerClientParticipantsUpdateMessageProtobuf", "PBCodable"},
	{"_MRPlayerClientPropertiesMessageProtobuf", "PBCodable"},
	{"_MRPreloadedPlaybackSessionInfo", "PBCodable"},
	{"_MRPresentRouteAuthorizationStatusMessageProtobuf", "PBCodable"},
	{"_MRPromptForRouteAuthorizationMessageProtobuf", "PBCodable"},
	{"_MRPromptForRouteAuthorizationResponseMessageProtobuf", "PBCodable"},
	{"_MRReceivedCommandAppOptionsProtobuf", "PBCodable"},
	{"_MRReceivedCommandProtobuf", "PBCodable"},
	{"_MRRegisterForGameControllerEventsMessageProtobuf", "PBCodable"},
	{"_MRRegisterGameControllerMessageProtobuf", "PBCodable"},
	{"_MRRegisterGameControllerResponseMessageProtobuf", "PBCodable"},
	{"_MRRegisterHIDDeviceMessageProtobuf", "PBCodable"},
	{"_MRRegisterHIDDeviceResultMessageProtobuf", "PBCodable"},
	{"_MRRegisterVoiceInputDeviceMessageProtobuf", "PBCodable"},
	{"_MRRegisterVoiceInputDeviceResponseMessageProtobuf", "PBCodable"},
	{"_MRRemoteArtworkProtobuf", "PBCodable"},
	{"_MRRemoteTextInputMessageProtobuf", "PBCodable"},
	{"_MRRemoveClientMessageProtobuf", "PBCodable"},
	{"_MRRemoveEndpointsMessageProtobuf", "PBCodable"},
	{"_MRRemoveOutputDevicesMessageProtobuf", "PBCodable"},
	{"_MRRemovePlayerMessageProtobuf", "PBCodable"},
	{"_MRRequestDetailsProtobuf", "PBCodable"},
	{"_MRRequestGroupSessionMessageProtobuf", "PBCodable"},
	{"_MRSendButtonEventMessageProtobuf", "PBCodable"},
	{"_MRSendCommandMessageProtobuf", "PBCodable"},
	{"_MRSendCommandResultHandlerDialogActionProtobuf", "PBCodable"},
	{"_MRSendCommandResultHandlerDialogProtobuf", "PBCodable"},
	{"_MRSendCommandResultMessageProtobuf", "PBCodable"},
	{"_MRSendCommandResultProtobuf", "PBCodable"},
	{"_MRSendCommandResultStatusProtobuf", "PBCodable"},
	{"_MRSendHIDEventMessageProtobuf", "PBCodable"},
	{"_MRSendHIDReportMessageProtobuf", "PBCodable"},
	{"_MRSendLyricsEventMessageProtobuf", "PBCodable"},
	{"_MRSendPackedVirtualTouchEventMessageProtobuf", "PBCodable"},
	{"_MRSendVirtualTouchEventMessageProtobuf", "PBCodable"},
	{"_MRSendVoiceInputMessageProtobuf", "PBCodable"},
	{"_MRSetArtworkMessageProtobuf", "PBCodable"},
	{"_MRSetConnectionStateMessageProtobuf", "PBCodable"},
	{"_MRSetConversationDetectionEnabledMessageProtobuf", "PBCodable"},
	{"_MRSetDiscoveryModeProtobufMessage", "PBCodable"},
	{"_MRSetHiliteModeMessageProtobuf", "PBCodable"},
	{"_MRSetListeningModeMessageProtobuf", "PBCodable"},
	{"_MRSetNowPlayingClientMessageProtobuf", "PBCodable"},
	{"_MRSetNowPlayingPlayerMessageProtobuf", "PBCodable"},
	{"_MRSetReadyStateMessageProtobuf", "PBCodable"},
	{"_MRSetRecordingStateMessageProtobuf", "PBCodable"},
	{"_MRSetStateMessageProtobuf", "PBCodable"},
	{"_MRSetVolumeMessageProtobuf", "PBCodable"},
	{"_MRSetVolumeMutedMessageProtobuf", "PBCodable"},
	{"_MRSupportedCommandsProtobuf", "PBCodable"},
	{"_MRSystemPlaybackCustomDataQueueProtobuf", "PBCodable"},
	{"_MRSystemPlaybackGenericTracklistQueueProtobuf", "PBCodable"},
	{"_MRSystemPlaybackQueueProtobuf", "PBCodable"},
	{"_MRTextEditingAttributesProtobuf", "PBCodable"},
	{"_MRTextInputMessageProtobuf", "PBCodable"},
	{"_MRTextInputTraitsProtobuf", "PBCodable"},
	{"_MRTransactionKeyProtobuf", "PBCodable"},
	{"_MRTransactionMessageProtobuf", "PBCodable"},
	{"_MRTransactionPacketProtobuf", "PBCodable"},
	{"_MRTransactionPacketsProtobuf", "PBCodable"},
	{"_MRTranscriptAlignmentProtobuf", "PBCodable"},
	{"_MRUnregisterGameControllerMessageProtobuf", "PBCodable"},
	{"_MRUpdateActiveSystemEndpointMessageProtobuf", "PBCodable"},
	{"_MRUpdateActiveSystemEndpointRequestProtobuf", "PBCodable"},
	{"_MRUpdateClientMessageProtobuf", "PBCodable"},
	{"_MRUpdateContentItemArtworkMessageProtobuf", "PBCodable"},
	{"_MRUpdateContentItemMessageProtobuf", "PBCodable"},
	{"_MRUpdateEndpointsMessageProtobuf", "PBCodable"},
	{"_MRUpdateOutputDevicesMessageProtobuf", "PBCodable"},
	{"_MRUpdatePlayerMessageProtobuf", "PBCodable"},
	{"_MRUserIdentityProtobuf", "PBCodable"},
	{"_MRValueProtobuf", "PBCodable"},
	{"_MRVideoThumbnailProtobuf", "PBCodable"},
	{"_MRVideoThumbnailRequestProtobuf", "PBCodable"},
	{"_MRVirtualTouchDeviceDescriptorProtobuf", "PBCodable"},
	{"_MRVirtualTouchEventProtobuf", "PBCodable"},
	{"_MRVoiceInputDevice", "PBCodable"},
	{"_MRVoiceInputDeviceDescriptorProtobuf", "PBCodable"},
	{"_MRVolumeControlAvailabilityProtobuf", "PBCodable"},
	{"_MRVolumeControlCapabilitiesDidChangeMessageProtobuf", "PBCodable"},
	{"_MRVolumeDidChangeMessageProtobuf", "PBCodable"},
	{"_MRVolumeMutedDidChangeMessageProtobuf", "PBCodable"},
	{"_MRWakeDeviceMessageProtobuf", "PBCodable"},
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
	if (ivc != 0) { fprintf(stderr, "FAIL ivars %s=%u\n", name, ivc); ++f; }
	id inst = [cls alloc];
	if (strcmp(super, "NSProxy") != 0) inst = [inst init]; // NSProxy has no init
	if (!inst || object_getClass(inst) != cls) { if (inst) [inst release]; fprintf(stderr, "FAIL alloc %s\n", name); return f + 1; }
	f += check_fwd_pipe((id)cls, NSSelectorFromString(@"mrPipeClsDirSel"), 1, name) + check_fwd_pipe((id)cls, NSSelectorFromString(@"mrPipeClsIndSel"), 0, name);
	f += check_fwd_pipe(inst, NSSelectorFromString(@"mrPipeInstDirSel"), 1, name) + check_fwd_pipe(inst, NSSelectorFromString(@"mrPipeInstIndSel"), 0, name);
	f += check_fwd_closed((id)cls, NSSelectorFromString(@"mrClosedClsDirSel"), 1, name) + check_fwd_closed((id)cls, NSSelectorFromString(@"mrClosedClsIndSel"), 0, name);
	f += check_fwd_closed(inst, NSSelectorFromString(@"mrClosedInstDirSel"), 1, name) + check_fwd_closed(inst, NSSelectorFromString(@"mrClosedInstIndSel"), 0, name);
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
		int classes = 0;
		for (int i = 0; i < kExpectedCount; ++i) {
			if (strncmp(kExpectedSyms[i], "_OBJC_CLASS_$_", 14) != 0) continue;
			f += check_class(h, hdr, kExpectedSyms[i] + 14); ++classes;
		}
		if (classes != kClassCount) { fprintf(stderr, "FAIL class table\n"); ++f; }
		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL mediaremote_test: %d\n", f); return 1; }
		printf("PASS: mediaremote_test\n");
		return 0;
	}
}
