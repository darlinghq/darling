# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(FMFCore)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(FMFCore
	PRIVATE
	CURRENT_VERSION
	VERSION "A"

	SOURCES
		src/FMFCore.c

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
		CoreLocation
		Contacts
		FMCore
		FMF

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFoundation AND TARGET swiftObjectiveC AND TARGET swiftDarwin AND TARGET FindMyLocate)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	set(fmfcore_modules Foundation ObjectiveC)
	set(fmfcore_overlay_targets swiftFoundation swiftObjectiveC)
	foreach (overlay IN ITEMS CoreLocation Contacts)
		if (TARGET swift${overlay})
			list(APPEND fmfcore_modules ${overlay})
			list(APPEND fmfcore_overlay_targets swift${overlay})
		endif()
	endforeach()

	add_darling_swift_object(FMFCore
		SOURCES
			swift/CoreEnumsAndConfig.swift
			swift/LocationAndAddressModels.swift
			swift/FriendAndAccountModels.swift
			swift/Actions.swift
			swift/SupportServices.swift
			swift/FMFManager.swift
		MODULES ${fmfcore_modules}
		MODULE_SUBDIR FMFCore
		SUBDIR_MODULES FindMyLocate/FindMyLocate
		FLAGS
			-Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/swift/Shims/module.modulemap"
			-Xcc "-fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap"
			-enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
	target_sources(FMFCore PRIVATE ${FMFCore_OBJECT})
	set_property(TARGET FMFCore APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(FMFCore PRIVATE
		"$<TARGET_FILE:FindMyLocate>"
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib")
	foreach (overlay_target IN LISTS fmfcore_overlay_targets)
		target_link_libraries(FMFCore PRIVATE "$<TARGET_FILE:${overlay_target}>")
	endforeach()
	add_dependencies(FMFCore FindMyLocate ${fmfcore_overlay_targets})
endif()
