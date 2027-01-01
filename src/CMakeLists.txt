project(darling-src)

# Kept for the targets that build against the host's C++ library (see src/startup/mldr/emu/ppc/backend/CMakeLists.txt).
set(DARLING_CXX_IMPLICIT_INCLUDE_DIRECTORIES ${CMAKE_CXX_IMPLICIT_INCLUDE_DIRECTORIES})
unset(CMAKE_C_IMPLICIT_INCLUDE_DIRECTORIES)
unset(CMAKE_CXX_IMPLICIT_INCLUDE_DIRECTORIES)

cmake_policy(SET CMP0005 NEW)

set(CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake")
include(mig)
include(pyc)
include(darling_unit)

# Swift is configured before the frameworks. Opt in only when the matching
# NaturalLanguage framework will be built from this checkout.
set(DARLING_BUILD_SWIFT_NATURALLANGUAGE OFF)
if (COMPONENT_system AND COMPONENT_dev_gui_stubs_common AND SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT
		AND NOT "fw-NaturalLanguage" IN_LIST DARLING_SKIP_UNITS
		AND NOT "fw-NaturalLanguage" IN_LIST DARLING_PREBUILT_UNITS
		AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/frameworks/NaturalLanguage/module.modulemap"
		AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/external/swift/overlays/NaturalLanguage/NLContextualEmbedding.swift")
	set(DARLING_BUILD_SWIFT_NATURALLANGUAGE ON)
endif()

# GeoToolbox is off by default in external/swift. It links CoreLocation, which is built with these components.
if ((COMPONENT_cli OR COMPONENT_dev_gui_common) AND NOT "fw-CoreLocation" IN_LIST DARLING_SKIP_UNITS)
	set(DARLING_BUILD_SWIFT_GEOTOOLBOX ON)
endif()

# SDK overlays that external/swift may build from source. The framework targets
# are declared later. An overlay is listed once external/swift has its directory.
# Prebuilt units count: they are imported as targets.
set(DARLING_SWIFT_SDK_OVERLAYS "")
macro(darling_swift_sdk_overlay module)
	if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND NOT "fw-${module}" IN_LIST DARLING_SKIP_UNITS
			AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/external/swift/overlays/${module}")
		list(APPEND DARLING_SWIFT_SDK_OVERLAYS ${module})
	endif()
endmacro()
if (COMPONENT_cli OR COMPONENT_dev_gui_common)
	darling_swift_sdk_overlay(CoreLocation)
	darling_swift_sdk_overlay(CloudKit)
	darling_swift_sdk_overlay(CryptoTokenKit)
endif()
if (COMPONENT_dev_gui_stubs_common)
	darling_swift_sdk_overlay(Contacts)
	darling_swift_sdk_overlay(GLKit)
	# AVFoundation links AVFAudio and AVRouting, which are in fw-AVFAudio and fw-AVRouting.
	if (NOT "fw-AVFAudio" IN_LIST DARLING_SKIP_UNITS AND NOT "fw-AVRouting" IN_LIST DARLING_SKIP_UNITS)
		darling_swift_sdk_overlay(AVFoundation)
	endif()
	darling_swift_sdk_overlay(SafariServices)
	darling_swift_sdk_overlay(SpriteKit)
endif()
if (COMPONENT_gui)
	darling_swift_sdk_overlay(OpenCL)
endif()
if (COMPONENT_gui_stubs)
	darling_swift_sdk_overlay(Photos)
	darling_swift_sdk_overlay(Vision)
	darling_swift_sdk_overlay(MapKit)
endif()
# MetalKit is in the gui-cluster unit and its overlay imports ModelIO, which is in fw-ModelIO.
if (COMPONENT_dev_gui_common AND COMPONENT_gui_stubs AND NOT "gui-cluster" IN_LIST DARLING_SKIP_UNITS
		AND NOT "fw-ModelIO" IN_LIST DARLING_SKIP_UNITS)
	darling_swift_sdk_overlay(Metal)
	darling_swift_sdk_overlay(MetalKit)
endif()

# Force linker settings to match 3.30.5 behavior
# Apple's ld64 in cctools does not support the `--dependency-file` flag
set(CMAKE_CXX_LINKER_DEPFILE_SUPPORTED FALSE)
set(CMAKE_C_LINKER_DEPFILE_SUPPORTED FALSE)
set(CMAKE_CXX_LINK_DEPENDS_USE_LINKER FALSE)
set(CMAKE_C_LINK_DEPENDS_USE_LINKER FALSE)

set(CMAKE_CXX_LINK_LIBRARY_USING_WHOLE_ARCHIVE_SUPPORTED FALSE)
set(CMAKE_C_LINK_LIBRARY_USING_WHOLE_ARCHIVE_SUPPORTED FALSE)

set(CMAKE_CXX_LINKER_INFORMATION_LOADED FALSE)
set(CMAKE_C_LINKER_INFORMATION_LOADED FALSE)
set(CMAKE_CXX_USE_LINKER_INFORMATION FALSE)
set(CMAKE_C_USE_LINKER_INFORMATION FALSE)

#
# start core components
#
# projects included here are strictly necessary for basic executables to function at all.
# it should be very clear which projects belong here. a project should only be here if it
# is one of the following or is necessary for one of the following:
#   * darlingserver
#   * dyld
#   * mldr
#   * libSystem
#   * the host-side `darling` executable
# this includes any build tools that are necessary to build any of those projects.
#
# these projects are always built
#

# What this first part installs runs on Linux (darlingserver, the launcher, mldr, the developer
# ld): it goes to the install component core_native, which is packaged per host architecture.
set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "core_native")

#add_subdirectory(external/xcbuild)
add_subdirectory(bsdln)

add_definitions(
	-DDARLING
)

set(DARLING TRUE)

execute_process(
	COMMAND git rev-parse --abbrev-ref HEAD
	WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
	OUTPUT_VARIABLE GIT_BRANCH
	OUTPUT_STRIP_TRAILING_WHITESPACE
)
execute_process(
	COMMAND git log -1 --format=%h
	WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
	OUTPUT_VARIABLE GIT_COMMIT_HASH
	OUTPUT_STRIP_TRAILING_WHITESPACE
)

configure_file(include/darling-config.h.in include/darling-config.h)
include_directories("${CMAKE_CURRENT_BINARY_DIR}/include")
include_directories("${CMAKE_CURRENT_SOURCE_DIR}/include")

include(compiler_include)
GetCompilerInclude(COMPILER_INC_PATH)
message(STATUS "Compiler include path detected as ${COMPILER_INC_PATH}")
include_directories(SYSTEM ${COMPILER_INC_PATH})

find_package(BISON)
find_package(FLEX)

set(DARLING_SDK_RELATIVE_PATH "Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk")
set(DARLING_ROOT_RELATIVE_TO_SDK "../../../../../..")

if (NOT DARLING_CROSS_BUILD)
	add_subdirectory(external/cctools-port/cctools/ld64/src)
	add_subdirectory(external/cctools-port/cctools/ar)
	#add_subdirectory(external/cctools-port/cctools/as)
	add_subdirectory(external/cctools-port/cctools/misc)

	#add_subdirectory(util)
	#add_subdirectory(libmach-o)
	#add_subdirectory(libdyld)
	add_subdirectory(buildtools)
	add_subdirectory(hosttools)
	add_subdirectory(libelfloader/wrapgen)
else()
	add_subdirectory(hosttools)

	if (DARLING_PREBUILT_TOOLS_DIR)
		# The tools were built by an earlier configure and build with the same DARLING_ARCHS (a restored
		# CI artifact): use them as they are.
		set(HOST_TOOLS_BUILD_DIR "${DARLING_PREBUILT_TOOLS_DIR}")
		# every tool that is copied or imported below: a missing one would otherwise be skipped by a copy
		# that is not checked, or fail much later in the build
		foreach(tool
				ld64/${APPLE_TARGET_TRIPLET_PRIMARY}-ld
				ar/${APPLE_TARGET_TRIPLET_PRIMARY}-ar
				ar/${APPLE_TARGET_TRIPLET_PRIMARY}-ranlib
				misc/lipo
				misc/${APPLE_TARGET_TRIPLET_PRIMARY}-install_name_tool
				buildtools/adhoc-sign
				buildtools/elfdep
				buildtools/getuuid
				buildtools/iconset2icns
				buildtools/macho-interface
				wrapgen/wrapgen
				rtsig)
			if (NOT EXISTS "${HOST_TOOLS_BUILD_DIR}/${tool}")
				message(FATAL_ERROR "DARLING_PREBUILT_TOOLS_DIR: ${HOST_TOOLS_BUILD_DIR}/${tool} is missing "
					"(the directory has to hold the tools built for DARLING_ARCHS=${DARLING_ARCHS})")
			endif()
		endforeach()
	else()
		set(HOST_TOOLS_BUILD_DIR "${CMAKE_BINARY_DIR}/host-tools-build")
		set(HOST_TOOLS_SRC_DIR "${CMAKE_BINARY_DIR}/host-tools-src")
		file(MAKE_DIRECTORY "${HOST_TOOLS_SRC_DIR}")

		darling_write_if_different("${HOST_TOOLS_SRC_DIR}/CMakeLists.txt" "
	cmake_minimum_required(VERSION 3.13)
	project(host_tools C CXX)
	add_subdirectory(\"${CMAKE_CURRENT_SOURCE_DIR}/external/cctools-port/cctools/ld64/src\" ld64)
	add_subdirectory(\"${CMAKE_CURRENT_SOURCE_DIR}/external/cctools-port/cctools/ar\" ar)
	add_subdirectory(\"${CMAKE_CURRENT_SOURCE_DIR}/external/cctools-port/cctools/misc\" misc)
	add_subdirectory(\"${CMAKE_CURRENT_SOURCE_DIR}/buildtools\" buildtools)
	add_subdirectory(\"${CMAKE_CURRENT_SOURCE_DIR}/libelfloader/wrapgen\" wrapgen)
	add_executable(rtsig \"${CMAKE_CURRENT_SOURCE_DIR}/startup/rtsig.c\")
	")

		# Tools that run during the build are built for the build machine with
		# CC_FOR_BUILD/CXX_FOR_BUILD or -DHOST_CC/-DHOST_CXX if given, otherwise
		# with the Clang that builds Darling, which targets the build machine
		# when no target is passed to it.
		if (DEFINED ENV{CC_FOR_BUILD} AND NOT "$ENV{CC_FOR_BUILD}" STREQUAL "")
			set(HOST_CC "$ENV{CC_FOR_BUILD}")
		elseif (NOT DEFINED HOST_CC)
			set(HOST_CC "${CMAKE_C_COMPILER}")
		endif()

		if (DEFINED ENV{CXX_FOR_BUILD} AND NOT "$ENV{CXX_FOR_BUILD}" STREQUAL "")
			set(HOST_CXX "$ENV{CXX_FOR_BUILD}")
		elseif (NOT DEFINED HOST_CXX)
			set(HOST_CXX "${CMAKE_CXX_COMPILER}")
		endif()

		execute_process(
			COMMAND ${CMAKE_COMMAND} -E env
				--unset=CFLAGS --unset=CXXFLAGS --unset=LDFLAGS --unset=CPPFLAGS
				# The host tools link against build-machine libraries. A cross build
				# normally points pkg-config at the target's .pc files, so hide that
				# setting from this build or it picks target libraries for host tools.
				--unset=PKG_CONFIG_LIBDIR --unset=PKG_CONFIG_PATH
				--unset=PKG_CONFIG_SYSROOT_DIR
				CC=${HOST_CC} CXX=${HOST_CXX}
				${CMAKE_COMMAND} -G "${CMAKE_GENERATOR}"
				-S "${HOST_TOOLS_SRC_DIR}"
				-B "${HOST_TOOLS_BUILD_DIR}"
				-DCMAKE_C_COMPILER=${HOST_CC}
				-DCMAKE_CXX_COMPILER=${HOST_CXX}
				-DCMAKE_BUILD_TYPE=Release
				-DAPPLE_TARGET_TRIPLET_PRIMARY=${APPLE_TARGET_TRIPLET_PRIMARY}
				-DAPPLE_ARCH_PRIMARY=${APPLE_ARCH_PRIMARY}
				"-DDARLING_ARCHS=${DARLING_ARCHS}"
				-DTARGET_ARM64=${TARGET_ARM64}
				-DTARGET_x86_64=${TARGET_x86_64}
				-DTARGET_i386=${TARGET_i386}
				-DADHOC_CODESIGN=${ADHOC_CODESIGN}
				-DDARLING_TOP_DIRECTORY=${CMAKE_SOURCE_DIR}
			RESULT_VARIABLE host_tools_cfg_res
		)
		if (NOT host_tools_cfg_res EQUAL 0)
			message(FATAL_ERROR "Failed to configure host tools for cross-compilation")
		endif()

		execute_process(
			COMMAND ${CMAKE_COMMAND} -E env
				--unset=CFLAGS --unset=CXXFLAGS --unset=LDFLAGS --unset=CPPFLAGS
				${CMAKE_COMMAND} --build "${HOST_TOOLS_BUILD_DIR}"
			RESULT_VARIABLE host_tools_build_res
		)
		if (NOT host_tools_build_res EQUAL 0)
			message(FATAL_ERROR "Failed to build host tools for cross-compilation")
		endif()
	endif()

	file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/src/external/cctools-port/cctools/ld64/src")
	file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/src/external/cctools-port/cctools/ar")
	file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/src/external/cctools-port/cctools/misc")
	file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/src/buildtools")
	file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/src/libelfloader/wrapgen")

	execute_process(COMMAND ${CMAKE_COMMAND} -E copy_if_different
		"${HOST_TOOLS_BUILD_DIR}/ld64/${APPLE_TARGET_TRIPLET_PRIMARY}-ld"
		"${CMAKE_BINARY_DIR}/src/external/cctools-port/cctools/ld64/src/${APPLE_TARGET_TRIPLET_PRIMARY}-ld")
	execute_process(COMMAND ${CMAKE_COMMAND} -E create_symlink
		"${APPLE_TARGET_TRIPLET_PRIMARY}-ld"
		"${CMAKE_BINARY_DIR}/src/external/cctools-port/cctools/ld64/src/ld")

	execute_process(COMMAND ${CMAKE_COMMAND} -E copy_if_different
		"${HOST_TOOLS_BUILD_DIR}/ar/${APPLE_TARGET_TRIPLET_PRIMARY}-ar"
		"${CMAKE_BINARY_DIR}/src/external/cctools-port/cctools/ar/${APPLE_TARGET_TRIPLET_PRIMARY}-ar")
	execute_process(COMMAND ${CMAKE_COMMAND} -E create_symlink
		"${APPLE_TARGET_TRIPLET_PRIMARY}-ar"
		"${CMAKE_BINARY_DIR}/src/external/cctools-port/cctools/ar/ar")

	execute_process(COMMAND ${CMAKE_COMMAND} -E copy_if_different
		"${HOST_TOOLS_BUILD_DIR}/ar/${APPLE_TARGET_TRIPLET_PRIMARY}-ranlib"
		"${CMAKE_BINARY_DIR}/src/external/cctools-port/cctools/ar/${APPLE_TARGET_TRIPLET_PRIMARY}-ranlib")
	execute_process(COMMAND ${CMAKE_COMMAND} -E create_symlink
		"${APPLE_TARGET_TRIPLET_PRIMARY}-ranlib"
		"${CMAKE_BINARY_DIR}/src/external/cctools-port/cctools/ar/ranlib")

	execute_process(COMMAND ${CMAKE_COMMAND} -E copy_if_different
		"${HOST_TOOLS_BUILD_DIR}/misc/lipo"
		"${CMAKE_BINARY_DIR}/src/external/cctools-port/cctools/misc/lipo")

	execute_process(COMMAND ${CMAKE_COMMAND} -E copy_if_different
		"${HOST_TOOLS_BUILD_DIR}/buildtools/elfdep"
		"${CMAKE_BINARY_DIR}/src/buildtools/elfdep")
	execute_process(COMMAND ${CMAKE_COMMAND} -E copy_if_different
		"${HOST_TOOLS_BUILD_DIR}/buildtools/getuuid"
		"${CMAKE_BINARY_DIR}/src/buildtools/getuuid")

	execute_process(COMMAND ${CMAKE_COMMAND} -E copy_if_different
		"${HOST_TOOLS_BUILD_DIR}/wrapgen/wrapgen"
		"${CMAKE_BINARY_DIR}/src/libelfloader/wrapgen/wrapgen")

	# use_ld64 runs adhoc-sign through $<TARGET_FILE:adhoc-sign>
	if (ADHOC_CODESIGN)
		add_executable(adhoc-sign IMPORTED GLOBAL)
		set_target_properties(adhoc-sign PROPERTIES
			IMPORTED_LOCATION "${HOST_TOOLS_BUILD_DIR}/buildtools/adhoc-sign")
	endif()

	add_executable(iconset2icns IMPORTED GLOBAL)
	set_target_properties(iconset2icns PROPERTIES
		IMPORTED_LOCATION "${HOST_TOOLS_BUILD_DIR}/buildtools/iconset2icns")

	# use_ld64 writes the interface files of dylibs with $<TARGET_FILE:macho-interface>
	add_executable(macho-interface IMPORTED GLOBAL)
	set_target_properties(macho-interface PROPERTIES
		IMPORTED_LOCATION "${HOST_TOOLS_BUILD_DIR}/buildtools/macho-interface")

	# swift/prebuilt_install.cmake runs the build-machine copy of
	# install_name_tool on the prebuilt dylibs. In a non-cross build the
	# in-tree cctools misc directory provides this target.
	add_executable(install_name_tool_host IMPORTED GLOBAL)
	set_target_properties(install_name_tool_host PROPERTIES
		IMPORTED_LOCATION "${HOST_TOOLS_BUILD_DIR}/misc/${APPLE_TARGET_TRIPLET_PRIMARY}-install_name_tool")

	# startup/rtsig.h is generated from the build machine's C library; see
	# src/startup/CMakeLists.txt
	set(DARLING_HOST_RTSIG "${HOST_TOOLS_BUILD_DIR}/rtsig")

	add_custom_target(${APPLE_TARGET_TRIPLET_PRIMARY}-ld)
	add_custom_target(${APPLE_TARGET_TRIPLET_PRIMARY}-ar)
	add_custom_target(ranlib)
	add_custom_target(lipo)
	add_custom_target(elfdep)
	add_custom_target(getuuid)
	add_custom_target(wrapgen)
	add_custom_target(stuff)
endif()
# add the Linux build of libsimple now
add_subdirectory(libsimple "${CMAKE_CURRENT_BINARY_DIR}/libsimple-linux")
add_subdirectory(external/darlingserver)

# host tests of the build-time ad-hoc signing (buildtools/adhoc-sign)
if (ADHOC_CODESIGN AND TARGET darlingserver_dc_codesign)
	add_subdirectory(${CMAKE_SOURCE_DIR}/tests/adhoc-sign ${CMAKE_CURRENT_BINARY_DIR}/adhoc-sign-tests)
endif()

# host test of the signature reader of codesign (src/tools/codesign), which runs on fixtures that Apple's tool signed
if (ADHOC_CODESIGN)
	add_subdirectory(${CMAKE_SOURCE_DIR}/src/tools/codesign/tests ${CMAKE_CURRENT_BINARY_DIR}/codesign-tests)
endif()

# host tests of the ASTC decoder (src/libtexturecodec): plain C, they need no Darling build
add_subdirectory(${CMAKE_SOURCE_DIR}/src/libtexturecodec/tests ${CMAKE_CURRENT_BINARY_DIR}/texturecodec-tests)
add_subdirectory(${CMAKE_SOURCE_DIR}/src/libdarlinginference/tests ${CMAKE_CURRENT_BINARY_DIR}/inference-tests)

# host tests of the libate codec (src/libate): they need no Darling build
add_subdirectory(${CMAKE_SOURCE_DIR}/src/libate/tests ${CMAKE_CURRENT_BINARY_DIR}/ate-tests)

# host tests of the entitlements DER encoder behind derq (src/tools/entitlements): plain C, they need no Darling build
add_subdirectory(${CMAKE_SOURCE_DIR}/src/tools/entitlements/tests ${CMAKE_CURRENT_BINARY_DIR}/entitlements-tests)

# host tests of the PEF container parser (src/libpef): plain C, they need no Darling build
add_subdirectory(${CMAKE_SOURCE_DIR}/src/libpef/tests ${CMAKE_CURRENT_BINARY_DIR}/pef-tests)

# macfork (tools/macfork), the host tool that unpacks MacBinary, AppleSingle, AppleDouble and BinHex files into a data fork
# with the resource fork and Finder info attributes, and its host tests: plain C++17, they need no Darling build
add_subdirectory(${CMAKE_SOURCE_DIR}/tools/macfork ${CMAKE_CURRENT_BINARY_DIR}/macfork)

# host tests of the classic 68k image builder (src/frameworks/Carbon/Classic): plain C, they need no Darling build
add_subdirectory(${CMAKE_SOURCE_DIR}/src/frameworks/Carbon/Classic ${CMAKE_CURRENT_BINARY_DIR}/classic-image-tests)

# host tests of the Apple IIgs support (src/frameworks/Carbon/IIgs): plain C, they need no Darling build
if (ENABLE_TESTS)
	add_subdirectory(${CMAKE_SOURCE_DIR}/src/frameworks/Carbon/IIgs ${CMAKE_CURRENT_BINARY_DIR}/iigs-tests)
endif()

# before startup, which builds a host library against libpipewire
include(PipeWire)
add_subdirectory(startup)
add_subdirectory(desktop-integration)
add_subdirectory(appinfo)

include_directories(${CMAKE_SOURCE_DIR}/basic-headers)

add_subdirectory(external/bootstrap_cmds)

# The rest is the Mach-O part of Darling, which is the same for every host architecture.
# DARLING_BUILD_MACHO=OFF builds and installs only the Linux part above.
if (NOT DARLING_BUILD_MACHO)
	return()
endif()
set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "core")

include(${CMAKE_SOURCE_DIR}/cmake/darling_desktop.cmake)
if (HAVE_PIPEWIRE_LIBRARY)
	include(wrap_elf)
	wrap_elf(pipewire "${PIPEWIRE_ELF_LIBRARY}" OPTIONAL darling_pipewire_available)
endif ()
if (HAVE_PIPEWIRE_LIBRARY)
	# The PipeWire client of the CoreAudio and capture backends, a host library of ours (src/startup/mldr/CMakeLists.txt):
	# 32-bit code cannot call into libpipewire itself.
	wrap_elf(darling-pwclient $<TARGET_FILE:darling-pwclient-elf> OPTIONAL darling_pwclient_available)
endif ()

add_definitions(
	-D__APPLE__
	-D__DYNAMIC__
	-D__MACH__
	-D_DARWIN_C_SOURCE
	-D_POSIX_C_SOURCE
	-DDARWIN
	-DTARGET_OS_MAC=1
	-DPLATFORM_MacOSX
)

include(macho_linker_flags)

set(CMAKE_AR "${CMAKE_BINARY_DIR}/src/external/cctools-port/cctools/ar/${APPLE_TARGET_TRIPLET_PRIMARY}-ar")
set(CMAKE_RANLIB "${CMAKE_BINARY_DIR}/src/external/cctools-port/cctools/ar/${APPLE_TARGET_TRIPLET_PRIMARY}-ranlib")
#set(CMAKE_ASM_COMPILER "${CMAKE_BINARY_DIR}/src/external/cctools-port/cctools/as/${APPLE_TARGET_TRIPLET_PRIMARY}-as")

# set macOS deployment version
string(REGEX REPLACE "-?-target[ =][^ ]+" "" CMAKE_C_FLAGS "${CMAKE_C_FLAGS}")
string(REGEX REPLACE "-?-target[ =][^ ]+" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
string(REGEX REPLACE "-?-target[ =][^ ]+" "" CMAKE_ASM_FLAGS "${CMAKE_ASM_FLAGS}")
string(REGEX REPLACE "-?-target[ =][^ ]+" "" CMAKE_OBJC_FLAGS "${CMAKE_OBJC_FLAGS}")

SET(CMAKE_C_FLAGS "-target ${APPLE_TARGET_TRIPLET_PRIMARY} ${CMAKE_C_FLAGS} -mmacosx-version-min=${CMAKE_OSX_DEPLOYMENT_TARGET}")
SET(CMAKE_CXX_FLAGS "-target ${APPLE_TARGET_TRIPLET_PRIMARY} ${CMAKE_CXX_FLAGS} -mmacosx-version-min=${CMAKE_OSX_DEPLOYMENT_TARGET}")
set(CMAKE_ASM_FLAGS "-target ${APPLE_TARGET_TRIPLET_PRIMARY} ${CMAKE_ASM_FLAGS}")
set(CMAKE_OBJC_FLAGS "-target ${APPLE_TARGET_TRIPLET_PRIMARY} ${CMAKE_OBJC_FLAGS} -mmacosx-version-min=${CMAKE_OSX_DEPLOYMENT_TARGET}")

add_definitions(-target ${APPLE_TARGET_TRIPLET_PRIMARY})

# clang's default CPU for an arm64 Darwin target is the Apple M1, so without this
# the Mach-O code uses ARMv8.4+ instructions (e.g. stlur from LRCPC2) and dies with
# SIGILL on most non-Apple arm64 hosts: a Raspberry Pi 4 (Cortex-A72, ARMv8.0) or
# Android phones with Cortex-A76/A78 cores (ARMv8.2). ARMv8.0 is what Linux and
# Android guarantee; raise it to trade portability for speed. It has to be -mcpu:
# for Darwin triples -march leaves "-target-cpu apple-m1" in place, and the CPU's
# features still apply. Hand-written assembly is left alone: it states its own
# instructions (and may check for them at run time), the CPU only gates what the
# assembler accepts. With other slices next to arm64 the option goes to the arm64
# compile only (-Xarch_arm64), so the Intel slices keep their own CPU.
# A target without an arm64 slice does not use the option; that must not be an
# error in the ones built with -Werror (clang can be told so since version 14).
#
# On an Intel host, arm64 code only ever runs in the Dynarmic translator, which
# implements the Apple M1's instructions because applications built for Apple
# silicon use them. There the baseline is the M1: ARMv8.0 has no LSE atomics, so
# every atomic in our libraries is a load-exclusive/store-exclusive loop, which
# the translator has to run through its exclusive monitor (about ten times the
# cost of the single locked instruction it makes of an LSE atomic).
if (TARGET_ARM64)
	darling_arch_from_processor("${CMAKE_SYSTEM_PROCESSOR}" _darling_host_arch)
	if (_darling_host_arch STREQUAL "arm64")
		set(_darling_arm64_cpu_default "generic")
	else()
		set(_darling_arm64_cpu_default "apple-m1")
	endif()
	set(DARLING_ARM64_CPU "${_darling_arm64_cpu_default}" CACHE STRING "Baseline -mcpu for compiled arm64 Mach-O code")
	if (DARLING_ARCHS STREQUAL "arm64")
		set(_darling_arm64_cpu_flag "-mcpu=${DARLING_ARM64_CPU}")
	else()
		set(_darling_arm64_cpu_flag "-Xarch_arm64 -mcpu=${DARLING_ARM64_CPU}")
		if (NOT CMAKE_C_COMPILER_VERSION VERSION_LESS 14)
			set(_darling_arm64_cpu_flag "--start-no-unused-arguments ${_darling_arm64_cpu_flag} --end-no-unused-arguments")
		endif()
	endif()
	foreach(lang C CXX OBJC OBJCXX)
		set(CMAKE_${lang}_FLAGS "${CMAKE_${lang}_FLAGS} ${_darling_arm64_cpu_flag}")
	endforeach()
endif()

include(darling_lib)
include(darling_stub_pch)
include(darling_static_lib)
include(darling_bundle)
include(darling_prefpane)

file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/${DARLING_SDK_RELATIVE_PATH}/usr/include)

include_directories(
	${CMAKE_SOURCE_DIR}/${DARLING_SDK_RELATIVE_PATH}/usr/include
	${CMAKE_BINARY_DIR}/${DARLING_SDK_RELATIVE_PATH}/usr/include
	${CMAKE_SOURCE_DIR}/framework-include
	${CMAKE_SOURCE_DIR}/framework-private-include
)

include_directories(AFTER
	${CMAKE_CURRENT_SOURCE_DIR}/external/lkm/include
	${CMAKE_CURRENT_SOURCE_DIR}/libDiagnosticMessagesClient/include
	${CMAKE_CURRENT_SOURCE_DIR}/libMobileGestalt/include
	${CMAKE_CURRENT_SOURCE_DIR}/lib/include

	# necessary because this is the expected behavior when using `xml2-config --cflags`
	# it adds `$sdk_dir/libxml2` to the include path
	${CMAKE_SOURCE_DIR}/${DARLING_SDK_RELATIVE_PATH}/usr/include/libxml2
	${CMAKE_BINARY_DIR}/${DARLING_SDK_RELATIVE_PATH}/usr/include/libxml2
)

# pkg-config can expose /usr/include in addition to package-specific headers.
# Omit that host root from Mach-O compile commands, where an explicit -I
# would bypass -nostdinc and allow Linux headers into Darwin SDK probes.
set(CMAKE_C_IMPLICIT_INCLUDE_DIRECTORIES /usr/include)
set(CMAKE_CXX_IMPLICIT_INCLUDE_DIRECTORIES /usr/include)

# These are static libraries and are added before the component subdirectories
# so components can link against them as real CMake targets. They are added here,
# after the Darwin compile flags above are set, so their objects use the SDK target.
# the shared loader of the dbus wrapper (see native); it has no components
darling_add_unit(core libdarlingdbus)
# static PipeWire client code used by CoreGraphics, AVFoundation and ScreenCaptureKit, and its host tests
if (HAVE_PIPEWIRE_LIBRARY)
	darling_add_unit(core libpipewire)
endif ()
# the texture decoder of ImageIO; static, so it has no components
darling_add_unit(core libtexturecodec)
darling_add_unit(core libdarlinginference)

# add the Mach-O build of libsimple now
darling_add_unit(core libsimple "${CMAKE_CURRENT_BINARY_DIR}/libsimple-darling")

darling_add_unit(core external/libkqueue)

# needs to come before libplatform because it generates mig headers that libplatform needs
darling_add_unit(core external/xnu/darling/src/libsystem_kernel)

darling_add_unit(core external/libplatform)
darling_add_unit(core external/libpthread)
darling_add_unit(core external/libtrace)
darling_add_unit(core external/libc)
darling_add_unit(core vchroot)

darling_add_unit(core lib)

# libstdc++ doesn't use the libc++ headers included below
darling_add_unit(core external/libstdcxx)

include_directories(BEFORE
	${CMAKE_SOURCE_DIR}/src/external/libcxx/include
)

add_definitions(-D_LIBC_NO_FEATURE_VERIFICATION)

darling_add_unit(core launchd)
darling_add_unit(core libm)
darling_add_unit(core external/dyld)
darling_add_unit(core external/libxpc)
darling_add_unit(core libgcc)
darling_add_unit(core external/copyfile)
darling_add_unit(core external/Libinfo)
darling_add_unit(core external/compiler-rt/lib/builtins)
darling_add_unit(core external/libnotify)
darling_add_unit(core duct/src)
darling_add_unit(core external/syslog)
darling_add_unit(core external/libclosure)
darling_add_unit(core external/keymgr)
darling_add_unit(core external/libunwind)
darling_add_unit(core external/libmalloc)
set(assert_short_names __ASSERT_MACROS_DEFINE_VERSIONS_WITHOUT_UNDERSCORES=1)
# AssertMacros.h has require(), check() and verify() only on request for C++ and for targets from 10.12 on.
add_compile_definitions(${assert_short_names})
darling_add_unit(core external/coretls)
remove_definitions(-D${assert_short_names})
darling_add_unit(core libsystem_coreservices)
darling_add_unit(core libsystem_featureflags)
darling_add_unit(core libsystem_eligibility)
darling_add_unit(core external/removefile)
darling_add_unit(core quarantine)
darling_add_unit(core sandbox)
darling_add_unit(core external/corecrypto)
add_compile_definitions(${assert_short_names})
darling_add_unit(core external/commoncrypto)
remove_definitions(-D${assert_short_names})
darling_add_unit(core networkextension)
darling_add_unit(core libcache)
darling_add_unit(core external/configd)
darling_add_unit(core external/mDNSResponder)
darling_add_unit(core external/libsystem)
darling_add_unit(core external/objc4/runtime)
darling_add_unit(core external/corefoundation)
darling_add_unit(core external/icu/darling)
darling_add_unit(core external/csu)
darling_add_unit(core external/libresolv)
darling_add_unit(core external/usertemplate)
darling_add_unit(core external/bsm)
darling_add_unit(core external/zlib)
# shellspawn can actually spawn any executable we want within the prefix,
# so we include it in core to allow executables to be executed with the `darling` command.
add_subdirectory(shellspawn)
# hands the system preferences to darlingserver before shellspawn accepts commands
add_subdirectory(prefsd)
# imports the host's CA certificates into the guest's System keychain
# Security and build-security-certificates are available with the system component.
if (COMPONENT_system)
	add_subdirectory(hostcerts)
endif()

# typically considered CLI components, but required by launchctl (which is necessary for launchd to bootstrap)
darling_add_unit(core external/libedit)
darling_add_unit(core external/ncurses)

#
# end core components
#
# the rest of the projects are not all neatly separated like the core components are because
# some projects build multiple targets which may be part of different components
#

if (COMPONENT_system)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "system")

	darling_add_unit(libiconv external/libiconv)
	darling_add_unit(bzip2 external/bzip2)
	# unar and lsar and the private XADMaster framework (needs Foundation, zlib, bzip2 and libiconv)
	darling_add_unit(unar external/unar)
	darling_add_unit(libressl-2.8.3 external/libressl-2.8.3)
	darling_add_unit(libressl-3.3.6 external/libressl-3.3.6)
	darling_add_unit(libarchive external/libarchive/libarchive)
	darling_add_unit(liblzma external/liblzma)
	add_subdirectory(external/OpenDirectory)
	darling_add_unit(openssl_certificates external/openssl_certificates)
	darling_add_unit(bash external/bash)
	darling_add_unit(zsh external/zsh)
	darling_add_unit(tcsh external/tcsh)
	darling_add_unit(files external/files)
	darling_add_unit(crontabs external/crontabs)
	# Swift code is 64-bit only
	if (DARLING_ARCHS_64BIT OR NOT DARLING_SKIP_EMPTY_SLICES)
		add_subdirectory(external/swift)
		# Mac Catalyst binaries load these at their /System/iOSSupport paths.
		darling_iossupport_swift_alias(libswiftWebKit.dylib)
		if (TARGET swiftSwiftUI AND NOT TARGET swiftSwiftUI_iOSSupport)
			darling_iossupport_alias(SwiftUI)
		endif()
	endif()
endif()

if (COMPONENT_cli)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "cli")

	darling_add_unit(darling-dmg external/darling-dmg)
	add_subdirectory(ArchiveUtility)
	add_subdirectory(DiskImageMounter)
	add_subdirectory(HostBrowser)
	add_subdirectory(Finder)
	darling_add_unit(bomutils external/bomutils)
	darling_add_unit(libutil external/libutil)
	add_subdirectory(xtrace)
	darling_add_unit(libxslt external/libxslt)
	darling_add_unit(openssl external/openssl/src)
	darling_add_unit(nghttp2 external/nghttp2)
	darling_add_unit(passwordserver_sasl external/passwordserver_sasl)
	darling_add_unit(curl external/curl)
	darling_add_unit(OpenLDAP external/OpenLDAP)
	darling_add_unit(pcre external/pcre)
	darling_add_unit(libpcap external/libpcap)
	darling_add_unit(libtelnet external/libtelnet)
	darling_add_unit(remote_cmds external/remote_cmds)
	add_subdirectory(external/IOKitTools)
	darling_add_unit(apr external/apr)
	darling_add_unit(xcselect xcselect)
	darling_add_unit(file external/file/file)
	darling_add_unit(shell_cmds external/shell_cmds)
	darling_add_unit(file_cmds external/file_cmds)
	darling_add_unit(text_cmds external/text_cmds)
	darling_add_unit(adv_cmds external/adv_cmds)
	darling_add_unit(network_cmds external/network_cmds)
	darling_add_unit(system_cmds external/system_cmds)
	darling_add_unit(mail_cmds external/mail_cmds)
	darling_add_unit(doc_cmds external/doc_cmds)
	darling_add_unit(basic_cmds external/basic_cmds)
	darling_add_unit(misc_cmds external/misc_cmds)
	darling_add_unit(patch_cmds external/patch_cmds)
	darling_add_unit(less external/less)
	darling_add_unit(grep external/grep)
	darling_add_unit(awk external/awk)
	darling_add_unit(groff external/groff)
	darling_add_unit(nano external/nano)
	darling_add_unit(man external/man)
	darling_add_unit(bc external/bc)
	darling_add_unit(zip external/zip)
	darling_add_unit(installer external/installer)
	darling_add_unit(bind9 external/bind9)
	add_subdirectory(external/netcat)
	darling_add_unit(gpatch external/gpatch)
	darling_add_unit(gnudiff external/gnudiff)
	darling_add_unit(openssh external/openssh)
	darling_add_unit(top external/top)
	darling_add_unit(lsof external/lsof)
	darling_add_unit(screen external/screen)
	add_subdirectory(unxip)
	darling_add_unit(rsync external/rsync)
	darling_add_unit(DSTools external/DSTools)
	add_subdirectory(libsysmon)
	add_subdirectory(PlistBuddy)
	add_subdirectory(libquit)
	add_subdirectory(libScreenReader)
	# lzfse's round-trip tests run its command-line tool, which is built for
	# the prefix and cannot run on the host
	set(LZFSE_DISABLE_TESTS TRUE)
	darling_add_unit(lzfse external/lzfse)
	add_subdirectory(clt)
	add_subdirectory(diskutil)
	add_subdirectory(ditto)
	add_subdirectory(mdfind)

	# these aren't used by anything we build (they're just included because they're also present in macOS)
	# TODO: maybe we should introduce another component (e.g. `lib_stock`) for libraries we don't need but are expected in a stock macOS installation.
	darling_add_unit(libressl-2.2.9 external/libressl-2.2.9)
	darling_add_unit(libressl-2.5.5 external/libressl-2.5.5)
	darling_add_unit(libressl-2.6.5 external/libressl-2.6.5)
endif()

set(darling_previous_component ${CMAKE_INSTALL_DEFAULT_COMPONENT_NAME})
set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "ffi")
darling_add_unit(libffi external/libffi)
# units further down that set no component of their own (vim, tools) keep theirs
set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME ${darling_previous_component})

if (COMPONENT_cli_dev)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "cli_dev")
	add_subdirectory(libgmalloc)
endif()

if (COMPONENT_cli OR COMPONENT_dev_gui_common)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "cli_gui_common")

	darling_add_unit(libxml2 external/libxml2)
	# Foundation links and re-exports CoreAutoLayout (the Auto Layout classes, a cocotron framework), so it is built with
	# Foundation even when the GUI components are not
	darling_add_unit(gui-cluster external/cocotron/CoreAutoLayout)
	darling_add_unit(foundation external/foundation)
	darling_add_unit(cfnetwork external/cfnetwork/src)
	darling_add_unit(sqlite external/sqlite)
	darling_add_unit(security external/openpam)
	darling_add_unit(energytrace external/energytrace)
	add_compile_definitions(${assert_short_names})
	darling_add_unit(libkxld external/xnu/libkern/kxld)
	remove_definitions(-D${assert_short_names})
	add_compile_definitions(${assert_short_names})
	darling_add_unit(IOKitUser external/IOKitUser)
	remove_definitions(-D${assert_short_names})
	darling_add_unit(xar external/xar)
	add_subdirectory(libpmenergy)
	darling_add_unit(DirectoryService external/DirectoryService)
	add_subdirectory(libacm)
	add_subdirectory(libaks)
	add_subdirectory(libchannel)
	darling_add_unit(libcompression libcompression)
	darling_add_unit(libAppleArchive libAppleArchive)
	darling_add_unit(libate libate)
	darling_add_unit(security external/Heimdal)
	darling_add_unit(libDiagnosticMessagesClient libDiagnosticMessagesClient)
	darling_add_unit(libRosetta libRosetta)
	darling_add_unit(liboah liboah)
	darling_add_unit(libhvf libhvf)
	add_subdirectory(libsandbox)
	add_subdirectory(libCRFSuite)
	add_subdirectory(libIOReport)
	add_subdirectory(libmis)
	darling_add_unit(security libCoreEntitlements)
	add_subdirectory(libChineseTokenizer)
	add_subdirectory(libCTGreenTeaLogger)
	add_subdirectory(libspindump)
	add_subdirectory(libLaunchServicesSupport)
	add_subdirectory(libParallelCompression)
	add_subdirectory(libAudioStatistics)
	add_subdirectory(libSMC)
	add_subdirectory(libtailspin)
	add_subdirectory(libsystemstats)
	add_subdirectory(cfprefsd)
	add_subdirectory(runningboardd)
	add_subdirectory(opendirectory_internal)
	darling_add_unit(fmdb external/fmdb)
	darling_add_unit(security external/libnetwork)
	darling_add_unit(libMobileGestalt libMobileGestalt)
	darling_add_unit(MITKerberosShim external/MITKerberosShim)
	add_subdirectory(MobileKeyBag)
	add_subdirectory(libimage4)
	add_subdirectory(libcryptex)
	add_subdirectory(libsysdiagnose)
	add_subdirectory(libboringssl)
	add_subdirectory(libBASupport)
	add_subdirectory(libSpatial)
	add_subdirectory(librealtime_safety)
	add_subdirectory(libAppleSSE)
	add_subdirectory(libmecab)
	add_subdirectory(libDisplayWarpSupport)
	# launchd's event monitor; needs CoreServices (FSEvents)
	add_subdirectory(eventmonitor)
	add_subdirectory(usernoted)
	add_subdirectory(mediaremoted)
endif()

if (COMPONENT_iokitd)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME iokitd)
	darling_add_unit(iokitd external/iokitd)
