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
 Properties, handlers and terminology of AppleScript scripts.
 Sources: Apple's Open Scripting Architecture Reference (2007,
 https://leopard-adc.pepas.com/documentation/Carbon/Reference/Open_Scripti_Architecture/)
 and Inside Macintosh: Interapplication Communication, chapter 10 (1993,
 https://developer.apple.com/library/archive/documentation/mac/IAC/IAC-422.html).
*/

#ifndef __OPENSCRIPTING_ASDEBUGGING_H__
#define __OPENSCRIPTING_ASDEBUGGING_H__

#include <OpenScripting/AppleScript.h>

#ifdef __cplusplus
extern "C" {
#endif

// OSAGetProperty, OSASetProperty, OSAGetHandler and OSASetHandler take
// kOSAModeDontDefine (OSA.h).

OSAError OSAGetProperty(ComponentInstance scriptingComponent, SInt32 modeFlags, OSAID contextID, const AEDesc* variableName, OSAID* resultingScriptValueID);
OSAError OSASetProperty(ComponentInstance scriptingComponent, SInt32 modeFlags, OSAID contextID, const AEDesc* variableName, OSAID scriptValueID);
OSAError OSAGetHandler(ComponentInstance scriptingComponent, SInt32 modeFlags, OSAID contextID, const AEDesc* handlerName, OSAID* resultingCompiledScriptID);
OSAError OSASetHandler(ComponentInstance scriptingComponent, SInt32 modeFlags, OSAID contextID, const AEDesc* handlerName, OSAID compiledScriptID);
OSAError OSAGetPropertyNames(ComponentInstance scriptingComponent, SInt32 modeFlags, OSAID contextID, AEDescList* resultingPropertyNames);
OSAError OSAGetHandlerNames(ComponentInstance scriptingComponent, SInt32 modeFlags, OSAID contextID, AEDescList* resultingHandlerNames);
OSAError OSAGetSysTerminology(ComponentInstance scriptingComponent, SInt32 modeFlags, short terminologyID, AEDesc* terminologyList);
OSAError OSACopyScriptingDefinition(const FSRef* ref, SInt32 modeFlags, CFDataRef* sdef);

#if !__LP64__
OSAError OSAGetAppTerminology(ComponentInstance scriptingComponent, long modeFlags, FSSpec *fileSpec,
	short terminologyID, Boolean *didLaunch, AEDesc *terminologyList);
OSAError ASGetAppTerminology(ComponentInstance scriptingComponent, FSSpec *fileSpec, short terminologyID,
	Boolean *didLaunch, AEDesc *terminologyList);
OSAError ASSetProperty(ComponentInstance scriptingComponent, OSAID contextID, const AEDesc *variableName,
	OSAID scriptValueID);
OSAError ASGetProperty(ComponentInstance scriptingComponent, OSAID contextID, const AEDesc *variableName,
	OSAID *resultingScriptValueID);
OSAError ASSetHandler(ComponentInstance scriptingComponent, OSAID contextID, const AEDesc *handlerName,
	OSAID compiledScriptID);
OSAError ASGetHandler(ComponentInstance scriptingComponent, OSAID contextID, const AEDesc *handlerName,
	OSAID *resultingCompiledScriptID);
#endif

#ifdef __cplusplus
}
#endif

#endif
