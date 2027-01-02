/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#include <CommerceKit/CommerceKit.h>

/* Load-only stub: lets dyld load apps that link this framework; add symbols as repros show them (see darlinghq/darling#4449). */

// Read through the symbols on macOS 26.7.3. Test: tests/src/app_string_constants_6.m
const CFStringRef CKMacAppStoreClientIdentifier = CFSTR("com.apple.appstore");
