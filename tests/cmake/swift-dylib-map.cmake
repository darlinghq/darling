# Checks which file cmake/swift_dylib_map.cmake maps the Metal overlay to: the one built from source when
# DARLING_SWIFT_SDK_OVERLAYS lists it, else the prebuilt one. Run with cmake -P.
cmake_minimum_required(VERSION 3.13)
get_filename_component(root "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
get_filename_component(work swift-dylib-map-test ABSOLUTE)
file(REMOVE_RECURSE "${work}")

# file(GLOB) takes CONFIGURE_DEPENDS only in a project
file(READ "${root}/cmake/swift_dylib_map.cmake" text)
string(REPLACE "CONFIGURE_DEPENDS" "" text "${text}")
file(WRITE "${work}/map.cmake" "${text}")

set(CMAKE_SOURCE_DIR "${work}/source")
set(CMAKE_BINARY_DIR "${work}/build")
file(WRITE "${CMAKE_SOURCE_DIR}/src/external/swift/libswiftMetal.dylib" "")
file(WRITE "${CMAKE_SOURCE_DIR}/src/external/swift/libswiftPhotos.dylib" "")
include("${work}/map.cmake")

function(check name library expected)
	_darling_swift_dylib_map_compute(map)
	foreach(prefix IN ITEMS "/usr/lib/swift" "@rpath")
		string(REGEX MATCHALL "-dylib_file,${prefix}/${library}:[^\"]*" actual "${map}")
		if (NOT "${actual}" STREQUAL "-dylib_file,${prefix}/${library}:${expected}/src/external/swift/${library}")
			message(FATAL_ERROR "${name}: ${library} is mapped by [${actual}], expected one entry for ${expected}")
		endif()
	endforeach()
	message(STATUS "${name}: ok")
endfunction()

set(DARLING_SWIFT_SDK_OVERLAYS "")
check("prebuilt Metal" libswiftMetal.dylib "${CMAKE_SOURCE_DIR}")
set(DARLING_SWIFT_SDK_OVERLAYS CoreLocation Metal)
check("Metal from source" libswiftMetal.dylib "${CMAKE_BINARY_DIR}")
check("another prebuilt library" libswiftPhotos.dylib "${CMAKE_SOURCE_DIR}")

file(REMOVE_RECURSE "${work}")
