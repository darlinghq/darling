/*
 This file is part of Darling.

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

#include <stdio.h>
#include <stdlib.h>

// Private functions that Xcode imports. Nothing permitted documents their arguments or results, so a call prints the
// name and aborts instead of answering with an invented value. They have no prototype here on purpose.
#define HITOOLBOX_FAIL_LOUD(name) \
	__attribute__((visibility("default"))) void name(void) \
	{ \
		fprintf(stderr, "HIToolbox: " #name " is not implemented\n"); \
		abort(); \
	}

HITOOLBOX_FAIL_LOUD(_CreateInputModeArrayForInputMethodInUIOrder)
