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
#                     ON: when SWIFT_TOOLCHAIN is empty, use the Linux Swift release that darling-swift is built
#                     with, downloaded (SHA-256 checked) into SWIFT_TOOLCHAIN_DOWNLOAD_DIR on the first configure
#                     and reused afterwards. OFF (default): never download anything.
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
option(SWIFT_TOOLCHAIN_DOWNLOAD "Download the Swift toolchain that builds the Swift SDK overlays (see cmake/swift_toolchain_download.cmake)" OFF)
option(SWIFT_TOOLCHAIN_REQUIRED "Fail to configure, instead of warning, when the Swift SDK overlays (including Combine.framework) would be skipped" OFF)
set(SWIFT_TOOLCHAIN_MIN_VERSION "6.3" CACHE INTERNAL "Oldest Swift compiler that can read the shipped stdlib interfaces")

set(SWIFT_TOOLCHAIN_FOUND FALSE)
unset(SWIFT_COMPILER)
unset(SWIFT_TOOLCHAIN_USR)
unset(SWIFT_TOOLCHAIN_VERSION)

macro(_swift_toolchain_skip reason)
	string(CONCAT _swift_skip_text "Swift toolchain: ${reason}.\n"
		"The Swift SDK overlays will NOT be built. That includes /System/Library/Frameworks/Combine.framework, so "
		"applications that link Combine fail to start with \"Library not loaded: .../Combine.framework/Versions/A/Combine\".\n")
	if (SWIFT_TOOLCHAIN MATCHES "^(OFF|NO|FALSE|0|N)$" AND NOT SWIFT_TOOLCHAIN_REQUIRED)
		message(STATUS "${_swift_skip_text}")
	else()
		string(APPEND _swift_skip_text
			"To build them, use the Linux Swift toolchain that darling-swift names in src/external/swift/version.txt "
			"(Swift ${SWIFT_TOOLCHAIN_MIN_VERSION} or newer works), for example swift-6.3.3-RELEASE-debian12.tar.gz (x86_64) or "
			"swift-6.3.3-RELEASE-debian12-aarch64.tar.gz from "
			"https://download.swift.org, and either unpack it and pass -DSWIFT_TOOLCHAIN=<unpacked directory>, or pass "
			"-DSWIFT_TOOLCHAIN_DOWNLOAD=ON to fetch it into the build directory. The Foundation overlay also needs the "
			"submodules src/external/swift-foundation and src/external/swift-cmark.\n"
			"Pass -DSWIFT_TOOLCHAIN=OFF to build without the overlays on purpose, or -DSWIFT_TOOLCHAIN_REQUIRED=ON to make "
			"this an error.")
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

if (SWIFT_TOOLCHAIN_DOWNLOAD AND "${SWIFT_TOOLCHAIN}" STREQUAL "" AND NOT SWIFT_COMPILER_EXECUTABLE)
	include("${CMAKE_CURRENT_LIST_DIR}/swift_toolchain_download.cmake")
	# From here on, the downloaded toolchain is the one that SWIFT_TOOLCHAIN names
	set(SWIFT_TOOLCHAIN "${SWIFT_TOOLCHAIN_DOWNLOADED_ROOT}")
endif()

if (SWIFT_TOOLCHAIN MATCHES "^(OFF|NO|FALSE|0|N)$")
	_swift_toolchain_skip("disabled by SWIFT_TOOLCHAIN=${SWIFT_TOOLCHAIN}")
else()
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
			file(GLOB _swift_candidates "/opt/swift-*/usr/bin" "/usr/local/swift*/usr/bin")
			list(SORT _swift_candidates)
			list(REVERSE _swift_candidates)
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

	if (NOT SWIFT_COMPILER)
		if (SWIFT_TOOLCHAIN)
			_swift_toolchain_skip("no swiftc under SWIFT_TOOLCHAIN=${SWIFT_TOOLCHAIN}")
		else()
			_swift_toolchain_skip("no swiftc found (set SWIFT_TOOLCHAIN to a Swift ${SWIFT_TOOLCHAIN_MIN_VERSION} toolchain)")
		endif()
	else()
		execute_process(COMMAND "${SWIFT_COMPILER}" --version
			RESULT_VARIABLE _swift_rc OUTPUT_VARIABLE _swift_out ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE)
		if (NOT _swift_rc EQUAL 0)
			_swift_toolchain_skip("${SWIFT_COMPILER} does not run on this host")
		elseif (NOT _swift_out MATCHES "Swift version ([0-9]+(\\.[0-9]+)+)")
			_swift_toolchain_skip("cannot parse the version of ${SWIFT_COMPILER}")
		else()
			set(_swift_version "${CMAKE_MATCH_1}")
			get_filename_component(_swift_bin "${SWIFT_COMPILER}" REALPATH)
			get_filename_component(_swift_bin "${_swift_bin}" DIRECTORY)
			get_filename_component(_swift_usr "${_swift_bin}" DIRECTORY)
			if (_swift_version VERSION_LESS SWIFT_TOOLCHAIN_MIN_VERSION)
				_swift_toolchain_skip("${SWIFT_COMPILER} is Swift ${_swift_version}, ${SWIFT_TOOLCHAIN_MIN_VERSION} or newer is required")
			elseif (NOT EXISTS "${_swift_usr}/lib/swift/shims" OR NOT IS_DIRECTORY "${_swift_usr}/lib/clang")
				_swift_toolchain_skip("${_swift_usr} lacks lib/swift/shims or lib/clang")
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
endif()
mark_as_advanced(SWIFT_COMPILER)
