project(system_eligibility)

cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -nostdinc -fPIC")

set(DYLIB_INSTALL_NAME "/usr/lib/system/libsystem_eligibility.dylib")
set(DYLIB_CURRENT_VERSION "286.60.23")
add_darling_library(system_eligibility SHARED eligibility.c)
make_fat(system_eligibility)

install(TARGETS system_eligibility DESTINATION libexec/darling/usr/lib/system)
