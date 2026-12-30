/* Copyright (C) 2026 Lubos Dolezel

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

#include <OSServices/SCSI.h>

#if !__LP64__
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MixedModeCallable.h>

SCSICallbackUPP NewSCSICallbackUPP(SCSICallbackProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeSCSICallbackUPP(SCSICallbackUPP userUPP)
{
}

void InvokeSCSICallbackUPP(void* scsiPB, SCSICallbackUPP userUPP)
{
	_MixedModeCallableProc(userUPP)(scsiPB);
}

OSErr SCSIAction(SCSI_PB* parameterBlock)
{
	if (!parameterBlock)
		return paramErr;
	if (parameterBlock->scsiPBLength < sizeof(*parameterBlock))
		return scsiPBLengthError;
	// Darling has no SCSI host bus adapter to queue commands on.
	parameterBlock->scsiResult = scsiNoHBA;
	return scsiNoHBA;
}

#endif
