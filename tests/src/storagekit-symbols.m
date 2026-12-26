// SPDX-License-Identifier: GPL-3.0-or-later
// Clean-room regression test for StorageKit class hierarchy, SKManager.allDisks
// ivar export/encoding, SKMountParams NSCopying, and exported string constants.
// CFLAGS: -framework Foundation -fno-objc-arc
#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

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