endif()

if (COMPONENT_dev_gui_common)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "cli_dev_gui_common")

	add_subdirectory(libaccessibility)
	darling_add_unit(openjdk external/openjdk) # *should* be in `cli` component, but requires AppKit
endif()

if (COMPONENT_cli_extra)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "cli_extra")

	darling_add_unit(gnutar external/gnutar/gnutar)
endif()

if (COMPONENT_gui)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "gui")

	# HarfBuzz, linked statically into the frameworks that shape text
	darling_add_unit(gui-cluster external/harfbuzz/darling)
	darling_add_unit(gui-cluster external/cocotron)

	# /System/Library/Fonts
	add_subdirectory(fonts)

	# /System/Library/Sounds
	add_subdirectory(sounds)

	add_subdirectory(CoreAudio)
	darling_add_unit(cups external/cups)
	add_subdirectory(pboard)
	add_subdirectory(distnoted)
	add_subdirectory(settingsd)
	add_subdirectory(locationd)

	# /Applications
	add_subdirectory(external/TextEdit)
	add_subdirectory(external/Console)
	add_subdirectory(external/Chess)
	add_subdirectory(external/iterm)
	add_subdirectory(SystemPreferences)
	add_subdirectory(prefpanes)

	# not currently used by anything we build
	darling_add_unit(dbuskit external/dbuskit)
