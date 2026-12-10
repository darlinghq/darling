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


#ifndef _iPodSync_H_
#define _iPodSync_H_

#import <Foundation/Foundation.h>

#import <iPodSync/ISyncFiltering.h>
#import <iPodSync/iPodContactFilter.h>
#import <iPodSync/iPodCalendarFilter.h>

void* CopySyncEngineDisplayNameForDataClass(void);
void* CopySyncEngineImageForDataClass(void);
void* IsiPodRegisteredForSync(void);
void* IsiPodRegisteredForSyncWithUID(void);
void* _ConvertCFStringToUInt64(void);
void* _iPodSynchronizeWithSyncUID(void);
void* iPodCancelSynchronization(void);
void* iPodCleanUp(void);
void* iPodHasFilesToCleanUp(void);
void* iPodIsSyncing(void);
void* iPodRegisterForSync(void);
void* iPodRegisterForSyncWithUIDAndName(void);
void* iPodSyncCopyAllSyncingiPodUIDAsCFStrings(void);
void* iPodSyncCopyLastSyncDate(void);
void* iPodSyncCopyLastSyncDateForUID(void);
void* iPodSyncCopySupportedSyncDataClasses(void);
void* iPodSyncCopySupportedSyncDataClassesWithUID(void);
void* iPodSyncCopySyncClientIDForUID(void);
void* iPodSyncCopySyncClientNameForUID(void);
void* iPodSyncCopySyncDataClasses(void);
void* iPodSyncCopySyncDataClassesWithUID(void);
void* iPodSyncGetCalendarsDataClassName(void);
void* iPodSyncGetContactsDataClassName(void);
void* iPodSyncGetSyncContactPictures(void);
void* iPodSyncGetSyncContactPicturesWithUID(void);
void* iPodSyncHasAddressBookEverSynced(void);
void* iPodSyncSetForceAddressBookToSyncOnce(void);
void* iPodSyncSetSyncContactPictures(void);
void* iPodSyncSetSyncContactPicturesWithUID(void);
void* iPodSyncSetSyncDataClasses(void);
void* iPodSyncSetSyncDataClassesWithUID(void);
void* iPodSynchronize(void);
void* iPodSynchronizeWithUID(void);
void* iPodSynchronizeiPodGroup(void);
void* iPodUnregisterForSync(void);
void* iPodUnregisterForSyncWithUID(void);

#endif
