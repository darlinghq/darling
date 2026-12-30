/* Copyright (C) 2026 Lubos Dolezel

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

#include <WebServicesCore/WSTypes.h>

WSTypeID WSGetWSTypeIDFromCFType(CFTypeRef ref)
{
	if (!ref)
		return eWSUnknownType;
	CFTypeID type = CFGetTypeID(ref);
	if (type == CFNullGetTypeID()) return eWSNullType;
	if (type == CFBooleanGetTypeID()) return eWSBooleanType;
	if (type == CFNumberGetTypeID()) return CFNumberIsFloatType(ref) ? eWSDoubleType : eWSIntegerType;
	if (type == CFStringGetTypeID()) return eWSStringType;
	if (type == CFDateGetTypeID()) return eWSDateType;
	if (type == CFDataGetTypeID()) return eWSDataType;
	if (type == CFArrayGetTypeID()) return eWSArrayType;
	if (type == CFDictionaryGetTypeID()) return eWSDictionaryType;
	return eWSUnknownType;
}

CFTypeID WSGetCFTypeIDFromWSTypeID(WSTypeID typeID)
{
	switch (typeID) {
		case eWSNullType: return CFNullGetTypeID();
		case eWSBooleanType: return CFBooleanGetTypeID();
		case eWSIntegerType:
		case eWSDoubleType: return CFNumberGetTypeID();
		case eWSStringType: return CFStringGetTypeID();
		case eWSDateType: return CFDateGetTypeID();
		case eWSDataType: return CFDataGetTypeID();
		case eWSArrayType: return CFArrayGetTypeID();
		case eWSDictionaryType: return CFDictionaryGetTypeID();
		default: return 0;
	}
}
