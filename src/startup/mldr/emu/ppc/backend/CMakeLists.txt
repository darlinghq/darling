# src/CMakeLists.txt unsets the implicit include directories, so CMake no longer drops /usr/include from the usage
# requirements of imported targets (fmt::fmt). As -isystem /usr/include it is searched before the C++ library's
# directory, and libstdc++'s <cmath> and <cstdlib> then fail to #include_next <math.h> and <stdlib.h>. This directory
# restores the filter for its C++ targets, dolphin-ppc and darling-ppc, and leaves the rest of mldr as it was.
set(CMAKE_CXX_IMPLICIT_INCLUDE_DIRECTORIES ${DARLING_CXX_IMPLICIT_INCLUDE_DIRECTORIES})

add_subdirectory(${DOLPHIN_PPC_DIR} ${CMAKE_BINARY_DIR}/src/external/dolphin-ppc EXCLUDE_FROM_ALL)
add_library(darling-ppc SHARED darling_ppc.cpp)
set_target_properties(darling-ppc PROPERTIES
	CXX_STANDARD 23
	CXX_STANDARD_REQUIRED ON
	CXX_VISIBILITY_PRESET hidden
	VISIBILITY_INLINES_HIDDEN ON
)
target_link_libraries(darling-ppc PRIVATE dolphin-ppc)
target_link_options(darling-ppc PRIVATE -Wl,--no-undefined)
install(TARGETS darling-ppc DESTINATION libexec/darling/lib)
