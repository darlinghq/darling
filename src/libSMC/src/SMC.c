/* SPDX-License-Identifier: GPL-3.0-only */

/*
 * Minimal clean-room stub for libSMC.dylib.
 *
 * Exports the 141 C-linkage symbols recorded for libSMC.dylib (54 function
 * stubs and 87 read-only zero-initialized lookup objects). Signatures, struct
 * layouts, return types, and runtime semantics are UNKNOWN; every return value
 * (0 or 1), stub kind, and 4-word backing buffer below is a conservative GUESS
 * to avoid -1 sign/bool hazards, magic hex error constants, and fabricated SMC
 * state. No IOKit services, hardware registers, or CoreFoundation objects are
 * touched.
 */

#include <stdint.h>

#define SMC_EXPORT __attribute__((visibility("default")))
#define SMC_STUB_ZERO(name) SMC_EXPORT int name(void) { return 0; }
#define SMC_STUB_ERR(name) SMC_EXPORT int name(void) { return 1; }
#define SMC_DATA_ZERO(name) SMC_EXPORT _Alignas(8) const uintptr_t name[4] = { 0 };

/* Group A: connection and key functions (6 symbols; 5 ERR, 1 ZERO). */
SMC_STUB_ERR(SMCCloseConnection)
SMC_STUB_ZERO(SMCMakeUInt32Key)
SMC_STUB_ERR(SMCOpenConnection)
SMC_STUB_ERR(SMCReadKey)
SMC_STUB_ERR(SMCReadKeyAsNumeric)
SMC_STUB_ERR(SMCWriteKey)

/* Group B1: function stubs returning 1 (GUESS error; 32 symbols). */
SMC_STUB_ERR(SMCAEPopulatePlatform)
SMC_STUB_ERR(SMCAccumGetChannelInfoForKey)
SMC_STUB_ERR(SMCCloseAppleSMC)
SMC_STUB_ERR(SMCConvertNumericToBytes)
SMC_STUB_ERR(SMCGetAccumStatus)
SMC_STUB_ERR(SMCGetAccumStatusFor)
SMC_STUB_ERR(SMCGetKeyFromIndex)
SMC_STUB_ERR(SMCGetKeyInfo)
SMC_STUB_ERR(SMCKextCall)
SMC_STUB_ERR(SMCOSAccumSampleChannel)
SMC_STUB_ERR(SMCOpenAppleSMC)
SMC_STUB_ERR(SMCOpenConnectionWithDefaultService)
SMC_STUB_ERR(SMCParseBytesForNumeric)
SMC_STUB_ERR(SMCProgramAccum)
SMC_STUB_ERR(SMCProgramAccum1Channel)
SMC_STUB_ERR(SMCProgramAccumDefaults)
SMC_STUB_ERR(SMCProgramAccumWithoutReset)
SMC_STUB_ERR(SMCReadKeyAsNumericWithKnownKeyInfo)
SMC_STUB_ERR(SMCReadKeyWithKnownSize)
SMC_STUB_ERR(SMCReadPKey)
SMC_STUB_ERR(SMCRegisterForNotification)
SMC_STUB_ERR(SMCRegisterForSubTypeNotification)
SMC_STUB_ERR(SMCRequestMacOSWakeFromAP)
SMC_STUB_ERR(SMCSetAccum1msChannels)
SMC_STUB_ERR(SMCSetAccum1secChannels)
SMC_STUB_ERR(SMCSetAccumBitShift)
SMC_STUB_ERR(SMCSetAccumMode)
SMC_STUB_ERR(SMCStartAccum)
SMC_STUB_ERR(SMCStopAccum)
SMC_STUB_ERR(SMCUnregisterForNotification)
SMC_STUB_ERR(SMCWriteKeyAsNumeric)
SMC_STUB_ERR(SMCWriteKeyWithKnownSize)

