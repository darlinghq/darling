/*
 This file is part of Darling.

 Copyright (C) 2021 Lubos Dolezel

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


#ifndef _OpenScripting_H_
#define _OpenScripting_H_

#include <OpenScripting/ASRegistry.h>
#include <OpenScripting/OSA.h>
#include <OpenScripting/OSAComp.h>
#include <OpenScripting/OSAGeneric.h>
#include <OpenScripting/AppleScript.h>
#include <OpenScripting/ASDebugging.h>

#ifdef __cplusplus
extern "C" {
#endif

// Still declared with placeholder types: functions without public documentation,
// and ASGetSourceStyles/ASSetSourceStyles (deprecated in Mac OS X 10.5), whose
// style handles come from HIToolbox's TextEdit.
void* ASGetSourceStyles(void);
void* ASSetSourceStyles(void);
void* OSAAuthorizeEvent(void);
void* OSACopyScript(void);
void* OSACopyScriptingDefinitionFromFile(void);
void* OSACopyScriptingDefinitionFromURL(void);
void* OSACopyURLForLibraryInDomainURL(void);
void* OSACopyURLForLibraryInFolderURL(void);
void* OSACopyURLForLibraryInScriptURL(void);
void* OSACopyURLForLibraryName(void);
void* OSACreateFile(void);
void* OSAFindEventHandler(void);
void* OSAGetCreateProgressProc(void);
void* OSAGetEventHandler(void);
void* OSAGetReleaseProgressProc(void);
void* OSAGetScriptDataFromURL(void);
void* OSAInstallEventHandler(void);
void* OSAInstallGestaltValues(void);
void* OSAInstallScriptingDescCoercions(void);
void* OSAInstallScriptingEventHandlers(void);
void* OSAInstallStdDescCoercions(void);
void* OSAInstallStdEventHandlers(void);
void* OSAInstallStdPtrCoercions(void);
void* OSAInstallUnitPtrCoercions(void);
void* OSAIsEventAuthorizationRequested(void);
void* OSAIsEventAuthorized(void);
void* OSAIsScriptableBundle(void);
void* OSAIsScriptableRef(void);
void* OSAIsScriptableURL(void);
void* OSALoadScriptData(void);
void* OSALoadScriptDataFromFile(void);
void* OSARecordEvent(void);
void* OSARemoveEventHandler(void);
void* OSARequestEventAuthorization(void);
void* OSASetCreateProgressProc(void);
void* OSASetReleaseProgressProc(void);
void* OSAStoreScriptDataToFile(void);
void* OSAStoreScriptDataToNewFile(void);
void* _HandleGDUT(void);
void* _OSACopyDisplayString(void);
void* _OSACopyScriptingDefinitionFromFile(void);
void* _OSACopySourceString(void);
void* _OSACreateURL(void);
void* _OSADoScriptURL(void);
void* _OSALoadExecuteURL(void);
void* _OSALoadURL(void);
void* _OSAStoreScriptDataToURL(void);
void* _OSAStoreURL(void);

#ifdef __cplusplus
}
#endif

// Applet Info.plist keys (Objective-C only, so that C code can include this header as it includes the others)
#ifdef __OBJC__
#import <Foundation/Foundation.h>
extern NSString* const OSAAppletShowStartupScreenKey;
extern NSString* const OSAAppletStayOpenKey;
#endif

#endif
