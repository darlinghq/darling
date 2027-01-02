project(unxip)

add_definitions(-nostdinc)

add_darling_executable(xip_extract_cpio xip_extract_cpio.c)
target_link_libraries(xip_extract_cpio system lzma xar)

add_darling_executable(unxip_extract unxip_extract.c)
target_include_directories(unxip_extract PRIVATE ${CMAKE_SOURCE_DIR}/src/external/libarchive/libarchive/libarchive)
target_link_libraries(unxip_extract system archive)

install(TARGETS xip_extract_cpio unxip_extract DESTINATION libexec/darling/usr/libexec)
install(PROGRAMS unxip DESTINATION libexec/darling/usr/bin)
