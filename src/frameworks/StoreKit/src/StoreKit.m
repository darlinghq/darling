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


#include <StoreKit/StoreKit.h>
#include <stdlib.h>
#include <stdio.h>

// SKErrorDomain is a documented public constant. Its value, "SKErrorDomain", was observed on macOS 26.7.3 (black box,
// tier 2: the string the exported symbol holds, read through dlsym and through the SDK header). No SKError class is
// implemented; SKError.h declares the one code that SKCloudServiceController returns.
// Test: tests/src/storekit_error_domain.m
NSString *const SKErrorDomain = @"SKErrorDomain";

static int verbose = 0;

__attribute__((constructor))
static void initme(void) {
    verbose = getenv("STUB_VERBOSE") != NULL;
}

void* SKTerminateForInvalidReceipt(void)
{
    if (verbose) puts("STUB: SKTerminateForInvalidReceipt called");
    return NULL;
}
