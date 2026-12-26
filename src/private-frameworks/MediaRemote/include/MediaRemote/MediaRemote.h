/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef MEDIAREMOTE_H
#define MEDIAREMOTE_H

#import <Foundation/Foundation.h>
#import <MediaServices/MediaServices.h>

#ifndef MEDIAREMOTE_EXPORT
#define MEDIAREMOTE_EXPORT __attribute__((visibility("default")))
#endif

MEDIAREMOTE_EXPORT @interface MRAVClusterController : NSObject @end
MEDIAREMOTE_EXPORT @interface MRAVConcreteOutputDeviceDescriptionImpl : NSObject @end
MEDIAREMOTE_EXPORT @interface MRAVDiscoverySessionHelper : NSObject @end
MEDIAREMOTE_EXPORT @interface MRAVDistantExternalDeviceFactory : NSObject @end
MEDIAREMOTE_EXPORT @interface MRAVDistantOutputDeviceDescriptionImpl : NSObject @end
MEDIAREMOTE_EXPORT @interface MRAVEndpoint : NSObject @end
MEDIAREMOTE_EXPORT @interface MRAVEndpointObserver : NSObject @end
MEDIAREMOTE_EXPORT @interface MRAVLightweightReconnaissanceSession : NSObject @end
MEDIAREMOTE_EXPORT @interface MRAVOutputContext : NSObject @end
MEDIAREMOTE_EXPORT @interface MRAVOutputContextModification : NSObject @end
MEDIAREMOTE_EXPORT @interface MRAVOutputDevice : NSObject @end
MEDIAREMOTE_EXPORT @interface MRAVOutputDeviceDescription : NSObject @end
MEDIAREMOTE_EXPORT @interface MRAVOutputDeviceSourceInfo : NSObject @end
MEDIAREMOTE_EXPORT @interface MRAVOutputDeviceSymbolProvider : NSObject @end
MEDIAREMOTE_EXPORT @interface MRAVReconnaissanceSession : NSObject @end
MEDIAREMOTE_EXPORT @interface MRAVRoutingDiscoverySession : NSObject @end
MEDIAREMOTE_EXPORT @interface MRAVRoutingDiscoverySessionConfiguration : NSObject @end
MEDIAREMOTE_EXPORT @interface MRAVRoutingDiscoverySessionOperation : NSObject @end
MEDIAREMOTE_EXPORT @interface MRAVRoutingDiscoverySessionOperationReport : NSObject @end
MEDIAREMOTE_EXPORT @interface MRActiveRoutesObserver : NSObject @end
MEDIAREMOTE_EXPORT @interface MRActiveSystemEndpointAssertion : NSObject @end
MEDIAREMOTE_EXPORT @interface MRAnimatedArtwork : NSObject @end
MEDIAREMOTE_EXPORT @interface MRApplicationActivity : NSObject @end
MEDIAREMOTE_EXPORT @interface MRApplicationConnection : NSObject @end
MEDIAREMOTE_EXPORT @interface MRApplicationConnectionContext : NSObject @end
MEDIAREMOTE_EXPORT @interface MRApplicationConnectionListener : NSObject @end
MEDIAREMOTE_EXPORT @interface MRApplicationConnectionMessage : NSObject @end
MEDIAREMOTE_EXPORT @interface MRApplicationConnectionMessageHeader : NSObject @end
MEDIAREMOTE_EXPORT @interface MRApplicationConnectionRequestInfo : NSObject @end
MEDIAREMOTE_EXPORT @interface MRArtwork : NSObject @end
MEDIAREMOTE_EXPORT @interface MRAudioBuffer : NSObject @end
MEDIAREMOTE_EXPORT @interface MRBannerCenter : NSObject @end
MEDIAREMOTE_EXPORT @interface MRBaseBannerRequest : NSObject @end
MEDIAREMOTE_EXPORT @interface MRCBProductInfo : NSObject @end
MEDIAREMOTE_EXPORT @interface MRClient : NSObject @end
MEDIAREMOTE_EXPORT @interface MRCodableGroupSessionParticipant : NSObject @end
MEDIAREMOTE_EXPORT @interface MRColorComponents : NSObject @end
MEDIAREMOTE_EXPORT @interface MRCommandInfo : NSObject @end
MEDIAREMOTE_EXPORT @interface MRCommandResult : NSObject @end
MEDIAREMOTE_EXPORT @interface MRCompanionLinkClient : NSObject @end
MEDIAREMOTE_EXPORT @interface MRContentItem : NSObject @end
MEDIAREMOTE_EXPORT @interface MRContentItemMetadata : NSObject @end
MEDIAREMOTE_EXPORT @interface MRContentItemMetadataAudioFormat : NSObject @end
MEDIAREMOTE_EXPORT @interface MRContentItemMetadataAudioRoute : NSObject @end
MEDIAREMOTE_EXPORT @interface MRCriticalSectionCoordinator : NSObject @end
MEDIAREMOTE_EXPORT @interface MRCriticalSectionMonitor : NSObject @end
MEDIAREMOTE_EXPORT @interface MRCriticalSectionToken : NSObject @end
MEDIAREMOTE_EXPORT @interface MRCryptoPairingIdentity : NSObject @end
MEDIAREMOTE_EXPORT @interface MRCryptoPairingSession : NSObject @end
MEDIAREMOTE_EXPORT @interface MRCryptoPairingSessionBlockDelegate : NSObject @end
MEDIAREMOTE_EXPORT @interface MRDataArtwork : NSObject @end
MEDIAREMOTE_EXPORT @interface MRDestination : NSObject @end
MEDIAREMOTE_EXPORT @interface MRDestinationResolver : NSObject @end
MEDIAREMOTE_EXPORT @interface MRDestinationResolverDependencies : NSObject @end
MEDIAREMOTE_EXPORT @interface MRDeviceIdentifierSymbolProvider : NSObject @end
MEDIAREMOTE_EXPORT @interface MRDeviceInfo : NSObject @end
MEDIAREMOTE_EXPORT @interface MRDeviceInfoRequest : NSObject @end
MEDIAREMOTE_EXPORT @interface MRExternalDeviceTransport : NSObject @end
MEDIAREMOTE_EXPORT @interface MRExternalDeviceTransportConnection : NSObject @end
MEDIAREMOTE_EXPORT @interface MRProtocolMessage : NSObject @end
MEDIAREMOTE_EXPORT @interface MRAVConcreteOutputContext : MRAVOutputContext @end
MEDIAREMOTE_EXPORT @interface MRAVConcreteOutputDevice : MRAVOutputDevice @end
MEDIAREMOTE_EXPORT @interface MRAVConcreteRoutingDiscoverySession : MRAVRoutingDiscoverySession @end
MEDIAREMOTE_EXPORT @interface MRAVDistantEndpoint : MRAVEndpoint @end
MEDIAREMOTE_EXPORT @interface MRAVDistantOutputDevice : MRAVOutputDevice @end
MEDIAREMOTE_EXPORT @interface MRAVDistantRoutingDiscoverySession : MRAVRoutingDiscoverySession @end
MEDIAREMOTE_EXPORT @interface MRAVOutputContextEndpoint : MRAVEndpoint @end
MEDIAREMOTE_EXPORT @interface MRAVOutputDeviceTransport : MRExternalDeviceTransport @end
MEDIAREMOTE_EXPORT @interface MRAVRoomOutputDevice : MRAVOutputDevice @end
MEDIAREMOTE_EXPORT @interface MRAVRoutingDiscoverySessionWrapper : NSProxy @end
MEDIAREMOTE_EXPORT @interface MRAVVirtualOutputDevice : MRAVOutputDevice @end
MEDIAREMOTE_EXPORT @interface MRAVXPCPipeTransport : MRExternalDeviceTransport @end
MEDIAREMOTE_EXPORT @interface MRAdjustVolumeMessage : MRProtocolMessage @end
MEDIAREMOTE_EXPORT @interface MRAirPlayTransportConnection : MRExternalDeviceTransportConnection @end
MEDIAREMOTE_EXPORT @interface MRApplicationConnectionProtocolMessage : MRProtocolMessage @end
MEDIAREMOTE_EXPORT @interface MRAudioFadeMessage : MRProtocolMessage @end
MEDIAREMOTE_EXPORT @interface MRAudioFadeResponseMessage : MRProtocolMessage @end
MEDIAREMOTE_EXPORT @interface MRBlockGuard : MSVBlockGuard @end
MEDIAREMOTE_EXPORT @interface MRClientUpdatesConfigMessage : MRProtocolMessage @end
MEDIAREMOTE_EXPORT @interface MRCompositeMessage : MRProtocolMessage @end
MEDIAREMOTE_EXPORT @interface MRConcreteEndpoint : MRAVEndpoint @end
MEDIAREMOTE_EXPORT @interface MRConfigureConnectionMessage : MRProtocolMessage @end
MEDIAREMOTE_EXPORT @interface MRCoreUtilsPairingSession : MRCryptoPairingSession @end
MEDIAREMOTE_EXPORT @interface MRCreateApplicationConnectionMessage : MRProtocolMessage @end
MEDIAREMOTE_EXPORT @interface MRCreateHostedEndpointRequestMessage : MRProtocolMessage @end
MEDIAREMOTE_EXPORT @interface MRCreateHostedEndpointResponseMessage : MRProtocolMessage @end
MEDIAREMOTE_EXPORT @interface MRCryptoPairingMessage : MRProtocolMessage @end
MEDIAREMOTE_EXPORT @interface MRDeviceInfoMessage : MRProtocolMessage @end
MEDIAREMOTE_EXPORT @interface MRAVLocalEndpoint : MRAVOutputContextEndpoint @end
MEDIAREMOTE_EXPORT @interface MRConfigureConnectionServiceMessage : MRConfigureConnectionMessage @end
MEDIAREMOTE_EXPORT @interface MRCoreUtilsSystemPairingSession : MRCoreUtilsPairingSession @end
MEDIAREMOTE_EXPORT @interface MRDeviceInfoOutputDevice : MRAVDistantOutputDevice @end
MEDIAREMOTE_EXPORT @interface MRDeviceInfoUpdateMessage : MRDeviceInfoMessage @end

#endif