endif()

if (COMPONENT_python)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "python")

	darling_add_unit(pyobjc external/python_modules)
	darling_add_unit(python external/python/2.7/Python-2.7.16)
endif()

if (COMPONENT_cli OR COMPONENT_python)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "cli_python_common")

	darling_add_unit(BerkeleyDB external/BerkeleyDB)
	darling_add_unit(expat external/expat)
endif()

if (COMPONENT_gui_frameworks AND COMPONENT_gui_stubs AND COMPONENT_python)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "pyobjc")

	# TODO: pyobjc should only build individual modules if the respective components are enabled.
	#       right now, it's all-or-nothing.
	darling_add_unit(pyobjc external/pyobjc)
endif()

if (COMPONENT_ruby)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "ruby")

	darling_add_unit(ruby external/ruby)
endif()

if (COMPONENT_perl)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "perl")

	darling_add_unit(perl external/perl)
endif()

#add_subdirectory(external/OpenAL)
#add_subdirectory(VideoDecodeAcceleration)
#add_subdirectory(external/glut)

darling_add_unit(wrap-elf native)

# has its own component checks
darling_add_unit(vim external/vim)

# has its own component checks
add_subdirectory(tools)

# these have their own component checks on a per-framework basis
darling_add_stub_pch()
add_subdirectory(frameworks)
add_subdirectory(private-frameworks)

