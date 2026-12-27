cmake_minimum_required(VERSION 3.13)
project(testfw)

set(src_dir ${CMAKE_CURRENT_SOURCE_DIR}/src)
set(testfw_sources
	${src_dir}/a.c
	${src_dir}/b.c
	src/c.c
	src/unused.c
)
add_library(TestFw SHARED ${testfw_sources})
