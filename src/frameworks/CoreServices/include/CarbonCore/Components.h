/*
This file is part of Darling.

Copyright (C) 2020 Lubos Dolezel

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

#ifndef COMPONENTS_H
#define COMPONENTS_H
#include <MacTypes.h>
#include <CarbonCore/Resources.h>
#include <CarbonCore/MixedMode.h>

struct ComponentDescription;
typedef struct ComponentDescription ComponentDescription;

typedef struct ComponentInstanceRecord* ComponentInstance;

typedef SInt32 ComponentResult;

typedef struct ComponentRecord
{
	long data[1];
} ComponentRecord;
typedef ComponentRecord* Component;

typedef struct ComponentParameters
{
	UInt8 flags;
	UInt8 paramSize;
	SInt16 what;
#if __LP64__
	UInt32 padding;
#endif
	// paramSize: the bytes of the arguments, without the ComponentInstance
	// 64-bit platforms:
	// params[0] is ComponentInstance
	// params[1+] are arguments
	//
	// 32-bit platforms
	// params[0 .. paramSize/4 - 1] are arguments in reverse order
	// params[paramSize/4] is ComponentInstance
	long params[1];
} ComponentParameters;

enum {
	registerComponentGlobal = 1,
	registerComponentNoDuplicates = 2,
	registerComponentAfterExisting = 4,
	registerComponentAliasesOnly = 8,
};

enum {
	cmpThreadSafe = 1UL << 28,
	cmpIsMissing = 1UL << 29,
	cmpWantsRegisterMessage = 1UL << 31
};
enum {
	componentDoAutoVersion = 1 << 0,
	componentWantsUnregister = 1 << 1,
	componentAutoVersionIncludeFlags = 1 << 2,
	componentHasMultiplePlatforms = 1 << 3,
	componentLoadResident = 1 << 4
};
typedef UInt32 CSComponentsThreadMode;
enum { kCSAcceptAllComponentsMode = 0, kCSAcceptThreadSafeComponentsOnlyMode = 1 };

#if !__LP64__
#pragma pack(push, 2)
typedef struct ComponentMPWorkFunctionHeaderRecord {
	UInt32 headerSize, recordSize, workFlags;
	UInt16 processorCount;
	UInt8 unused, isRunning;
} ComponentMPWorkFunctionHeaderRecord, *ComponentMPWorkFunctionHeaderRecordPtr;
#pragma pack(pop)
typedef ComponentResult (*ComponentMPWorkFunctionProcPtr)(void* globalRefCon, ComponentMPWorkFunctionHeaderRecordPtr header);
typedef OSErr (*GetMissingComponentResourceProcPtr)(Component c, OSType resType, short resID, void* refCon, Handle* resource);
typedef ComponentMPWorkFunctionProcPtr ComponentMPWorkFunctionUPP;
typedef GetMissingComponentResourceProcPtr GetMissingComponentResourceUPP;
#endif

enum {
	kComponentOpenSelect = -1,
	kComponentCloseSelect = -2,
	kComponentCanDoSelect = -3,
	kComponentVersionSelect = -4,
	kComponentRegisterSelect = -5,
	kComponentTargetSelect = -6,
	kComponentUnregisterSelect = -7,
	kComponentGetMPWorkFunctionSelect = -8,
	kComponentExecuteWiredActionSelect = -9,
	kComponentGetPublicResourceSelect = -10,
};

enum {
	defaultComponentIdentical = 0,
	defaultComponentFlags = 1,
	defaultComponentAnyManufacturer = 2,
	defaultComponentAnySubType = 4,
	defaultComponentAnyFlagsAnyManufacturer = (defaultComponentFlags + defaultComponentAnyManufacturer),
	defaultComponentAnyFlagsAnyManufacturerAnySubType = (defaultComponentFlags + defaultComponentAnyManufacturer + defaultComponentAnySubType),
};

enum {
	platform68k = 1,
	platformPowerPC = 2,
	platformInterpreted = 3,
	platformWin32 = 4,
	platformPowerPCNativeEntryPoint = 5,
	platformIA32NativeEntryPoint = 6,
	platformPowerPC64NativeEntryPoint = 7,
	platformX86_64NativeEntryPoint = 8,
	platformARM64NativeEntryPoint = 9,
};

// The records of a 'thng' resource have 2-byte alignment
#pragma pack(push, 2)
typedef struct ResourceSpec
{
	OSType resType;
	SInt16 resID;
} ResourceSpec;

typedef struct ComponentPlatformInfo
{
	SInt32 componentFlags;
	ResourceSpec component;
	SInt16 platformType;
} ComponentPlatformInfo;

struct ComponentDescription
{
	OSType componentType, componentSubType, componentManufacturer;
	UInt32 componentFlags, componentFlagsMask;
};

typedef struct ExtComponentResource
{
	ComponentDescription cd;
	ResourceSpec component;
	ResourceSpec componentName;
	ResourceSpec componentInfo;
	ResourceSpec componentIcon;
	SInt32 componentVersion;
	SInt32 componentRegisterFlags;
	SInt16 componentIconFamily;
	SInt32 count;
	ComponentPlatformInfo platformArray[1];
} ExtComponentResource;
#pragma pack(pop)

typedef ComponentResult (*ComponentRoutineProcPtr)(ComponentParameters* cp, Handle componentStorage);
typedef ComponentRoutineProcPtr ComponentRoutineUPP;
// The routine of a component function (a call on an instance), as the Component Manager of Classic called it
typedef ComponentResult (*ComponentFunctionProcPtr)(void);
typedef ComponentFunctionProcPtr ComponentFunctionUPP;

#ifdef __cplusplus
extern "C" {
#endif

void CSSetComponentsThreadMode(CSComponentsThreadMode mode);
CSComponentsThreadMode CSGetComponentsThreadMode(void);

#if !__LP64__
OSErr GetComponentPublicResource(Component aComponent, OSType resourceType, short resourceID, Handle* theResource);
OSErr GetComponentPublicResourceList(OSType resourceType, short resourceID, long flags, ComponentDescription* cd,
	GetMissingComponentResourceUPP missingProc, void* refCon, void* atomContainerPtr);
OSErr GetComponentPublicIndString(Component aComponent, Str255 theString, short strListID, short index);
OSErr RegisterComponentFile(const FSSpec* spec, short global);
OSErr RegisterComponentFileEntries(const FSSpec* spec, short global, const ComponentDescription* toRegister, UInt32 registerCount);
OSErr RegisterComponentFileRef(const FSRef* ref, short global);
OSErr RegisterComponentFileRefEntries(const FSRef* ref, short global, const ComponentDescription* toRegister, UInt32 registerCount);
ComponentResult CallComponentGetMPWorkFunction(ComponentInstance ci, ComponentMPWorkFunctionUPP* workFunction, void** refCon);
ComponentResult CallComponentGetPublicResource(ComponentInstance ci, OSType resourceType, short resourceID, Handle* resource);
ComponentMPWorkFunctionUPP NewComponentMPWorkFunctionUPP(ComponentMPWorkFunctionProcPtr userRoutine);
GetMissingComponentResourceUPP NewGetMissingComponentResourceUPP(GetMissingComponentResourceProcPtr userRoutine);
void DisposeComponentMPWorkFunctionUPP(ComponentMPWorkFunctionUPP userUPP);
void DisposeGetMissingComponentResourceUPP(GetMissingComponentResourceUPP userUPP);
ComponentResult InvokeComponentMPWorkFunctionUPP(void* globalRefCon, ComponentMPWorkFunctionHeaderRecordPtr header, ComponentMPWorkFunctionUPP userUPP);
OSErr InvokeGetMissingComponentResourceUPP(Component c, OSType resType, short resID, void* refCon,
	Handle* resource, GetMissingComponentResourceUPP userUPP);
#endif

Component FindNextComponent(Component prev, ComponentDescription* desc);
long CountComponents(ComponentDescription* desc);

OSErr OpenAComponent(Component comp, ComponentInstance* out);
ComponentInstance OpenComponent(Component comp);
ComponentInstance OpenDefaultComponent(OSType componentType, OSType componentSubType);

OSErr CloseComponent(ComponentInstance inst);

// Removes a component that RegisterComponent registered: invalidComponentID for one that is not registered,
// validInstancesExist while it has open instances
OSErr UnregisterComponent(Component aComponent);
ComponentRoutineUPP NewComponentRoutineUPP(ComponentRoutineProcPtr userRoutine);
void DisposeComponentRoutineUPP(ComponentRoutineUPP userUPP);
ComponentResult InvokeComponentRoutineUPP(ComponentParameters* cp, Handle componentStorage, ComponentRoutineUPP userUPP);

// Calls func with the parameters of a request (and before them the storage): the component's routine for the request.
// procInfo says how a 68K or PowerPC routine of the Mixed Mode Manager takes them, and is not used: every parameter is
// passed as a long.
ComponentResult CallComponentFunction(ComponentParameters* params, ProcPtr func);
// The Universal Interfaces' spelling of CallComponentFunction for a routine given as a UPP: the same call
ComponentResult CallComponentUPP(ComponentParameters* params, ProcPtr func);
ComponentResult CallComponentFunctionWithStorage(Handle storage, ComponentParameters* params, ProcPtr func);
ComponentResult CallComponentFunctionWithStorageProcInfo(Handle storage, ComponentParameters* params, ProcPtr func,
	ProcInfoType procInfo);
Component RegisterComponent(ComponentDescription *cd, ComponentRoutineUPP componentEntryPoint, SInt16 global,
	Handle componentName, Handle componentInfo, Handle componentIcon);
OSErr SetDefaultComponent(Component c, SInt16 flags);

// ComponentResult CallComponentFunction(ComponentParameters *params, ComponentFunctionUPP func);
ComponentResult CallComponentDispatch(ComponentParameters *cp);

Handle GetComponentInstanceStorage(ComponentInstance aComponentInstance);
void SetComponentInstanceStorage(ComponentInstance aComponentInstance, Handle theStorage);

OSErr OpenAComponentResFile(Component aComponent, ResFileRefNum* resRef);
OSErr GetComponentInfo(Component aComponent, ComponentDescription *cd, Handle componentName, Handle componentInfo, Handle componentIcon);

ComponentResult CallComponentCanDo(ComponentInstance ci, SInt16 ftnNumber);
#if !__LP64__
ComponentResult CallComponentOpen(ComponentInstance ci, ComponentInstance self);
ComponentResult CallComponentClose(ComponentInstance ci, ComponentInstance self);
ComponentResult CallComponentVersion(ComponentInstance ci);
ComponentResult CallComponentRegister(ComponentInstance ci);
ComponentResult CallComponentTarget(ComponentInstance ci, ComponentInstance target);
ComponentResult CallComponentUnregister(ComponentInstance ci);
OSErr GetComponentIndString(Component aComponent, Str255 theString, short strListID, short index);
long GetComponentInstanceA5(ComponentInstance aComponentInstance);
Component ResolveComponentAlias(Component aComponent);
long GetComponentTypeModSeed(OSType componentType);
#endif
OSErr OpenADefaultComponent(OSType componentType, OSType componentSubType, ComponentInstance *ci);

long CountComponentInstances(Component aComponent);
OSErr CloseComponentResFile(ResFileRefNum refnum);

// The value the Component Manager keeps for a component for its owner: 0 until set; for a Component it does not know,
// GetComponentRefcon gives 0 and SetComponentRefcon does nothing
long GetComponentRefcon(Component aComponent);
void SetComponentRefcon(Component aComponent, long theRefcon);
// Opens the resource file of a component and makes it current: its reference number, or -1 (and ResError) when there is none
ResFileRefNum OpenComponentResFile(Component aComponent);
// A copy of a resource of the component's file, to be disposed of by the caller
OSErr GetComponentResource(Component aComponent, OSType resType, SInt16 resID, Handle* theResource);
// A component function is called through the routine pointer itself, so that the UPP calls only convert the pointer
ComponentFunctionUPP NewComponentFunctionUPP(ProcPtr userRoutine, ProcInfoType procInfo);
void DisposeComponentFunctionUPP(ComponentFunctionUPP userUPP);

// Hides a component from searches and gives the identifier through which the capturing component opens it; NULL if the component
// is unknown or already captured. UncaptureComponent takes that identifier: invalidComponentID or componentNotCaptured otherwise.
Component CaptureComponent(Component capturedComponent, Component capturingComponent);
OSErr UncaptureComponent(Component aComponent);
// Tells the component behind ci that target is its target (the kComponentTargetSelect request)
long ComponentSetTarget(ComponentInstance ci, ComponentInstance target);
// Passes a request to another component instance, whose result it returns
ComponentResult DelegateComponentCall(ComponentParameters* originalParams, ComponentInstance delegateComponentInstance);
// Whether the component supports the request of code ftnNumber
long ComponentFunctionImplemented(ComponentInstance ci, SInt16 ftnNumber);
long GetComponentVersion(ComponentInstance ci);
// A value that changes when the set of registered components does
long GetComponentListModSeed(void);
// The last error SetComponentInstanceError stored for the connection; reading it clears it
OSErr GetComponentInstanceError(ComponentInstance aComponentInstance);
void SetComponentInstanceError(ComponentInstance aComponentInstance, OSErr theError);
// NULL: the icons of the components here are not kept
OSErr GetComponentIconSuite(Component aComponent, Handle* iconSuite);
// NULL: a component resource's code cannot be loaded here
Component RegisterComponentResource(Handle cr, SInt16 global);
// The number of components registered: 0 for a file with no 'thng' resource, negative when they cannot be registered
long RegisterComponentResourceFile(ResFileRefNum resRefNum, SInt16 global);

// Apple private API
Component GetComponentIDFromComponentInstance(ComponentInstance inst);

#ifdef __cplusplus
}
#endif

enum
{
	kAppleManufacturer = 'appl'
};

#endif

