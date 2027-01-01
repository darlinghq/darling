project(JetEngine)

remove_sdk_framework(JetEngine
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(FRAMEWORK_VERSION "A")

generate_sdk_framework(JetEngine
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/JetEngine"
	PRIVATE
)

# With Swift the framework has the 64-bit slices only, without it the load-only stub for every slice.
if (TARGET swiftDispatch AND TARGET swiftFoundation)
	set(DARLING_LIB_64BIT_ONLY TRUE)
	set(jetengine_fat)
	set(jetengine_libraries system objc Foundation Accounts)
else()
	set(jetengine_fat FAT)
	set(jetengine_libraries system)
endif()

add_framework(JetEngine
	${jetengine_fat}
	CURRENT_VERSION
	PRIVATE
	IOSSUPPORT_ALIAS
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/JetEngine.c

	DEPENDENCIES
		${jetengine_libraries}
)

if (TARGET swiftDispatch AND TARGET swiftFoundation)
	set(DARLING_SWIFT_STDLIB_MODULES "${DARLING_SWIFT_SOURCE_DIR}/stdlib-modules")
	add_darling_swift_object(JetEngine
		SOURCES
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/ObjectGraph.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/OpaqueMetatype.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Promise.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Services.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Actions.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Pages.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Metrics.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/State.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Events.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Preferences.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Logging.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Games.swift"
			"${CMAKE_CURRENT_SOURCE_DIR}/swift/Podcasts.swift"
		MODULES Dispatch Foundation
		# Other Swift code imports it with SUBDIR_MODULES JetEngine/JetEngine.
		MODULE_SUBDIR JetEngine
		# Code that imports JetEngine needs this module map too.
		# No autolinking: the framework names its Swift libraries below.
		FLAGS -Xcc "-fmodule-map-file=${CMAKE_CURRENT_SOURCE_DIR}/swift/shims/module.modulemap"
			-enable-library-evolution -Xfrontend -disable-all-autolinking -Xfrontend -disable-force-load-symbols)
	target_sources(JetEngine PRIVATE ${JetEngine_OBJECT})
	set_property(TARGET JetEngine APPEND_STRING PROPERTY LINK_FLAGS
		" -mmacosx-version-min=${DARLING_SWIFT_DEPLOYMENT_TARGET} \"-Wl,-alias_list,${CMAKE_CURRENT_SOURCE_DIR}/swift/aliases.txt\" \"-Wl,-L,${CMAKE_BINARY_DIR}/src/external/swift\" \"-Wl,-L,${DARLING_SWIFT_SOURCE_DIR}\"")
	set_property(TARGET JetEngine APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/swift/aliases.txt")
	# By file: the target would also link the libraries that swiftDispatch links.
	target_link_libraries(JetEngine PRIVATE "${DARLING_SWIFT_SOURCE_DIR}/libswiftCore.dylib" "$<TARGET_FILE:swiftDispatch>" "$<TARGET_FILE:swiftFoundation>")
	add_dependencies(JetEngine swiftDispatch swiftFoundation)
endif()
