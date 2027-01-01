# Redirects the guest paths of the Swift overlay to the dylibs shipped in
# src/external/swift, so ld64 never looks for them on the host.
#
# The SDK's .tbd files and the overlays name their dependencies either by the
# absolute install name (/usr/lib/swift/libswiftX.dylib) or, for the older
# overlays, by @rpath/libswiftX.dylib. Both forms are mapped to the same file.
#
# The map covers:
# 1. Dylibs shipped in the swift submodule's source directory. They are found
#    with a glob, so the list follows the submodule instead of being kept here.
#    A symlink such as libswiftCompatibilitySpan.dylib -> libswiftCore.dylib is
#    mapped like any other entry.
# 2. Dylibs the submodule's CMakeLists.txt builds into the binary directory
#    (the overlays compiled from source, the re-export dylibs for the split
#    Darwin overlay and the WebKit stub). Their output names are fixed by that
#    CMakeLists.txt, so they are listed. The overlays exist only when the build
#    found a Swift toolchain; an entry for a dylib that is not built is harmless,
#    since ld64 only opens the file when a link refers to it.
# 3. Framework bundles (Combine.framework, CryptoKit.framework).
#
# The Foundation, CoreGraphics, CoreText, AppKit, CoreData and CloudKit overlays are mapped to the placeholders that
# Foundation, CoreGraphics, CoreText, AppKit, CoreData and CloudKit re-export, because the overlays link those
# frameworks and cannot be their dependencies (see below).

set(DARLING_SWIFT_SOURCE_DIR "${CMAKE_SOURCE_DIR}/src/external/swift")

# Dylibs generated in ${CMAKE_BINARY_DIR}/src/external/swift (see the swift
# submodule's CMakeLists.txt).
set(DARLING_SWIFT_GENERATED_DYLIBS
	libswiftDarwin.dylib
	libswiftSystem.dylib
	libswiftSystem_Foundation.dylib
	libswiftAppleArchive.dylib
	libswiftObjectiveC.dylib
	libswiftCoreFoundation.dylib
	libswiftDispatch.dylib
	libswiftos.dylib
	libswiftOSLog.dylib
	libswiftXPC.dylib
	libswiftUniformTypeIdentifiers.dylib
	libswiftIOKit.dylib
	libswiftCoreAudio.dylib
	libswiftCompression.dylib
	libswift_errno.dylib
	libswift_DarwinFoundation1.dylib
	libswift_DarwinFoundation2.dylib
	libswift_DarwinFoundation3.dylib
	libswift_math.dylib
	libswift_signal.dylib
	libswift_stdio.dylib
	libswift_time.dylib
	libswiftsys_time.dylib
	libswiftunistd.dylib
	libswiftWebKit.dylib
)

set(DARLING_SWIFT_FRAMEWORKS
	Combine
	CryptoKit
	DeveloperToolsSupport
)

