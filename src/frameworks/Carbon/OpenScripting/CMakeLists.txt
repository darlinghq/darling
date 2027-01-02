project(OpenScripting)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")

set(SUBFRAMEWORK_VERSION "A")

generate_sdk_subframework(OpenScripting
	BASE_PATH ${carbon_sdk_path}
	VERSION ${SUBFRAMEWORK_VERSION}
	HEADER "include/OpenScripting"
)

add_framework(OpenScripting
	FAT
	CURRENT_VERSION
	VERSION ${SUBFRAMEWORK_VERSION}
	PARENT "Carbon"

	SOURCES
		src/OpenScripting.m
		src/OSACalls.c
		src/OSAStorage.c

	DEPENDENCIES
		system
		objc
		Foundation
		CoreFoundation
		CoreServices
)
# the request codes that OpenScripting and Darling's AppleScript component share
target_include_directories(OpenScripting PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/private-include)

# The generic scripting component: a component bundle like the AppleScript one, and a client of the OSA calls
include(darling_bundle)
set(generic_component_dir libexec/darling/System/Library/Components/GenericScripting.component/Contents)
add_darling_bundle(GenericScriptingComponent "" generic/GenericScripting.c)
target_include_directories(GenericScriptingComponent PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/private-include)
target_compile_options(GenericScriptingComponent PRIVATE -fvisibility=hidden)
target_link_libraries(GenericScriptingComponent system OpenScripting CoreServices CoreFoundation)
set_target_properties(GenericScriptingComponent PROPERTIES OUTPUT_NAME "GenericScripting" PREFIX "" SUFFIX "")

find_package(Python3 COMPONENTS Interpreter REQUIRED)
set(generic_rsrc "${CMAKE_CURRENT_BINARY_DIR}/GenericScripting.rsrc")
add_custom_command(OUTPUT "${generic_rsrc}"
	COMMAND ${Python3_EXECUTABLE} -I "${CMAKE_CURRENT_SOURCE_DIR}/generic/component_rsrc.py" "${generic_rsrc}"
	DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generic/component_rsrc.py"
	COMMENT "Writing GenericScripting.rsrc")
add_custom_target(GenericScriptingComponentResources ALL DEPENDS "${generic_rsrc}")
add_dependencies(GenericScriptingComponent GenericScriptingComponentResources)

install(TARGETS GenericScriptingComponent DESTINATION ${generic_component_dir}/MacOS)
install(FILES generic/Info.plist DESTINATION ${generic_component_dir})
install(FILES "${generic_rsrc}" DESTINATION ${generic_component_dir}/Resources)

# osascript and osacompile, on the OSA calls
include(darling_exe)
foreach (tool osascript osacompile)
	add_darling_executable(${tool} tools/${tool}.c tools/osatool.c)
	target_link_libraries(${tool} OpenScripting CoreServices CoreFoundation)
endforeach ()
install(TARGETS osascript osacompile DESTINATION libexec/darling/usr/bin)

# The ppc slice (opt-in, see cmake/darling_ppc.cmake), with the functions of Mac OS X 10.4 and 10.5
if (DARLING_PPC)
	set(cf_ppc_mirror_dir "${CMAKE_BINARY_DIR}/src/external/corefoundation/ppc-mirror")
	set(fnd_ppc_mirror "${CMAKE_BINARY_DIR}/src/external/foundation/ppc-mirror/foundation")
	darling_ppc_library(OpenScripting
		SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/OpenScripting.m" "${CMAKE_CURRENT_SOURCE_DIR}/src/OSACalls.c"
			"${CMAKE_CURRENT_SOURCE_DIR}/src/OSAStorage.c"
		COMPILE_DEPENDS "${cf_ppc_mirror_dir}/corefoundation.stamp" "${fnd_ppc_mirror}.stamp"
		INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/include" "${CMAKE_CURRENT_SOURCE_DIR}/private-include"
			"${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
			"${fnd_ppc_mirror}/include" "${fnd_ppc_mirror}/include/Foundation"
		OUTPUT_NAME OpenScripting
		INSTALL_NAME /System/Library/Frameworks/Carbon.framework/Versions/A/Frameworks/OpenScripting.framework/Versions/A/OpenScripting
		COMPATIBILITY_VERSION ${DYLIB_COMPAT_VERSION}
		CURRENT_VERSION ${DYLIB_CURRENT_VERSION}
		LIBRARIES system objc CoreFoundation Foundation CoreServices
		STATIC_LIBGCC)
	darling_ppc_library(GenericScriptingComponent BUNDLE
		SOURCES generic/GenericScripting.c
		COMPILE_DEPENDS "${cf_ppc_mirror_dir}/corefoundation.stamp"
		INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/include" "${CMAKE_CURRENT_SOURCE_DIR}/private-include"
			"${cf_ppc_mirror_dir}/corefoundation" "${cf_ppc_mirror_dir}/corefoundation/include"
		COMPILE_OPTIONS -fvisibility=hidden
		OUTPUT_NAME GenericScripting
		LIBRARIES system OpenScripting CoreServices CoreFoundation)
	add_dependencies(GenericScriptingComponent_ppc cf_ppc_mirror)
	darling_ppc_merge(GenericScriptingComponent GenericScriptingComponent)

	add_dependencies(OpenScripting_ppc cf_ppc_mirror foundation_ppc_mirror_target)
	darling_ppc_merge(OpenScripting OpenScripting)
endif ()
