# Run with: cmake -P tests/darling-vulkan.cmake
# Checks that cmake/darling_vulkan.cmake builds Metal only against headers indium compiles with.
cmake_minimum_required(VERSION 3.13)
get_filename_component(here "${CMAKE_CURRENT_LIST_FILE}" DIRECTORY)
include("${here}/../cmake/darling_vulkan.cmake")

# stands in for FindVulkan, so no Vulkan needs to be installed
macro(find_package)
	set(Vulkan_FOUND TRUE)
	set(Vulkan_INCLUDE_DIRS "${HEADERS}")
endmacro()
set(LLVM_CONFIG_PROGRAM llvm-config)

# Used by the checks at the bottom, which run this file again with these set.
if (DEFINED MODE)
	darling_select_metal("${MODE}" selected)
	message("selected=${selected}")
	return()
endif()

set(work "${CMAKE_CURRENT_BINARY_DIR}/darling-vulkan-test")
file(WRITE "${work}/old/vulkan/vulkan_core.h" "#define VK_VERSION_1_2 1\n")
file(WRITE "${work}/early13/vulkan/vulkan_core.h" "#define VK_VERSION_1_3 1\n")
file(WRITE "${work}/new/vulkan/vulkan_core.h" "#define VK_VERSION_1_3 1\n#define VK_KHR_maintenance5 1\n")

# check(<mode> <headers> <whether configuring succeeds> <regex the output matches>)
function(check mode headers succeeds pattern)
	execute_process(COMMAND "${CMAKE_COMMAND}" -DMODE=${mode} "-DHEADERS=${work}/${headers}" -P "${here}/darling-vulkan.cmake"
		RESULT_VARIABLE status OUTPUT_VARIABLE out ERROR_VARIABLE out)
	# CMake wraps the text of errors
	string(REGEX REPLACE "[ \n]+" " " flat "${out}")
	if ((succeeds AND NOT status EQUAL 0) OR (NOT succeeds AND status EQUAL 0) OR NOT flat MATCHES "${pattern}")
		message(SEND_ERROR "ENABLE_METAL=${mode} with ${headers} headers: status ${status}, output: ${out}")
	endif()
endfunction()

check(auto new TRUE "selected=ON")
check(auto old TRUE "needs Vulkan headers 1.3.260 or newer.*selected=OFF")
check(auto early13 TRUE "VK_KHR_maintenance5.*selected=OFF")
check(on new TRUE "selected=on")
check(on old FALSE "needs Vulkan headers 1.3.260 or newer.*ENABLE_METAL=OFF")
check(off old TRUE "selected=off")

file(REMOVE_RECURSE "${work}")
message(STATUS "darling-vulkan checks done")
