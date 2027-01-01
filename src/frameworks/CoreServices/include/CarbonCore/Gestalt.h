/*
This file is part of Darling.

Copyright (C) 2012-2013 Lubos Dolezel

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

#ifndef GESTALT_H
#define GESTALT_H

// As in the macOS SDK, the header declares the types it uses (OSErr, OSType, SInt32) itself
#include <MacTypes.h>

#define gestaltSystemVersion 'sysv'
#define gestaltSystemVersionMajor 'sys1'
#define gestaltSystemVersionMinor 'sys2'
#define gestaltSystemVersionBugFix 'sys3'
#define gestaltSystemVersionPatch gestaltSystemVersionBugFix

#define gestaltSysArchitecture 'sysa'
#define gestaltPowerPC 2
#define gestaltIntel 10

/* The native processor: its type and family (gestaltCPU...), answered to PowerPC programs */
#define gestaltNativeCPUtype 'cput'
#define gestaltNativeCPUfamily 'cpuf'
enum {
	gestaltCPU750 = 0x0108, /* G3 */
	gestaltCPUG4 = 0x010C /* 7400 */
};

/* The bits of the features of a PowerPC processor */
#define gestaltPowerPCProcessorFeatures 'ppcf'
enum {
	gestaltPowerPCHasGraphicsInstructions = 0,
	gestaltPowerPCHasSTFIWXInstruction = 1,
	gestaltPowerPCHasSquareRootInstructions = 2,
	gestaltPowerPCHasDCBAInstruction = 3,
	gestaltPowerPCHasVectorInstructions = 4,
	gestaltPowerPCHasDataStreams = 5
};

/* Open Transport */
#define gestaltOpenTpt 'otan'
#define gestaltOpenTptVersions 'otvr'
enum {
	gestaltOpenTptPresentMask = 0x00000001,
	gestaltOpenTptLoadedMask = 0x00000002,
	gestaltOpenTptAppleTalkPresentMask = 0x00000004,
	gestaltOpenTptAppleTalkLoadedMask = 0x00000008,
	gestaltOpenTptTCPPresentMask = 0x00000010,
	gestaltOpenTptTCPLoadedMask = 0x00000020,
	gestaltOpenTptIPXSPXPresentMask = 0x00000040,
	gestaltOpenTptIPXSPXLoadedMask = 0x00000080
};

/* The selectors of the Toolbox managers that Gestalt answers. */
#define gestaltAddressingModeAttr 'addr'
#define gestaltAppearanceVersion 'apvr'
#define gestaltBusClkSpeed 'bclk'
#define gestaltCarbonVersion 'cbon'
#define gestaltCFMAttr 'cfrg'
#define gestaltDisplayMgrAttr 'dply'
#define gestaltDisplayMgrVers 'dplv'
#define gestaltAppleEventsAttr 'evnt'
#define gestaltColorMatchingVersion 'cmtc'
#define gestaltMemoryMapAttr 'mmap'
#define gestaltFSAttr 'fs  '
#define gestaltIconUtilitiesAttr 'icon'
#define gestaltKeyboardType 'kbd '
#define gestaltLogicalRAMSize 'lram'
#define gestaltMenuMgrAttr 'menu'
#define gestaltNotificationMgrAttr 'nmgr'
#define gestaltOSAttr 'os  '
#define gestaltLogicalPageSize 'pgsz'
#define gestaltQuickdrawVersion 'qd  '
#define gestaltQuickdrawFeatures 'qdrw'
#define gestaltPhysicalRAMSize 'ram '
#define gestaltResourceMgrAttr 'rsrc'
#define gestaltSoundAttr 'snd '
#define gestaltTimeMgrVersion 'tmgr'
#define gestaltTSMgrVersion 'tsmv'
#define gestaltVersion 'vers'
#define gestaltVMAttr 'vm  '
#define gestaltWindowMgrAttr 'wind'

#ifdef __cplusplus
extern "C" {
#endif

OSErr Gestalt(OSType selector, SInt32* response);
OSErr NewGestaltValue(OSType selector, SInt32 newValue);
OSErr ReplaceGestaltValue(OSType selector, SInt32 replacementValue);
OSErr SetGestaltValue(OSType selector, SInt32 newValue);
OSErr DeleteGestaltValue(OSType selector);

// A selector whose answer a function computes (Inside Macintosh: Operating System Utilities, Gestalt Manager). Deprecated since Mac OS X 10.3.
typedef OSErr (*SelectorFunctionProcPtr)(OSType selector, SInt32* response);
typedef SelectorFunctionProcPtr SelectorFunctionUPP;
#if !__LP64__
SelectorFunctionUPP NewSelectorFunctionUPP(SelectorFunctionProcPtr userRoutine);
void DisposeSelectorFunctionUPP(SelectorFunctionUPP userUPP);
OSErr InvokeSelectorFunctionUPP(OSType selector, long* response, SelectorFunctionUPP userUPP);
#endif
OSErr NewGestalt(OSType selector, SelectorFunctionUPP gestaltFunction);
OSErr ReplaceGestalt(OSType selector, SelectorFunctionUPP gestaltFunction, SelectorFunctionUPP* oldGestaltFunction);

#ifdef __cplusplus
}
#endif

#endif

