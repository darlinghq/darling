# LDFLAGS from the environment is meant for the host's ELF linker: ld64 stops at options such as --as-needed or -z.
# CMake keeps it in the same variables as -DCMAKE_SHARED_LINKER_FLAGS and the like, so those do not reach Mach-O either.
# Included where the Mach-O part of the build starts; _pie_flag is what the top level adds for executables.
set(CMAKE_SHARED_LINKER_FLAGS "")
set(CMAKE_MODULE_LINKER_FLAGS "")
set(CMAKE_EXE_LINKER_FLAGS "${_pie_flag}")