if (COMPONENT_gui_stubs)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "gui_stubs")

	darling_add_unit(libnfshared libnfshared)
endif()

# The guest tests of tests/src, after the frameworks they link
if (ENABLE_TESTS)
	add_subdirectory("${CMAKE_SOURCE_DIR}/tests/src" "${CMAKE_BINARY_DIR}/tests/src")
endif()

# Subprojects after this line need C++ headers

include_directories(BEFORE
	${CMAKE_CURRENT_SOURCE_DIR}/external/libcxxabi/include
)

#
# start core components with C++
#

set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "core")

darling_add_unit(libcxxabi external/libcxxabi)
darling_add_unit(libcxx external/libcxx)

darling_add_unit(libdispatch external/libdispatch)
add_subdirectory(external/cctools)

#
# end core components with C++
#

if (COMPONENT_cli OR COMPONENT_dev_gui_common)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "cli_gui_common")

	darling_add_unit(security external/SmartCardServices)
	add_compile_definitions(${assert_short_names})
	darling_add_unit(security external/security)
	remove_definitions(-D${assert_short_names})
	darling_add_unit(security external/SecurityTokend)
endif()

if (COMPONENT_cli)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "cli")

	darling_add_unit(dtrace external/dtrace)
	darling_add_unit(libauto external/libauto)
