/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

// Xcode imports these two functions. macOS exports them, but no public header declares them and nothing permitted
// documents their arguments, so a call prints the name and aborts instead of returning an invented result.

#include <stdio.h>
#include <stdlib.h>

#define VIMAGE_FAIL_LOUD(name) \
    __attribute__((visibility("default"))) void name(void); \
    void name(void) { \
        fprintf(stderr, "vImage: " #name " is not implemented\n"); \
        abort(); \
    }

VIMAGE_FAIL_LOUD(vImageDecodeVectorHalf)
VIMAGE_FAIL_LOUD(vImageEncodeVectorHalf)
