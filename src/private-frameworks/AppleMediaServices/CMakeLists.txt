# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(AppleMediaServices)

remove_sdk_framework(AppleMediaServices
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")
set(DARLING_LIB_64BIT_ONLY TRUE)

generate_sdk_framework(AppleMediaServices
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/AppleMediaServices"
	PRIVATE
)

add_framework(AppleMediaServices
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/ACAccountStore+AMS.m
		src/AMSBag.m
		src/AMSConstants.m
		src/AMSPromise.m
		src/AMSPushHandler.m
		src/AMSStubClasses.m

	DEPENDENCIES
		system
		objc
		Foundation
		Accounts
)

target_include_directories(AppleMediaServices PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_options(AppleMediaServices PRIVATE -fobjc-arc)

# The Swift API is part of the framework, as on macOS. It exists for the 64-bit slices only, as the framework does.
if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFoundation)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(AppleMediaServices
		SOURCES
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/StoreReviewGatingController.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/PrivateIdentifiersProvider.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/CampaignAttributor.swift"
		MODULES Foundation
		MODULE_SUBDIR AppleMediaServices
		FLAGS -Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/swift/shims/module.modulemap"
			-Xcc "-fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap"
			-enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
	target_sources(AppleMediaServices PRIVATE ${AppleMediaServices_OBJECT})
	set_property(TARGET AppleMediaServices APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	target_link_libraries(AppleMediaServices PRIVATE
		"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib"
		"$<TARGET_FILE:swiftFoundation>")
	add_dependencies(AppleMediaServices swiftFoundation)
endif()

# Guest regression test, run by ctest in a prefix: ctest -R AppleMediaServices
if(ENABLE_TESTS)
	set(DARLING_TEST_RUNNER "darling;exec" CACHE STRING
		"Command list used to execute Darwin regression programs")
	add_darling_executable(AppleMediaServices_test "${CMAKE_SOURCE_DIR}/tests/src/applemediaservices.m")
	target_include_directories(AppleMediaServices_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
	target_link_libraries(AppleMediaServices_test system objc Foundation AppleMediaServices)
	add_test(NAME AppleMediaServices COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:AppleMediaServices_test>)
	set_tests_properties(AppleMediaServices PROPERTIES TIMEOUT 60)
	add_darling_executable(AppleMediaServices_symbols_test "${CMAKE_SOURCE_DIR}/tests/src/applemediaservices_symbols.m")
	target_link_libraries(AppleMediaServices_symbols_test system objc Foundation AppleMediaServices)
	add_test(NAME AppleMediaServices_symbols COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:AppleMediaServices_symbols_test>)
	set_tests_properties(AppleMediaServices_symbols PROPERTIES TIMEOUT 60)
	if (SWIFT_TOOLCHAIN_FOUND AND BUILD_TARGET_64BIT AND TARGET swiftFoundation)
		add_darling_swift_object(applemediaservices_storereview_test
			SOURCES "${CMAKE_SOURCE_DIR}/tests/src/applemediaservices_storereview.swift"
			MODULES Foundation
			SUBDIR_MODULES AppleMediaServices/AppleMediaServices
			FLAGS -Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/swift/shims/module.modulemap"
				-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
		foreach (arch IN ITEMS x86_64 arm64)
			if (NOT "${arch}" IN_LIST DARLING_ARCHS)
				continue()
			endif()
			set(target applemediaservices_storereview_${arch})
			add_darling_executable(${target} ARCHS ${arch} SOURCES ${applemediaservices_storereview_test_OBJECT})
			set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
			set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
				" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
			target_link_libraries(${target} system objc AppleMediaServices "${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
				"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib" swiftFoundation)
			add_dependencies(${target} AppleMediaServices swiftFoundation)
			add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
			set_tests_properties(${target} PROPERTIES TIMEOUT 60)
		endforeach()

		if (TARGET swiftObjectiveC AND TARGET swiftDarwin)
			add_darling_swift_object(applemediaservices_campaign_attributor_test
				SOURCES "${CMAKE_SOURCE_DIR}/tests/src/applemediaservices_campaign_attributor.swift"
				MODULES Foundation ObjectiveC Darwin
				SUBDIR_MODULES AppleMediaServices/AppleMediaServices
				FLAGS -Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/swift/shims/module.modulemap"
					-Xcc "-fmodule-map-file=${DARLING_SWIFT_SOURCE_DIR}/overlays/shims/overlay-shims.modulemap"
					-Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
			set(previous)
			foreach (arch IN LISTS DARLING_ARCHS_64BIT)
				set(target applemediaservices_campaign_attributor_${arch})
				add_darling_executable(${target} ARCHS ${arch} SOURCES ${applemediaservices_campaign_attributor_test_OBJECT})
				set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
				if (previous)
					add_dependencies(${target} ${previous})
				endif()
				set(previous ${target})
				set_property(TARGET ${target} APPEND_STRING PROPERTY LINK_FLAGS
					" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
				target_link_libraries(${target} system objc Foundation AppleMediaServices
					"${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
					"${DARLING_SWIFT_SOURCE_DIR}/libswift_Concurrency.dylib"
					"$<TARGET_FILE:swiftFoundation>"
					"$<TARGET_FILE:swiftObjectiveC>"
					"$<TARGET_FILE:swiftDarwin>")
				add_dependencies(${target} AppleMediaServices swiftFoundation swiftObjectiveC swiftDarwin)
				add_test(NAME ${target} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:${target}>)
				set_tests_properties(${target} PROPERTIES TIMEOUT 60)
			endforeach()
		endif()
	endif()
	foreach (name IN ITEMS account_stores promise)
		add_darling_executable(AppleMediaServices_${name}_test "${CMAKE_SOURCE_DIR}/tests/src/applemediaservices_${name}.m")
		target_compile_options(AppleMediaServices_${name}_test PRIVATE -fobjc-arc)
		target_link_libraries(AppleMediaServices_${name}_test system objc Foundation Accounts AppleMediaServices)
		add_test(NAME AppleMediaServices_${name} COMMAND ${DARLING_TEST_RUNNER} $<TARGET_FILE:AppleMediaServices_${name}_test>)
		set_tests_properties(AppleMediaServices_${name} PROPERTIES TIMEOUT 120)
	endforeach()
endif()
