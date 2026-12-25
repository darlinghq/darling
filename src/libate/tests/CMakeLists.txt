# Host tests of the libate codec (src/libate/src/ate_codec.cpp), run with ctest. They are built with the
# build machine's compiler and need no Darling build.
project(ate-tests CXX)

set(ASTCENC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../external/astc-encoder/Source)
file(GLOB ASTCENC_HOST_SOURCES ${ASTCENC_DIR}/astcenc_*.cpp)

add_executable(test_ate_codec
	test_ate_codec.cpp
	../src/ate_codec.cpp
	${ASTCENC_HOST_SOURCES}
)
target_include_directories(test_ate_codec PRIVATE host-include ../include ../src ${ASTCENC_DIR}
	${CMAKE_CURRENT_SOURCE_DIR}/../../libtexturecodec/include)
target_compile_options(test_ate_codec PRIVATE -std=c++17 -O2)
# dtc_host is defined by src/libtexturecodec/tests
target_link_libraries(test_ate_codec PRIVATE dtc_host m pthread)
add_test(NAME ate_codec COMMAND test_ate_codec)
