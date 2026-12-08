# Copyright (C) 2026 Darling contributors
#
# Downloads the Linux Swift toolchain that builds the Swift SDK overlays (src/external/swift). Included by
# swift_toolchain.cmake when SWIFT_TOOLCHAIN_DOWNLOAD is ON, SWIFT_TOOLCHAIN is empty, and no usable local
# toolchain was found.
#
# The release is the one named by darling-swift's version.txt (SWIFT_TOOLCHAIN_DOWNLOAD_VERSION), as the Debian 12
# build for the host architecture (the host needs a glibc and libraries compatible with Debian 12, as for any
# toolchain unpacked by hand). The archive is checked against the SHA-256 below, unpacked into SWIFT_TOOLCHAIN_DOWNLOAD_DIR, and deleted. A toolchain that is already unpacked
# there is reused without any network access.
#
# Cache variables:
#   SWIFT_TOOLCHAIN_DOWNLOAD_DIR       where the toolchain is unpacked (default: swift-toolchain in the build directory;
#                                      point it outside the build directory to share it between build directories)
#   SWIFT_TOOLCHAIN_DOWNLOAD_URL_BASE  the server, laid out like download.swift.org (default: https://download.swift.org)
#   SWIFT_TOOLCHAIN_DOWNLOAD_SHA256    expected SHA-256 of the archive (default: the value pinned below)
#
# Result:
#   SWIFT_TOOLCHAIN_DOWNLOADED_ROOT    the unpacked toolchain
#   SWIFT_TOOLCHAIN_DOWNLOAD_ERROR     non-empty reason if download failed and SWIFT_TOOLCHAIN_REQUIRED is OFF

set(SWIFT_TOOLCHAIN_DOWNLOAD_VERSION "6.3.3" CACHE INTERNAL "Swift release downloaded by SWIFT_TOOLCHAIN_DOWNLOAD (darling-swift's version.txt)")
set(SWIFT_TOOLCHAIN_DOWNLOAD_DIR "${CMAKE_BINARY_DIR}/swift-toolchain" CACHE PATH "Where SWIFT_TOOLCHAIN_DOWNLOAD unpacks the Swift toolchain")
set(SWIFT_TOOLCHAIN_DOWNLOAD_URL_BASE "https://download.swift.org" CACHE STRING
	"Server that SWIFT_TOOLCHAIN_DOWNLOAD fetches the Swift toolchain from")
set(SWIFT_TOOLCHAIN_DOWNLOAD_SHA256 "" CACHE STRING "SHA-256 of the Swift toolchain archive (empty: the pinned value)")

