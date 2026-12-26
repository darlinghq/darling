/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <MediaRemote/MediaRemote.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "MediaRemote.m must be compiled with MRC (-fno-objc-arc)"
#endif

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
MEDIAREMOTE_FWD_CLASS(MRExternalDeviceTransport)
MEDIAREMOTE_FWD_CLASS(MRExternalDeviceTransportConnection)
MEDIAREMOTE_FWD_CLASS(MRProtocolMessage)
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
MEDIAREMOTE_FWD_CLASS(MRAVLocalEndpoint)
MEDIAREMOTE_FWD_CLASS(MRConfigureConnectionServiceMessage)
MEDIAREMOTE_FWD_CLASS(MRCoreUtilsSystemPairingSession)
MEDIAREMOTE_FWD_CLASS(MRDeviceInfoOutputDevice)
MEDIAREMOTE_FWD_CLASS(MRDeviceInfoUpdateMessage)

#undef MEDIAREMOTE_FWD_CLASS
#undef MEDIAREMOTE_PROXY_CLASS
