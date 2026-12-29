/* Copyright (C) 2026 Lubos Dolezel */

#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

static const struct {
	const char* framework;
	const char* names;
} groups[] = {
#if !__LP64__
	{ "/System/Library/Frameworks/ApplicationServices.framework/ApplicationServices",
	  "NewFBCCallbackUPP DisposeFBCCallbackUPP InvokeFBCCallbackUPP FBCSetSessionCallback "
	  "FBCSetCallback NewFBCHitTestUPP DisposeFBCHitTestUPP InvokeFBCHitTestUPP FBCSetSessionHitTest "
	  "FBCSetHeapReservation FBCVolumeIsIndexed FBCVolumeIsRemote FBCVolumeIndexTimeStamp "
	  "FBCVolumeIndexPhysicalSize FBCCreateSearchSession FBCCloneSearchSession "
	  "FBCAddAllVolumesToSession FBCSetSessionVolumes FBCAddVolumeToSession FBCRemoveVolumeFromSession "
	  "FBCGetSessionVolumeCount FBCGetSessionVolumes FBCDoQuerySearch FBCDoCFStringSearch "
	  "FBCDoExampleSearch FBCBlindExampleSearch FBCBlindExampleSearchWithCallback FBCGetHitCount "
	  "FBCGetHitDocument FBCGetHitDocumentRef FBCGetHitScore FBCSummarize FBCSummarizeCFString "
	  "FBCGetSummaryOfCFString FBCGetSummarySentenceCount FBCGetSummarySentences FBCDisposeSummary "
	  "FBCReleaseSessionHits FBCDestroySearchSession FBCIndexItems FBCIndexItemsInLanguages "
	  "FBCFindIndexFileFolderForFolder FBCDeleteIndexFileForFolder FBCGetMatchedWords FBCGetTopicWords "
	  "FBCDestroyWordList LSInit LSTerm MacGetCurrentProcess "
	},
#endif
	{ "/System/Library/Frameworks/ApplicationServices.framework/ApplicationServices",
	  "AECreateDescFromExternalPtr AEGetDescDataRange NewAEDisposeExternalUPP "
	  "DisposeAEDisposeExternalUPP InvokeAEDisposeExternalUPP AEGetRegisteredMachPort AEDecodeMessage "
	  "AEProcessMessage AECreateRemoteProcessResolver AEDisposeRemoteProcessResolver "
	  "AERemoteProcessResolverGetProcesses AERemoteProcessResolverScheduleWithRunLoop "
	},
#if !__LP64__
	{ "/System/Library/Frameworks/Carbon.framework/Carbon",
	  "NewColorChangedUPP NewUserEventUPP DisposeColorChangedUPP DisposeUserEventUPP "
	  "InvokeColorChangedUPP InvokeUserEventUPP NewNSLURLFilterUPP NewNSLEventUPP "
	  "DisposeNSLURLFilterUPP DisposeNSLEventUPP InvokeNSLURLFilterUPP InvokeNSLEventUPP "
	  "NSLStandardGetURL NSLGetDefaultDialogOptions NSLFreeURL NSLSaveURLAliasToFolder "
	  "NavDialogGetSaveFileExtensionHidden NavDialogSetSaveFileExtensionHidden OSAGetAppTerminology "
	  "ASSetProperty ASGetProperty ASSetHandler ASGetHandler ASGetAppTerminology "
	  "NewOSACreateAppleEventUPP NewOSASendUPP DisposeOSACreateAppleEventUPP DisposeOSASendUPP "
	  "InvokeOSACreateAppleEventUPP InvokeOSASendUPP NewOSAActiveUPP DisposeOSAActiveUPP "
	  "InvokeOSAActiveUPP HRGetHTMLRenderingLibVersion HRNewReference HRNewReferenceInWindow "
	  "HRDisposeReference HRFreeMemory HRScreenConfigurationChanged HRIsHREvent HRSetGrafPtr "
	  "HRSetWindowRef HRSetEmbeddingControl HRActivate HRDeactivate HRDraw HRDrawInPort "
	  "HRSetRenderingRect HRGetRenderedImageSize HRGetRenderedImageSize32 HRScrollToLocation "
	  "HRScrollToImageLocation32 HRForceQuickdraw HRSetScrollbarState HRSetDrawBorder "
	  "HRSetGrowboxCutout HRGoToFile HRGoToURL HRGoToAnchor HRGoToPtr HRGoToFSRef HRGoToCFURL "
	  "HRGoToAnchorCFString HRGoToData HRGetRootURL HRGetBaseURL HRGetHTMLURL HRGetTitle HRGetHTMLFile "
	  "HRGetRootURLAsCFString HRGetBaseURLAsCFString HRGetHTMLURLAsCFURL HRGetTitleAsCFString "
	  "HRGetHTMLFileAsFSRef HRUtilCreateFullURL HRUtilGetFSSpecFromURL HRUtilGetURLFromFSSpec "
	  "HRUtilCreateFullCFURL HRUtilGetFSRefFromURL HRUtilGetURLFromFSRef HRRegisterWasURLVisitedUPP "
	  "HRUnregisterWasURLVisitedUPP HRRegisterWasCFURLVisitedUPP HRUnregisterWasCFURLVisitedUPP "
	  "HRRegisterNewURLUPP HRUnregisterNewURLUPP HRRegisterNewCFURLUPP HRUnregisterNewCFURLUPP "
	  "HRRegisterURLToFSSpecUPP HRUnregisterURLToFSSpecUPP HRRegisterURLToFSRefUPP "
	  "HRUnregisterURLToFSRefUPP NewHRWasURLVisitedUPP NewHRWasCFURLVisitedUPP NewHRNewURLUPP "
	  "NewHRNewCFURLUPP NewHRURLToFSSpecUPP NewHRURLToFSRefUPP DisposeHRWasURLVisitedUPP "
	  "DisposeHRWasCFURLVisitedUPP DisposeHRNewURLUPP DisposeHRNewCFURLUPP DisposeHRURLToFSSpecUPP "
	  "DisposeHRURLToFSRefUPP InvokeHRWasURLVisitedUPP InvokeHRWasCFURLVisitedUPP InvokeHRNewURLUPP "
	  "InvokeHRNewCFURLUPP InvokeHRURLToFSSpecUPP InvokeHRURLToFSRefUPP InkTextInsertAlternatesInMenu "
	  "URLGetPropertySize KCAddItem KCAddAppleSharePassword KCAddGenericPassword KCAddInternetPassword "
	  "KCAddInternetPasswordWithPath KCUnlock KCCreateKeychain KCChangeSettings "
	  "kcaddapplesharepassword kcaddgenericpassword kcaddinternetpassword kcaddinternetpasswordwithpath "
	  "kcunlock kccreatekeychain "
	},
#endif
#if !__LP64__
	{ "/System/Library/Frameworks/CoreServices.framework/CoreServices",
	  "KCSetInteractionAllowed KCIsInteractionAllowed KCMakeKCRefFromFSSpec KCMakeKCRefFromAlias "
	  "KCMakeAliasFromKCRef KCReleaseKeychain KCGetDefaultKeychain KCSetDefaultKeychain KCGetStatus "
	  "KCGetKeychain KCGetKeychainName KCCountKeychains KCGetIndKeychain NewKCCallbackUPP "
	  "DisposeKCCallbackUPP InvokeKCCallbackUPP KCFindAppleSharePassword KCFindInternetPassword "
	  "KCFindInternetPasswordWithPath KCFindGenericPassword KCAddCallback KCRemoveCallback KCNewItem "
	  "KCSetAttribute KCGetAttribute KCSetData KCUpdateItem KCReleaseItem KCCopyItem KCFindFirstItem "
	  "KCFindNextItem KCReleaseSearch KCDeleteItem KCGetData KCLock kcgetkeychainname "
	  "kcfindapplesharepassword kcfindinternetpassword kcfindinternetpasswordwithpath "
	  "kcfindgenericpassword NewNSLMgrNotifyUPP NewNSLClientNotifyUPP DisposeNSLMgrNotifyUPP "
	  "DisposeNSLClientNotifyUPP InvokeNSLMgrNotifyUPP InvokeNSLClientNotifyUPP NSLLibraryVersion "
	  "NSLStandardRegisterURL NSLStandardDeregisterURL NSLHexEncodeText NSLHexDecodeText "
	  "NSLMakeNewServicesList NSLAddServiceToServicesList NSLDisposeServicesList NSLMakeNewNeighborhood "
	  "NSLCopyNeighborhood NSLFreeNeighborhood NSLGetNameFromNeighborhood NSLMakeServicesRequestPB "
	  "NSLFreeTypedDataPtr NSLGetNextUrl NSLGetNextNeighborhood NSLErrorToString NSLOpenNavigationAPI "
	  "NSLCloseNavigationAPI NSLPrepareRequest NSLStartNeighborhoodLookup NSLStartServicesLookup "
	  "NSLContinueLookup NSLCancelRequest NSLDeleteRequest NSLParseServicesRequestPB "
	  "NSLParseServiceRegistrationPB NSLGetErrorStringsFromResource NSLServiceIsInServiceList "
	  "NSLGetServiceFromURL NSLGetNeighborhoodLength NSLNewThread NSLDisposeThread OTCreatePortRef "
	  "OTGetBusTypeFromPortRef OTGetSlotFromPortRef OTSetDeviceTypeInPortRef OTSetBusTypeInPortRef "
	  "OTFindPort OTFindPortByRef OTRegisterAsClientInContext OTUnregisterAsClientInContext "
	  "OTAllocInContext OTFree OTBufferDataSize OTReadBuffer OTReleaseBuffer OTSetFirstClearBit "
	  "OTClearBit OTSetBit OTTestBit OTInitDDPNBPAddress OTCompareDDPAddresses OTInitNBPEntity "
	  "OTGetNBPEntityLengthAsAddress OTSetAddressFromNBPEntity OTSetAddressFromNBPString "
	  "OTSetNBPEntityFromAddress OTSetNBPName OTSetNBPType OTSetNBPZone OTExtractNBPName "
	  "OTExtractNBPType OTExtractNBPZone DisableWUTime SetWUTime GetWUTime BatteryStatus ModemStatus "
	  "GetCPUSpeed IdleUpdate EnableIdle DisableIdle SleepQInstall SleepQRemove AOn AOnIgnoreModem BOn "
	  "AOff BOff PMFeatures GetSleepTimeout SetSleepTimeout GetHardDiskTimeout SetHardDiskTimeout "
	  "HardDiskPowered SpinDownHardDisk IsSpindownDisabled SetSpindownDisable HardDiskQInstall "
	  "HardDiskQRemove GetScaledBatteryInfo GetIntModemInfo SetIntModemState MaximumProcessorSpeed "
	  "MinimumProcessorSpeed CurrentProcessorSpeed FullProcessorSpeed SetProcessorSpeed "
	  "GetSCSIDiskModeAddress SetSCSIDiskModeAddress GetWakeupTimer SetWakeupTimer "
	  "IsProcessorCyclingEnabled EnableProcessorCycling BatteryCount GetBatteryVoltage GetBatteryTimes "
	  "GetDimmingTimeout SetDimmingTimeout DimmingControl IsDimmingControlDisabled "
	  "IsAutoSlpControlDisabled PMgrStateQInstall PMgrStateQRemove DelaySystemIdle GetStartupTimer "
	  "SetStartupTimer GetLastActivity GetSoundMixerState SetSoundMixerState GetDimSuspendState "
	  "SetDimSuspendState NewSleepQUPP NewHDSpindownUPP NewPMgrStateChangeUPP DisposeSleepQUPP "
	  "DisposeHDSpindownUPP DisposePMgrStateChangeUPP InvokeSleepQUPP InvokeHDSpindownUPP "
	  "InvokePMgrStateChangeUPP NewSCSICallbackUPP DisposeSCSICallbackUPP InvokeSCSICallbackUPP "
	  "SCSIAction NewSystemSoundCompletionUPP DisposeSystemSoundCompletionUPP "
	  "InvokeSystemSoundCompletionUPP AlertSoundPlay AlertSoundPlayCustomSound SystemSoundPlay "
	  "SystemSoundGetActionID SystemSoundRemoveActionID SystemSoundSetCompletionRoutine "
	  "SystemSoundRemoveCompletionRoutine "
	},
#endif
	{ "/System/Library/Frameworks/CoreServices.framework/CoreServices",
	  "CFNetDiagnosticCreateWithStreams CFNetDiagnosticCreateWithURL CFNetDiagnosticSetName "
	  "CFNetDiagnosticDiagnoseProblemInteractively CFNetDiagnosticCopyNetworkStatusPassively "
	  "__MDItemCopyAttributesEllipsis1 WSMethodInvocationGetTypeID WSMethodInvocationCreate "
	  "WSMethodInvocationCreateFromSerialization WSMethodInvocationCopySerialization "
	  "WSMethodInvocationSetParameters WSMethodInvocationCopyParameters WSMethodInvocationSetProperty "
	  "WSMethodInvocationCopyProperty WSMethodInvocationInvoke WSMethodInvocationSetCallBack "
	  "WSMethodInvocationScheduleWithRunLoop WSMethodInvocationUnscheduleFromRunLoop "
	  "WSMethodResultIsFault WSMethodInvocationAddSerializationOverride "
	  "WSMethodInvocationAddDeserializationOverride WSProtocolHandlerGetTypeID WSProtocolHandlerCreate "
	  "WSProtocolHandlerCopyRequestDictionary WSProtocolHandlerCopyReplyDictionary "
	  "WSProtocolHandlerCopyReplyDocument WSProtocolHandlerCopyFaultDocument "
	  "WSProtocolHandlerCopyRequestDocument WSProtocolHandlerCopyProperty WSProtocolHandlerSetProperty "
	  "WSProtocolHandlerSetSerializationOverride WSProtocolHandlerSetDeserializationOverride "
	  "WSGetWSTypeIDFromCFType WSGetCFTypeIDFromWSTypeID SKIndexGetDocumentState "
	  "SKIndexCopyDocumentForDocumentID "
	},
};

int main(void)
{
	int missing = 0;
	for (size_t i = 0; i < sizeof(groups) / sizeof(groups[0]); ++i) {
		void* image = dlopen(groups[i].framework, RTLD_LAZY | RTLD_LOCAL);
		if (!image) {
			fprintf(stderr, "%s: %s\n", groups[i].framework, dlerror());
			++missing;
			continue;
		}
		for (const char* start = groups[i].names; *start;) {
			size_t length = strcspn(start, " ");
			char name[96];
			if (length >= sizeof(name))
				return 1;
			memcpy(name, start, length);
			name[length] = 0;
			if (!dlsym(image, name)) {
				fprintf(stderr, "%s: missing %s\n", groups[i].framework, name);
				++missing;
			}
			start += length + (start[length] == ' ');
		}
		dlclose(image);
	}
	return missing != 0;
}
