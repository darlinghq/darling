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

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/* GUESS: symbol kind (data vs function), 64-bit width, and value of
   TimeSyncSystemDomainClockIdentifier are not publicly documented; exported as a
   64-bit data symbol so callers linking the constant bind cleanly. */
const uint64_t TimeSyncSystemDomainClockIdentifier = 0;

#define TIMESYNC_FAIL_LOUD(name) \
	void name(void) { \
		fprintf(stderr, "Darling: unimplemented private function " #name "\n"); \
		fflush(stderr); \
		abort(); \
	}

/* Fail-loud placeholders: signatures and behavior are not publicly documented. */
TIMESYNC_FAIL_LOUD(TimeSyncAddgPTPServices)
TIMESYNC_FAIL_LOUD(TimeSyncClockAddAWDLPort)
TIMESYNC_FAIL_LOUD(TimeSyncClockAddUDPv4EndToEndPort)
TIMESYNC_FAIL_LOUD(TimeSyncClockAddUDPv6EndToEndPort)
TIMESYNC_FAIL_LOUD(TimeSyncClockCreateWithClockIdentifer)
TIMESYNC_FAIL_LOUD(TimeSyncClockDispose)
TIMESYNC_FAIL_LOUD(TimeSyncClockGetClockRateAndAnchors)
TIMESYNC_FAIL_LOUD(TimeSyncClockGetgPTPGrandmasterIdentity)
TIMESYNC_FAIL_LOUD(TimeSyncClockRemoveAWDLPort)
TIMESYNC_FAIL_LOUD(TimeSyncClockRemoveUDPv4EndToEndPort)
TIMESYNC_FAIL_LOUD(TimeSyncClockRemoveUDPv6EndToEndPort)
TIMESYNC_FAIL_LOUD(TimeSyncClockSetLockStateChangeCallback)
TIMESYNC_FAIL_LOUD(TimeSyncClockSetMasterChangeCallback)
TIMESYNC_FAIL_LOUD(TimeSyncClockSetgPTPGrandmasterAndPortChangeCallback)
TIMESYNC_FAIL_LOUD(TimeSyncClockSetgPTPGrandmasterChangeCallback)
TIMESYNC_FAIL_LOUD(TimeSyncClockSetgPTPLocalPortChangeCallback)
