# Copyright (C) 2026 Lubos Dolezel

set(SUBFRAMEWORK_VERSION "A")

generate_sdk_subframework(HTMLRendering
	BASE_PATH ${carbon_sdk_path}
	VERSION ${SUBFRAMEWORK_VERSION}
	HEADER "include/HTMLRendering"
)

add_framework(HTMLRendering
	FAT
	CURRENT_VERSION
	VERSION ${SUBFRAMEWORK_VERSION}
	PARENT "Carbon"
	SOURCES src/HTMLRendering.c include/HTMLRendering/HTMLRendering.h
	DEPENDENCIES system CoreServices CoreFoundation
)

if (DARLING_PPC)
	darling_ppc_framework(HTMLRendering PARENT Carbon SOURCES src/HTMLRendering.c LIBRARIES CoreServices CoreFoundation)
endif ()
