/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

#ifdef __LP64__
#include "GCWirelessDiscovery.h"

#include <Block.h>
#include <stdbool.h>

// The main queue owns all request state. The refresh is scheduled separately so
// starts and stops already queued for the same discovery can replace or cancel it.
static dispatch_block_t pendingRefresh;
static dispatch_block_t pendingCompletion;
static bool discoveryPending;
static bool refreshScheduled;

static void finishDiscovery(bool refresh)
{
	if (!discoveryPending)
		return;

	dispatch_block_t scan = pendingRefresh;
	dispatch_block_t completion = pendingCompletion;
	pendingRefresh = NULL;
	pendingCompletion = NULL;
	discoveryPending = false;

	if (scan) {
		if (refresh)
			scan();
		Block_release(scan);
	}
	if (completion) {
		// A refresh can enqueue connection notifications. Deliver them before completion.
		dispatch_async(dispatch_get_main_queue(), completion);
		Block_release(completion);
	}
}

void GCStartHIDWirelessDiscovery(dispatch_block_t refresh, dispatch_block_t completion)
{
	dispatch_async(dispatch_get_main_queue(), ^{
		if (pendingRefresh)
			Block_release(pendingRefresh);
		if (pendingCompletion)
			Block_release(pendingCompletion);
		pendingRefresh = refresh ? Block_copy(refresh) : NULL;
		pendingCompletion = completion ? Block_copy(completion) : NULL;
		discoveryPending = true;

		if (!refreshScheduled) {
			refreshScheduled = true;
			dispatch_async(dispatch_get_main_queue(), ^{
				refreshScheduled = false;
				finishDiscovery(true);
			});
		}
	});
}

void GCCancelHIDWirelessDiscovery(void)
{
	dispatch_async(dispatch_get_main_queue(), ^{
		finishDiscovery(false);
	});
}
#endif
