project(GameCenterUI)

remove_sdk_framework(GameCenterUI
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(GameCenterUI
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/GameCenterUI"
	PRIVATE
)

# With Swift the framework has the 64-bit slices only, without it just the Objective-C class for every slice.
if (TARGET swiftAppKit)
	set(DARLING_LIB_64BIT_ONLY TRUE)
	set(gamecenterui_fat)
	set(gamecenterui_libraries system objc Foundation AppKit)
else()
	set(gamecenterui_fat FAT)
	set(gamecenterui_libraries system objc Foundation)
endif()

add_framework(GameCenterUI
	${gamecenterui_fat}
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/GameCenterUI.m

	DEPENDENCIES
		${gamecenterui_libraries}
)

target_include_directories(GameCenterUI PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

if (TARGET swiftAppKit)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(GameCenterUI
		SOURCES
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Achievements.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Dashboard.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Jet.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Navigation.swift"
		MODULES AppKit Dispatch Foundation
		# JetUI's module imports JetEngine's.
		SUBDIR_MODULES JetEngine/JetEngine JetUI/JetUI
		MODULE_SUBDIR GameCenterUI
		# No autolinking: the framework names its Swift libraries below.
		FLAGS -Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/swift/shims/module.modulemap"
			-Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/../JetEngine/swift/shims/module.modulemap"
			-Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/../JetUI/swift/shims/module.modulemap"
			-enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
	target_sources(GameCenterUI PRIVATE ${GameCenterUI_OBJECT})
	set_property(TARGET GameCenterUI APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	# By file: the targets would also link the libraries that the overlays link.
	target_link_libraries(GameCenterUI PRIVATE "${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib"
		"$<TARGET_FILE:swiftFoundation>" "$<TARGET_FILE:swiftCoreGraphics>"
		"$<TARGET_FILE:swiftObjectiveC>" "$<TARGET_FILE:swiftAppKit>" "$<TARGET_FILE:JetUI>")
	add_dependencies(GameCenterUI swiftDispatch swiftFoundation swiftCoreGraphics swiftObjectiveC swiftAppKit JetUI)
endif()