endif()

if (COMPONENT_dev_gui_common)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "cli_dev_gui_common")

	darling_add_unit(gui-cluster external/metal)

	# Guest tests of Metal, built from the tests in the darling-metal submodule
	if (ENABLE_TESTS AND BUILD_METAL)
		add_subdirectory("${CMAKE_SOURCE_DIR}/tests/metal" "${CMAKE_BINARY_DIR}/tests/metal")
	endif()
endif()

# JavaScriptCore, and with the webkit component WebCore, WebKitLegacy and WebKit,
# built by WebKit's own build (see external/WebKit/darling/CMakeLists.txt)
# (JavaScriptCore has an i386 slice, WebKit does not: a build without a 64-bit slice skips WebKit only)
if ((COMPONENT_jsc OR COMPONENT_webkit) AND (DARLING_ARCHS_64BIT OR NOT DARLING_SKIP_EMPTY_SLICES OR NOT COMPONENT_webkit))
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "jsc")

	darling_add_unit(jsc external/WebKit/darling)
	# Mac Catalyst binaries, such as Books, load JavaScriptCore at its /System/iOSSupport path.
	darling_iossupport_alias(JavaScriptCore)
endif()

# The WebKit runner, the helper through which the proxy slices of WebKit.framework (i386, ppc) show
# pages of the real 64-bit WebKit: it links the real WebKit, so it comes after it
# (see frameworks/WebKit/RunnerProtocol/WKRProtocol.h)
if (COMPONENT_webkit AND DARLING_ARCHS_64BIT)
	set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "jsc")

	darling_add_unit(webkit-runner frameworks/WebKit/Runner)
endif()

# The units' descriptions, once every directory has been added. What libsystem_kernel publishes (for CoreServices
# and prefsd) is part of the description of the core unit.
foreach (_darling_unit IN LISTS DARLING_EXPORT_UNITS)
	if (_darling_unit STREQUAL "core")
		darling_export_unit(core GLOBAL_PROPERTIES
			DARLING_KERNEL_RELEASE DARLING_OS_PRODUCT_VERSION DARLING_OS_BUILD_VERSION)
	else ()
		darling_export_unit(${_darling_unit})
	endif ()
endforeach()

# Last of all: the arm64 libraries installed above are translated ahead of time (darling-aot).
if (TARGET darling-aot)
	add_subdirectory(startup/mldr/emu/arm64/aot-install)
endif()
