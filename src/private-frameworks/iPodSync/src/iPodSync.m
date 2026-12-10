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


#include <iPodSync/iPodSync.h>
#include <stdlib.h>
#include <stdio.h>

static int verbose = 0;

__attribute__((constructor))
static void initme(void) {
    verbose = getenv("STUB_VERBOSE") != NULL;
}

void* CopySyncEngineDisplayNameForDataClass(void)
{
    if (verbose) puts("STUB: CopySyncEngineDisplayNameForDataClass called");
    return NULL;
}

void* CopySyncEngineImageForDataClass(void)
{
    if (verbose) puts("STUB: CopySyncEngineImageForDataClass called");
    return NULL;
}

void* IsiPodRegisteredForSync(void)
{
    if (verbose) puts("STUB: IsiPodRegisteredForSync called");
    return NULL;
}

void* IsiPodRegisteredForSyncWithUID(void)
{
    if (verbose) puts("STUB: IsiPodRegisteredForSyncWithUID called");
    return NULL;
}

void* _ConvertCFStringToUInt64(void)
{
    if (verbose) puts("STUB: _ConvertCFStringToUInt64 called");
    return NULL;
}

void* _iPodSynchronizeWithSyncUID(void)
{
    if (verbose) puts("STUB: _iPodSynchronizeWithSyncUID called");
    return NULL;
}

void* iPodCancelSynchronization(void)
{
    if (verbose) puts("STUB: iPodCancelSynchronization called");
    return NULL;
}

void* iPodCleanUp(void)
{
    if (verbose) puts("STUB: iPodCleanUp called");
    return NULL;
}

void* iPodHasFilesToCleanUp(void)
{
    if (verbose) puts("STUB: iPodHasFilesToCleanUp called");
    return NULL;
}

void* iPodIsSyncing(void)
{
    if (verbose) puts("STUB: iPodIsSyncing called");
    return NULL;
}

void* iPodRegisterForSync(void)
{
    if (verbose) puts("STUB: iPodRegisterForSync called");
    return NULL;
}

void* iPodRegisterForSyncWithUIDAndName(void)
{
    if (verbose) puts("STUB: iPodRegisterForSyncWithUIDAndName called");
    return NULL;
}

void* iPodSyncCopyAllSyncingiPodUIDAsCFStrings(void)
{
    if (verbose) puts("STUB: iPodSyncCopyAllSyncingiPodUIDAsCFStrings called");
    return NULL;
}

void* iPodSyncCopyLastSyncDate(void)
{
    if (verbose) puts("STUB: iPodSyncCopyLastSyncDate called");
    return NULL;
}

void* iPodSyncCopyLastSyncDateForUID(void)
{
    if (verbose) puts("STUB: iPodSyncCopyLastSyncDateForUID called");
    return NULL;
}

void* iPodSyncCopySupportedSyncDataClasses(void)
{
    if (verbose) puts("STUB: iPodSyncCopySupportedSyncDataClasses called");
    return NULL;
}

void* iPodSyncCopySupportedSyncDataClassesWithUID(void)
{
    if (verbose) puts("STUB: iPodSyncCopySupportedSyncDataClassesWithUID called");
    return NULL;
}

void* iPodSyncCopySyncClientIDForUID(void)
{
    if (verbose) puts("STUB: iPodSyncCopySyncClientIDForUID called");
    return NULL;
}

void* iPodSyncCopySyncClientNameForUID(void)
{
    if (verbose) puts("STUB: iPodSyncCopySyncClientNameForUID called");
    return NULL;
}

void* iPodSyncCopySyncDataClasses(void)
{
    if (verbose) puts("STUB: iPodSyncCopySyncDataClasses called");
    return NULL;
}

void* iPodSyncCopySyncDataClassesWithUID(void)
{
    if (verbose) puts("STUB: iPodSyncCopySyncDataClassesWithUID called");
    return NULL;
}

void* iPodSyncGetCalendarsDataClassName(void)
{
    if (verbose) puts("STUB: iPodSyncGetCalendarsDataClassName called");
    return NULL;
}

void* iPodSyncGetContactsDataClassName(void)
{
    if (verbose) puts("STUB: iPodSyncGetContactsDataClassName called");
    return NULL;
}

void* iPodSyncGetSyncContactPictures(void)
{
    if (verbose) puts("STUB: iPodSyncGetSyncContactPictures called");
    return NULL;
}

void* iPodSyncGetSyncContactPicturesWithUID(void)
{
    if (verbose) puts("STUB: iPodSyncGetSyncContactPicturesWithUID called");
    return NULL;
}

void* iPodSyncHasAddressBookEverSynced(void)
{
    if (verbose) puts("STUB: iPodSyncHasAddressBookEverSynced called");
    return NULL;
}

void* iPodSyncSetForceAddressBookToSyncOnce(void)
{
    if (verbose) puts("STUB: iPodSyncSetForceAddressBookToSyncOnce called");
    return NULL;
}

void* iPodSyncSetSyncContactPictures(void)
{
    if (verbose) puts("STUB: iPodSyncSetSyncContactPictures called");
    return NULL;
}

void* iPodSyncSetSyncContactPicturesWithUID(void)
{
    if (verbose) puts("STUB: iPodSyncSetSyncContactPicturesWithUID called");
    return NULL;
}

void* iPodSyncSetSyncDataClasses(void)
{
    if (verbose) puts("STUB: iPodSyncSetSyncDataClasses called");
    return NULL;
}

void* iPodSyncSetSyncDataClassesWithUID(void)
{
    if (verbose) puts("STUB: iPodSyncSetSyncDataClassesWithUID called");
    return NULL;
}

void* iPodSynchronize(void)
{
    if (verbose) puts("STUB: iPodSynchronize called");
    return NULL;
}

void* iPodSynchronizeWithUID(void)
{
    if (verbose) puts("STUB: iPodSynchronizeWithUID called");
    return NULL;
}

void* iPodSynchronizeiPodGroup(void)
{
    if (verbose) puts("STUB: iPodSynchronizeiPodGroup called");
    return NULL;
}

void* iPodUnregisterForSync(void)
{
    if (verbose) puts("STUB: iPodUnregisterForSync called");
    return NULL;
}

void* iPodUnregisterForSyncWithUID(void)
{
    if (verbose) puts("STUB: iPodUnregisterForSyncWithUID called");
    return NULL;
}
