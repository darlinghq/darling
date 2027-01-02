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

#include <CarbonCore/MixedModeCallable.h>
#include <CarbonCore/Components.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MacMemory.h>
#include <cstring>
#include "ComponentManager.h"

Component FindNextComponent(Component prev, ComponentDescription* desc)
{
	std::vector<Component> components = ComponentManager::instance()->findMatching(desc);
	if (components.empty())
		return nullptr;

	if (prev == nullptr)
		return components[0];

	for (size_t i = 0; i < components.size()-1; i++)
	{
		if (components[i] == prev)
		{
			return components[i+1];
		}
	}

	return nullptr;
}

OSErr OpenADefaultComponent(OSType componentType, OSType componentSubType, ComponentInstance *ci)
{
	ComponentDescription desc = {
		.componentType = componentType,
		.componentSubType = componentSubType,
		.componentManufacturer = 0,
		.componentFlags = 0,
		.componentFlagsMask = 0,
	};
	Component c = FindNextComponent(nullptr, &desc);

	if (!c)
	{
		*ci = nullptr;
		// cantFindHandler, not invalidComponentID: black-box observation of macOS 10.14.4, for an unknown type and
		// for an unknown subtype of a known type
		return cantFindHandler;
	}

	return OpenAComponent(c, ci);
}

long CountComponentInstances(Component aComponent)
{
	return ComponentManager::instance()->componentInstances(aComponent);
}

long CountComponents(ComponentDescription* desc)
{
	return ComponentManager::instance()->findMatching(desc).size();
}

OSErr OpenAComponent(Component comp, ComponentInstance* out)
{
	return ComponentManager::instance()->instantiate(comp, out);
}

ComponentInstance OpenComponent(Component comp)
{
	ComponentInstance rv;
	if (ComponentManager::instance()->instantiate(comp, &rv) == noErr)
		return rv;
	return nullptr;
}

ComponentInstance OpenDefaultComponent(OSType componentType, OSType componentSubType)
{
	ComponentInstance ci = nullptr;
	if (OpenADefaultComponent(componentType, componentSubType, &ci) != noErr)
		return nullptr;
	return ci;
}

OSErr CloseComponent(ComponentInstance inst)
{
	return ComponentManager::instance()->dispose(inst);
}

Component RegisterComponent(ComponentDescription *cd, ComponentRoutineUPP componentEntryPoint, SInt16 global,
	Handle componentName, Handle componentInfo, Handle componentIcon)
{
	return ComponentManager::instance()->registerComponent(cd, componentEntryPoint, global,
		(const char*) componentName, (const char*) componentInfo, (void*) componentIcon);
}

OSErr UnregisterComponent(Component aComponent)
{
	return (OSErr) ComponentManager::instance()->unregisterComponent(aComponent);
}

ComponentRoutineUPP NewComponentRoutineUPP(ComponentRoutineProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeComponentRoutineUPP(ComponentRoutineUPP userUPP)
{
}

ComponentResult InvokeComponentRoutineUPP(ComponentParameters* cp, Handle componentStorage, ComponentRoutineUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(cp, componentStorage);
}

// The arguments of a request in the order of the routine's parameters. paramSize counts their bytes, a long each, without the
// instance (Inside Macintosh: More Macintosh Toolbox, chapter 6). On 32-bit machines params holds them last first, followed by the
// instance; on 64-bit ones params[0] is the instance and the arguments follow in order.
static int requestArguments(const ComponentParameters* params, long* args, int max)
{
	int count = params->paramSize / (int) sizeof(long);
	if (count > max)
		count = max;
#if __LP64__
	for (int i = 0; i < count; i++)
		args[i] = params->params[1 + i];
#else
	for (int i = 0; i < count; i++)
		args[i] = params->params[count - 1 - i];
#endif
	return count;
}

static ComponentResult callWithArguments(ProcPtr func, bool withStorage, Handle storage, const ComponentParameters* params)
{
	enum { kMax = 15 };
	long a[kMax + 1] = {};
	int n = 0;
	if (!func || !params)
		return badComponentSelector;
	if (withStorage)
		a[n++] = (long) storage;
	requestArguments(params, a + n, kMax - n);
	// Every argument is a long, so a call with all of them passes the ones the routine takes, in its registers or on the stack
	typedef ComponentResult (*Routine)(long, long, long, long, long, long, long, long, long, long, long, long, long, long, long);
	return _MixedModeCallableProc((Routine) func)(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9], a[10], a[11], a[12], a[13], a[14]);
}

