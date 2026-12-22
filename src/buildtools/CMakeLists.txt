project(buildtools)

# The Mach-O headers of cctools-port for tools that run on Linux. Its foreign directory has the Apple
# headers they include, but also a stdio.h and others, so it is searched after the system's.
add_library(cctools_host_headers INTERFACE)
target_include_directories(cctools_host_headers INTERFACE ${CMAKE_SOURCE_DIR}/src/external/cctools-port/cctools/include)
target_compile_options(cctools_host_headers INTERFACE
	"SHELL:-idirafter ${CMAKE_SOURCE_DIR}/src/external/cctools-port/cctools/include/foreign")
if (CMAKE_HOST_SYSTEM_PROCESSOR MATCHES "aarch64|arm64")
	target_compile_definitions(cctools_host_headers INTERFACE __arm64__)
endif()

include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)
link_libraries(cctools_host_headers)

add_executable(getuuid getuuid.c)
add_executable(elfdep elfdep.c)
add_executable(iconset2icns iconset2icns.c)

if (ADHOC_CODESIGN)
	# signs the linked Mach-O images (see use_ld64)
	find_package(OpenSSL REQUIRED COMPONENTS Crypto)
	add_executable(adhoc-sign adhoc-sign.c)
	target_link_libraries(adhoc-sign PRIVATE OpenSSL::Crypto)
endif (ADHOC_CODESIGN)

#add_subdirectory(Rez)
