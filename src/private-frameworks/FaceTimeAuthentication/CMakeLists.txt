# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(FaceTimeAuthentication)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT)
	set(DYLIB_COMPAT_VERSION "1.0.0")
	set(DYLIB_CURRENT_VERSION "1.0.0")
	set(DARLING_LIB_64BIT_ONLY TRUE)
	set(swift_dir "${DARLING_TOP_DIRECTORY}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")

	add_darling_swift_object(FaceTimeAuthentication
		SOURCES src/FaceTimeAuthentication.swift
		MODULES Foundation ObjectiveC
		# No autolinking: the shim header would add frameworks that are not linked here.
		FLAGS -enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)

	add_framework(FaceTimeAuthentication
		IOSSUPPORT
		CURRENT_VERSION
		PRIVATE
		VERSION "A"

		SOURCES
			${FaceTimeAuthentication_OBJECT}

		DEPENDENCIES
			system
			objc
			Foundation
	)
	set_target_properties(FaceTimeAuthentication PROPERTIES LINKER_LANGUAGE C)
	set_property(TARGET FaceTimeAuthentication APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
	target_link_libraries(FaceTimeAuthentication PRIVATE "${swift_dir}/libswiftCore.dylib")
	foreach (module IN ITEMS Foundation ObjectiveC)
		target_link_libraries(FaceTimeAuthentication PRIVATE "$<TARGET_FILE:swift${module}>")
		add_dependencies(FaceTimeAuthentication swift${module})
	endforeach()
endif()
