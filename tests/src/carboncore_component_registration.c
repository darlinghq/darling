// Copyright (C) 2026 Lubos Dolezel

#include <CoreServices/CoreServices.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); return 1; } } while (0)

#if !__LP64__
static ComponentResult work(void* context, ComponentMPWorkFunctionHeaderRecordPtr header)
{
	return context == header && header->headerSize == sizeof(*header) ? noErr : paramErr;
}

static OSErr missing(Component component, OSType type, short id, void* context, Handle* resource)
{
	*resource = NewHandle(0);
	return *resource ? noErr : memFullErr;
}

static ComponentResult entry(ComponentParameters* params, Handle storage)
{
	switch (params->what)
	{
		case kComponentOpenSelect:
		case kComponentCloseSelect:
			return noErr;
		case kComponentGetMPWorkFunctionSelect:
			*(ComponentMPWorkFunctionUPP*) params->params[1] = NewComponentMPWorkFunctionUPP(work);
			*(void**) params->params[0] = NULL;
			return noErr;
		case kComponentGetPublicResourceSelect:
		{
			static const char strlist[] = {0, 1, 3, 'a', 'b', 'c'};
			return PtrToHand(strlist, (Handle*) params->params[0], sizeof(strlist));
		}
		default:
			return badComponentSelector;
	}
}

#ifdef __ppc__
#define THIS_PLATFORM platformPowerPCNativeEntryPoint
#else
#define THIS_PLATFORM platformIA32NativeEntryPoint
#endif

static int addResource(ResFileRefNum file, const void* bytes, Size size, ResType type, ResID id)
{
	Handle data = NULL;
	CHECK(PtrToHand(bytes, &data, size) == noErr);
	UseResFile(file);
	AddResource(data, type, id, (ConstStr255Param) "\000");
	CHECK(ResError() == noErr);
	return 0;
}

// A 'thng' with one platform, byte by byte as a resource file has it: big-endian, 2-byte alignment
static int registerFromFile(void)
{
	static const UInt8 thng[] = {
		't','e','s','t', 't','h','n','g', 't','e','s','t', 0,0,0,0, 0,0,0,0, // description
		0,0,0,0, 0,0,               // code: in the platform record
		'S','T','R',' ', 0,128,     // name
		'S','T','R',' ', 0,129,     // information
		0,0,0,0, 0,0,               // icon
		0,0,0,1, 0,0,0,8, 0,0,      // version, registration flags, icon family
		0,0,0,1,                    // platform count
		0x10,0,0,0, 'd','l','l','e', 0,128, 0,THIS_PLATFORM
	};
	static const char entryName[] = "FixtureEntry";
	static const UInt8 name[] = {7, 'F','i','x','t','u','r','e'};

	CHECK(sizeof(ResourceSpec) == 6 && sizeof(ComponentPlatformInfo) == 12);
	CHECK(offsetof(ExtComponentResource, count) == 54 && offsetof(ExtComponentResource, platformArray) == 58);
	CHECK(sizeof(thng) == 70);

	char directory[] = "/tmp/carbon-thng.XXXXXX";
	CHECK(mkdtemp(directory));
	FSRef folder, file;
	CHECK(FSPathMakeRef((const UInt8*) directory, &folder, NULL) == noErr);
	FSCatalogInfo catalog;
	CHECK(FSGetCatalogInfo(&folder, kFSCatInfoVolume | kFSCatInfoNodeID, &catalog, NULL, NULL, NULL) == noErr);
	FSSpec spec;
	CHECK(FSMakeFSSpec(catalog.volume, catalog.nodeID, (ConstStringPtr) "\001c", &spec) == fnfErr);
	FSpCreateResFile(&spec, 0, 0, smSystemScript);
	CHECK(ResError() == noErr);
	ResFileRefNum previous = CurResFile();
	ResFileRefNum map = FSpOpenResFile(&spec, fsRdWrPerm);
	CHECK(map != -1);
	CHECK(addResource(map, thng, sizeof(thng), 0x74686E67, 128) == 0);
	CHECK(addResource(map, entryName, sizeof(entryName), 0x646C6C65, 128) == 0);
	CHECK(addResource(map, name, sizeof(name), 0x53545220, 128) == 0);
	CloseResFile(map);
	UseResFile(previous);
	CHECK(FSpMakeFSRef(&spec, &file) == noErr);

	ComponentDescription wanted = {0x74657374, 0x74686E67, 0x74657374, 0, 0};
	ComponentDescription other = {0x6E6F6E65, 0, 0, 0, 0};
	CHECK(RegisterComponentFileRefEntries(&file, 0, &other, 1) == resNotFound);
	CHECK(FindNextComponent(NULL, &wanted) == NULL);
	CHECK(RegisterComponentFileRef(&file, 0) == noErr);
	Component component = FindNextComponent(NULL, &wanted);
	CHECK(component);
	ComponentDescription got;
	Handle gotName = NewHandle(0);
	CHECK(GetComponentInfo(component, &got, gotName, NULL, NULL) == noErr);
	CHECK(got.componentFlags == cmpThreadSafe);
	CHECK(GetHandleSize(gotName) == sizeof(name) && memcmp(*gotName, name, sizeof(name)) == 0);
	DisposeHandle(gotName);
	CHECK(UnregisterComponent(component) == noErr);

	char path[256];
	snprintf(path, sizeof(path), "%s/c", directory);
	CHECK(unlink(path) == 0);
	CHECK(rmdir(directory) == 0);
	return 0;
}
#endif

