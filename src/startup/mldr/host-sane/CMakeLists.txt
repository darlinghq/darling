# The host side of the SANE data source of TWAIN.framework. libsane is loaded at run time, so it is neither a
# build dependency nor a required one: without it the adapter reports that there is no scanner support.
add_library(darling-sane-elf SHARED sane.c)
# -pthread, not find_package(Threads): see src/libpef/tests/CMakeLists.txt (FindThreads fails under the Darwin target flags).
target_compile_options(darling-sane-elf PRIVATE -pthread)
target_link_options(darling-sane-elf PRIVATE -pthread -Wl,--no-undefined)
target_link_libraries(darling-sane-elf PRIVATE ${CMAKE_DL_LIBS})
set_target_properties(darling-sane-elf PROPERTIES OUTPUT_NAME darling-sane)
install(TARGETS darling-sane-elf DESTINATION libexec/darling/lib)
