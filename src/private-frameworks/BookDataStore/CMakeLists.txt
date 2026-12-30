# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(BookDataStore)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(DARLING_LIB_64BIT_ONLY TRUE)

add_framework(BookDataStore
	CURRENT_VERSION
	PRIVATE
	VERSION "A"

	SOURCES
		src/BookDataStore.m

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_include_directories(BookDataStore PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
set_source_files_properties(src/BookDataStore.m PROPERTIES COMPILE_FLAGS "-fobjc-arc")

if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET Coherence AND TARGET swiftInternalSwiftProtobuf AND TARGET swiftFoundation AND TARGET swiftos AND TARGET swiftObjectiveC AND TARGET swiftDarwin)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(BookDataStore
		SOURCES
			swift/PBPropertyParams.swift
			swift/PBPropertyTimeSlice.swift
			swift/ObservableAndCRDT.swift
			swift/ReadingGoals.swift
			swift/ReadingHistoryModels.swift
			swift/ReadingHistoryDataStore.swift
		MODULES InternalSwiftProtobuf Foundation os ObjectiveC Darwin
		SUBDIR_MODULES Coherence/Coherence
		MODULE_SUBDIR BookDataStore
		FLAGS -enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols
			-Xcc "-I${CMAKE_CURRENT_SOURCE_DIR}/include"
			-Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/shim/module.modulemap"
			-Xcc "-fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap")
	target_sources(BookDataStore PRIVATE ${BookDataStore_OBJECT})
	set_property(TARGET BookDataStore APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(BookDataStore PRIVATE
		Coherence
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib")
	add_dependencies(BookDataStore Coherence)
	foreach (module IN ITEMS InternalSwiftProtobuf Foundation os ObjectiveC Darwin)
		target_link_libraries(BookDataStore PRIVATE "$<TARGET_FILE:swift${module}>")
		add_dependencies(BookDataStore swift${module})
	endforeach()
endif()