ComponentResult CallComponentFunction(ComponentParameters* params, ProcPtr func)
{
	return callWithArguments(func, false, nullptr, params);
}

ComponentResult CallComponentUPP(ComponentParameters* params, ProcPtr func)
{
	return callWithArguments(func, false, nullptr, params);
}

ComponentResult CallComponentFunctionWithStorage(Handle storage, ComponentParameters* params, ProcPtr func)
{
	return callWithArguments(func, true, storage, params);
}

ComponentResult CallComponentFunctionWithStorageProcInfo(Handle storage, ComponentParameters* params, ProcPtr func,
	ProcInfoType procInfo)
{
	(void) procInfo;
	return callWithArguments(func, true, storage, params);
}

OSErr SetDefaultComponent(Component c, SInt16 flags)
{
	ComponentManager::instance()->setDefault(c, flags);
	return noErr;
}

ComponentResult CallComponentDispatch(ComponentParameters *cp)
{
	return ComponentManager::instance()->dispatch(cp);
}

Handle GetComponentInstanceStorage(ComponentInstance aComponentInstance)
{
	return ComponentManager::instance()->getStorage(aComponentInstance);
}

void SetComponentInstanceStorage(ComponentInstance aComponentInstance, Handle theStorage)
{
	ComponentManager::instance()->setStorage(aComponentInstance, theStorage);
}

OSErr OpenAComponentResFile(Component aComponent, ResFileRefNum* resRef)
{
	return ComponentManager::instance()->resFileForComponent(aComponent, resRef);
}

static void stringToHandle(const std::string& str, Handle h)
{
	ReallocateHandle(h, str.length() + 1);
	Ptr p = *h;

	p[0] = str.length();
	memcpy(p+1, str.c_str(), str.length());
}

OSErr GetComponentInfo(Component aComponent, ComponentDescription *cd,
	Handle componentName, Handle componentInfo, Handle componentIcon)
{
	ComponentManager::ComponentData cmd;
	OSStatus status;

	status = ComponentManager::instance()->componentData(aComponent, &cmd);
	if (status != noErr)
		return status;
	
	if (cd)
		*cd = cmd.cd;
	if (componentName)
		stringToHandle(cmd.name, componentName);
	if (componentInfo)
		stringToHandle(cmd.info, componentInfo);

	if (componentIcon)
		EmptyHandle(componentIcon);

	return noErr;
}

ComponentResult CallComponentCanDo(ComponentInstance ci, SInt16 ftnNumber)
{
	ComponentParameters* params = (ComponentParameters*) alloca(sizeof(ComponentParameters) + sizeof(long));

	// one parameter, the request code (paramSize does not count the instance)
	params->flags = 0;
	params->what = kComponentCanDoSelect;
	params->paramSize = sizeof(long);

#if __LP64__
	params->params[0] = long(ci);
	params->params[1] = ftnNumber;
#else

	params->params[1] = long(ci);
#ifdef __ppc__
	params->params[0] = long(ftnNumber) << 16;
#else
	params->params[0] = ftnNumber;
#endif

#endif
	return ComponentManager::instance()->dispatch(params);
}

OSErr CloseComponentResFile(ResFileRefNum refnum)
{
	CloseResFile(refnum);
	return ResError();
}

#if !__LP64__
static ComponentResult callComponentInstance(ComponentInstance ci, SInt16 selector, ComponentInstance argument)
{
	struct {
		ComponentParameters parameters;
		long instance;
	} request = {};
	request.parameters.paramSize = sizeof(long);
	request.parameters.what = selector;
	request.parameters.params[0] = (long) argument;
	request.instance = (long) ci;
	return CallComponentDispatch(&request.parameters);
}

static ComponentResult callComponentSelector(ComponentInstance ci, SInt16 selector)
{
	ComponentParameters request = {};
	request.what = selector;
	request.params[0] = (long) ci;
	return CallComponentDispatch(&request);
}

