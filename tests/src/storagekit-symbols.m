// SPDX-License-Identifier: GPL-3.0-or-later
// Clean-room regression test for StorageKit class hierarchy, SKManager.allDisks
// ivar export/encoding, SKManager visibleRoles/listeners, SKMountParams NSCopying,
// and exported string constants.
// CFLAGS: -framework Foundation -fno-objc-arc -DDARLING=1
#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#ifdef DARLING
static int g_listener_deallocs = 0;

@interface SKTestListener : NSObject
@end

@implementation SKTestListener
- (void)dealloc
{
	g_listener_deallocs++;
	[super dealloc];
}
@end
#endif

static void check_class(void *handle, const char *name, const char *super_name)
{
	Class cls = objc_getClass(name);
	CHECK(cls != Nil);
	if (cls == Nil)
		return;
#ifdef __LP64__
	if (handle) {
		char sym[128];
		snprintf(sym, sizeof(sym), "OBJC_CLASS_$_%s", name);
		CHECK((Class)dlsym(handle, sym) == cls);
		snprintf(sym, sizeof(sym), "OBJC_METACLASS_$_%s", name);
		CHECK((Class)dlsym(handle, sym) == object_getClass(cls));
	}
#else
	(void)handle;
#endif
	const char *img = class_getImageName(cls);
	CHECK(img != NULL && strstr(img, "StorageKit.framework") != NULL);
	Class sup = class_getSuperclass(cls);
	CHECK(sup != Nil && strcmp(class_getName(sup), super_name) == 0);
}

