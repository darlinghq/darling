project(AVRouting)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

remove_sdk_framework(AVRouting)

generate_sdk_framework(AVRouting
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/AVRouting"
)

add_framework(AVRouting
	FAT
	CURRENT_VERSION
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/AVExecutionEnvironment.m
		src/AVFigEndpointFigRoutingContextOutputDeviceTranslator.m
		src/AVFigEndpointOutputDeviceImpl.m
		src/AVFigEndpointUIAgentOutputContextManagerImpl.m
		src/AVFigEndpointUIAgentOutputDeviceAuthorizationSessionImpl.m
		src/AVFigRouteDescriptorFigRoutingContextOutputDeviceTranslator.m
		src/AVFigRouteDescriptorOutputDeviceImpl.m
		src/AVFigRouteDiscovererOutputDeviceDiscoverySessionFactory.m
		src/AVFigRouteDiscovererOutputDeviceDiscoverySessionImpl.m
		src/AVFigRoutingContextOutputContextImpl.m
		src/AVOutputContext.m
		src/AVOutputContextCommunicationChannel.m
		src/AVOutputContextDestinationChange.m
		src/AVOutputContextManager.m
		src/AVOutputDevice.m
		src/AVOutputDeviceAuthorizationRequest.m
		src/AVOutputDeviceAuthorizationSession.m
		src/AVOutputDeviceAuthorizedPeer.m
		src/AVOutputDeviceDiscoverySession.m
		src/AVOutputDeviceDiscoverySessionAvailableOutputDevices.m
		src/AVPairedDevice.m

	DEPENDENCIES
		system
		objc
		Foundation
)