ComponentResult CallComponentOpen(ComponentInstance ci, ComponentInstance self)
{
	return callComponentInstance(ci, kComponentOpenSelect, self);
}

ComponentResult CallComponentClose(ComponentInstance ci, ComponentInstance self)
{
	return callComponentInstance(ci, kComponentCloseSelect, self);
}

ComponentResult CallComponentVersion(ComponentInstance ci) { return GetComponentVersion(ci); }
ComponentResult CallComponentRegister(ComponentInstance ci) { return callComponentSelector(ci, kComponentRegisterSelect); }
ComponentResult CallComponentTarget(ComponentInstance ci, ComponentInstance target) { return ComponentSetTarget(ci, target); }
ComponentResult CallComponentUnregister(ComponentInstance ci) { return callComponentSelector(ci, kComponentUnregisterSelect); }

// Native component instances have no 68K globals register.
long GetComponentInstanceA5(ComponentInstance aComponentInstance)
{
	(void) aComponentInstance;
	return 0;
}

Component ResolveComponentAlias(Component aComponent) { return ComponentManager::instance()->resolveAlias(aComponent); }
long GetComponentTypeModSeed(OSType componentType) { return ComponentManager::instance()->typeSeed(componentType); }

static OSErr getComponentString(Component aComponent, Str255 theString, short strListID, short index,
	OSErr (*load)(Component, OSType, short, Handle*))
{
	if (!theString || index < 1)
		return paramErr;
	theString[0] = 0;
	Handle resource = nullptr;
	OSErr error = load(aComponent, 0x53545223, strListID, &resource); // STR#
	if (error != noErr)
		return error;

	const auto* bytes = reinterpret_cast<const UInt8*>(*resource);
	const Size size = GetHandleSize(resource);
	error = resNotFound;
	if (size >= 2 && index <= (bytes[0] << 8 | bytes[1]))
	{
		Size offset = 2;
		for (short i = 1; i <= index && offset < size; ++i)
		{
			Size length = bytes[offset] + 1;
			if (length > size - offset)
				break;
			if (i == index)
			{
				memcpy(theString, bytes + offset, (size_t) length);
				error = noErr;
				break;
			}
			offset += length;
		}
	}
	DisposeHandle(resource);
	return error;
}
OSErr GetComponentIndString(Component aComponent, Str255 theString, short strListID, short index)
{
	return getComponentString(aComponent, theString, strListID, index, GetComponentResource);
}

OSErr GetComponentPublicIndString(Component aComponent, Str255 theString, short strListID, short index)
{
	return getComponentString(aComponent, theString, strListID, index, GetComponentPublicResource);
}

#endif

long GetComponentRefcon(Component aComponent)
{
	long value = 0;
	ComponentManager::instance()->refcon(aComponent, &value);
	return value;
}

void SetComponentRefcon(Component aComponent, long theRefcon)
{
	ComponentManager::instance()->setRefcon(aComponent, theRefcon);
}

ResFileRefNum OpenComponentResFile(Component aComponent)
{
	ResFileRefNum refNum = kResFileNotOpened;
	OSStatus status = OpenAComponentResFile(aComponent, &refNum);
	if (status != noErr)
	{
		LMSetResErr((SInt16) status);
		return -1;
	}
	return refNum;
}

OSErr GetComponentResource(Component aComponent, OSType resType, SInt16 resID, Handle* theResource)
{
	if (!theResource)
		return paramErr;
	*theResource = nullptr;
	ResFileRefNum refNum = kResFileNotOpened;
	OSStatus status = OpenAComponentResFile(aComponent, &refNum);
	if (status != noErr)
		return (OSErr) status;
	ResFileRefNum previous = CurResFile();
	UseResFile(refNum);
	Handle res = Get1Resource(resType, resID);
	OSErr err = res ? noErr : ResError();
	if (res)
	{
		// a copy, so that closing the file does not take the data away from the caller
		Handle copy = res;
		err = HandToHand(&copy);
		*theResource = err == noErr ? copy : nullptr;
		ReleaseResource(res);
	}
	else if (err == noErr)
		err = resNotFound;
	UseResFile(previous);
	CloseResFile(refNum);
	return err;
}

