project(Network)

remove_sdk_framework(Network)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(Network
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/Network"
)

add_framework(Network
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/Network.m
        src/NWAWDLibnetcoreMPTCPStatsReport.m
        src/NWSystemPathMonitor.m
        src/NWPBCloseConnection.m
        src/NWAWDLBEndpointsFetchReport.m
        src/NWTCPConnection.m
        src/NWAWDLibnetcoreTCPECNInterfaceStatsReport.m
        src/NWAWDNWAPIUsage.m
        src/NWAddressEndpoint.m
        src/NWPBEndpoint.m
        src/NWAWDLibnetcoreTCPKernelStats.m
        src/NWAWDNWConnectionReport.m
        src/NWHostEndpoint.m
        src/NWMonitor.m
        src/NWAWDMPTCPConnectionReport.m
        src/NWAWDLibnetcoreConnectionStatisticsReport.m
        src/NWAWDLibnetcoreStatsReport.m
        src/NWConnection.m
        src/NWAWDNWActivity.m
        src/NWAWDLibnetcoreNetworkdStatsReport.m
        src/NWPBBrowseDescriptor.m
        src/NWRemotePacketProxy.m
        src/NWPBServiceBrowse.m
        src/NWPBAgent.m
        src/NWPBAgentClass.m
        src/ManagedNetworkSettings.m
        src/NWAWDLibnetcoreTCPStatsReport.m
        src/NWAWDLibnetcoreCellularFallbackReport.m
        src/NWAWDNWDeviceReport.m
        src/NWAWDLBConnectionReport.m
        src/NWAdvertiseDescriptor.m
        src/NWEndpoint.m
        src/NWAWDLibnetcoreTCPTFOStatsReport.m
        src/NWPBParameters.m
        src/NWAWDNWActivityEpilogue.m
        src/NWPBUpdateBrowse.m
        src/NWNetworkAgentRegistration.m
        src/NWPHContext.m
        src/NWPHHandler.m
        src/NWPrivilegedHelper.m
        src/NWUDPSession.m
        src/NWRemoteConnectionWriteRequest.m
        src/NWRemoteConnectionDirector.m
        src/NWNetworkDescription.m
        src/NWUDPListener.m
        src/NWParameters.m
        src/NWGenericNetworkAgent.m
        src/NWPBAddressEndpoint.m
        src/NWBonjourServiceEndpoint.m
        src/NWPath.m
        src/NWPathFlow.m
        src/NWRemoteConnectionWrapper.m
        src/NWRemoteBrowserWrapper.m
        src/NWRemoteConnectionActor.m
        src/NWAWDLibnetcoreMbufStatsReport.m
        src/NWPBHostEndpoint.m
        src/NWAWDMPTCPSubflowSwitchingReport.m
        src/NWAWDNWL2Report.m
        src/NWPBCommandMessage.m
        src/NWStreamConnection.m
        src/NWPBOpenConnection.m
        src/NWProtocolTransform.m
        src/NWInterface.m
        src/NWPBStartBrowse.m
        src/NWAWDLibnetcoreConnectionDataUsageSnapshot.m
        src/NWBrowser.m
        src/NWAWDMPTCPConnectionInterfaceReport.m
        src/NWBonjourBrowseDescriptor.m
        src/NWPBPath.m
        src/NWAWDLibnetcoreRNFActivityNotification.m
        src/NWMessage.m
        src/NWOutboundMessage.m
        src/NWInboundMessage.m
        src/NWMessageConnection.m
        src/NWL2Report.m
        src/NWDeviceReport.m
        src/NWActivityStatistics.m
        src/NWActivityEpilogueStatistics.m
        src/NWActivityEmptyTrigger.m
        src/NWPBStopBrowse.m
        src/NWConnectionStatistics.m
        src/NWPBInterface.m
        src/NWPBSendData.m
        src/NWAWDLibnetcoreTCPConnectionReport.m
        src/NWAWDNWActivityEmptyTrigger.m
        src/NWPBServiceEndpoint.m
        src/NWDatagramConnection.m
        src/NWBrowseDescriptor.m
        src/NWAWDLBClientConnectionReport.m
        src/NWPBUpdatePath.m
        src/NWResolver.m
        src/NWTCPListener.m
        src/NWPathEvaluator.m
        src/NWAWDLibnetcoreTCPECNStatsReport.m

    DEPENDENCIES
        system
        objc
        Foundation
)

reexport(Network libnetwork ${CMAKE_BINARY_DIR}/src/external/libnetwork/libnetwork.dylib)

# Modern clients bind Swift Network symbols to the framework. The overlay
# links Network itself, so the build uses a placeholder with its install name.
# At runtime the re-export loads Darling's installed Swift overlay.
#
# Without a Swift toolchain this build installs no overlay, so Network is built without the re-export unless the
# overlay is provided some other way (built from source in a separate build, as in a mixed slot): set
# DARLING_REEXPORT_SWIFT_OVERLAYS=ON (declared in src/external/cocotron/CMakeLists.txt, which is added before this
# directory, and a cache variable once declared) then. The re-export is a non-weak load command, so only turn it on
# when the overlay is installed at its install name. Without it, Swift symbols that applications bind to Network, such
# as $s7Network13NWPathMonitorCMa, are collected as missing and dyld aborts when they are called.
if ((SWIFT_TOOLCHAIN_FOUND OR DARLING_REEXPORT_SWIFT_OVERLAYS) AND BUILD_TARGET_64BIT)
    set(DYLIB_INSTALL_NAME "/usr/lib/swift/libswiftNetwork.dylib")
    set(DARLING_LIB_64BIT_ONLY TRUE)
    add_darling_library(swiftNetwork_placeholder SHARED swift_overlay_placeholder.c)
    set(DARLING_LIB_64BIT_ONLY FALSE)
    unset(DYLIB_INSTALL_NAME)
    target_link_libraries(swiftNetwork_placeholder system)

    add_dependencies(Network swiftNetwork_placeholder)
    darling_xarch_options(swift_reexport ARCHS ${DARLING_ARCHS_64BIT}
        OPTIONS "-Wl,-reexport_library,${CMAKE_CURRENT_BINARY_DIR}/libswiftNetwork_placeholder.dylib")
    target_link_options(Network PRIVATE ${swift_reexport})
elseif (NOT SWIFT_TOOLCHAIN_FOUND AND NOT DARLING_REEXPORT_SWIFT_OVERLAYS)
    message(STATUS "Network: no Swift toolchain and DARLING_REEXPORT_SWIFT_OVERLAYS is OFF, so no Swift overlay re-export")
elseif (DARLING_REEXPORT_SWIFT_OVERLAYS)
    message(WARNING "Network: DARLING_REEXPORT_SWIFT_OVERLAYS is ON but there is no 64-bit slice, so no Swift overlay re-export")
endif()
