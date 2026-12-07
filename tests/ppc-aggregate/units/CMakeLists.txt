# the libraries that are defined by deferred calls, which run at the end of their directory
darling_ppc_static_library(stat SOURCES ${CMAKE_BINARY_DIR}/stat.c)
add_library(objs INTERFACE)
set(PPC_OBJECT_SOURCES_objs ${CMAKE_BINARY_DIR}/objs.c)
darling_ppc_object_library(objs)
