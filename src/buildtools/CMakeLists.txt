project(buildtools)

include(cctools_host_headers.cmake)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)
link_libraries(cctools_host_headers)

add_executable(getuuid getuuid.c)
add_executable(elfdep elfdep.c)
add_executable(iconset2icns iconset2icns.c)
# writes the interface files of the linked dylibs (see cmake/darling_interface.cmake)
add_executable(macho-interface macho-interface.c)

if (ADHOC_CODESIGN)
	# signs the linked Mach-O images (see use_ld64)
	find_package(OpenSSL REQUIRED COMPONENTS Crypto)
	add_executable(adhoc-sign adhoc-sign.c)
	target_link_libraries(adhoc-sign PRIVATE OpenSSL::Crypto)
endif (ADHOC_CODESIGN)

#add_subdirectory(Rez)
