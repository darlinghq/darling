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


#include <iPod/iPod.h>
#include <stdlib.h>
#include <stdio.h>

static int verbose = 0;

__attribute__((constructor))
static void initme(void) {
    verbose = getenv("STUB_VERBOSE") != NULL;
}

void* iPodAquireLock(void)
{
    if (verbose) puts("STUB: iPodAquireLock called");
    return NULL;
}

void* iPodCopyConnected(void)
{
    if (verbose) puts("STUB: iPodCopyConnected called");
    return NULL;
}

void* iPodCopyConnectedWithOptions(void)
{
    if (verbose) puts("STUB: iPodCopyConnectedWithOptions called");
    return NULL;
}

void* iPodCopyMountpoint(void)
{
    if (verbose) puts("STUB: iPodCopyMountpoint called");
    return NULL;
}

void* iPodCopyName(void)
{
    if (verbose) puts("STUB: iPodCopyName called");
    return NULL;
}

void* iPodCopyPreferences(void)
{
    if (verbose) puts("STUB: iPodCopyPreferences called");
    return NULL;
}

void* iPodCopyRevision(void)
{
    if (verbose) puts("STUB: iPodCopyRevision called");
    return NULL;
}

void* iPodCreate(void)
{
    if (verbose) puts("STUB: iPodCreate called");
    return NULL;
}

void* iPodGetLockCount(void)
{
    if (verbose) puts("STUB: iPodGetLockCount called");
    return NULL;
}

void* iPodGetTypeID(void)
{
    if (verbose) puts("STUB: iPodGetTypeID called");
    return NULL;
}

void* iPodGetUniqueID(void)
{
    if (verbose) puts("STUB: iPodGetUniqueID called");
    return NULL;
}

void* iPodIsDiskAniPod(void)
{
    if (verbose) puts("STUB: iPodIsDiskAniPod called");
    return NULL;
}

void* iPodPreferenceGetTypeID(void)
{
    if (verbose) puts("STUB: iPodPreferenceGetTypeID called");
    return NULL;
}

void* iPodPreferenceGetValue(void)
{
    if (verbose) puts("STUB: iPodPreferenceGetValue called");
    return NULL;
}

void* iPodPreferenceSetValue(void)
{
    if (verbose) puts("STUB: iPodPreferenceSetValue called");
    return NULL;
}

void* iPodRegisterServer(void)
{
    if (verbose) puts("STUB: iPodRegisterServer called");
    return NULL;
}

void* iPodRegisterWithServer(void)
{
    if (verbose) puts("STUB: iPodRegisterWithServer called");
    return NULL;
}

void* iPodRegisterWithServerWithOptions(void)
{
    if (verbose) puts("STUB: iPodRegisterWithServerWithOptions called");
    return NULL;
}

void* iPodReleaseLock(void)
{
    if (verbose) puts("STUB: iPodReleaseLock called");
    return NULL;
}

void* iPodServerBroadcastMessage(void)
{
    if (verbose) puts("STUB: iPodServerBroadcastMessage called");
    return NULL;
}

void* iPodServerRegister(void)
{
    if (verbose) puts("STUB: iPodServerRegister called");
    return NULL;
}

void* iPodSetPreferences(void)
{
    if (verbose) puts("STUB: iPodSetPreferences called");
    return NULL;
}

void* iPodUnregisterFromServer(void)
{
    if (verbose) puts("STUB: iPodUnregisterFromServer called");
    return NULL;
}
