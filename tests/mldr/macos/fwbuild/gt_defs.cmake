# SPDX-License-Identifier: GPL-3.0-only
# Ground truth for adv.py: a plain CMake configure of a case, with only the signature of Darling's add_framework (its keyword lists
# are checked against cmake/darling_framework.cmake by adv.py, so this copy cannot drift) and the object-library sources it adds.
include(CMakeParseArguments)
function(add_framework name)
	cmake_parse_arguments(FRAMEWORK "CURRENT_VERSION;FAT;PRIVATE;IOSSUPPORT;IOSSUPPORT_ALIAS;CIRCULAR;NO_INSTALL" "VERSION;LINK_FLAGS;PARENT;PARENT_VERSION;TARGET_NAME;PARENT_COMPONENT;PARENT_DIR"
		"SOURCES;DEPENDENCIES;CIRCULAR_DEPENDENCIES;RESOURCES;UPWARD_DEPENDENCIES;OBJECTS;STRONG_DEPENDENCIES" ${ARGN})
	if(FRAMEWORK_CURRENT_VERSION)
		set(my_name "${name}")
	else()
		set(my_name "${name}_${FRAMEWORK_VERSION}")
	endif()
	add_library(${my_name} SHARED ${FRAMEWORK_SOURCES} ${FRAMEWORK_OBJECTS})
endfunction()
