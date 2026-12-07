# The project that tests/skipped-install.cmake configures: the install() calls that follow a target
# skipped for lack of a slice (DARLING_NO_SLICE).
cmake_minimum_required(VERSION 3.18)
project(skipped_install C)

set(DARLING_ARCHS i386)
include("${DARLING_SOURCE_DIR}/cmake/architecture.cmake")

# A skipped library (an object library of an empty file), and a skipped executable (a real target
# that is not built).
darling_make_skipped_target(skipped_lib)
file(WRITE "${CMAKE_BINARY_DIR}/standin.c" "int main(void) { return 0; }\n")
add_executable(skipped_tool EXCLUDE_FROM_ALL "${CMAKE_BINARY_DIR}/standin.c")
set_target_properties(skipped_tool PROPERTIES DARLING_NO_SLICE TRUE)

file(WRITE "${CMAKE_BINARY_DIR}/kept.txt" "kept\n")

install(TARGETS skipped_lib skipped_tool DESTINATION bin)
install(TARGETS skipped_tool RUNTIME DESTINATION sbin)
install(PROGRAMS $<TARGET_FILE:skipped_tool> DESTINATION bin RENAME renamed)
install(FILES $<TARGET_FILE:skipped_tool> "${CMAKE_BINARY_DIR}/kept.txt" DESTINATION share)
install(FILES "${CMAKE_BINARY_DIR}/kept.txt" DESTINATION share RENAME other.txt)
# a ';' in an argument of another form must reach the built-in command in one piece
install(CODE "message(STATUS \"code;with;semicolons\")")