ComponentFunctionUPP NewComponentFunctionUPP(ProcPtr userRoutine, ProcInfoType procInfo)
{
	return (ComponentFunctionUPP) userRoutine;
}

void DisposeComponentFunctionUPP(ComponentFunctionUPP userUPP)
{
}

Component GetComponentIDFromComponentInstance(ComponentInstance inst)
{
	return ComponentManager::instance()->componentID(inst);
}

Component CaptureComponent(Component capturedComponent, Component capturingComponent)
{
	(void) capturingComponent;
	return ComponentManager::instance()->capture(capturedComponent);
}

OSErr UncaptureComponent(Component aComponent)
{
	return (OSErr) ComponentManager::instance()->uncapture(aComponent);
}

long ComponentSetTarget(ComponentInstance ci, ComponentInstance target)
{
	return ComponentManager::instance()->setTarget(ci, target);
}

ComponentResult DelegateComponentCall(ComponentParameters* originalParams, ComponentInstance delegateComponentInstance)
{
	return ComponentManager::instance()->delegate(originalParams, delegateComponentInstance);
}

long ComponentFunctionImplemented(ComponentInstance ci, SInt16 ftnNumber)
{
	// the answer to the can-do request is 1 or 0; a bad instance gives a negative error
	return CallComponentCanDo(ci, ftnNumber) > 0;
}

long GetComponentVersion(ComponentInstance ci)
{
	return ComponentManager::instance()->version(ci);
}

long GetComponentListModSeed(void)
{
	return ComponentManager::instance()->listSeed();
}

OSErr GetComponentInstanceError(ComponentInstance aComponentInstance)
{
	return ComponentManager::instance()->takeError(aComponentInstance);
}

void SetComponentInstanceError(ComponentInstance aComponentInstance, OSErr theError)
{
	ComponentManager::instance()->setError(aComponentInstance, theError);
}

OSErr GetComponentIconSuite(Component aComponent, Handle* iconSuite)
{
	ComponentManager::ComponentData cmd;

	if (!iconSuite)
		return paramErr;
	*iconSuite = nullptr;
	return (OSErr) ComponentManager::instance()->componentData(aComponent, &cmd);
}

Component RegisterComponentResource(Handle cr, SInt16 global)
{
	(void) cr;
	(void) global;
	return nullptr;
}

long RegisterComponentResourceFile(ResFileRefNum resRefNum, SInt16 global)
{
	(void) global;
	ResFileRefNum previous = CurResFile();
	UseResFile(resRefNum);
	OSErr err = ResError();
	if (err != noErr)
		return err;
	ResourceCount count = Count1Resources('thng');
	UseResFile(previous);
	return count == 0 ? 0 : invalidComponentID;
}

static thread_local CSComponentsThreadMode componentsThreadMode = kCSAcceptAllComponentsMode;

void CSSetComponentsThreadMode(CSComponentsThreadMode mode)
{
	if (mode == kCSAcceptAllComponentsMode || mode == kCSAcceptThreadSafeComponentsOnlyMode)
		componentsThreadMode = mode;
}

CSComponentsThreadMode CSGetComponentsThreadMode(void)
{
	return componentsThreadMode;
}

#if !__LP64__
ComponentResult CallComponentGetMPWorkFunction(ComponentInstance ci, ComponentMPWorkFunctionUPP* workFunction, void** refCon)
{
	if (!workFunction || !refCon)
		return paramErr;
	struct {
		ComponentParameters parameters;
		long outputFunction, instance;
	} request = {};
	*workFunction = nullptr;
	*refCon = nullptr;
	request.parameters.what = kComponentGetMPWorkFunctionSelect;
	request.parameters.paramSize = 2 * sizeof(long);
	request.parameters.params[0] = (long) refCon;
	request.outputFunction = (long) workFunction;
	request.instance = (long) ci;
	return CallComponentDispatch(&request.parameters);
}

ComponentResult CallComponentGetPublicResource(ComponentInstance ci, OSType resourceType, short resourceID, Handle* resource)
{
	if (!resource)
		return paramErr;
	struct {
		ComponentParameters parameters;
		long id, type, instance;
	} request = {};
	*resource = nullptr;
	request.parameters.what = kComponentGetPublicResourceSelect;
	request.parameters.paramSize = 3 * sizeof(long);
	request.parameters.params[0] = (long) resource;
#ifdef __ppc__
	request.id = (UInt32) (UInt16) resourceID << 16;
#else
	request.id = resourceID;
#endif
	request.type = resourceType;
	request.instance = (long) ci;
	return CallComponentDispatch(&request.parameters);
}

