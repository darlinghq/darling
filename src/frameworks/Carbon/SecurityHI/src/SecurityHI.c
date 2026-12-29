/*
 This file is part of Darling.

 Copyright (C) 2021 Lubos Dolezel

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


#include <SecurityHI/SecurityHI.h>
#include <stdlib.h>
#include <stdio.h>

static int verbose = 0;

__attribute__((constructor))
static void initme(void) {
    verbose = getenv("STUB_VERBOSE") != NULL;
}

void* SecChooseIdentity(void)
{
    if (verbose) puts("STUB: SecChooseIdentity called");
    return NULL;
}

void* SecChooseIdentityAsSheet(void)
{
    if (verbose) puts("STUB: SecChooseIdentityAsSheet called");
    return NULL;
}

void* SecDisplayCertificate(void)
{
    if (verbose) puts("STUB: SecDisplayCertificate called");
    return NULL;
}

void* SecDisplayCertificateGroup(void)
{
    if (verbose) puts("STUB: SecDisplayCertificateGroup called");
    return NULL;
}

void* SecEditTrust(void)
{
    if (verbose) puts("STUB: SecEditTrust called");
    return NULL;
}

void* SecEditTrustAsSheet(void)
{
    if (verbose) puts("STUB: SecEditTrustAsSheet called");
    return NULL;
}