/*
 * Group B2: function stubs returning 0 (GUESS false/NULL/zero; 16 symbols).
 * Leading single underscore on _smcNotificationCallback and
 * _unregisterForNotification maps to double-underscore Mach-O exports.
 */
SMC_STUB_ZERO(AccumSetupSettingsCPU)
SMC_STUB_ZERO(AccumSetupSettingsGPU)
SMC_STUB_ZERO(AccumSetupSettingsHP)
SMC_STUB_ZERO(SMCAccumCheckMinMaxSupport)
SMC_STUB_ZERO(SMCAccumIsSupported)
SMC_STUB_ZERO(SMCCreateAccumProgrammableChannelsDict1ms)
SMC_STUB_ZERO(SMCCreateAccumProgrammableChannelsDict1sec)
SMC_STUB_ZERO(SMCGetTypeDescriptionForNumericType)
SMC_STUB_ZERO(SMCOSAccumIsSupported)
SMC_STUB_ZERO(SMCReadBigEndianArrayToUIntMax)
SMC_STUB_ZERO(SMCReadLittleEndianArrayToUIntMax)
SMC_STUB_ZERO(SMCSignExtendToIntMax)
SMC_STUB_ZERO(SMCUInt32ToString)
SMC_STUB_ZERO(_smcNotificationCallback)
SMC_STUB_ZERO(_unregisterForNotification)
SMC_STUB_ZERO(getSMCQueue)

/* Group B3: read-only zero-initialized lookup array (GUESS data; 1 symbol). */
SMC_DATA_ZERO(AccumulatorPlatformStructLookupArray)

/* Group C1: atmam 1ms lookup symbols (GUESS data; 10 symbols). */
SMC_DATA_ZERO(atmamDataAccumLookupSt1ms_K17)
SMC_DATA_ZERO(atmamDataAccumLookupSt1ms_K19)
SMC_DATA_ZERO(atmamDataAccumLookupSt1ms_K6)
SMC_DATA_ZERO(atmamDataAccumLookupSt1ms_K69)
SMC_DATA_ZERO(atmamDataAccumLookupSt1ms_K84)
SMC_DATA_ZERO(atmamDataAccumLookupSt1ms_M96)
SMC_DATA_ZERO(atmamDataAccumLookupSt1ms_M97)
SMC_DATA_ZERO(atmamDataAccumLookupSt1ms_k18)
SMC_DATA_ZERO(atmamDataAccumLookupSt1ms_m87)
SMC_DATA_ZERO(atmamDataAccumLookupSt1ms_m98)

/* Group C2: atmas 1ms lookup symbols (GUESS data; 33 symbols). */
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_D1)
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_D2)
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_D7)
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_D7I)
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_D8)
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_J11)
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_J15)
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_J16)
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_J16G)
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_J17)
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_J30)
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_J31)
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_J40G)
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_J40I)
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_J40S)
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_J41)
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_J44)
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_J45)
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_J45G)
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_J50I)
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_J50S)
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_J52)
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_J53)
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_J64)
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_J70)
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_J78)
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_J90)
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_J92)
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_K16)
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_K21)
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_K90I)
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_K91F)
SMC_DATA_ZERO(atmasDataAccumLookupSt1ms_K92)

/* Group C3: atmas 1sec lookup symbols (GUESS data; 43 symbols). */
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_D1)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_D2)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_D7)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_D7I)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_D8)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_J11)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_J15)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_J16)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_J16G)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_J17)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_J30)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_J31)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_J40G)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_J40I)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_J40S)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_J41)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_J44)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_J45)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_J45G)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_J50I)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_J50S)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_J52)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_J53)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_J64)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_J70)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_J78)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_J90)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_J92)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_K16)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_K17)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_K19)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_K21)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_K6)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_K69)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_K84)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_K90I)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_K91F)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_K92)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_M96)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_M97)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_k18)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_m87)
SMC_DATA_ZERO(atmasDataAccumLookupSt1sec_m98)
