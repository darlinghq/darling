/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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


#ifndef _iPod_H_
#define _iPod_H_

void* iPodAquireLock(void);
void* iPodCopyConnected(void);
void* iPodCopyConnectedWithOptions(void);
void* iPodCopyMountpoint(void);
void* iPodCopyName(void);
void* iPodCopyPreferences(void);
void* iPodCopyRevision(void);
void* iPodCreate(void);
void* iPodGetLockCount(void);
void* iPodGetTypeID(void);
void* iPodGetUniqueID(void);
void* iPodIsDiskAniPod(void);
void* iPodPreferenceGetTypeID(void);
void* iPodPreferenceGetValue(void);
void* iPodPreferenceSetValue(void);
void* iPodRegisterServer(void);
void* iPodRegisterWithServer(void);
void* iPodRegisterWithServerWithOptions(void);
void* iPodReleaseLock(void);
void* iPodServerBroadcastMessage(void);
void* iPodServerRegister(void);
void* iPodSetPreferences(void);
void* iPodUnregisterFromServer(void);

#endif
