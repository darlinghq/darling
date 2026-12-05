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

#include <Foundation/Foundation.h>

// TODO
typedef int GLKMatrix3;
typedef int GLKMatrix4;

// Kept as the real 4x float layout: Xcode's GPUDebuggerMTLSupport binds
// GLKQuaternionIdentity as a data symbol and reads a full GLKQuaternion.
typedef struct { float x, y, z, w; } GLKQuaternion;

extern const GLKQuaternion GLKQuaternionIdentity;