# Builds the whole flag string once; it is identical for every target.
function(_darling_swift_dylib_map_compute out)
	set(map "")
	set(generated_dylibs ${DARLING_SWIFT_GENERATED_DYLIBS})
	if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT
			AND EXISTS "${DARLING_SWIFT_SOURCE_DIR}/overlays/CoreMedia/CMTime.swift")
		list(APPEND generated_dylibs libswiftCoreMedia.dylib)
	endif()
	# The QuartzCore and Observation overlays are built from source as well, and the submodule still holds prebuilt
	# libraries of the same names. Without an entry here those would win and a link would follow their dependencies
	# (Metal, CoreImage, ...) to /System/Library/Frameworks paths that do not exist on the build host.
	if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT
			AND EXISTS "${DARLING_SWIFT_SOURCE_DIR}/overlays/QuartzCore/QuartzCore.swift")
		list(APPEND generated_dylibs libswiftQuartzCore.dylib)
	endif()
	if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT
			AND EXISTS "${DARLING_SWIFT_SOURCE_DIR}/overlays/Observation/observation.cmake"
			AND EXISTS "${DARLING_SWIFT_SOURCE_DIR}/../swift-runtime-headers/include/swift/Threading/ThreadLocalStorage.h")
		list(APPEND generated_dylibs libswiftObservation.dylib)
	endif()
	# The same holds for these overlays of src/external/swift/overlays/sdk-frameworks.cmake. Linked through the
	# prebuilt libswiftMetal, for one, a clean build stops in SwiftUI with @rpath/libswiftIOKit.dylib not found,
	# because the built overlays do not load that library and nothing orders it before them.
	foreach(module AVFoundation CoreLocation Metal Photos)
		if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND module IN_LIST DARLING_SWIFT_SDK_OVERLAYS)
			list(APPEND generated_dylibs libswift${module}.dylib)
		endif()
	endforeach()
	if (DARLING_BUILD_SWIFT_NATURALLANGUAGE)
		list(APPEND generated_dylibs libswiftNaturalLanguage.dylib)
	endif()

	# CloudKit re-exports the CloudKit overlay through a placeholder (see the CloudKit CMakeLists.txt). The submodule
	# holds a prebuilt of the same name, and the first entry for an install name wins, so this stays above the glob.
	if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND CloudKit IN_LIST DARLING_SWIFT_SDK_OVERLAYS
			AND CoreLocation IN_LIST DARLING_SWIFT_SDK_OVERLAYS)
		set(ck_placeholder "${CMAKE_BINARY_DIR}/src/frameworks/CloudKit/libswiftCloudKit_placeholder.dylib")
		string(APPEND map " \"-Wl,-dylib_file,/usr/lib/swift/libswiftCloudKit.dylib:${ck_placeholder}\" \"-Wl,-dylib_file,@rpath/libswiftCloudKit.dylib:${ck_placeholder}\"")
	endif()

	# CONFIGURE_DEPENDS makes the generator re-run the glob at build time, so a
	# dylib added to the submodule is picked up without a manual re-configure.
	file(GLOB src_dylibs CONFIGURE_DEPENDS "${DARLING_SWIFT_SOURCE_DIR}/libswift*.dylib")
	if (NOT src_dylibs AND EXISTS "${DARLING_SWIFT_SOURCE_DIR}/CMakeLists.txt")
		# An empty list here means every Swift dylib would be unmappable and
		# ld64 would fail much later with "file not found" on each target.
		message(FATAL_ERROR "src/external/swift is present but contains no libswift*.dylib files")
	endif()

	foreach(swift_dylib ${src_dylibs})
		get_filename_component(swift_name "${swift_dylib}" NAME)
		list(FIND generated_dylibs "${swift_name}" _is_gen)
		if (_is_gen EQUAL -1)
			string(APPEND map " \"-Wl,-dylib_file,/usr/lib/swift/${swift_name}:${swift_dylib}\" \"-Wl,-dylib_file,@rpath/${swift_name}:${swift_dylib}\"")
		endif()
	endforeach()

	foreach(gen_name ${generated_dylibs})
		set(gen_path "${CMAKE_BINARY_DIR}/src/external/swift/${gen_name}")
		string(APPEND map " \"-Wl,-dylib_file,/usr/lib/swift/${gen_name}:${gen_path}\" \"-Wl,-dylib_file,@rpath/${gen_name}:${gen_path}\"")
	endforeach()

	# Foundation re-exports the Foundation overlay, which itself links Foundation. Foundation therefore re-exports
	# an empty placeholder dylib that carries the overlay's install name (see the Foundation CMakeLists.txt), and
	# links inside the build, which reach the overlay through that re-export, resolve the install name to the
	# placeholder: the overlay cannot be a dependency of the targets it is built from.
	set(placeholder "${CMAKE_BINARY_DIR}/src/external/foundation/libswiftFoundation_placeholder.dylib")
	string(APPEND map " \"-Wl,-dylib_file,/usr/lib/swift/libswiftFoundation.dylib:${placeholder}\" \"-Wl,-dylib_file,@rpath/libswiftFoundation.dylib:${placeholder}\"")

	# CoreGraphics re-exports the CoreGraphics overlay in the same way (see the CoreGraphics CMakeLists.txt), so the
	# overlay's install name resolves to CoreGraphics' placeholder inside the build. The overlay links CoreGraphics
	# and cannot be a dependency of it.
	set(cg_placeholder "${CMAKE_BINARY_DIR}/src/external/cocotron/CoreGraphics/libswiftCoreGraphics_placeholder.dylib")
	string(APPEND map " \"-Wl,-dylib_file,/usr/lib/swift/libswiftCoreGraphics.dylib:${cg_placeholder}\" \"-Wl,-dylib_file,@rpath/libswiftCoreGraphics.dylib:${cg_placeholder}\"")

	# Network re-exports its Swift overlay in the same way.
	set(network_placeholder "${CMAKE_BINARY_DIR}/src/frameworks/Network/libswiftNetwork_placeholder.dylib")
	string(APPEND map " \"-Wl,-dylib_file,/usr/lib/swift/libswiftNetwork.dylib:${network_placeholder}\" \"-Wl,-dylib_file,@rpath/libswiftNetwork.dylib:${network_placeholder}\"")

	# CoreText re-exports the CoreText overlay in the same way (see the CoreText CMakeLists.txt), so the overlay's
	# install name resolves to CoreText's placeholder inside the build. The overlay links CoreText and cannot be a
	# dependency of it.
	set(ct_placeholder "${CMAKE_BINARY_DIR}/src/external/cocotron/CoreText/libswiftCoreText_placeholder.dylib")
	string(APPEND map " \"-Wl,-dylib_file,/usr/lib/swift/libswiftCoreText.dylib:${ct_placeholder}\" \"-Wl,-dylib_file,@rpath/libswiftCoreText.dylib:${ct_placeholder}\"")

	# AppKit re-exports the AppKit overlay in the same way (see the AppKit CMakeLists.txt), so the overlay's install
	# name resolves to AppKit's placeholder inside the build. The overlay links AppKit and cannot be a dependency of
	# it, which is also why libswiftAppKit.dylib is not in DARLING_SWIFT_GENERATED_DYLIBS: -dylib_file entries are
	# matched in order, and the first one for an install name wins.
	set(ak_placeholder "${CMAKE_BINARY_DIR}/src/external/cocotron/AppKit/libswiftAppKit_placeholder.dylib")
	string(APPEND map " \"-Wl,-dylib_file,/usr/lib/swift/libswiftAppKit.dylib:${ak_placeholder}\" \"-Wl,-dylib_file,@rpath/libswiftAppKit.dylib:${ak_placeholder}\"")

	# CoreData re-exports the CoreData overlay in the same way (see the CoreData CMakeLists.txt), so the overlay's
	# install name resolves to CoreData's placeholder inside the build. The overlay links CoreData and cannot be a
	# dependency of it.
	set(cd_placeholder "${CMAKE_BINARY_DIR}/src/external/cocotron/CoreData/libswiftCoreData_placeholder.dylib")
	string(APPEND map " \"-Wl,-dylib_file,/usr/lib/swift/libswiftCoreData.dylib:${cd_placeholder}\" \"-Wl,-dylib_file,@rpath/libswiftCoreData.dylib:${cd_placeholder}\"")

	foreach(fw_name ${DARLING_SWIFT_FRAMEWORKS})
		set(fw_binary "${DARLING_SWIFT_SOURCE_DIR}/${fw_name}.framework/Versions/A/${fw_name}")
		if (NOT EXISTS "${fw_binary}")
			set(fw_binary "${CMAKE_BINARY_DIR}/src/external/swift/${fw_name}.framework/Versions/A/${fw_name}")
		endif()
		string(APPEND map " \"-Wl,-dylib_file,/System/Library/Frameworks/${fw_name}.framework/Versions/A/${fw_name}:${fw_binary}\" \"-Wl,-dylib_file,@rpath/${fw_name}.framework/Versions/A/${fw_name}:${fw_binary}\" \"-Wl,-dylib_file,@rpath/${fw_name}.framework/${fw_name}:${fw_binary}\"")
	endforeach()

	set(${out} "${map}" PARENT_SCOPE)
endfunction()

function(add_swift_dylib_map target)
	if (NOT TARGET ${target})
		return()
	endif()

	get_property(map GLOBAL PROPERTY DARLING_SWIFT_DYLIB_MAP)
	if (NOT map)
		_darling_swift_dylib_map_compute(map)
		set_property(GLOBAL PROPERTY DARLING_SWIFT_DYLIB_MAP "${map}")
	endif()

	if (map)
		set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS " ${map}")
	endif()
endfunction()
