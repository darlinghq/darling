// Copyright (C) 2026 Lubos Dolezel

#include <dlfcn.h>
#include <stdio.h>

static const char* const symbols[] = {
	"NewAVLCompareItemsUPP", "NewAVLItemSizeUPP", "NewAVLDisposeItemUPP", "NewAVLWalkUPP",
	"DisposeAVLCompareItemsUPP", "DisposeAVLItemSizeUPP", "DisposeAVLDisposeItemUPP", "DisposeAVLWalkUPP",
	"InvokeAVLCompareItemsUPP", "InvokeAVLItemSizeUPP", "InvokeAVLDisposeItemUPP", "InvokeAVLWalkUPP",
	"AVLInit", "AVLDispose", "AVLWalk", "AVLCount",
	"AVLGetIndItem", "AVLInsert", "AVLRemove", "AVLFind",
	"AVLGetRefcon", "ResolveAliasWithMountFlags", "NewAliasFilterUPP", "DisposeAliasFilterUPP",
	"InvokeAliasFilterUPP", "ResolveAliasFileWithMountFlagsNoUI", "FSResolveAliasWithMountFlags", "FSFollowFinderAlias",
	"FSNewAliasUnicode", "FSNewAliasMinimalUnicode", "FSMatchAlias", "FSMatchAliasNoUI",
	"GetAliasUserType", "SetAliasUserType", "GetAliasSizeFromPtr", "GetAliasUserTypeFromPtr",
	"SetAliasUserTypeWithPtr", "ConvertBundlePreLocator", "NewCollectionFlattenUPP", "NewCollectionExceptionUPP",
	"DisposeCollectionFlattenUPP", "DisposeCollectionExceptionUPP", "InvokeCollectionFlattenUPP", "InvokeCollectionExceptionUPP",
	"FlattenCollection", "FlattenPartialCollection", "UnflattenCollection", "GetCollectionExceptionProc",
	"SetCollectionExceptionProc", "GetNewCollection", "AddCollectionItemHdl", "GetCollectionItemHdl",
	"ReplaceIndexedCollectionItemHdl", "GetIndexedCollectionItemHdl", "FlattenCollectionToHdl", "UnflattenCollectionFromHdl",
	"CSSetComponentsThreadMode", "CSGetComponentsThreadMode", "GetComponentTypeModSeed", "ResolveComponentAlias",
	"GetComponentPublicResource", "GetComponentPublicResourceList", "GetComponentPublicIndString", "GetComponentIndString",
	"GetComponentInstanceA5", "RegisterComponentFile", "RegisterComponentFileEntries", "RegisterComponentFileRef",
	"RegisterComponentFileRefEntries", "CallComponentOpen", "CallComponentClose", "CallComponentVersion",
	"CallComponentRegister", "CallComponentTarget", "CallComponentUnregister", "CallComponentGetMPWorkFunction",
	"CallComponentGetPublicResource", "NewComponentMPWorkFunctionUPP", "NewGetMissingComponentResourceUPP", "DisposeComponentMPWorkFunctionUPP",
	"DisposeGetMissingComponentResourceUPP", "InvokeComponentMPWorkFunctionUPP", "InvokeGetMissingComponentResourceUPP", "ValidDate",
	"SetDateTime", "SetTime", "NewDebugComponent", "NewDebugOption",
	"DisposeDebugComponent", "GetDebugComponentInfo", "GetDebugOptionInfo", "SetDebugOptionValue",
	"NewDebugComponentCallbackUPP", "NewDebugAssertOutputHandlerUPP", "DisposeDebugComponentCallbackUPP", "DisposeDebugAssertOutputHandlerUPP",
	"InvokeDebugComponentCallbackUPP", "InvokeDebugAssertOutputHandlerUPP", "PBWaitIOComplete", "NewIOCompletionUPP",
	"DisposeIOCompletionUPP", "InvokeIOCompletionUPP", "PBMakeFSRefAsync", "PBMakeFSRefUnicodeAsync",
	"PBCompareFSRefsSync", "PBCompareFSRefsAsync", "PBCreateFileUnicodeAsync", "PBCreateDirectoryUnicodeAsync",
	"PBDeleteObjectAsync", "PBMoveObjectAsync", "PBExchangeObjectsAsync", "PBRenameUnicodeAsync",
	"PBGetCatalogInfoAsync", "PBSetCatalogInfoAsync", "FSCreateFileAndOpenForkUnicode", "PBCreateFileAndOpenForkUnicodeSync",
	"PBCreateFileAndOpenForkUnicodeAsync", "PBCreateForkSync", "PBCreateForkAsync", "PBDeleteForkSync",
	"PBDeleteForkAsync", "PBGetForkCBInfoSync", "PBGetForkCBInfoAsync", "FSLockRange",
	"PBXLockRangeSync", "PBXLockRangeAsync", "FSUnlockRange", "PBXUnlockRangeSync",
	"PBXUnlockRangeAsync", "PBGetVolumeInfoSync", "PBGetVolumeInfoAsync", "FSSetVolumeInfo",
	"PBSetVolumeInfoSync", "PBSetVolumeInfoAsync", "FSIsFSRefValid", "InvokeFNSubscriptionUPP",
	"NewFSVolumeMountUPP", "NewFSVolumeUnmountUPP", "NewFSVolumeEjectUPP", "DisposeFSVolumeMountUPP",
	"DisposeFSVolumeUnmountUPP", "DisposeFSVolumeEjectUPP", "InvokeFSVolumeMountUPP", "InvokeFSVolumeUnmountUPP",
	"InvokeFSVolumeEjectUPP", "FSCreateVolumeOperation", "FSDisposeVolumeOperation", "FSMountLocalVolumeSync",
	"FSMountLocalVolumeAsync", "FSMountServerVolumeSync", "FSMountServerVolumeAsync", "FSGetAsyncMountStatus",
	"FSUnmountVolumeAsync", "FSGetAsyncUnmountStatus", "FSCancelVolumeOperation", "FSEjectVolumeAsync",
	"FSGetAsyncEjectStatus", "FSCopyDiskIDForVolume", "FSCopyURLForVolume", "FSGetVolumeForDiskID",
	"FSCopyDADiskForVolume", "FSGetVolumeForDADisk", "FSFileOperationGetTypeID", "FSFileOperationCreate",
	"FSFileOperationScheduleWithRunLoop", "FSFileOperationUnscheduleFromRunLoop", "FSCopyObjectAsync", "FSMoveObjectAsync",
	"FSPathCopyObjectAsync", "FSPathMoveObjectAsync", "FSFileOperationCancel", "FSFileOperationCopyStatus",
	"FSPathFileOperationCopyStatus", "FSFileSecurityGetTypeID", "FSFileSecurityCreate", "FSFileSecurityCreateWithFSPermissionInfo",
	"FSFileSecurityRefCreateCopy", "FSFileSecurityGetOwnerUUID", "FSFileSecuritySetOwnerUUID", "FSFileSecurityGetGroupUUID",
	"FSFileSecuritySetGroupUUID", "FSFileSecurityCopyAccessControlList", "FSFileSecuritySetAccessControlList", "FSFileSecurityGetOwner",
	"FSFileSecuritySetOwner", "FSFileSecurityGetGroup", "FSFileSecuritySetGroup", "FSFileSecurityGetMode",
	"FSFileSecuritySetMode", "PBHGetVolParmsAsync", "PBFlushVolAsync", "PBHOpenDenyAsync",
	"PBHOpenRFDenyAsync", "PBHGetDirAccessAsync", "PBHSetDirAccessAsync", "PBHMapIDAsync",
	"PBHMapNameAsync", "PBHCopyFileAsync", "PBCreateFileIDRefAsync", "PBResolveFileIDRefAsync",
	"PBDeleteFileIDRefAsync", "PBXGetVolInfoAsync", "PBAllocateAsync", "PBLockRangeAsync",
	"PBUnlockRangeAsync", "PBHSetVolAsync", "PBHGetVolAsync", "PBCatMoveAsync",
	"PBDirCreateAsync", "PBAllocContigAsync", "PBSetVInfoSync", "PBSetVInfoAsync",
	"PBHGetVInfoAsync", "PBHOpenAsync", "PBHOpenRFAsync", "PBHOpenDFAsync",
	"PBHCreateAsync", "PBHDeleteAsync", "PBHRenameAsync", "PBHRstFLockAsync",
	"PBHSetFLockAsync", "PBHGetFInfoAsync", "PBHSetFInfoAsync", "PBMakeFSSpecSync",
	"PBMakeFSSpecAsync", "PBHGetLogInInfoAsync", "PBHMoveRenameAsync", "PBGetXCatInfoSync",
	"PBGetXCatInfoAsync", "PBExchangeFilesAsync", "PBGetForeignPrivsAsync", "PBSetForeignPrivsAsync",
	"PBDTAddIconAsync", "PBDTGetIconAsync", "PBDTGetIconInfoAsync", "PBDTAddAPPLAsync",
	"PBDTRemoveAPPLAsync", "PBDTGetAPPLAsync", "PBDTSetCommentAsync", "PBDTRemoveCommentAsync",
	"PBDTGetCommentAsync", "PBDTFlushAsync", "PBDTResetAsync", "PBDTGetInfoAsync",
	"PBDTDeleteAsync", "PBShareAsync", "PBUnshareAsync", "PBGetUGEntryAsync",
	"FindFolderExtended", "ReleaseFolder", "FSFindFolderExtended", "NewFolderManagerNotificationUPP",
	"DisposeFolderManagerNotificationUPP", "InvokeFolderManagerNotificationUPP", "AddFolderDescriptor", "GetFolderDescriptor",
	"GetFolderTypes", "RemoveFolderDescriptor", "GetFolderName", "AddFolderRouting",
	"RemoveFolderRouting", "FindFolderRouting", "GetFolderRoutings", "InvalidateFolderDescriptorCache",
	"IdentifyFolder", "FSpDetermineIfSpecIsEnclosedByFolder", "FSDetermineIfRefIsEnclosedByFolder", "FolderManagerRegisterNotificationProc",
	"FolderManagerUnregisterNotificationProc", "FolderManagerRegisterCallNotificationProcs", "NewSelectorFunctionUPP", "DisposeSelectorFunctionUPP",
	"InvokeSelectorFunctionUPP", "LMSetBootDrive", "LMSetSysMap", "LMSetIntlSpec",
	"LMGetCurApName", "LMSetCurApName", "LMGetSysResName", "LMSetSysResName",
	"LMGetFinderName", "LMSetFinderName", "LMGetToolScratch", "LMSetToolScratch",
	"LMGetLvl2DT", "LMSetLvl2DT", "LMGetSysZone", "LMSetSysZone",
	"LMGetApplZone", "LMSetApplZone", "SysBreak", "SysBreakStr",
	"SysBreakFunc", "S64BitwiseNot", "U32SetU", "U64BitwiseNot",
	"MPDataToCode", "MPSetExceptionHandler", "MPDisposeTaskException", "MPExtractTaskState",
	"MPSetTaskState", "MPThrowException", "MPRegisterDebugger", "MPUnregisterDebugger",
	"MPRemoteCallCFM", "MPGetNextCpuID", "MPGetNextTaskID", "GetSysPPtr",
	"WriteParam", "InitUtil", "MakeDataExecutable", "WriteLocation",
	"PLstrncmp", "PLstrncpy", "PLstrncat", "PLstrrchr",
	"PLstrpbrk", "PLstrspn", "PLstrstr", "PLpos",
	"NewResErrUPP", "DisposeResErrUPP", "InvokeResErrUPP", "MacLoadResource",
	"FSpResourceFileAlreadyOpen", "FSpOpenOrphanResFile", "IntlTokenize", "MacReplaceText",
	"MacCompareString", "ResolveDefaultTextEncoding", "GetTextEncodingName", "NearestMacTextEncodings",
	"UCGetCharProperty", "TECCountDirectTextEncodingConversions", "TECGetDirectTextEncodingConversions", "TECCountDestinationTextEncodings",
	"TECGetDestinationTextEncodings", "TECGetTextEncodingInternetName", "TECCreateConverterFromPath", "TECCountSubTextEncodings",
	"TECGetSubTextEncodings", "TECGetEncodingList", "TECCreateOneToManyConverter", "TECConvertTextToMultipleEncodings",
	"TECFlushMultipleEncodings", "TECCountWebTextEncodings", "TECCountAvailableSniffers", "TECGetAvailableSniffers",
	"TECSetBasicOptions", "TECCopyTextEncodingInternetNameAndMIB", "TECGetTextEncodingFromInternetNameOrMIB", "MacGetCurrentThread",
	"NewIndexToUCStringUPP", "DisposeIndexToUCStringUPP", "InvokeIndexToUCStringUPP", "UCTypeSelectCompare",
	"UCTypeSelectWalkList", "scalbl",
};

int main(void)
{
	const char* frameworks[] = {
		"/System/Library/Frameworks/CoreServices.framework/Versions/A/Frameworks/CarbonCore.framework/CarbonCore",
		"/System/Library/Frameworks/Carbon.framework/Carbon",
		"/System/Library/Frameworks/CoreServices.framework/CoreServices",
	};
	int failed = 0;
	for (unsigned i = 0; i < sizeof(frameworks) / sizeof(*frameworks); ++i)
	{
		void* framework = dlopen(frameworks[i], RTLD_LAZY | RTLD_LOCAL);
		if (!framework)
		{
			fprintf(stderr, "%s: %s\n", frameworks[i], dlerror());
			failed = 1;
			continue;
		}
		for (unsigned j = 0; j < sizeof(symbols) / sizeof(*symbols); ++j)
		{
			if (!dlsym(framework, symbols[j]))
			{
				fprintf(stderr, "%s: missing %s\n", frameworks[i], symbols[j]);
				failed = 1;
			}
		}
		dlclose(framework);
	}
	return failed;
}