OSErr GetComponentPublicResource(Component aComponent, OSType resourceType, short resourceID, Handle* theResource)
{
	if (!theResource)
		return paramErr;
	*theResource = nullptr;
	ComponentInstance instance;
	OSErr status = OpenAComponent(aComponent, &instance);
	if (status != noErr)
		return status;
	ComponentResult result = CallComponentGetPublicResource(instance, resourceType, resourceID, theResource);
	CloseComponent(instance);
	if (result == badComponentSelector || result == resNotFound || (result == noErr && !*theResource))
	{
		// Fall back to the component's resource file when its selector supplies no resource.
		return GetComponentResource(aComponent, resourceType, resourceID, theResource);
	}
	return (OSErr) result;
}

OSErr GetComponentPublicResourceList(OSType resourceType, short resourceID, long flags, ComponentDescription* cd,
	GetMissingComponentResourceUPP missingProc, void* refCon, void* atomContainerPtr)
{
	if (!cd || !atomContainerPtr)
		return paramErr;
	*static_cast<Handle*>(atomContainerPtr) = nullptr;
	// CarbonCore has no QuickTime atom-container backend for the list result.
	return unimpErr;
}

OSErr RegisterComponentFileRefEntries(const FSRef* ref, short global, const ComponentDescription* toRegister, UInt32 registerCount)
{
	if (!ref || (registerCount && !toRegister))
		return paramErr;
	UInt8 path[4096];
	OSStatus status = FSRefMakePath(ref, path, sizeof(path));
	if (status != noErr)
		return status;
	ComponentManager* manager = ComponentManager::instance();
	bool isBundle;
	const char* fileName = reinterpret_cast<const char*>(path);
	ResFileRefNum map = manager->openComponentLibrary(ref, fileName, &isBundle);
	if (map == kResFileNotOpened)
		return resFNotFound;

	long registered = manager->registerResources(fileName, isBundle, map, global, toRegister, registerCount);
	CloseResFile(map);
	if (registered < 0)
		return registered;
	// Distinguish a usable library from a resource file without a matching native entry.
	return registered ? (OSErr) noErr : (OSErr) resNotFound;
}

OSErr RegisterComponentFileRef(const FSRef* ref, short global)
{
	return RegisterComponentFileRefEntries(ref, global, nullptr, 0);
}

OSErr RegisterComponentFileEntries(const FSSpec* spec, short global, const ComponentDescription* toRegister, UInt32 registerCount)
{
	if (!spec || (registerCount && !toRegister))
		return paramErr;
	FSRef ref;
	OSErr status = FSpMakeFSRef(spec, &ref);
	return status == noErr ? RegisterComponentFileRefEntries(&ref, global, toRegister, registerCount) : status;
}

OSErr RegisterComponentFile(const FSSpec* spec, short global)
{
	return RegisterComponentFileEntries(spec, global, nullptr, 0);
}

ComponentMPWorkFunctionUPP NewComponentMPWorkFunctionUPP(ComponentMPWorkFunctionProcPtr userRoutine)
{
	return userRoutine;
}

GetMissingComponentResourceUPP NewGetMissingComponentResourceUPP(GetMissingComponentResourceProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeComponentMPWorkFunctionUPP(ComponentMPWorkFunctionUPP userUPP)
{
}

void DisposeGetMissingComponentResourceUPP(GetMissingComponentResourceUPP userUPP)
{
}

ComponentResult InvokeComponentMPWorkFunctionUPP(void* globalRefCon, ComponentMPWorkFunctionHeaderRecordPtr header, ComponentMPWorkFunctionUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(globalRefCon, header) : paramErr;
}

OSErr InvokeGetMissingComponentResourceUPP(Component c, OSType resType, short resID, void* refCon,
	Handle* resource, GetMissingComponentResourceUPP userUPP)
{
	return userUPP ? _MixedModeCallableProc(userUPP)(c, resType, resID, refCon, resource) : paramErr;
}
#endif
