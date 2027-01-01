# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Darling Developers

project(VisionKitCore)

remove_sdk_framework(VisionKitCore
	PRIVATE
)

set(DYLIB_COMPAT_VERSION "1.0.0")
set(DYLIB_CURRENT_VERSION "1.0.0")
set(FRAMEWORK_VERSION "A")

generate_sdk_framework(VisionKitCore
	VERSION ${FRAMEWORK_VERSION}
	HEADER "include/VisionKitCore"
	PRIVATE
)

add_framework(VisionKitCore
	FAT
	CURRENT_VERSION
	PRIVATE
	VERSION ${FRAMEWORK_VERSION}

	SOURCES
		src/VisionKitCore.m
		src/VKCImageAnalyzer.m
		src/VKCImageAnalysisOverlayView.m
		src/VKCRemoveBackground.m

	DEPENDENCIES
		system
		objc
		Foundation
		AppKit
		CoreGraphics

	LINK_FLAGS "-Wl,-no_implicit_dylibs"
)

target_compile_options(VisionKitCore PRIVATE -fno-objc-arc -fvisibility=hidden)
target_include_directories(VisionKitCore PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
