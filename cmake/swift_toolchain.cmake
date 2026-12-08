# Copyright (C) 2026 Lubos Dolezel
#
# Detects the Swift toolchain that builds the Swift SDK overlays (src/external/swift).
#
# The overlays are optional: when no usable toolchain is found, they are skipped with a warning and
# everything else builds as before. The overlays include Combine.framework, so a build without a toolchain
# has no /System/Library/Frameworks/Combine.framework and the applications that link it do not start.
#
# Cache variables:
#   SWIFT_TOOLCHAIN   Root of a Swift toolchain, i.e. the directory that contains usr/bin/swiftc (or the usr
#                     directory itself). Leave empty to search $SWIFT_TOOLCHAIN in the environment,
#                     /opt/swift-*, /usr/local/swift*, and then PATH. Set it to OFF to skip the overlays.
#   SWIFT_TOOLCHAIN_DOWNLOAD
#                     ON (default on Linux): when no usable local Swift toolchain is found (and SWIFT_TOOLCHAIN is empty),
#                     use the Linux Swift release that darling-swift is built with, downloaded (SHA-256 checked) into
#                     SWIFT_TOOLCHAIN_DOWNLOAD_DIR on the first configure and reused afterwards. OFF: never download.
#   SWIFT_TOOLCHAIN_REQUIRED
#                     ON: stop configuring with an error when the overlays would be skipped, instead of a warning.
#
# Results:
#   SWIFT_TOOLCHAIN_FOUND     TRUE when a swiftc of at least SWIFT_TOOLCHAIN_MIN_VERSION was found
#   SWIFT_COMPILER            full path of swiftc
#   SWIFT_TOOLCHAIN_USR       the toolchain's usr directory (holds bin/, lib/swift, lib/clang)
#   SWIFT_TOOLCHAIN_VERSION   version reported by swiftc
#
# The compiler only needs to run on the build host: the overlays are cross-compiled for macOS from the
# stdlib module interfaces kept next to the Swift runtime in the swift submodule, not from the toolchain's
# own (Linux) stdlib.

set(SWIFT_TOOLCHAIN "" CACHE STRING
	"Swift toolchain used to build the Swift SDK overlays (root directory, empty to auto-detect, OFF to skip)")
