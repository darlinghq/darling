project(_IconServices_SwiftUI)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftSwiftUI)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")
	set(DARLING_SWIFT_RUNTIME_DIR "${DARLING_TOP_DIRECTORY}/src/external/swift")
	get_directory_property(swiftui_flags DIRECTORY "${DARLING_SWIFT_RUNTIME_DIR}" DEFINITION osui_swiftui_test_flags)

	add_darling_swift_library(_IconServices_SwiftUI
		PRIVATE_FRAMEWORK
		SOURCES
			src/AsyncIconImage.swift
		MODULES
			SwiftUI
			CoreFoundation
			CoreGraphics
			Foundation
			ObjectiveC
			Darwin
		FLAGS
			-Xcc -fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/src/module.modulemap
			-Xcc -fmodule-map-file=${DARLING_TOP_DIRECTORY}/src/external/swift/overlays/shims/overlay-shims.modulemap
			${swiftui_flags}
		LINK_FLAGS
			"\"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\""
		LIBRARIES
			CoreGraphics
			Foundation
			IconServices
	)

	install(FILES Info.plist
		DESTINATION libexec/darling/System/Library/PrivateFrameworks/_IconServices_SwiftUI.framework/Versions/A/Resources
	)
	InstallSymlink("Versions/Current/Resources"
		"${CMAKE_INSTALL_PREFIX}/libexec/darling/System/Library/PrivateFrameworks/_IconServices_SwiftUI.framework/Resources"
	)
else()
	remove_sdk_framework(_IconServices_SwiftUI
		PRIVATE
	)

	generate_sdk_framework(_IconServices_SwiftUI
		VERSION ${FRAMEWORK_VERSION}
		HEADER "include/_IconServices_SwiftUI"
		PRIVATE
	)

	add_framework(_IconServices_SwiftUI
		FAT
		CURRENT_VERSION
		PRIVATE
		VERSION ${FRAMEWORK_VERSION}

		SOURCES
			src/_IconServices_SwiftUI.c

		DEPENDENCIES
			system
	)
endif()

if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(minimal_leaf_pfw1_test "${CMAKE_SOURCE_DIR}/tests/src/minimal_leaf_pfw1.c")
	target_link_libraries(minimal_leaf_pfw1_test system)
	add_test(NAME minimal_leaf_pfw1 COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:minimal_leaf_pfw1_test>)
	set_tests_properties(minimal_leaf_pfw1 PROPERTIES TIMEOUT 60)
endif()
