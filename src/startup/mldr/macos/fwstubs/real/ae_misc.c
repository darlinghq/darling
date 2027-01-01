// SPDX-License-Identifier: GPL-3.0-only
// Two small real parts of the stub library AE that the event part of HIToolbox binds to:
// _MixedModeCallable(proc): the pointer itself (no mixed mode hook is installed, and NULL stays NULL), as the header says.
// _AEProcessQueuedEvent(class, id): no event is ever queued here, and Darling's AEPrivate.h says noOutstandingHLE (-608) when there is none.
typedef short OSErr; typedef unsigned int u32;
__attribute__((visibility("default"))) void *_MixedModeCallable(void *proc) { return proc; }
__attribute__((visibility("default"))) OSErr _AEProcessQueuedEvent(u32 eventClass, u32 eventID) { (void)eventClass; (void)eventID; return -608; }
