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

#ifndef __AEPrivate_H__
#define __AEPrivate_H__

// Not part of the public headers: what the event manager above the Apple Event Manager (HIToolbox) needs to
// hand received Apple events out as high-level events.

#include <AE/AEDataModel.h>

#ifdef __cplusplus
extern "C" {
#endif

// While queueing is on, an Apple event that is received from another process is kept instead of being dispatched as soon as it arrives; the event loop then processes it with
// AEProcessAppleEvent(). `notify` is called, on any thread, when an event was queued. Turning queueing off
// dispatches what is queued.
void _AESetEventQueueing(Boolean enable, void (*notify)(void));

// Marks the first queued event that was not handed out yet as handed out, and returns its class and ID.
// false when there is none.
Boolean _AEClaimQueuedEvent(AEEventClass* eventClass, AEEventID* eventID);

// Dispatches the first queued event of the class and ID that was handed out and sends its reply.
// noOutstandingHLE when there is none; otherwise the result of the handler (errAEEventNotHandled for none).
OSErr _AEProcessQueuedEvent(AEEventClass eventClass, AEEventID eventID);

// Hands the event to this process as if another process had sent it: it is queued for the event loop while events are
// queued (_AESetEventQueueing), and otherwise its handler runs at once. Nobody waits for an answer.
OSStatus _AEReceiveEvent(const AppleEvent* event);

__attribute__((visibility("hidden"))) OSStatus _AEUnflattenDescWithSize(const void* buffer, size_t size, AEDesc* result);

// Removes every attribute with the keyword from the event. Within AE only.
__attribute__((visibility("hidden"))) void _AEDeleteAttribute(AppleEvent* event, AEKeyword keyword);

#ifdef __cplusplus
}
#endif

#endif
