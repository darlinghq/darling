# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Lubos Dolezel

add_framework(IconFoundation
	FAT PRIVATE VERSION A CURRENT_VERSION
	SOURCES IFIconSpecification.m IFImage.m IFImageBag.m IFSymbolStubs.m
	DEPENDENCIES system objc Foundation CoreGraphics ImageIO
)
target_compile_options(IconFoundation PRIVATE -fobjc-arc)
