project(JetUI)

remove_sdk_framework(JetUI
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(JetUI
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/JetUI"
	PRIVATE
)

# With Swift the framework has the 64-bit slices only, without it the load-only stub for every slice.
if (TARGET swiftAppKit)
	set(DARLING_LIB_64BIT_ONLY TRUE)
	set(jetui_fat)
	set(jetui_sources src/JetUI.m)
	set(jetui_libraries system objc Foundation AppKit)
else()
	set(jetui_fat FAT)
	set(jetui_sources)
	set(jetui_libraries system)
endif()

add_framework(JetUI
	${jetui_fat}
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/JetUI.c
		${jetui_sources}

	DEPENDENCIES
		${jetui_libraries}
)

if (TARGET swiftAppKit)
	target_include_directories(JetUI PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(JetUI
		SOURCES
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Controllers.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Content.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Dimensions.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Extensions.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Flow.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Fonts.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Geometry.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Loading.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Measuring.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Podcasts.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Positions.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Reuse.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Separator.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Stacks.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Text.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Traits.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Views.swift"
		MODULES AppKit Dispatch Foundation
		SUBDIR_MODULES JetEngine/JetEngine
		MODULE_SUBDIR JetUI
		# No autolinking: the framework names its Swift libraries below.
		FLAGS -Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/swift/shims/module.modulemap"
			-Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/../JetEngine/swift/shims/module.modulemap"
			-enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
	target_sources(JetUI PRIVATE ${JetUI_OBJECT})
	set_property(TARGET JetUI APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	# By file: the targets would also link the libraries that the overlays link.
	target_link_libraries(JetUI PRIVATE "${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"$<TARGET_FILE:swiftDispatch>" "$<TARGET_FILE:swiftFoundation>" "$<TARGET_FILE:swiftCoreGraphics>"
		"$<TARGET_FILE:swiftObjectiveC>" "$<TARGET_FILE:swiftAppKit>" "$<TARGET_FILE:JetEngine>")
	add_dependencies(JetUI swiftDispatch swiftFoundation swiftCoreGraphics swiftObjectiveC swiftAppKit JetEngine)
endif()
