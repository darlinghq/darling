/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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


#include <ForceFeedback/ForceFeedback.h>
#include <string.h>

/*
 * Darling has no force feedback devices: no HID device has the interface and no
 * device or effect reference is ever valid.
 */

HRESULT FFCreateDevice(io_service_t hidDevice, FFDeviceObjectReference *pDeviceReference)
{
	// GUESS: the code for a missing output pointer
	if (!pDeviceReference)
		return FFERR_INVALIDPARAM;
	*pDeviceReference = NULL;
	return FFIsForceFeedback(hidDevice);
}

HRESULT FFReleaseDevice(FFDeviceObjectReference deviceReference)
{
	return FFERR_INVALIDPARAM;
}

HRESULT FFIsForceFeedback(io_service_t hidDevice)
{
	// GUESS: a null object is the failure the header gives FFERR_INVALIDPARAM for
	return hidDevice ? FFERR_NOINTERFACE : FFERR_INVALIDPARAM;
}

HRESULT FFDeviceCreateEffect(
	FFDeviceObjectReference deviceReference,
	CFUUIDRef uuidRef,
	FFEFFECT *pEffectDefinition,
	FFEffectObjectReference *pEffectReference)
{
	if (pEffectReference)
		*pEffectReference = NULL;
	return FFERR_INVALIDPARAM;
}

HRESULT FFDeviceReleaseEffect(
	FFDeviceObjectReference deviceReference,
	FFEffectObjectReference effectReference)
{
	return FFERR_INVALIDPARAM;
}

HRESULT FFDeviceEscape(FFDeviceObjectReference deviceReference, FFEFFESCAPE *pFFEffectEscape)
{
	return FFERR_INVALIDPARAM;
}

HRESULT FFDeviceGetForceFeedbackState(FFDeviceObjectReference deviceReference, FFState *pFFState)
{
	if (pFFState)
		*pFFState = 0;
	return FFERR_INVALIDPARAM;
}

HRESULT FFDeviceSendForceFeedbackCommand(
	FFDeviceObjectReference deviceReference,
	FFCommandFlag flags)
{
	return FFERR_INVALIDPARAM;
}

HRESULT FFDeviceSetForceFeedbackProperty(
	FFDeviceObjectReference deviceReference,
	FFProperty property,
	void *pValue)
{
	return FFERR_INVALIDPARAM;
}

HRESULT FFDeviceGetForceFeedbackProperty(
	FFDeviceObjectReference deviceReference,
	FFProperty property,
	void *pValue,
	IOByteCount valueSize)
{
	// both properties are a UInt32; a buffer of another size is left alone
	if (pValue && valueSize == sizeof(UInt32))
		*(UInt32 *)pValue = 0;
	return FFERR_INVALIDPARAM;
}

HRESULT FFDeviceSetCooperativeLevel(
	FFDeviceObjectReference deviceReference,
	void *taskIdentifier,
	FFCooperativeLevelFlag flags)
{
	// GUESS: the header only calls this unimplemented; answered like the other device functions
	return FFERR_INVALIDPARAM;
}

HRESULT FFDeviceGetForceFeedbackCapabilities(
	FFDeviceObjectReference deviceReference,
	FFCAPABILITIES *pFFCapabilities)
{
	if (pFFCapabilities)
		memset(pFFCapabilities, 0, sizeof(*pFFCapabilities));
	return FFERR_INVALIDPARAM;
}

HRESULT FFEffectDownload(FFEffectObjectReference effectReference)
{
	return FFERR_INVALIDPARAM;
}

HRESULT FFEffectEscape(FFEffectObjectReference effectReference, FFEFFESCAPE *pFFEffectEscape)
{
	return FFERR_INVALIDPARAM;
}

HRESULT FFEffectGetEffectStatus(FFEffectObjectReference effectReference, FFEffectStatusFlag *pFlags)
{
	if (pFlags)
		*pFlags = FFEGES_NOTPLAYING;
	return FFERR_INVALIDPARAM;
}

HRESULT FFEffectGetParameters(
	FFEffectObjectReference effectReference,
	FFEFFECT *pFFEffect,
	FFEffectParameterFlag flags)
{
	return FFERR_INVALIDPARAM;
}

HRESULT FFEffectSetParameters(
	FFEffectObjectReference effectReference,
	FFEFFECT *pFFEffect,
	FFEffectParameterFlag flags)
{
	return FFERR_INVALIDPARAM;
}

HRESULT FFEffectStart(
	FFEffectObjectReference effectReference,
	UInt32 iterations,
	FFEffectStartFlag flags)
{
	return FFERR_INVALIDPARAM;
}

HRESULT FFEffectStop(FFEffectObjectReference effectReference)
{
	return FFERR_INVALIDPARAM;
}

HRESULT FFEffectUnload(FFEffectObjectReference effectReference)
{
	return FFERR_INVALIDPARAM;
}
