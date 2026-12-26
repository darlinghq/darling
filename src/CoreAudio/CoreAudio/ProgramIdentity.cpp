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

#include "ProgramIdentity.h"
#include <CoreFoundation/CFBundle.h>
#include <CoreFoundation/CFString.h>
#include <crt_externs.h>
#include <cstring>

static std::string cfStringToUTF8(CFStringRef str)
{
	char buffer[256];
	if (str && CFStringGetCString(str, buffer, sizeof(buffer), kCFStringEncodingUTF8))
		return buffer;
	return std::string();
}

static std::string appNameFromExecutable()
{
	const char* name = (*_NSGetArgv())[0];
	if (!name)
		return "Darling";
	const char* p = std::strrchr(name, '/');

	if (p && *(p+1))
		return p+1;
	return name;
}

static ProgramIdentity findIdentity()
{
	ProgramIdentity identity;
	identity.name = appNameFromExecutable();

	CFBundleRef mainBundle = CFBundleGetMainBundle();
	if (!mainBundle)
		return identity;
	identity.identifier = cfStringToUTF8(CFBundleGetIdentifier(mainBundle));

	CFDictionaryRef infoDict = CFBundleGetLocalInfoDictionary(mainBundle);
	if (!infoDict)
		infoDict = CFBundleGetInfoDictionary(mainBundle);
	if (infoDict)
	{
		CFStringRef name = (CFStringRef) CFDictionaryGetValue(infoDict, CFSTR("CFBundleDisplayName"));
		if (!name)
			name = (CFStringRef) CFDictionaryGetValue(infoDict, CFSTR("CFBundleName"));

		std::string bundleName = cfStringToUTF8(name);
		if (!bundleName.empty())
			identity.name = bundleName;
	}
	return identity;
}

const ProgramIdentity& programIdentity()
{
	// never destroyed: audio threads can still run while the process exits
	static const ProgramIdentity& identity = *new ProgramIdentity(findIdentity());
	return identity;
}
