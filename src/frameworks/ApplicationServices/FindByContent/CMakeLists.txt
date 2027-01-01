# Copyright (C) 2026 Lubos Dolezel

set(SUBFRAMEWORK_VERSION "A")

generate_sdk_subframework(FindByContent
	BASE_PATH ${applicationservices_sdk_path}
	VERSION ${SUBFRAMEWORK_VERSION}
	HEADER "include/FindByContent"
)

add_framework(FindByContent
	FAT
	CURRENT_VERSION
	VERSION ${SUBFRAMEWORK_VERSION}
	PARENT "ApplicationServices"
	SOURCES src/FindByContent.c src/FBCSummary.c include/FindByContent/FindByContent.h
	DEPENDENCIES system CoreServices CoreFoundation SearchKit
)

if (DARLING_PPC)
	darling_ppc_framework(FindByContent PARENT ApplicationServices SOURCES src/FindByContent.c src/FBCSummary.c
		LIBRARIES CoreServices CoreFoundation SearchKit)
endif ()