if (NOT CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
	message(FATAL_ERROR "SWIFT_TOOLCHAIN_DOWNLOAD fetches a Linux toolchain, but the build host is ${CMAKE_HOST_SYSTEM_NAME}")
endif()

# SHA-256 of swift-6.3.3-RELEASE-<platform>.tar.gz (download.swift.org); each also verifies against its detached
# .sig with the Swift release signing key
cmake_host_system_information(RESULT _swift_host_arch QUERY OS_PLATFORM)
if (_swift_host_arch MATCHES "^(x86_64|AMD64)$")
	set(_swift_platform "debian12")
	set(_swift_pinned_sha256 "19e0c78cad5418ad48bfa87aa20c53ac9ac9996d1695d04dd94f7c7ea4eb133f")
elseif (_swift_host_arch MATCHES "^(aarch64|arm64)$")
	set(_swift_platform "debian12-aarch64")
	set(_swift_pinned_sha256 "ecba8ef87b54a5048d466af500f3169c939a6b8a2cb7c600f76b5184457f293a")
else()
	message(FATAL_ERROR "SWIFT_TOOLCHAIN_DOWNLOAD has no Swift toolchain for the host architecture ${_swift_host_arch}")
endif()
if (NOT SWIFT_TOOLCHAIN_DOWNLOAD_SHA256)
	set(SWIFT_TOOLCHAIN_DOWNLOAD_SHA256 "${_swift_pinned_sha256}")
endif()

set(_swift_release "swift-${SWIFT_TOOLCHAIN_DOWNLOAD_VERSION}-RELEASE")
set(_swift_name "${_swift_release}-${_swift_platform}")
set(SWIFT_TOOLCHAIN_DOWNLOADED_ROOT "${SWIFT_TOOLCHAIN_DOWNLOAD_DIR}/${_swift_name}")

# Build directories that share SWIFT_TOOLCHAIN_DOWNLOAD_DIR must not download and unpack at the same time. No GUARD FILE:
# CMake 4.2 crashes on it in a `cmake -P` script (no file lock scope), so the lock is process-wide and released below.
file(MAKE_DIRECTORY "${SWIFT_TOOLCHAIN_DOWNLOAD_DIR}")
file(LOCK "${SWIFT_TOOLCHAIN_DOWNLOAD_DIR}/.lock" TIMEOUT 3600)

if (EXISTS "${SWIFT_TOOLCHAIN_DOWNLOADED_ROOT}/usr/bin/swiftc")
	message(STATUS "Swift toolchain: reusing ${SWIFT_TOOLCHAIN_DOWNLOADED_ROOT}")
else()
	set(_swift_archive "${SWIFT_TOOLCHAIN_DOWNLOAD_DIR}/${_swift_name}.tar.gz")
	set(_swift_url "${SWIFT_TOOLCHAIN_DOWNLOAD_URL_BASE}/swift-${SWIFT_TOOLCHAIN_DOWNLOAD_VERSION}-release/${_swift_platform}/${_swift_release}/${_swift_name}.tar.gz")
	message(STATUS "Swift toolchain: downloading ${_swift_url}")
	file(DOWNLOAD "${_swift_url}" "${_swift_archive}" STATUS _swift_status SHOW_PROGRESS)
	list(GET _swift_status 0 _swift_status_code)
	if (NOT _swift_status_code EQUAL 0)
		file(REMOVE "${_swift_archive}")
		if (SWIFT_TOOLCHAIN_REQUIRED)
			message(FATAL_ERROR "Downloading ${_swift_url} failed: ${_swift_status}\n"
				"Unpack a Swift ${SWIFT_TOOLCHAIN_DOWNLOAD_VERSION} toolchain yourself and pass -DSWIFT_TOOLCHAIN=<directory> instead.")
		endif()
		set(SWIFT_TOOLCHAIN_DOWNLOAD_ERROR "downloading ${_swift_url} failed: ${_swift_status}")
	endif()
	if (NOT SWIFT_TOOLCHAIN_DOWNLOAD_ERROR)
	file(SHA256 "${_swift_archive}" _swift_sha256)
	string(TOLOWER "${SWIFT_TOOLCHAIN_DOWNLOAD_SHA256}" _swift_expected)
	if (NOT _swift_sha256 STREQUAL _swift_expected)
		file(REMOVE "${_swift_archive}")
		message(FATAL_ERROR "${_swift_url} has SHA-256 ${_swift_sha256}, expected ${_swift_expected}; the archive was discarded")
	endif()

	# Unpack next to the final directory and rename, so that an interrupted unpack is never mistaken for a toolchain
	set(_swift_partial "${SWIFT_TOOLCHAIN_DOWNLOAD_DIR}/${_swift_name}.partial")
	file(REMOVE_RECURSE "${_swift_partial}")
	file(MAKE_DIRECTORY "${_swift_partial}")
	execute_process(COMMAND "${CMAKE_COMMAND}" -E tar xzf "${_swift_archive}"
		WORKING_DIRECTORY "${_swift_partial}" RESULT_VARIABLE _swift_rc)
	if (NOT _swift_rc EQUAL 0 OR NOT EXISTS "${_swift_partial}/${_swift_name}/usr/bin/swiftc")
		message(FATAL_ERROR "${_swift_archive} did not unpack to ${_swift_name}/usr/bin/swiftc")
	endif()
	file(RENAME "${_swift_partial}/${_swift_name}" "${SWIFT_TOOLCHAIN_DOWNLOADED_ROOT}")
	file(REMOVE_RECURSE "${_swift_partial}")
	file(REMOVE "${_swift_archive}")
	endif()
endif()
file(LOCK "${SWIFT_TOOLCHAIN_DOWNLOAD_DIR}/.lock" RELEASE)
unset(_swift_host_arch)
unset(_swift_platform)
unset(_swift_pinned_sha256)
unset(_swift_release)
unset(_swift_name)
unset(_swift_archive)
unset(_swift_url)
unset(_swift_status)
unset(_swift_status_code)
unset(_swift_sha256)
unset(_swift_expected)
unset(_swift_partial)
unset(_swift_rc)