# Explicit executable takes precedence over automatic root/PATH search; OFF still disables overlays.
set(SWIFT_COMPILER_EXECUTABLE "" CACHE FILEPATH "Explicit host Swift compiler/legacy driver executable")
if (CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
	set(_swift_download_default ON)
else()
	set(_swift_download_default OFF)
endif()
option(SWIFT_TOOLCHAIN_DOWNLOAD "Download the Swift toolchain that builds the Swift SDK overlays when none is found locally (see cmake/swift_toolchain_download.cmake)" ${_swift_download_default})
unset(_swift_download_default)
option(SWIFT_TOOLCHAIN_REQUIRED "Fail to configure, instead of warning, when the Swift SDK overlays (including Combine.framework) would be skipped" OFF)
set(SWIFT_TOOLCHAIN_SEARCH_SYSTEM ON CACHE INTERNAL "Search /opt/swift-* and /usr/local/swift* during auto-detection")
set(SWIFT_TOOLCHAIN_MIN_VERSION "6.3" CACHE INTERNAL "Oldest Swift compiler that can read the shipped stdlib interfaces")

set(SWIFT_TOOLCHAIN_FOUND FALSE)
unset(SWIFT_COMPILER)
unset(SWIFT_TOOLCHAIN_USR)
unset(SWIFT_TOOLCHAIN_VERSION)

macro(_swift_toolchain_skip reason)
	string(CONCAT _swift_skip_text "Swift toolchain: ${reason}.\n"
		"The Swift SDK overlays will NOT be built. That includes /System/Library/Frameworks/Combine.framework, so "
		"applications that link Combine fail to start with \"Library not loaded: .../Combine.framework/Versions/A/Combine\".\n")
	if (_swift_toolchain_upper MATCHES "^(OFF|NO|FALSE|0|N)$" AND NOT SWIFT_TOOLCHAIN_REQUIRED)
		message(STATUS "${_swift_skip_text}")
	else()
		string(APPEND _swift_skip_text
			"To build them, use the Linux Swift toolchain that darling-swift names in src/external/swift/version.txt "
			"(Swift ${SWIFT_TOOLCHAIN_MIN_VERSION} or newer works), for example swift-6.3.3-RELEASE-debian12.tar.gz (x86_64) or "
			"swift-6.3.3-RELEASE-debian12-aarch64.tar.gz from "
			"https://download.swift.org, and either unpack it and pass -DSWIFT_TOOLCHAIN=<unpacked directory>, or leave "
			"-DSWIFT_TOOLCHAIN_DOWNLOAD=ON to fetch it into the build directory. The Foundation overlay also needs the "
			"submodules src/external/swift-foundation and src/external/swift-cmark.\n"
			"Pass -DSWIFT_TOOLCHAIN=OFF or -DSWIFT_TOOLCHAIN_DOWNLOAD=OFF to build without the overlays on purpose, or "
			"-DSWIFT_TOOLCHAIN_REQUIRED=ON to make this an error.")
		if (SWIFT_TOOLCHAIN_REQUIRED)
			message(FATAL_ERROR "${_swift_skip_text}")
		endif()
		message(WARNING "${_swift_skip_text}")
	endif()
	unset(_swift_skip_text)
	set(SWIFT_TOOLCHAIN_FOUND FALSE)
	unset(SWIFT_COMPILER)
	unset(SWIFT_TOOLCHAIN_USR)
	unset(SWIFT_TOOLCHAIN_VERSION)
endmacro()

macro(_swift_toolchain_validate out_reason)
	set(${out_reason} "")
	if (NOT SWIFT_COMPILER)
		if (SWIFT_TOOLCHAIN)
			set(${out_reason} "no swiftc under SWIFT_TOOLCHAIN=${SWIFT_TOOLCHAIN}")
		else()
			set(${out_reason} "no swiftc found (set SWIFT_TOOLCHAIN to a Swift ${SWIFT_TOOLCHAIN_MIN_VERSION} toolchain)")
		endif()
	else()
		execute_process(COMMAND "${SWIFT_COMPILER}" --version
			RESULT_VARIABLE _swift_rc OUTPUT_VARIABLE _swift_out ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
		if (NOT _swift_rc EQUAL 0)
			set(${out_reason} "${SWIFT_COMPILER} does not run on this host")
		elseif (NOT _swift_out MATCHES "Swift version ([0-9]+(\\.[0-9]+)+)")
			set(${out_reason} "cannot parse the version of ${SWIFT_COMPILER}")
		else()
			set(_swift_version "${CMAKE_MATCH_1}")
			get_filename_component(_swift_bin "${SWIFT_COMPILER}" REALPATH)
			get_filename_component(_swift_bin "${_swift_bin}" DIRECTORY)
			get_filename_component(_swift_usr "${_swift_bin}" DIRECTORY)
			if (_swift_version VERSION_LESS SWIFT_TOOLCHAIN_MIN_VERSION)
				set(${out_reason} "${SWIFT_COMPILER} is Swift ${_swift_version}, ${SWIFT_TOOLCHAIN_MIN_VERSION} or newer is required")
			elseif (NOT EXISTS "${_swift_usr}/lib/swift/shims" OR NOT IS_DIRECTORY "${_swift_usr}/lib/clang")
				set(${out_reason} "${_swift_usr} lacks lib/swift/shims or lib/clang")
			else()
				set(SWIFT_TOOLCHAIN_FOUND TRUE)
				set(SWIFT_TOOLCHAIN_USR "${_swift_usr}")
				set(SWIFT_TOOLCHAIN_VERSION "${_swift_version}")
				message(STATUS "Swift toolchain: ${SWIFT_COMPILER} (Swift ${SWIFT_TOOLCHAIN_VERSION}); the Swift SDK overlays will be built")
			endif()
			unset(_swift_version)
			unset(_swift_bin)
			unset(_swift_usr)
		endif()
		unset(_swift_rc)
		unset(_swift_out)
	endif()
endmacro()

string(TOUPPER "${SWIFT_TOOLCHAIN}" _swift_toolchain_upper)
if (_swift_toolchain_upper MATCHES "^(OFF|NO|FALSE|0|N)$")
	_swift_toolchain_skip("disabled by SWIFT_TOOLCHAIN=${SWIFT_TOOLCHAIN}")
elseif (DEFINED DARLING_BUILD_MACHO AND NOT DARLING_BUILD_MACHO)
	set(SWIFT_TOOLCHAIN_FOUND FALSE)
elseif (DEFINED DARLING_SKIP_EMPTY_SLICES AND DARLING_SKIP_EMPTY_SLICES AND NOT DARLING_ARCHS_64BIT)
	set(SWIFT_TOOLCHAIN_FOUND FALSE)
else()
	if (NOT SWIFT_TOOLCHAIN_DOWNLOAD AND _SWIFT_TOOLCHAIN_FROM_DOWNLOAD)
		unset(SWIFT_COMPILER CACHE)
		set(_SWIFT_TOOLCHAIN_FROM_DOWNLOAD FALSE CACHE INTERNAL "")
	endif()
	if (SWIFT_COMPILER_EXECUTABLE)
		if (NOT IS_ABSOLUTE "${SWIFT_COMPILER_EXECUTABLE}" OR
			NOT EXISTS "${SWIFT_COMPILER_EXECUTABLE}" OR IS_DIRECTORY "${SWIFT_COMPILER_EXECUTABLE}")
			message(FATAL_ERROR "SWIFT_COMPILER_EXECUTABLE must be an absolute existing file")
		endif()
		set(SWIFT_COMPILER "${SWIFT_COMPILER_EXECUTABLE}")
	else()
		# find_program caches its result; a changed SWIFT_TOOLCHAIN must search again.
		if (NOT "${SWIFT_TOOLCHAIN}" STREQUAL "${_SWIFT_TOOLCHAIN_SEARCHED_FOR}")
			unset(SWIFT_COMPILER CACHE)
		endif()
		set(_SWIFT_TOOLCHAIN_SEARCHED_FOR "${SWIFT_TOOLCHAIN}" CACHE INTERNAL "")

		if (SWIFT_TOOLCHAIN)
			find_program(SWIFT_COMPILER NAMES swiftc
				PATHS "${SWIFT_TOOLCHAIN}/usr/bin" "${SWIFT_TOOLCHAIN}/bin"
				NO_DEFAULT_PATH)
		else()
			set(_swift_candidates)
			if (SWIFT_TOOLCHAIN_SEARCH_SYSTEM)
				file(GLOB _swift_candidates "/opt/swift-*/usr/bin" "/usr/local/swift*/usr/bin")
				list(SORT _swift_candidates)
				list(REVERSE _swift_candidates)
			endif()
			find_program(SWIFT_COMPILER NAMES swiftc
				HINTS ENV SWIFT_TOOLCHAIN
				PATHS ${_swift_candidates})
			unset(_swift_candidates)
		endif()
	endif()

	if (SWIFT_COMPILER)
		get_filename_component(_swift_proxy "${SWIFT_COMPILER}" REALPATH)
		get_filename_component(_swift_proxy_name "${_swift_proxy}" NAME)
		if (_swift_proxy_name STREQUAL "swiftly")
			# Swiftly's swiftc is a proxy, not a compiler in the selected toolchain.
			# Resolve it before checking the compiler version and its resources.
			execute_process(COMMAND "${_swift_proxy}" use --print-location
				RESULT_VARIABLE _swiftly_rc OUTPUT_VARIABLE _swiftly_root
				ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
			if (_swiftly_rc EQUAL 0 AND NOT "${_swiftly_root}" STREQUAL "")
				# Keep the proxy in the cache so the selection is resolved again on reconfigure.
				set(SWIFT_COMPILER "${_swiftly_root}/usr/bin/swiftc")
			else()
				set(SWIFT_COMPILER "SWIFT_COMPILER-NOTFOUND")
			endif()
			unset(_swiftly_rc)
			unset(_swiftly_root)
		endif()
		unset(_swift_proxy)
		unset(_swift_proxy_name)
	endif()

	_swift_toolchain_validate(_swift_skip_reason)
	if (NOT SWIFT_TOOLCHAIN_FOUND AND SWIFT_TOOLCHAIN_DOWNLOAD AND "${SWIFT_TOOLCHAIN}" STREQUAL ""
			AND NOT SWIFT_COMPILER_EXECUTABLE AND CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
		set(SWIFT_TOOLCHAIN_DOWNLOAD_ERROR "")
		include("${CMAKE_CURRENT_LIST_DIR}/swift_toolchain_download.cmake")
		if (SWIFT_TOOLCHAIN_DOWNLOAD_ERROR)
			set(_swift_skip_reason "${SWIFT_TOOLCHAIN_DOWNLOAD_ERROR}")
		else()
			unset(SWIFT_COMPILER CACHE)
			find_program(SWIFT_COMPILER NAMES swiftc
				PATHS "${SWIFT_TOOLCHAIN_DOWNLOADED_ROOT}/usr/bin" "${SWIFT_TOOLCHAIN_DOWNLOADED_ROOT}/bin"
				NO_DEFAULT_PATH)
			set(_SWIFT_TOOLCHAIN_FROM_DOWNLOAD TRUE CACHE INTERNAL "")
			_swift_toolchain_validate(_swift_skip_reason)
		endif()
	endif()
	if (NOT SWIFT_TOOLCHAIN_FOUND)
		_swift_toolchain_skip("${_swift_skip_reason}")
	endif()
	unset(_swift_skip_reason)
endif()
unset(_swift_toolchain_upper)
mark_as_advanced(SWIFT_COMPILER)
