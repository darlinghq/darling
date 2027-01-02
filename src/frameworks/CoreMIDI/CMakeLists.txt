project(CoreMIDI)

remove_sdk_framework(CoreMIDI)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "69.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(CoreMIDI
    VERSION ${FRAMEWORK_VERSION}
    HEADER "include/CoreMIDI"
)

add_framework(CoreMIDI
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/CoreMIDI.m
        src/MIDICIProfile.m
        src/MIDICIProfileState.m
        src/MIDICISession.m
        src/BLEMIDIAccessor.m
        src/MIDINetworkSession.m
        src/MIDINetworkHost.m
        src/MIDINetworkConnection.m
        src/MIDIServices.m

    DEPENDENCIES
        system
        objc
        Foundation
)

# What MIDI drivers link: the same functions, with the interface that a driver has
add_framework(CoreMIDIServer
    FAT
    CURRENT_VERSION
    VERSION ${FRAMEWORK_VERSION}

    SOURCES
        src/CoreMIDIServer.c

    DEPENDENCIES
        system
        CoreMIDI
)
reexport(CoreMIDIServer CoreMIDI ${CMAKE_CURRENT_BINARY_DIR}/CoreMIDI)

# The ppc slice (opt-in, see cmake/darling_ppc.cmake): the C interface of Mac OS X 10.0 and later. The classes are newer
# than the last Mac OS X for PowerPC.
if (DARLING_PPC)
	darling_ppc_framework(CoreMIDI
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/CoreMIDI.m" "${CMAKE_CURRENT_SOURCE_DIR}/src/MIDIServices.m"
		LIBRARIES CoreFoundation)
	darling_ppc_library(CoreMIDIServer
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/CoreMIDIServer.c"
		OUTPUT_NAME CoreMIDIServer
		INSTALL_NAME /System/Library/Frameworks/CoreMIDIServer.framework/Versions/A/CoreMIDIServer
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		REEXPORT CoreMIDI
		LIBRARIES system)
	darling_ppc_merge(CoreMIDIServer CoreMIDIServer)
endif ()
