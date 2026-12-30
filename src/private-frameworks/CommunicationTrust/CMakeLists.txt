project(CommunicationTrust)

remove_sdk_framework(CommunicationTrust
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

generate_sdk_framework(CommunicationTrust
	VERSION "A"
	HEADER "include/CommunicationTrust"
	PRIVATE
)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")
	set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_TOP_DIRECTORY}/src/external/swift")

	add_darling_swift_library(CommunicationTrust
		PRIVATE_FRAMEWORK
		SOURCES src/BlockList.swift
		MODULES LiveCommunicationKit
		LINK_FLAGS -Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift
	)
else()
	# Without the Swift part, programs that only load the framework still work.
	add_framework(CommunicationTrust
		FAT
		CURRENT_VERSION
		PRIVATE
		VERSION "A"

		SOURCES
			src/CommunicationTrust.c

		DEPENDENCIES
			system
	)
endif()
