# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

# Mac Catalyst assembly frameworks: Objective-C assembly stubs plus Swift APIs when built with Swift.
project(NewsAssemblies)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)
set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_TOP_DIRECTORY}/src/external/swift/stdlib-modules")

set(_news_assemblies_swift_flags
	-Xcc -fmodule-map-file=${DARLING_TOP_DIRECTORY}/src/external/swift/overlays/shims/overlay-shims.modulemap
	-Xcc -fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/../TeaFoundation/shim/module.modulemap
	-enable-library-evolution
	-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)

foreach (name IN ITEMS NewsAds NewsAnalytics NewsEngagement NewsPersonalization NewsSubscription)
	add_framework(${name}
		CURRENT_VERSION
		PRIVATE
		IOSSUPPORT
		VERSION "A"

		SOURCES
			src/${name}.m

		DEPENDENCIES
			system
			objc
			Foundation
	)
	target_compile_options(${name} PRIVATE -fvisibility=hidden -fno-objc-arc)
endforeach()

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftTeaFoundation AND TARGET swiftFoundation)
	# NewsPersonalization depends only on TeaFoundation.
	add_darling_swift_object(NewsPersonalization
		SOURCES src/NewsPersonalization.swift
		MODULES Foundation Combine TeaFoundation
		MODULE_SUBDIR iOSSupport
		FLAGS ${_news_assemblies_swift_flags})
	target_sources(NewsPersonalization PRIVATE ${NewsPersonalization_OBJECT})
	set_property(TARGET NewsPersonalization APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_TOP_DIRECTORY}/src/external/swift\"")
	target_link_libraries(NewsPersonalization PRIVATE
		"${DARLING_TOP_DIRECTORY}/src/external/swift/libswiftCore.dylib"
		swiftTeaFoundation swiftFoundation)
	add_dependencies(NewsPersonalization swiftTeaFoundation swiftFoundation)

	if (TARGET swiftTeaSettings)
		foreach (name IN ITEMS NewsEngagement NewsSubscription)
			add_darling_swift_object(${name}
				SOURCES src/${name}.swift
				MODULES Foundation Combine TeaFoundation TeaSettings
				MODULE_SUBDIR iOSSupport
				FLAGS ${_news_assemblies_swift_flags})
			target_sources(${name} PRIVATE ${${name}_OBJECT})
			set_property(TARGET ${name} APPEND_STRING PROPERTY LINK_FLAGS
				" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_TOP_DIRECTORY}/src/external/swift\"")
			target_link_libraries(${name} PRIVATE
				"${DARLING_TOP_DIRECTORY}/src/external/swift/libswiftCore.dylib"
				swiftTeaFoundation swiftTeaSettings swiftFoundation)
			add_dependencies(${name} swiftTeaFoundation swiftTeaSettings swiftFoundation)
		endforeach()

		if (TARGET swiftCoreGraphics)
			add_darling_swift_object(NewsAds
				SOURCES src/NewsAds.swift
				MODULES Foundation CoreGraphics Combine TeaFoundation TeaSettings
				MODULE_SUBDIR iOSSupport
				FLAGS ${_news_assemblies_swift_flags})
			target_sources(NewsAds PRIVATE ${NewsAds_OBJECT})
			set_property(TARGET NewsAds APPEND_STRING PROPERTY LINK_FLAGS
				" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_TOP_DIRECTORY}/src/external/swift\"")
			target_link_libraries(NewsAds PRIVATE
				"${DARLING_TOP_DIRECTORY}/src/external/swift/libswiftCore.dylib"
				CoreGraphics swiftCoreGraphics swiftTeaFoundation swiftTeaSettings swiftFoundation)
			add_dependencies(NewsAds swiftCoreGraphics swiftTeaFoundation swiftTeaSettings swiftFoundation)
		endif()
	endif()
endif()
