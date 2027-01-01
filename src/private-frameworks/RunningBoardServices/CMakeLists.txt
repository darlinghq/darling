# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Lubos Dolezel

project(RunningBoardServices)

remove_sdk_framework(RunningBoardServices PRIVATE)
set(DYLIB_COMPAT_VERSION "1.0.0")

generate_sdk_framework(RunningBoardServices
	VERSION A
	HEADER "include/RunningBoardServices"
	PRIVATE
)

add_framework(RunningBoardServices
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION A
	SOURCES src/RunningBoardServices.m src/RBSProcessHandle.m src/RBSProcessMonitor.m
	DEPENDENCIES system objc Foundation
)

target_include_directories(RunningBoardServices PRIVATE include)
target_compile_definitions(RunningBoardServices PRIVATE PRIVATE=1)
target_sources(RunningBoardServices PRIVATE src/RBSGrant.m)
