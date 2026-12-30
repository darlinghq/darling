# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(FMIPCore)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(FMIPCore
	PRIVATE
	CURRENT_VERSION
	VERSION "A"

	SOURCES
		src/FMIPCore.c

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
		CoreGraphics
		CoreLocation

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFoundation AND TARGET swiftCoreGraphics AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	set(fmipcore_modules Foundation CoreGraphics ObjectiveC)
	set(fmipcore_overlay_targets swiftFoundation swiftCoreGraphics swiftObjectiveC)
	if (TARGET swiftCoreLocation)
		list(APPEND fmipcore_modules CoreLocation)
		list(APPEND fmipcore_overlay_targets swiftCoreLocation)
	endif()

	add_darling_swift_object(FMIPCore
		SOURCES
			swift/CoreConstantsAndConfig.swift
			swift/StateOptionSetsAndEnums.swift
			swift/AdditionalEnumsAndErrors.swift
			swift/LocationAddressAndMetadata.swift
			swift/SharesAndAlerts.swift
			swift/ProductInformation.swift
			swift/ItemsAndGroups.swift
			swift/FMIPDevice.swift
			swift/AnalyticsAndDeviceActions.swift
			swift/ItemAndSharingActions.swift
			swift/CachesAndDiscovery.swift
			swift/FMIPManagerConfigAndDelegate.swift
			swift/FMIPManager.swift
			swift/FMIPManagerActions.swift
		MODULES ${fmipcore_modules}
		MODULE_SUBDIR FMIPCore
		FLAGS
			-Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/swift/Shims/module.modulemap"
			-Xcc "-fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap"
			-enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
	target_sources(FMIPCore PRIVATE ${FMIPCore_OBJECT})
	set_property(TARGET FMIPCore APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(FMIPCore PRIVATE
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib")
	foreach (overlay_target IN LISTS fmipcore_overlay_targets)
		target_link_libraries(FMIPCore PRIVATE "$<TARGET_FILE:${overlay_target}>")
	endforeach()
	add_dependencies(FMIPCore ${fmipcore_overlay_targets})
endif()
