/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

/*
 The Component Manager request codes of the property and handler calls
 (ASDebugging.h). Apple's documentation gives these calls but not their request
 codes, so OpenScripting and Darling's AppleScript component agree on codes of
 their own, in the component-specific range above the AppleScript requests
 (kASSelectInit and the following ones, AppleScript.h). A scripting component
 written for macOS would not know them.
*/

#ifndef __OPENSCRIPTING_OSAPRIVATESELECTORS_H__
#define __OPENSCRIPTING_OSAPRIVATESELECTORS_H__

enum {
	kDarlingOSASelectGetProperty = 0x1101,
	kDarlingOSASelectSetProperty = 0x1102,
	kDarlingOSASelectGetPropertyNames = 0x1103,
	kDarlingOSASelectGetHandler = 0x1104,
	kDarlingOSASelectSetHandler = 0x1105,
	kDarlingOSASelectGetHandlerNames = 0x1106,
	kDarlingOSASelectGetAppTerminology = 0x1107,
	kDarlingOSASelectGetSysTerminology = 0x1108,
};

#endif
