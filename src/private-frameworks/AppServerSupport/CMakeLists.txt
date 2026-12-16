# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Lubos Dolezel

add_framework(AppServerSupport
	PRIVATE
	VERSION A
	CURRENT_VERSION
	SOURCES AppServerSupport.m
	DEPENDENCIES system objc xpc CoreFoundation Foundation ServiceManagement
)