int main(void)
{
	CSComponentsThreadMode original = CSGetComponentsThreadMode();
	CSSetComponentsThreadMode(kCSAcceptThreadSafeComponentsOnlyMode);
	CHECK(CSGetComponentsThreadMode() == kCSAcceptThreadSafeComponentsOnlyMode);
	CSSetComponentsThreadMode(kCSAcceptAllComponentsMode);
	CHECK(CSGetComponentsThreadMode() == kCSAcceptAllComponentsMode);
#if !__LP64__
	ComponentDescription description = {0x74657374, 0x72657374, 0x6C6F636C, 0, 0};
	ComponentRoutineUPP routine = NewComponentRoutineUPP(entry);
	Component id = RegisterComponent(&description, routine, 0, NULL, NULL, NULL);
	CHECK(id != NULL);
	ComponentInstance instance = OpenComponent(id);
	CHECK(instance != NULL);

	ComponentMPWorkFunctionUPP function = NULL;
	void* context = NULL;
	CHECK(CallComponentGetMPWorkFunction(instance, &function, &context) == noErr && function != NULL);
	DisposeComponentMPWorkFunctionUPP(function);
	function = NewComponentMPWorkFunctionUPP(work);
	ComponentMPWorkFunctionHeaderRecord header = {0};
	header.headerSize = sizeof(header);
	CHECK(InvokeComponentMPWorkFunctionUPP(&header, &header, function) == noErr);
	DisposeComponentMPWorkFunctionUPP(function);
	GetMissingComponentResourceUPP missing_callback = NewGetMissingComponentResourceUPP(missing);
	Handle data = NULL;
	CHECK(InvokeGetMissingComponentResourceUPP(id, 0x53545223, 1, NULL, &data, missing_callback) == noErr && data);
	DisposeHandle(data);
	CHECK(CallComponentGetPublicResource(instance, 0x53545223, 1, &data) == noErr && GetHandleSize(data) == 6);
	DisposeHandle(data);
	CHECK(GetComponentPublicResource(id, 0x53545223, 1, &data) == noErr && GetHandleSize(data) == 6);
	DisposeHandle(data);
	Str255 name;
	CHECK(GetComponentPublicIndString(id, name, 1, 1) == noErr && name[0] == 3 && memcmp(name + 1, "abc", 3) == 0);
	CHECK(GetComponentPublicIndString(id, name, 1, 2) != noErr);
	CHECK(GetComponentPublicResourceList(0x53545223, 1, 0, &description, missing_callback, NULL, NULL) != noErr);
	DisposeGetMissingComponentResourceUPP(missing_callback);
	CHECK(CloseComponent(instance) == noErr);
	CHECK(UnregisterComponent(id) == noErr);
	DisposeComponentRoutineUPP(routine);

	FSRef root;
	FSSpec spec;
	CHECK(FSPathMakeRef((const UInt8*) "/", &root, NULL) == noErr);
	CHECK(FSGetCatalogInfo(&root, 0, NULL, NULL, &spec, NULL) == noErr);
	CHECK(RegisterComponentFile(&spec, 0) != noErr);
	CHECK(RegisterComponentFileEntries(&spec, 0, &description, 1) != noErr);
	CHECK(RegisterComponentFileRef(&root, 0) != noErr);
	CHECK(RegisterComponentFileRefEntries(&root, 0, &description, 1) != noErr);
	CHECK(registerFromFile() == 0);
#endif
	CSSetComponentsThreadMode(original);
	return 0;
}