static void check_string_const(void *handle, const char *sym_name, NSString *expected)
{
	void *sym = dlsym(handle, sym_name);
	CHECK(sym != NULL);
	if (!sym)
		return;
	NSString *value = *(NSString *const *)sym;
	CHECK(value != nil && [value isKindOfClass:[NSString class]]);
	if (value != nil && [value isKindOfClass:[NSString class]])
		CHECK([value isEqualToString:expected]);
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	void *handle = dlopen("/System/Library/PrivateFrameworks/StorageKit.framework/Versions/A/StorageKit", RTLD_NOW);
	if (!handle)
		fprintf(stderr, "dlopen failed: %s\n", dlerror());
	CHECK(handle != NULL);

	check_class(handle, "SKDisk", "NSObject");
	check_class(handle, "SKBaseManager", "NSObject");
	check_class(handle, "SKManager", "SKBaseManager");
	check_class(handle, "SKAPFSContainerDisk", "SKDisk");
	check_class(handle, "SKAPFSDisk", "SKDisk");
	check_class(handle, "SKAPFSStoreDisk", "SKDisk");
	check_class(handle, "SKBindableDisk", "NSObject");
	check_class(handle, "SKCSDisk", "SKDisk");
	check_class(handle, "SKCSLVGDisk", "SKDisk");
	check_class(handle, "SKDiskImageCreateParams", "NSObject");
	check_class(handle, "SKDiskImageResizeLimitsParams", "NSObject");
	check_class(handle, "SKDiskImageResizeParams", "NSObject");
	check_class(handle, "SKMountParams", "NSObject");
	check_class(handle, "SKRAIDDisk", "SKDisk");

	Class mgr = objc_getClass("SKManager");
	if (mgr != Nil) {
		Ivar iv = class_getInstanceVariable(mgr, "allDisks");
		CHECK(iv != NULL);
		if (iv != NULL) {
			const char *enc = ivar_getTypeEncoding(iv);
			CHECK(enc != NULL && strcmp(enc, "@\"NSMutableSet\"") == 0);
		}
#ifdef __LP64__
		if (handle)
			CHECK(dlsym(handle, "OBJC_IVAR_$_SKManager.allDisks") != NULL);
#endif
		id inst = [[mgr alloc] init];
		CHECK(inst != nil);
		if (inst != nil && iv != NULL) {
			id disks = object_getIvar(inst, iv);
			CHECK(disks != nil && [disks isKindOfClass:[NSMutableSet class]]);
		}
		[inst release];

#ifdef DARLING
		// Unmeasured on macOS: defaultVisibleRoles, visibleRoles, and listener registration.
		SEL rolesSel = sel_registerName("defaultVisibleRoles");
		CHECK([mgr respondsToSelector:rolesSel]);
		Method rolesMethod = class_getClassMethod(mgr, rolesSel);
		CHECK(rolesMethod != NULL);
		Class baseMgr = objc_getClass("SKBaseManager");
		CHECK(baseMgr != Nil && class_getClassMethod(baseMgr, rolesSel) == NULL);
		if (rolesMethod != NULL) {
			char retType[16] = {0};
			method_getReturnType(rolesMethod, retType, sizeof(retType));
			CHECK(retType[0] == '@');
			CHECK(method_getNumberOfArguments(rolesMethod) == 2);
			IMP imp = method_getImplementation(rolesMethod);
			Dl_info impInfo = {0};
			int impOk = (imp != NULL && dladdr((const void *)imp, &impInfo) != 0);
			CHECK(impOk);
			if (impOk)
				CHECK(impInfo.dli_fname != NULL && strstr(impInfo.dli_fname, "StorageKit.framework") != NULL);
#ifdef __LP64__
			Dl_info clsInfo = {0};
			void *clsSym = handle ? dlsym(handle, "OBJC_CLASS_$_SKManager") : NULL;
			int clsOk = (clsSym != NULL && dladdr(clsSym, &clsInfo) != 0);
			CHECK(clsOk);
			if (impOk && clsOk)
				CHECK(impInfo.dli_fbase == clsInfo.dli_fbase);
#endif
		}
		if ([mgr respondsToSelector:rolesSel]) {
			id roles = [mgr performSelector:rolesSel];
			CHECK(roles != nil && [roles isKindOfClass:[NSSet class]]);
			if ([roles isKindOfClass:[NSSet class]]) {
				NSSet *expected = [NSSet setWithObjects:
					@"kSKDiskRoleLegacyMacData",
					@"kSKDiskRoleLegacyMacSystem",
					@"kSKDiskRoleMacData",
					@"kSKDiskRoleMacSystem",
					@"kSKDiskRoleNoRole",
					@"kSKDiskRolePhysicalDisk",
					@"kSKDiskRoleWindowsData",
					@"kSKDiskRoleWindowsSystem",
					nil];
				CHECK([roles isEqualToSet:expected]);
				CHECK([mgr performSelector:rolesSel] == roles);
			}
		}

		SEL getVisSel = sel_registerName("visibleRoles");
		SEL setVisSel = sel_registerName("setVisibleRoles:");
		CHECK([mgr instancesRespondToSelector:getVisSel]);
		CHECK([mgr instancesRespondToSelector:setVisSel]);
		CHECK(baseMgr != Nil && ![baseMgr instancesRespondToSelector:getVisSel]);
		CHECK(baseMgr != Nil && ![baseMgr instancesRespondToSelector:setVisSel]);
		Method getVisM = class_getInstanceMethod(mgr, getVisSel);
		Method setVisM = class_getInstanceMethod(mgr, setVisSel);
		CHECK(getVisM != NULL && setVisM != NULL);
		if (getVisM != NULL && setVisM != NULL) {
			char gRet[16] = {0}, sRet[16] = {0}, sArg[16] = {0};
			method_getReturnType(getVisM, gRet, sizeof(gRet));
			method_getReturnType(setVisM, sRet, sizeof(sRet));
			method_getArgumentType(setVisM, 2, sArg, sizeof(sArg));
			CHECK(gRet[0] == '@' && method_getNumberOfArguments(getVisM) == 2);
			CHECK(sRet[0] == 'v' && method_getNumberOfArguments(setVisM) == 3 && sArg[0] == '@');
			Dl_info gInfo = {0}, sInfo = {0};
			int gOk = dladdr((const void *)method_getImplementation(getVisM), &gInfo) != 0;
			int sOk = dladdr((const void *)method_getImplementation(setVisM), &sInfo) != 0;
			CHECK(gOk && gInfo.dli_fname != NULL && strstr(gInfo.dli_fname, "StorageKit.framework") != NULL);
			CHECK(sOk && sInfo.dli_fname != NULL && strstr(sInfo.dli_fname, "StorageKit.framework") != NULL);
		}
		id mgrInst = [[mgr alloc] init];
		id mgrInst2 = [[mgr alloc] init];
		CHECK(mgrInst != nil && mgrInst2 != nil);
		if (mgrInst != nil && mgrInst2 != nil &&
		    [mgrInst respondsToSelector:getVisSel] && [mgrInst respondsToSelector:setVisSel]) {
			id initial = [mgrInst performSelector:getVisSel];
			id initial2 = [mgrInst2 performSelector:getVisSel];
			CHECK(initial != nil && [initial isKindOfClass:[NSSet class]]);
			CHECK(initial2 != nil && [initial2 isKindOfClass:[NSSet class]]);
			if ([mgr respondsToSelector:rolesSel]) {
				id defRoles = [mgr performSelector:rolesSel];
				CHECK([initial isEqualToSet:defRoles]);
				CHECK([initial2 isEqualToSet:defRoles]);
			}
			NSMutableSet *custom = [NSMutableSet setWithObject:@"kSKDiskRoleMacData"];
			[mgrInst performSelector:setVisSel withObject:custom];
			[custom addObject:@"kSKDiskRoleBooter"];
			id updated = [mgrInst performSelector:getVisSel];
			CHECK(updated != nil && [updated isKindOfClass:[NSSet class]]);
			CHECK([updated count] == 1 && [updated containsObject:@"kSKDiskRoleMacData"]);
			CHECK(![updated containsObject:@"kSKDiskRoleBooter"]);
			if ([mgr respondsToSelector:rolesSel])
				CHECK([[mgrInst2 performSelector:getVisSel] isEqualToSet:[mgr performSelector:rolesSel]]);
			[mgrInst performSelector:setVisSel withObject:nil];
			CHECK([mgrInst performSelector:getVisSel] == nil);
			if ([mgr respondsToSelector:rolesSel])
				CHECK([[mgrInst2 performSelector:getVisSel] isEqualToSet:[mgr performSelector:rolesSel]]);
		}
		[mgrInst2 release];
		[mgrInst release];

		SEL addLisSel = sel_registerName("addListener:");
		SEL remLisSel = sel_registerName("removeListener:");
		CHECK([mgr instancesRespondToSelector:addLisSel]);
		CHECK([mgr instancesRespondToSelector:remLisSel]);
		CHECK(baseMgr != Nil && ![baseMgr instancesRespondToSelector:addLisSel]);
		CHECK(baseMgr != Nil && ![baseMgr instancesRespondToSelector:remLisSel]);
		Method addLisM = class_getInstanceMethod(mgr, addLisSel);
		Method remLisM = class_getInstanceMethod(mgr, remLisSel);
		CHECK(addLisM != NULL && remLisM != NULL);
		if (addLisM != NULL && remLisM != NULL) {
			char aRet[16] = {0}, rRet[16] = {0}, aArg[16] = {0}, rArg[16] = {0};
			method_getReturnType(addLisM, aRet, sizeof(aRet));
			method_getReturnType(remLisM, rRet, sizeof(rRet));
			method_getArgumentType(addLisM, 2, aArg, sizeof(aArg));
			method_getArgumentType(remLisM, 2, rArg, sizeof(rArg));
			CHECK(aRet[0] == 'v' && method_getNumberOfArguments(addLisM) == 3 && aArg[0] == '@');
			CHECK(rRet[0] == 'v' && method_getNumberOfArguments(remLisM) == 3 && rArg[0] == '@');
			Dl_info aInfo = {0}, rInfo = {0};
			int aOk = dladdr((const void *)method_getImplementation(addLisM), &aInfo) != 0;
			int rOk = dladdr((const void *)method_getImplementation(remLisM), &rInfo) != 0;
			CHECK(aOk && aInfo.dli_fname != NULL && strstr(aInfo.dli_fname, "StorageKit.framework") != NULL);
			CHECK(rOk && rInfo.dli_fname != NULL && strstr(rInfo.dli_fname, "StorageKit.framework") != NULL);
		}
		id lisMgr = [[mgr alloc] init];
		CHECK(lisMgr != nil);
		if (lisMgr != nil && [lisMgr respondsToSelector:addLisSel] && [lisMgr respondsToSelector:remLisSel]) {
			NSObject *unregistered = [[NSObject alloc] init];
			[lisMgr performSelector:remLisSel withObject:unregistered];
			g_listener_deallocs = 0;
			NSAutoreleasePool *inner = [[NSAutoreleasePool alloc] init];
			SKTestListener *listener = [[SKTestListener alloc] init];
			[lisMgr performSelector:addLisSel withObject:listener];
			[lisMgr performSelector:addLisSel withObject:listener];
			[listener release];
			[inner release];
			CHECK(g_listener_deallocs == 1);
			[lisMgr performSelector:addLisSel withObject:nil];
			[lisMgr performSelector:remLisSel withObject:unregistered];
			[lisMgr performSelector:remLisSel withObject:nil];
			[unregistered release];
		}
		[lisMgr release];
#endif
	}

	Class mp = objc_getClass("SKMountParams");
	if (mp != Nil) {
		CHECK(class_conformsToProtocol(mp, @protocol(NSCopying)));
		id orig = [[mp alloc] init];
		id copy = [orig copy];
		CHECK(copy != nil && [copy isKindOfClass:mp]);
		[copy release];
		[orig release];
	}

	static const struct {
		const char *name;
		const char *value;
	} k_consts[] = {
		{ "SKAPFSVolumeRoleData", "SKAPFSVolumeRoleData" },
		{ "SKAPFSVolumeRoleInstaller", "kSKAPFSVolumeRoleInstaller" },
		{ "SKAPFSVolumeRoleNone", "kSKAPFSVolumeRoleNone" },
		{ "SKAPFSVolumeRolePreboot", "kSKAPFSVolumeRolePreboot" },
		{ "SKAPFSVolumeRoleRecovery", "kSKAPFSVolumeRoleRecovery" },
		{ "SKAPFSVolumeRoleSystem", "kSKAPFSVolumeRoleSystem" },
		{ "SKAPFSVolumeRoleUser", "kSKAPFSVolumeRoleUser" },
		{ "SKAPFSVolumeRoleVM", "kSKAPFSVolumeRoleVM" },
		{ "SKErrorDomain", "com.apple.StorageKit" },
		{ "kSKDiskFileSystem3rdPartyPrefix", "kSKDiskFileSystem_" },
		{ "kSKDiskFileSystemAPFS", "kSKDiskFileSystemAPFS" },
		{ "kSKDiskFileSystemExFAT", "kSKDiskFileSystemExFAT" },
		{ "kSKDiskFileSystemFAT", "kSKDiskFileSystemFAT" },
		{ "kSKDiskFileSystemHFS", "kSKDiskFileSystemOSX" },
		{ "kSKDiskFileSystemNTFS", "kSKDiskFileSystemNTFS" },
		{ "kSKDiskMountOptionMountPoint", "kSKDiskMountOptionMountPoint" },
		{ "kSKDiskMountOptionToolOptions", "kSKDiskMountOptionToolOptions" },
		{ "kSKDiskPartitionMapAPM", "kSKDiskPartitionMapAPM" },
		{ "kSKDiskPartitionMapGPT", "kSKDiskPartitionMapGPT" },
		{ "kSKDiskPartitionMapMBR", "kSKDiskPartitionMapMBR" },
		{ "kSKDiskRoleBooter", "kSKDiskRoleBooter" },
		{ "kSKDiskRoleLegacyMacData", "kSKDiskRoleLegacyMacData" },
		{ "kSKDiskRoleLegacyMacSystem", "kSKDiskRoleLegacyMacSystem" },
		{ "kSKDiskRoleMacData", "kSKDiskRoleMacData" },
		{ "kSKDiskRoleMacSystem", "kSKDiskRoleMacSystem" },
		{ "kSKDiskRoleNoRole", "kSKDiskRoleNoRole" },
		{ "kSKDiskRolePhysicalDisk", "kSKDiskRolePhysicalDisk" },
		{ "kSKDiskRoleRecovery", "kSKDiskRoleRecovery" },
		{ "kSKDiskRoleSnapshot", "kSKDiskRoleSnapshot" },
		{ "kSKDiskRoleStorageImplementation", "kSKDiskRoleStorageImplementation" },
		{ "kSKDiskRoleUnknown", "kSKDiskRoleUnknown" },
		{ "kSKDiskRoleVirtualMemory", "kSKDiskRoleVirtualMemory" },
		{ "kSKDiskRoleWindowsData", "kSKDiskRoleWindowsData" },
		{ "kSKDiskRoleWindowsSystem", "kSKDiskRoleWindowsSystem" },
		{ "kSKDiskTypeAPFSContainer", "kSKDiskTypeAPFSContainer" },
		{ "kSKDiskTypeAPFSLV", "kSKDiskTypeAPFSLV" },
		{ "kSKDiskTypeAPFSPS", "kSKDiskTypeAPFSPS" },
		{ "kSKDiskTypeAPMWholeDisk", "kSKDiskTypeAPMWholeDisk" },
		{ "kSKDiskTypeAppleBoot", "kSKDiskTypeAppleBoot" },
		{ "kSKDiskTypeAppleCoreDump", "kSKDiskTypeAppleCoreDump" },
		{ "kSKDiskTypeCSLV", "kSKDiskTypeCSLV" },
		{ "kSKDiskTypeCSLVG", "kSKDiskTypeCSLVG" },
		{ "kSKDiskTypeCSPV", "kSKDiskTypeCSPV" },
		{ "kSKDiskTypeEFI", "kSKDiskTypeEFI" },
		{ "kSKDiskTypeExFAT", "kSKDiskTypeExFAT" },
		{ "kSKDiskTypeFAT", "kSKDiskTypeFAT" },
		{ "kSKDiskTypeGPTWholeDisk", "kSKDiskTypeGPTWholeDisk" },
		{ "kSKDiskTypeHFS", "kSKDiskTypeHFS" },
		{ "kSKDiskTypeISOOpticalWholeDisk", "kSKDiskTypeISOOpticalWholeDisk" },
		{ "kSKDiskTypeMBRWholeDisk", "kSKDiskTypeMBRWholeDisk" },
		{ "kSKDiskTypeNTFS", "kSKDiskTypeNTFS" },
		{ "kSKDiskTypeOtherRecognizable", "kSKDiskTypeOtherRecognizable_" },
		{ "kSKDiskTypeOtherUnrecognized", "kSKDiskTypeOtherUnrecognized_" },
		{ "kSKDiskTypeRAID", "kSKDiskTypeRAID" },
		{ "kSKDiskTypeUninitalized", "kSKDiskTypeUninitalized" },
		{ "kSKEIAvailableSpace", "Available Space" },
		{ "kSKEIBootable", "Bootable" },
		{ "kSKEICanBeRepaired", "Can be repaired" },
		{ "kSKEICanBeVerified", "Can be verified" },
		{ "kSKEICaseSensitive", "Case Sensitive" },
		{ "kSKEIConnectionBus", "Connection Bus" },
		{ "kSKEICoreStorageLogicalVolumeGroupUUID", "CoreStorage LVG UUID" },
		{ "kSKEICoreStorageVolumeUUID", "CoreStorage Volume UUID" },
		{ "kSKEIDevNodeName", "Dev Node Name" },
		{ "kSKEIDeviceTreePath", "Device Tree" },
		{ "kSKEIDiskCapacity", "Disk Capacity" },
		{ "kSKEIDiskNumber", "Disk Number" },
		{ "kSKEIEjectable", "Ejectable" },
		{ "kSKEIFileCount", "File Count" },
		{ "kSKEIFileSystem", "File System" },
		{ "kSKEIFileSystemUUID", "File System UUID" },
		{ "kSKEIFreeSpace", "Free Space" },
		{ "kSKEIIsEncrypted", "Is Encrypted" },
		{ "kSKEIJournaled", "Journaled" },
		{ "kSKEILocation", "Location" },
		{ "kSKEIMediaName", "Media Name" },
		{ "kSKEIMediaType", "Media Type" },
		{ "kSKEIMountPoint", "Mount Point" },
		{ "kSKEIOwnersEnabled", "Owners Enabled" },
		{ "kSKEIParentDisks", "Parent Disk" },
		{ "kSKEIPartitionMapScheme", "Partition Map Scheme" },
		{ "kSKEIPartitionMapSize", "Partition Map Size" },
		{ "kSKEIPartitionNumber", "Partition Number" },
		{ "kSKEIPurgeableSpace", "Purgeable Space" },
		{ "kSKEIRootlessEnabled", "Rootless Enabled" },
		{ "kSKEISMARTStatus", "SMART Status" },
		{ "kSKEISolidState", "Solid State" },
		{ "kSKEIUsedSpace", "Used Space" },
		{ "kSKEIVolumeName", "Volume Name" },
		{ "kSKEIVolumeType", "Volume Type" },
		{ "kSKEIWritable", "Writable" },
		{ "kSKFDEUserTypeKey", "UserType" },
		{ "kSKRAIDDiskMemberTypeMember", "member" },
		{ "kSKRAIDDiskMemberTypeSpare", "spare" },
		{ "kSKRAIDDiskTypeJBOD", "concat" },
		{ "kSKRAIDDiskTypeMirrored", "mirror" },
		{ "kSKRAIDDiskTypeStriped", "stripe" },
	};
	if (handle) {
		for (size_t i = 0; i < sizeof(k_consts) / sizeof(k_consts[0]); i++)
			check_string_const(handle, k_consts[i].name, [NSString stringWithUTF8String:k_consts[i].value]);
	}

	[pool release];
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
