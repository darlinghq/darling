# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(CookingSupport)

# A framework of /System/iOSSupport, for Mac Catalyst applications.
if (NOT SWIFT_TOOLCHAIN_FOUND)
	message(STATUS "Skipping CookingSupport.framework: no Swift toolchain")
elseif (NOT TARGET swiftTeaFoundation)
	message(STATUS "Skipping CookingSupport.framework: missing target swiftTeaFoundation")
elseif (BUILD_TARGET_64BIT)
	set(DYLIB_COMPAT_VERSION "1.0.0")
	set(DYLIB_CURRENT_VERSION "1.0.0")
	set(DARLING_LIB_64BIT_ONLY TRUE)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")

	add_darling_swift_object(CookingSupport
		SOURCES src/Assembly.swift
		MODULES Foundation Combine TeaFoundation
		MODULE_SUBDIR iOSSupport
		FLAGS -Xcc -fmodule-map-file=${DARLING_TOP_DIRECTORY}/src/external/swift/overlays/shims/overlay-shims.modulemap
			-Xcc -fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/../TeaFoundation/shim/module.modulemap
			-enable-library-evolution
			-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)

	add_framework(CookingSupport
		IOSSUPPORT
		PRIVATE
		CURRENT_VERSION
		VERSION A
		SOURCES ${CookingSupport_OBJECT}
		DEPENDENCIES system objc
	)
	set_target_properties(CookingSupport PROPERTIES LINKER_LANGUAGE C)
	set_property(TARGET CookingSupport APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_TOP_DIRECTORY}/src/external/swift\"")
	target_link_libraries(CookingSupport PRIVATE "${DARLING_TOP_DIRECTORY}/src/external/swift/libswiftCore.dylib" swiftTeaFoundation)
	add_dependencies(CookingSupport swiftTeaFoundation)
endif()
