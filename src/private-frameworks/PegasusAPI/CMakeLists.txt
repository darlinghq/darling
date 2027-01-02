# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2027 Darling Developers

project(PegasusAPI)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT)
	set(DYLIB_COMPAT_VERSION "1.0.0")
	set(DYLIB_CURRENT_VERSION "1.0.0")
	set(DARLING_LIB_64BIT_ONLY TRUE)
	set(swift_dir "${DARLING_TOP_DIRECTORY}/src/external/swift")
	set(DARLING_SWIFT_STDLIB_MODULES "${swift_dir}/stdlib-modules")

	add_darling_swift_object(PegasusAPI
		SOURCES src/PegasusAPI.swift
		MODULE_SUBDIR PegasusAPI
		FLAGS -enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc -fmodule-map-file=${swift_dir}/overlays/shims/overlay-shims.modulemap)

	add_framework(PegasusAPI
		CURRENT_VERSION
		PRIVATE
		VERSION "A"

		SOURCES
			${PegasusAPI_OBJECT}

		DEPENDENCIES
			system
			objc
	)
	set_target_properties(PegasusAPI PROPERTIES LINKER_LANGUAGE C)
	set_property(TARGET PegasusAPI APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${swift_dir}\"")
	target_link_libraries(PegasusAPI PRIVATE "${swift_dir}/libswiftCore.dylib")
endif()
