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
 The generic scripting component (subtype kOSAGenericScriptingComponentSubtype),
 which passes each call on to the scripting component that owns the script.
 Sources: Apple's Open Scripting Architecture Reference (2007,
 https://leopard-adc.pepas.com/documentation/Carbon/Reference/Open_Scripti_Architecture/)
 and Inside Macintosh: Interapplication Communication, chapter 10 (1993,
 https://developer.apple.com/library/archive/documentation/mac/IAC/IAC-422.html).
*/

#ifndef __OPENSCRIPTING_OSAGENERIC_H__
#define __OPENSCRIPTING_OSAGENERIC_H__

#include <OpenScripting/OSA.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
	kGenericComponentVersion = 0x0100,
};

enum {
	kGSSSelectGetDefaultScriptingComponent    = 0x1001,
	kGSSSelectSetDefaultScriptingComponent    = 0x1002,
	kGSSSelectGetScriptingComponent           = 0x1003,
	kGSSSelectGetScriptingComponentFromStored = 0x1004,
	kGSSSelectGenericToRealID                 = 0x1005,
	kGSSSelectRealToGenericID                 = 0x1006,
	kGSSSelectOutOfRange                      = 0x1007,
};

typedef OSType ScriptingComponentSelector;
typedef OSAID GenericID;

OSAError OSAGetDefaultScriptingComponent(ComponentInstance genericScriptingComponent, ScriptingComponentSelector* scriptingSubType);
OSAError OSASetDefaultScriptingComponent(ComponentInstance genericScriptingComponent, ScriptingComponentSelector scriptingSubType);
OSAError OSAGetScriptingComponent(ComponentInstance genericScriptingComponent, ScriptingComponentSelector scriptingSubType, ComponentInstance* scriptingInstance);
OSAError OSAGetScriptingComponentFromStored(ComponentInstance genericScriptingComponent, const AEDesc* scriptData, ScriptingComponentSelector* scriptingSubType);
OSAError OSAGenericToRealID(ComponentInstance genericScriptingComponent, OSAID* theScriptID, ComponentInstance* theExactComponent);
OSAError OSARealToGenericID(ComponentInstance genericScriptingComponent, OSAID* theScriptID, ComponentInstance theExactComponent);

#ifdef __cplusplus
}
#endif

#endif
