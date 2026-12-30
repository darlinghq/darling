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

// Apple event handler tables and delivery between processes.
//
// A process that installs an event handler can receive events: it opens an anonymous XPC listener
// and announces its endpoint (with its pid and bundle identifier) to launchservicesd, which keeps
// the directory of receivers. AESendMessage asks launchservicesd for the target's endpoint,
// connects to it directly and sends the flattened event. The receiver runs the handler on the
// main run loop, as Apple event handlers expect, and returns the flattened reply.
//
// A program that fetches its events with the classic Event Manager (WaitNextEvent) takes them one at a
// time, as high-level events, and passes each to AEProcessAppleEvent. For it the received events are queued
// (see AEPrivate.h) instead of being dispatched as soon as they arrive.
//
// Code without XPC (the ppc slice, see LSDMachProtocol.h) speaks the same protocol over plain Mach
// messages: the process checks in with a send right to an event port, served by a CFMachPort on the main
// run loop, and AESendMessage sends the event to the port the lookup answers with.

#include <AE/AE.h>
#include <AE/AEPrivate.h>
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MixedModeCallable.h>
#include <CoreFoundation/CoreFoundation.h>
#include <mach/mach.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../LaunchServices/LSDProtocol.h"
#include "../LaunchServices/LSDMachProtocol.h"
#if !LSD_USE_MACH_TRANSPORT
#include <dispatch/dispatch.h>
#include <xpc/xpc.h>
#include <xpc/private.h>
#endif

typedef struct AEHandlerEntry {
	AEEventClass eventClass;
	AEEventID eventID;
	AEEventHandlerUPP handler;
	SRefCon refcon;
	Boolean system;
} AEHandlerEntry;

static pthread_mutex_t g_handlerLock = PTHREAD_MUTEX_INITIALIZER;
static AEHandlerEntry* g_handlers;
static size_t g_handlerCount, g_handlerCapacity;

static void startReceiver(void);

static AEHandlerEntry* findExact(AEEventClass eventClass, AEEventID eventID, Boolean system)
{
	for (size_t i = 0; i < g_handlerCount; i++) {
		AEHandlerEntry* e = &g_handlers[i];
		if (e->eventClass == eventClass && e->eventID == eventID && e->system == system)
			return e;
	}
	return NULL;
}

OSErr AEInstallEventHandler(AEEventClass theAEEventClass, AEEventID theAEEventID, AEEventHandlerUPP handler,
	SRefCon handlerRefcon, Boolean isSysHandler)
{
	if (handler == NULL)
		return paramErr;

	pthread_mutex_lock(&g_handlerLock);
	AEHandlerEntry* entry = findExact(theAEEventClass, theAEEventID, isSysHandler);
	if (entry == NULL) {
		if (g_handlerCount == g_handlerCapacity) {
			size_t capacity = g_handlerCapacity ? g_handlerCapacity * 2 : 8;
			AEHandlerEntry* grown = realloc(g_handlers, capacity * sizeof(*grown));
			if (grown == NULL) {
				pthread_mutex_unlock(&g_handlerLock);
				return memFullErr;
			}
			g_handlers = grown;
			g_handlerCapacity = capacity;
		}
		entry = &g_handlers[g_handlerCount++];
		entry->eventClass = theAEEventClass;
		entry->eventID = theAEEventID;
		entry->system = isSysHandler;
	}
	entry->handler = handler;
	entry->refcon = handlerRefcon;
	pthread_mutex_unlock(&g_handlerLock);

	startReceiver();
	return noErr;
}

OSErr AERemoveEventHandler(AEEventClass theAEEventClass, AEEventID theAEEventID, AEEventHandlerUPP handler, Boolean isSysHandler)
{
	OSErr err = errAEHandlerNotFound;
	pthread_mutex_lock(&g_handlerLock);
	AEHandlerEntry* entry = findExact(theAEEventClass, theAEEventID, isSysHandler);
	// QUIRK: as for special handlers, a handler that is not the installed one is not removed and the call
	// succeeds (Mojave 10.14.4 i386, tier 2). Test: test_dispatch in tests/src/ae_event_dispatch.c
	if (entry != NULL) {
		if (handler == NULL || entry->handler == handler)
			*entry = g_handlers[--g_handlerCount];
		err = noErr;
	}
	pthread_mutex_unlock(&g_handlerLock);
	return err;
}

OSErr AEGetEventHandler(AEEventClass theAEEventClass, AEEventID theAEEventID, AEEventHandlerUPP* handler,
	SRefCon* handlerRefcon, Boolean isSysHandler)
{
	OSErr err = errAEHandlerNotFound;
	pthread_mutex_lock(&g_handlerLock);
	AEHandlerEntry* entry = findExact(theAEEventClass, theAEEventID, isSysHandler);
	if (entry != NULL) {
		if (handler)
			*handler = entry->handler;
		if (handlerRefcon)
			*handlerRefcon = entry->refcon;
		err = noErr;
	}
	pthread_mutex_unlock(&g_handlerLock);
	return err;
}

// --- Special handlers ---

typedef struct AESpecialEntry {
	AEKeyword functionClass;
	AEEventHandlerUPP handler;
	Boolean system;
} AESpecialEntry;

static AESpecialEntry* g_special;
static size_t g_specialCount, g_specialCapacity;

static AESpecialEntry* findSpecial(AEKeyword functionClass, Boolean system)
{
	for (size_t i = 0; i < g_specialCount; i++) {
		if (g_special[i].functionClass == functionClass && g_special[i].system == system)
			return &g_special[i];
	}
	return NULL;
}

OSErr AEInstallSpecialHandler(AEKeyword functionClass, AEEventHandlerUPP handler, Boolean isSysHandler)
{
	if (handler == NULL)
		return paramErr;

	pthread_mutex_lock(&g_handlerLock);
	AESpecialEntry* entry = findSpecial(functionClass, isSysHandler);
	if (entry == NULL) {
		if (g_specialCount == g_specialCapacity) {
			size_t capacity = g_specialCapacity ? g_specialCapacity * 2 : 4;
			AESpecialEntry* grown = realloc(g_special, capacity * sizeof(*grown));
			if (grown == NULL) {
				pthread_mutex_unlock(&g_handlerLock);
				return memFullErr;
			}
			g_special = grown;
			g_specialCapacity = capacity;
		}
		entry = &g_special[g_specialCount++];
		entry->functionClass = functionClass;
		entry->system = isSysHandler;
	}
	entry->handler = handler;
	pthread_mutex_unlock(&g_handlerLock);
	return noErr;
}

OSErr AERemoveSpecialHandler(AEKeyword functionClass, AEEventHandlerUPP handler, Boolean isSysHandler)
{
	OSErr err = errAEHandlerNotFound;
	pthread_mutex_lock(&g_handlerLock);
	AESpecialEntry* entry = findSpecial(functionClass, isSysHandler);
	// QUIRK: a handler that is not the installed one is not removed, and the call still succeeds; NULL
	// identifies the entry by its class alone. Not documented (the reference calls the handler a safeguard).
	// Evidence: black-box observation on Mojave 10.14.4 i386 (tier 2, AERemoveSpecialHandler with another
	// handler returned noErr and AEGetSpecialHandler still found the entry).
	// Test: test_special_handlers in tests/src/ae_event_dispatch.c
	if (entry != NULL) {
		if (handler == NULL || entry->handler == handler)
			*entry = g_special[--g_specialCount];
		err = noErr;
	}
	pthread_mutex_unlock(&g_handlerLock);
	return err;
}

OSErr AEGetSpecialHandler(AEKeyword functionClass, AEEventHandlerUPP* handler, Boolean isSysHandler)
{
	OSErr err = errAEHandlerNotFound;
	pthread_mutex_lock(&g_handlerLock);
	AESpecialEntry* entry = findSpecial(functionClass, isSysHandler);
	if (entry != NULL) {
		if (handler)
			*handler = entry->handler;
		err = noErr;
	}
	if (err != noErr && handler)
		*handler = NULL;
	pthread_mutex_unlock(&g_handlerLock);
	return err;
}

// --- Dispatch ---

// Runs the handler of one dispatch table entry; the entry is copied out so that the handler may change the
// tables.
static OSErr callSpecial(AEKeyword functionClass, Boolean system, const AppleEvent* event, AppleEvent* reply)
{
	AEEventHandlerUPP handler = NULL;
	pthread_mutex_lock(&g_handlerLock);
	AESpecialEntry* entry = findSpecial(functionClass, system);
	if (entry != NULL)
		handler = entry->handler;
	pthread_mutex_unlock(&g_handlerLock);
	return handler ? _MixedModeCallableProc(handler)(event, reply, 0) : errAEEventNotHandled;
}

// Calls the one entry of a dispatch table that matches the event best: the exact class and ID, then the class
// with any ID, any class with the ID, any class and ID.
// QUIRK: the entries after the best one are not tried when its handler answers errAEEventNotHandled: that
// answer goes on to the next dispatch table only. Not documented (the reference suggests wildcard handlers
// answer it to pass events on). Evidence: black-box observation on Mojave 10.14.4 i386 (tier 2: an exact entry
// answering errAEEventNotHandled left the class and wildcard entries uncalled).
// Test: test_dispatch in tests/src/ae_event_dispatch.c
static OSErr callTable(Boolean system, AEEventClass eventClass, AEEventID eventID, const AppleEvent* event, AppleEvent* reply)
{
	static const struct { Boolean anyClass, anyID; } order[] = { { false, false }, { false, true }, { true, false }, { true, true } };

	for (size_t o = 0; o < 4; o++) {
		AEHandlerEntry entry;
		pthread_mutex_lock(&g_handlerLock);
		AEHandlerEntry* found = findExact(order[o].anyClass ? typeWildCard : eventClass,
			order[o].anyID ? typeWildCard : eventID, system);
		Boolean have = found != NULL;
		if (have)
			entry = *found;
		pthread_mutex_unlock(&g_handlerLock);
		if (have)
			return _MixedModeCallableProc(entry.handler)(event, reply, entry.refcon);
	}
	return errAEEventNotHandled;
}

// Runs the handler for an event in the calling thread, in the order of the dispatch tables: the
// application's pre-dispatch handler, its event handlers, then the same two of the system tables. The
// reply, if any, is filled in by the handler.
static OSErr dispatchEvent(const AppleEvent* event, AppleEvent* reply)
{
	AEEventClass eventClass = 0;
	AEEventID eventID = 0;
	DescType type;
	Size size;
	if (AEGetAttributePtr(event, keyEventClassAttr, typeType, &type, &eventClass, sizeof(eventClass), &size) != noErr ||
		AEGetAttributePtr(event, keyEventIDAttr, typeType, &type, &eventID, sizeof(eventID), &size) != noErr)
		return errAENotAppleEvent;

	for (int system = 0; system < 2; system++) {
		OSErr err = callSpecial(keyPreDispatch, system, event, reply);
		if (err != errAEEventNotHandled)
			return err;
		err = callTable(system, eventClass, eventID, event, reply);
		if (err != errAEEventNotHandled)
			return err;
	}
	return errAEEventNotHandled;
}

// --- The sender of an event ---

// Names the sender in an event (or reply) that came in. What the event holds itself was written by the sender and is
// never kept; with no token (NULL) the event names no sender.
static void setSender(AppleEvent* event, const audit_token_t* token)
{
	_AEDeleteAttribute(event, keySenderPIDAttr);
	_AEDeleteAttribute(event, keySenderAuditTokenAttr);
	if (token == NULL)
		return;
	UInt32 pid = token->val[5];
	AEPutAttributePtr(event, keySenderPIDAttr, typeUInt32, &pid, sizeof(pid));
	AEPutAttributePtr(event, keySenderAuditTokenAttr, typeAuditToken, token, sizeof(*token));
}

// --- The current event and events being handled ---

typedef struct AEAnswerTarget {
	mach_port_t port;
#if !LSD_USE_MACH_TRANSPORT
	xpc_object_t message;
#endif
} AEAnswerTarget;

static void finishAnswer(AEAnswerTarget target, OSErr err, AppleEvent* replyEvent);

// An event from the time its handlers start to the time its reply is sent; suspending it delays the latter.
typedef struct AETransaction {
	struct AETransaction* next;
	AppleEvent event;
	AppleEvent reply;
	AEAnswerTarget target;
	Boolean fromSelf;    // sent by this process
	Boolean replyTaken;  // the reply descriptor was handed to the sender, who disposes it
	Boolean running;     // the first dispatch has not returned
	Boolean suspended;
	Boolean resuming;    // AEResumeTheCurrentEvent is at work
	Boolean wasSuspended;
} AETransaction;

static AETransaction* g_transactions;  // under g_handlerLock

static pthread_key_t g_currentKey;

static void createCurrentKey(void)
{
	pthread_key_create(&g_currentKey, free);
}

// The calling thread's current event; a null descriptor when it has none
static AppleEvent* currentEvent(void)
{
	static pthread_once_t once = PTHREAD_ONCE_INIT;
	pthread_once(&once, createCurrentKey);
	AppleEvent* current = pthread_getspecific(g_currentKey);
	if (current == NULL) {
		current = malloc(sizeof(*current));
		if (current != NULL) {
			AEInitializeDesc(current);
			pthread_setspecific(g_currentKey, current);
		}
	}
	return current;
}

// Called with g_handlerLock held
static AETransaction* findTransaction(const AppleEvent* event)
{
	for (AETransaction* t = g_transactions; t != NULL; t = t->next) {
		if (t->event.dataHandle == event->dataHandle)
			return t;
	}
	return NULL;
}

// Called with g_handlerLock held
static void unlinkTransaction(AETransaction* transaction)
{
	for (AETransaction** p = &g_transactions; *p != NULL; p = &(*p)->next) {
		if (*p == transaction) {
			*p = transaction->next;
			return;
		}
	}
}

// Runs the handler (the dispatch tables when it is kAEUseStandardDispatch) with the event of the transaction as the
// current event.
static OSErr dispatchTransaction(AETransaction* t, AEEventHandlerUPP handler, SRefCon refcon)
{
	AppleEvent* current = currentEvent();
	AppleEvent previous;
	if (current == NULL)
		return memFullErr;
	previous = *current;
	*current = t->event;
	OSErr err = handler == (AEEventHandlerUPP)(uintptr_t) kAEUseStandardDispatch
		? dispatchEvent(&t->event, &t->reply) : _MixedModeCallableProc(handler)(&t->event, &t->reply, refcon);
	*current = previous;
	return err;
}

// Sends the reply and lets go of the transaction, which is not in the list any more
static void finishTransaction(AETransaction* t, OSErr err)
{
	// An event that this process sent to itself has the handler's error as the result of the send, unless the
	// send has returned already
	if (err != noErr && (!t->fromSelf || t->wasSuspended)) {
		SInt32 number = err;
		AEPutParamPtr(&t->reply, keyErrorNumber, typeSInt32, &number, sizeof(number));
	}
	finishAnswer(t->target, err, &t->reply);
	AEDisposeDesc(&t->event);
	if (!t->replyTaken)
		AEDisposeDesc(&t->reply);
	free(t);
}

// Takes over the event and the answer target. replyOut, if any, receives the reply event.
static OSErr runTransaction(AppleEvent* event, AEAnswerTarget target, Boolean fromSelf, AppleEvent* replyOut)
{
	AETransaction* t = calloc(1, sizeof(*t));
	OSErr err = memFullErr;
	if (t != NULL) {
		AEInitializeDesc(&t->reply);
		err = AECreateAppleEvent(kCoreEventClass, kAEAnswer, NULL, kAutoGenerateReturnID, kAnyTransactionID, &t->reply);
	}
	if (err != noErr) {
		AppleEvent noReply;
		AEInitializeDesc(&noReply);
		finishAnswer(target, err, &noReply);
		AEDisposeDesc(event);
		free(t);
		return err;
	}
	t->event = *event;
	AEInitializeDesc(event);
	t->target = target;
	t->fromSelf = fromSelf;
	t->running = true;
	t->replyTaken = replyOut != NULL;

	pthread_mutex_lock(&g_handlerLock);
	t->next = g_transactions;
	g_transactions = t;
	pthread_mutex_unlock(&g_handlerLock);

	err = dispatchTransaction(t, (AEEventHandlerUPP)(uintptr_t) kAEUseStandardDispatch, 0);
	if (replyOut)
		*replyOut = t->reply;

	pthread_mutex_lock(&g_handlerLock);
	t->running = false;
	Boolean pending = t->suspended || t->resuming;
	if (!pending)
		unlinkTransaction(t);
	pthread_mutex_unlock(&g_handlerLock);

	if (!pending)
		finishTransaction(t, err);
	// A send of a process to itself does not wait for a suspended event
	else if (fromSelf)
		err = errAETimeout;
	return err;
}

// Runs the handler of an event that another process sent, or that is treated so
static OSErr processEvent(AppleEvent* event, AEAnswerTarget target)
{
	return runTransaction(event, target, false, NULL);
}

static OSStatus sendToSelf(const AppleEvent* event, AppleEvent* reply)
{
	AppleEvent copy;
	AEInitializeDesc(&copy);
	OSErr err = AEDuplicateDesc(event, &copy);
	if (err != noErr)
		return err;
	audit_token_t token;
	mach_msg_type_number_t count = TASK_AUDIT_TOKEN_COUNT;
	kern_return_t kr = task_info(mach_task_self(), TASK_AUDIT_TOKEN, (task_info_t) &token, &count);
	setSender(&copy, kr == KERN_SUCCESS ? &token : NULL);
	return runTransaction(&copy, (AEAnswerTarget) { 0 }, true, reply);
}

OSErr AEGetTheCurrentEvent(AppleEvent* theAppleEvent)
{
	if (theAppleEvent == NULL)
		return paramErr;
	AppleEvent* current = currentEvent();
	if (current == NULL)
		return memFullErr;
	*theAppleEvent = *current;
	return noErr;
}

OSErr AESetTheCurrentEvent(const AppleEvent* theAppleEvent)
{
	if (theAppleEvent == NULL)
		return paramErr;
	AppleEvent* current = currentEvent();
	if (current == NULL)
		return memFullErr;
	*current = *theAppleEvent;
	return noErr;
}

OSErr AESuspendTheCurrentEvent(const AppleEvent* theAppleEvent)
{
	if (theAppleEvent == NULL)
		return paramErr;
	AppleEvent* current = currentEvent();
	// An event that is not the current one is left alone
	if (current == NULL || theAppleEvent->dataHandle == NULL || current->dataHandle != theAppleEvent->dataHandle)
		return noErr;

	pthread_mutex_lock(&g_handlerLock);
	AETransaction* t = findTransaction(theAppleEvent);
	if (t != NULL) {
		t->suspended = true;
		t->wasSuspended = true;
	}
	pthread_mutex_unlock(&g_handlerLock);
	return noErr;
}

// The event is identified by the data storage of the caller's copy of it; the reply needs no identification.
// errAENotAppleEvent for an event that is not suspended.
OSErr AEResumeTheCurrentEvent(const AppleEvent* theAppleEvent, const AppleEvent* reply, AEEventHandlerUPP dispatcher,
	SRefCon handlerRefcon)
{
	if (theAppleEvent == NULL)
		return paramErr;

	pthread_mutex_lock(&g_handlerLock);
	AETransaction* t = findTransaction(theAppleEvent);
	if (t == NULL || !t->suspended || t->resuming) {
		pthread_mutex_unlock(&g_handlerLock);
		return errAENotAppleEvent;
	}
	t->suspended = false;
	t->resuming = true;
	pthread_mutex_unlock(&g_handlerLock);

	OSErr err = noErr;
	if (dispatcher != (AEEventHandlerUPP)(uintptr_t) kAENoDispatch)
		err = dispatchTransaction(t, dispatcher, handlerRefcon);

	pthread_mutex_lock(&g_handlerLock);
	t->resuming = false;
	// the handler may have suspended the event again, or the first dispatch may still be running
	Boolean pending = t->suspended || t->running;
	if (!pending)
		unlinkTransaction(t);
	pthread_mutex_unlock(&g_handlerLock);

	if (!pending)
		finishTransaction(t, err);
	return err == errAEEventNotHandled ? errAEHandlerNotFound : err;
}

// --- User interaction ---

static AEInteractAllowed g_interactionAllowed = kAEInteractWithLocal;

OSErr AESetInteractionAllowed(AEInteractAllowed level)
{
	if (level < kAEInteractWithSelf || level > kAEInteractWithAll)
		return paramErr;
	g_interactionAllowed = level;
	return noErr;
}

OSErr AEGetInteractionAllowed(AEInteractAllowed* level)
{
	if (level == NULL)
		return paramErr;
	*level = g_interactionAllowed;
	return noErr;
}

// The application needs no notification or wait to come forward, so the call only applies the interaction levels:
// the one the sender of the current event asked for, then the one the application allows. All other senders are
// processes on this computer.
OSErr AEInteractWithUser(SInt32 timeOutInTicks, struct NMRec* nmReqPtr, AEIdleUPP idleProc)
{
	AppleEvent* current = currentEvent();
	if (current == NULL || current->dataHandle == NULL)
		return noErr;

	SInt32 level = 0;
	DescType type;
	Size size;
	if (AEGetAttributePtr(current, keyInteractLevelAttr, typeSInt32, &type, &level, sizeof(level), &size) == noErr &&
		(level & (kAENeverInteract | kAECanInteract | kAEAlwaysInteract)) == kAENeverInteract)
		return errAENoUserInteraction;

	pthread_mutex_lock(&g_handlerLock);
	AETransaction* t = findTransaction(current);
	Boolean fromSelf = t != NULL && t->fromSelf;
	pthread_mutex_unlock(&g_handlerLock);

	return !fromSelf && g_interactionAllowed == kAEInteractWithSelf ? errAENoUserInteraction : noErr;
}

// --- Other ---

// The reply of a sender cannot be told to wait longer: the call succeeds and the sender's timeout stays.
OSErr AEResetTimer(const AppleEvent* reply)
{
	return reply == NULL ? paramErr : noErr;
}

OSErr AEManagerInfo(AEKeyword keyword, long* result)
{
	if (result == NULL)
		return paramErr;
	switch (keyword) {
		case keyAERecorderCount:
			*result = 0; // there is no recording
			return noErr;
		case keyAEVersion:
			*result = 0x01018000; // version 1.0.1, final, in the format of a 'vers' resource
			return noErr;
		default:
			return paramErr;
	}
}

// --- Connection to launchservicesd ---

#if LSD_USE_MACH_TRANSPORT

static CFMutableDictionaryRef createRequest(const char* op)
{
	CFMutableDictionaryRef request = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	lsdMachSetString(request, LSD_KEY_OP, op);
	return request;
}

static CFDictionaryRef lsdRequest(CFDictionaryRef request, int64_t timeoutMs, mach_port_t port,
	mach_msg_type_name_t disposition, mach_port_t* outPort)
{
	return lsdMachCall(lsdMachServicePort(), LSD_MACH_MSGID_REQUEST, request, port, disposition, timeoutMs, outPort);
}

#else

static xpc_connection_t lsdConnection(void)
{
	static dispatch_once_t once;
	static xpc_connection_t connection;
	dispatch_once(&once, ^{
		const char* name = getenv(LSD_SERVICE_NAME_OVERRIDE_ENV);
		// Privileged: any process can register the name in its own session, but not in the system's
		connection = xpc_connection_create_mach_service(name ? name : LSD_SERVICE_NAME,
			dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), name ? 0 : XPC_CONNECTION_MACH_SERVICE_PRIVILEGED);
		if (connection == NULL)
			return;
		xpc_connection_set_event_handler(connection, ^(xpc_object_t event) {
			// Errors need no action: the next request fails by itself, and a request after
			// an interruption reconnects.
		});
		xpc_connection_resume(connection);
	});
	return connection;
}

static xpc_object_t lsdRequest(xpc_object_t request, int64_t timeoutMs)
{
	xpc_connection_t connection = lsdConnection();
	if (connection == NULL)
		return NULL;

	__block xpc_object_t answer = NULL;
	dispatch_semaphore_t done = dispatch_semaphore_create(0);
	xpc_connection_send_message_with_reply(connection, request, dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0),
		^(xpc_object_t reply) {
			if (xpc_get_type(reply) == XPC_TYPE_DICTIONARY)
				answer = xpc_retain(reply);
			dispatch_semaphore_signal(done);
		});
	if (dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, timeoutMs * NSEC_PER_MSEC)) != 0) {
		// The reply block may still run later: leave `answer` alone.
		return NULL;
	}
	dispatch_release(done);
	return answer;
}

static Boolean isProcessToken(const audit_token_t* token)
{
	return (pid_t) token->val[5] > 0;
}

// Finds who sent the event (or reply) in a message; false when that is not known. The message's Mach trailer, which the
// sender cannot write, names the process that sent the message. That is the sender of the event too, unless the message
// has LSD_KEY_AUDIT_TOKEN: then it claims to pass on an event of another process. Only launchservicesd is believed about
// that: the trailer has to be equal to that of launchservicesd's last reply to this process, which came over a
// privileged connection to its service name (and not over one to a name from the environment).
static Boolean copySender(xpc_object_t message, audit_token_t* token)
{
	xpc_dictionary_get_audit_token(message, token);
	if (xpc_dictionary_get_value(message, LSD_KEY_AUDIT_TOKEN) == NULL)
		return isProcessToken(token);

	xpc_connection_t connection = lsdConnection();
	audit_token_t server;
	if (connection == NULL || getenv(LSD_SERVICE_NAME_OVERRIDE_ENV) != NULL)
		return false;
	xpc_connection_get_audit_token(connection, &server);
	if (!isProcessToken(&server) || memcmp(token, &server, sizeof(server)) != 0)
		return false;

	size_t length = 0;
	const void* original = xpc_dictionary_get_data(message, LSD_KEY_AUDIT_TOKEN, &length);
	if (original == NULL || length != sizeof(*token))
		return false;
	memcpy(token, original, sizeof(*token));
	return isProcessToken(token);
}

#endif

// --- Receiving ---

static mach_port_t g_eventPort;

// Sends the answer of an event: the reply event and its error, to whoever sent it, and lets go of the target
static OSStatus answerMachMessage(mach_port_t target, OSErr err, const AppleEvent* replyEvent)
{
	if (target == MACH_PORT_NULL)
		return errAEReplyNotValid;

	CFMutableDictionaryRef answer = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	lsdMachSetInt64(answer, LSD_KEY_ERR, err);
	Size size = 0;
	AEFlattenDesc(replyEvent, NULL, 0, &size);
	if (size > 0) {
		void* flat = malloc(size);
		if (flat != NULL) {
			if (AEFlattenDesc(replyEvent, flat, size, &size) == noErr)
				lsdMachSetData(answer, LSD_KEY_REPLY, flat, size);
			free(flat);
		}
	}
	kern_return_t sent = lsdMachReply(target, LSD_MACH_MSGID_EVENT, answer, MACH_PORT_NULL, 0);
	CFRelease(answer);
	return sent == KERN_SUCCESS ? noErr : errAEReplyNotValid;
}

#if !LSD_USE_MACH_TRANSPORT

static xpc_connection_t g_listener;

// Sends the answer of an event that came in a message: the reply event and its error, to whoever sent it
static void answerMessage(xpc_object_t message, OSErr err, AppleEvent* replyEvent)
{
	xpc_object_t reply = xpc_dictionary_create_reply(message);
	if (reply == NULL)
		return;

	xpc_dictionary_set_int64(reply, LSD_KEY_ERR, err);
	Size size = 0;
	AEFlattenDesc(replyEvent, NULL, 0, &size);
	if (size > 0) {
		void* flat = malloc(size);
		if (flat != NULL) {
			if (AEFlattenDesc(replyEvent, flat, size, &size) == noErr)
				xpc_dictionary_set_data(reply, LSD_KEY_REPLY, flat, size);
			free(flat);
		}
	}
	xpc_connection_send_message(xpc_dictionary_get_remote_connection(message), reply);
	xpc_release(reply);
}

#endif

static void finishAnswer(AEAnswerTarget target, OSErr err, AppleEvent* replyEvent)
{
	if (target.port != MACH_PORT_NULL)
		answerMachMessage(target.port, err, replyEvent);
#if !LSD_USE_MACH_TRANSPORT
	if (target.message != NULL) {
		answerMessage(target.message, err, replyEvent);
		xpc_release(target.message);
	}
#endif
}

// --- Events that wait for a classic event loop ---

typedef struct QueuedEvent {
	struct QueuedEvent* next;
	AppleEvent event;
	AEAnswerTarget message;  // whom to answer once the event is processed; none when nobody waits
	AEEventClass eventClass;
	AEEventID eventID;
	Boolean claimed;         // the event loop has been told about it
} QueuedEvent;

static QueuedEvent* g_queue;
static Boolean g_queueing;
static void (*g_queueNotify)(void);

static Boolean eventClassAndID(const AppleEvent* event, AEEventClass* eventClass, AEEventID* eventID)
{
	DescType type;
	Size size;
	return AEGetAttributePtr(event, keyEventClassAttr, typeType, &type, eventClass, sizeof(*eventClass), &size) == noErr &&
		AEGetAttributePtr(event, keyEventIDAttr, typeType, &type, eventID, sizeof(*eventID), &size) == noErr;
}

// Takes over the event and the message (both may be consumed) when events are queued
static Boolean enqueueEvent(AppleEvent* event, AEAnswerTarget message)
{
	pthread_mutex_lock(&g_handlerLock);
	Boolean queueing = g_queueing;
	void (*notify)(void) = g_queueNotify;
	QueuedEvent* entry = NULL;
	if (queueing) {
		entry = calloc(1, sizeof(*entry));
		if (entry != NULL && !eventClassAndID(event, &entry->eventClass, &entry->eventID)) {
			free(entry);
			entry = NULL;
		}
	}
	if (entry != NULL) {
		entry->event = *event;
		entry->message = message;
		QueuedEvent** tail = &g_queue;
		while (*tail)
			tail = &(*tail)->next;
		*tail = entry;
	}
	pthread_mutex_unlock(&g_handlerLock);

	if (entry == NULL)
		return false;
	if (notify)
		notify();
	return true;
}

// Runs or queues a flattened event that came in from the sender (NULL: not known); takes over the answer target
static void handleIncomingEvent(const void* data, size_t length, const audit_token_t* sender, AEAnswerTarget target)
{
	AppleEvent event;
	AEInitializeDesc(&event);
	OSErr err = data ? (OSErr) _AEUnflattenDescWithSize(data, length, &event) : errAECorruptData;
	if (err != noErr) {
		AppleEvent noReply;
		AEInitializeDesc(&noReply);
		finishAnswer(target, err, &noReply);
		AEDisposeDesc(&event);
		return;
	}
	setSender(&event, sender);
	_AEDeleteAttribute(&event, keyReplyPortAttr);
	if (!enqueueEvent(&event, target))
		processEvent(&event, target);
}

// An event that this process hands to itself as if another process had sent it: it waits for the event loop while
// events are queued (the quit request of the window system of a classic program is such an event) and runs its handler
// otherwise. Nobody waits for an answer. (AESendMessage to the own process runs the handler directly instead.)
OSStatus _AEReceiveEvent(const AppleEvent* event)
{
	AppleEvent copy;

	if (event == NULL)
		return paramErr;
	AEInitializeDesc(&copy);
	OSErr err = AEDuplicateDesc(event, &copy);
	if (err != noErr)
		return err;
	if (enqueueEvent(&copy, (AEAnswerTarget) { 0 }))
		return noErr;
	return processEvent(&copy, (AEAnswerTarget) { 0 });
}

#if !LSD_USE_MACH_TRANSPORT
static void handleIncoming(xpc_object_t message)
{
	size_t length = 0;
	const void* data = xpc_dictionary_get_data(message, LSD_KEY_EVENT, &length);
	audit_token_t sender;
	Boolean known = copySender(message, &sender);
	handleIncomingEvent(data, length, known ? &sender : NULL, (AEAnswerTarget) { .message = xpc_retain(message) });
}
#endif

void _AESetEventQueueing(Boolean enable, void (*notify)(void))
{
	QueuedEvent* released = NULL;
	pthread_mutex_lock(&g_handlerLock);
	g_queueing = enable;
	g_queueNotify = enable ? notify : NULL;
	if (!enable) {
		released = g_queue;
		g_queue = NULL;
	}
	pthread_mutex_unlock(&g_handlerLock);

	// Events that were waiting when the queueing ended are processed at once
	while (released) {
		QueuedEvent* entry = released;
		released = entry->next;
		processEvent(&entry->event, entry->message);
		free(entry);
	}
}

Boolean _AEClaimQueuedEvent(AEEventClass* eventClass, AEEventID* eventID)
{
	Boolean found = false;
	pthread_mutex_lock(&g_handlerLock);
	for (QueuedEvent* entry = g_queue; entry; entry = entry->next) {
		if (!entry->claimed) {
			entry->claimed = true;
			*eventClass = entry->eventClass;
			*eventID = entry->eventID;
			found = true;
			break;
		}
	}
	pthread_mutex_unlock(&g_handlerLock);
	return found;
}

OSErr _AEProcessQueuedEvent(AEEventClass eventClass, AEEventID eventID)
{
	QueuedEvent* entry = NULL;
	pthread_mutex_lock(&g_handlerLock);
	for (QueuedEvent** p = &g_queue; *p; p = &(*p)->next) {
		if ((*p)->claimed && (*p)->eventClass == eventClass && (*p)->eventID == eventID) {
			entry = *p;
			*p = entry->next;
			break;
		}
	}
	pthread_mutex_unlock(&g_handlerLock);
	if (entry == NULL)
		return noOutstandingHLE;

	OSErr err = processEvent(&entry->event, entry->message);
	free(entry);
	return err;
}

#if LSD_USE_MACH_TRANSPORT

static void announceToLaunchServices(void)
{
	CFMutableDictionaryRef request = createRequest(LSD_OP_AE_CHECKIN);
	lsdMachSetInt64(request, LSD_KEY_PID, getpid());
	CFBundleRef main = CFBundleGetMainBundle();
	CFStringRef identifier = main ? CFBundleGetIdentifier(main) : NULL;
	char buffer[512];
	if (identifier && CFStringGetCString(identifier, buffer, sizeof(buffer), kCFStringEncodingUTF8))
		lsdMachSetString(request, LSD_KEY_BUNDLE_ID, buffer);
	CFDictionaryRef reply = lsdRequest(request, 10000, g_eventPort, MACH_MSG_TYPE_MAKE_SEND, NULL);
	CFRelease(request);
	if (reply)
		CFRelease(reply);
}

static void* announceThread(void* arg)
{
	announceToLaunchServices();
	return NULL;
}

#endif

static OSStatus decodeMachEvent(mach_msg_header_t* header, AppleEvent* event)
{
	CFDictionaryRef dictionary = NULL;
	mach_port_t extra = MACH_PORT_NULL;
	// GUESS: Use the corrupt-data result for a message that cannot carry an event.
	if (header->msgh_id != LSD_MACH_MSGID_EVENT || !lsdMachParse(header, &dictionary, &extra))
		return errAECorruptData;
	CFDataRef data = lsdMachGetData(dictionary, LSD_KEY_EVENT);
	OSStatus status = data ? _AEUnflattenDescWithSize(CFDataGetBytePtr(data), CFDataGetLength(data), event)
		: errAECorruptData;
	CFRelease(dictionary);
	if (status == noErr) {
		AEEventClass eventClass;
		AEEventID eventID;
		if (event->descriptorType != typeAppleEvent || !eventClassAndID(event, &eventClass, &eventID)) {
			AEDisposeDesc(event);
			return errAENotAppleEvent;
		}
		setSender(event, NULL);
		_AEDeleteAttribute(event, keyReplyPortAttr);
		if (extra != MACH_PORT_NULL)
			mach_port_deallocate(mach_task_self(), extra);
	}
	return status;
}

OSStatus AEDecodeMessage(mach_msg_header_t* header, AppleEvent* event, AppleEvent* reply)
{
	if (header == NULL || event == NULL || reply == NULL || event == reply)
		return paramErr;
	AEInitializeDesc(event);
	AEInitializeDesc(reply);
	OSStatus status = decodeMachEvent(header, event);
	if (status != noErr)
		return status;
	if (header->msgh_remote_port == MACH_PORT_NULL)
		return noErr;

	status = AECreateAppleEvent(kCoreEventClass, kAEAnswer, NULL, kAutoGenerateReturnID, kAnyTransactionID, reply);
	if (status == noErr)
		status = AEPutAttributePtr(reply, keyReplyPortAttr, typeReplyPortAttr, &header->msgh_remote_port,
			sizeof(header->msgh_remote_port));
	if (status != noErr) {
		AEDisposeDesc(event);
		AEDisposeDesc(reply);
	}
	return status;
}

OSStatus AEProcessMessage(mach_msg_header_t* header)
{
	if (header == NULL)
		return paramErr;
	AppleEvent event;
	AEInitializeDesc(&event);
	OSStatus status = decodeMachEvent(header, &event);
	if (status != noErr)
		return status;
	return processEvent(&event, (AEAnswerTarget) { .port = header->msgh_remote_port });
}

// Mach reception reuses the event queue and transaction table used by XPC.
static void receiveEvent(CFMachPortRef port, void* msg, CFIndex size, void* info)
{
	mach_msg_header_t* message = msg;
	if (size < sizeof(*message))
		return;
	if (message->msgh_size > size)
		return;
	AppleEvent event;
	AEInitializeDesc(&event);
	OSStatus status = decodeMachEvent(message, &event);
	if (status != noErr) {
		// The sender of an event that cannot be read is told why.
		if (message->msgh_id == LSD_MACH_MSGID_EVENT && message->msgh_remote_port != MACH_PORT_NULL) {
			AppleEvent noReply;
			AEInitializeDesc(&noReply);
			answerMachMessage(message->msgh_remote_port, (OSErr) status, &noReply);
			message->msgh_remote_port = MACH_PORT_NULL;
		}
		mach_msg_destroy(message);
		return;
	}
	AEAnswerTarget target = { .port = message->msgh_remote_port };
	if (!enqueueEvent(&event, target))
		processEvent(&event, target);
}

static void startMachReceiverOnce(void)
{
	// Without launchservicesd (SCDontUseServer) nothing can send events to this process.
	const char* skip = getenv("SCDontUseServer");
	if (skip != NULL && atoi(skip) != 0)
		return;

	if (mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &g_eventPort) != KERN_SUCCESS)
		return;
	CFMachPortContext context = { 0, NULL, NULL, NULL, NULL };
	CFMachPortRef port = CFMachPortCreateWithPort(NULL, g_eventPort, receiveEvent, &context, NULL);
	CFRunLoopSourceRef source = port ? CFMachPortCreateRunLoopSource(NULL, port, 0) : NULL;
	if (source == NULL) {
		mach_port_mod_refs(mach_task_self(), g_eventPort, MACH_PORT_RIGHT_RECEIVE, -1);
		g_eventPort = MACH_PORT_NULL;
		return;
	}
	CFRunLoopAddSource(CFRunLoopGetMain(), source, kCFRunLoopCommonModes);
	CFRelease(source);

#if LSD_USE_MACH_TRANSPORT
	// The check-in may wait for launchservicesd; the caller does not.
	pthread_t thread;
	if (pthread_create(&thread, NULL, announceThread, NULL) == 0)
		pthread_detach(thread);
#endif
}

mach_port_t AEGetRegisteredMachPort(void)
{
	static pthread_once_t once = PTHREAD_ONCE_INIT;
	pthread_once(&once, startMachReceiverOnce);
	return g_eventPort;
}

#if LSD_USE_MACH_TRANSPORT

static void startReceiver(void)
{
	AEGetRegisteredMachPort();
}

#else

static void announceToLaunchServices(void)
{
	xpc_object_t request = xpc_dictionary_create(NULL, NULL, 0);
	xpc_dictionary_set_string(request, LSD_KEY_OP, LSD_OP_AE_CHECKIN);
	xpc_dictionary_set_int64(request, LSD_KEY_PID, getpid());
	CFBundleRef main = CFBundleGetMainBundle();
	CFStringRef identifier = main ? CFBundleGetIdentifier(main) : NULL;
	char buffer[512];
	if (identifier && CFStringGetCString(identifier, buffer, sizeof(buffer), kCFStringEncodingUTF8))
		xpc_dictionary_set_string(request, LSD_KEY_BUNDLE_ID, buffer);
	xpc_object_t endpoint = xpc_endpoint_create(g_listener);
	xpc_dictionary_set_value(request, LSD_KEY_ENDPOINT, endpoint);
	xpc_release(endpoint);
	xpc_object_t reply = lsdRequest(request, 10000);
	if (reply)
		xpc_release(reply);
}

static void startReceiver(void)
{
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		// Without launchservicesd (SCDontUseServer) nothing can send events to this process.
		const char* skip = getenv("SCDontUseServer");
		if (skip != NULL && atoi(skip) != 0)
			return;

		g_listener = xpc_connection_create(NULL, dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0));
		if (g_listener == NULL)
			return;
		xpc_connection_set_event_handler(g_listener, ^(xpc_object_t peer) {
			if (xpc_get_type(peer) != XPC_TYPE_CONNECTION)
				return;
			xpc_connection_set_event_handler((xpc_connection_t) peer, ^(xpc_object_t message) {
				if (xpc_get_type(message) != XPC_TYPE_DICTIONARY)
					return;
				xpc_retain(message);
				CFRunLoopRef main = CFRunLoopGetMain();
				CFRunLoopPerformBlock(main, kCFRunLoopCommonModes, ^{
					handleIncoming(message);
					xpc_release(message);
				});
				CFRunLoopWakeUp(main);
			});
			xpc_connection_resume((xpc_connection_t) peer);
		});

		dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
			announceToLaunchServices();
			// Events that launchservicesd sends at once wait until its reply has told who it is (copySender)
			xpc_connection_resume(g_listener);
		});
	});
}

#endif

// --- Sending ---

#if LSD_USE_MACH_TRANSPORT

// Delivers an event to another process: the lookup answers with a port on which that process takes events.
static OSStatus sendToProcess(const AppleEvent* event, pid_t pid, const char* bundleID, AppleEvent* reply,
	Boolean wantReply, int64_t timeoutMs)
{
	CFMutableDictionaryRef lookup = createRequest(LSD_OP_AE_LOOKUP);
	if (pid > 0) {
		lsdMachSetInt64(lookup, LSD_KEY_PID, pid);
		lsdMachSetInt64(lookup, LSD_KEY_WAIT_MS, timeoutMs);
	} else {
		lsdMachSetString(lookup, LSD_KEY_BUNDLE_ID, bundleID);
	}
	mach_port_t target = MACH_PORT_NULL;
	CFDictionaryRef found = lsdRequest(lookup, timeoutMs + 5000, MACH_PORT_NULL, 0, &target);
	CFRelease(lookup);
	int64_t lookupErr = found ? lsdMachGetInt64(found, LSD_KEY_ERR) : procNotFound;
	if (found)
		CFRelease(found);
	if (lookupErr != 0 || target == MACH_PORT_NULL) {
		if (target != MACH_PORT_NULL)
			mach_port_deallocate(mach_task_self(), target);
		return lookupErr != 0 ? (OSStatus) lookupErr : procNotFound;
	}

	Size flatSize = 0;
	OSErr err = noErr;
	AEFlattenDesc(event, NULL, 0, &flatSize);
	void* flat = flatSize > 0 ? malloc(flatSize) : NULL;
	if (flat == NULL || (err = (OSErr) AEFlattenDesc(event, flat, flatSize, &flatSize)) != noErr) {
		free(flat);
		mach_port_deallocate(mach_task_self(), target);
		return err != noErr ? err : memFullErr;
	}
	CFMutableDictionaryRef message = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	lsdMachSetData(message, LSD_KEY_EVENT, flat, flatSize);
	free(flat);

	// Without a reply wanted, the event goes without a reply port and is not answered.
	OSStatus result = noErr;
	CFDictionaryRef answer = lsdMachCall(target, LSD_MACH_MSGID_EVENT, message, MACH_PORT_NULL, 0,
		wantReply ? timeoutMs : 0, NULL);
	CFRelease(message);
	if (wantReply) {
		if (answer == NULL) {
			mach_port_type_t type = 0;
			Boolean dead = mach_port_type(mach_task_self(), target, &type) != KERN_SUCCESS ||
				(type & MACH_PORT_TYPE_DEAD_NAME);
			result = dead ? procNotFound : errAETimeout;
		} else {
			result = (OSStatus) lsdMachGetInt64(answer, LSD_KEY_ERR);
			CFDataRef data = lsdMachGetData(answer, LSD_KEY_REPLY);
			if (data != NULL && reply != NULL && AEUnflattenDesc(CFDataGetBytePtr(data), reply) == noErr)
				setSender(reply, NULL);
		}
	}
	if (answer != NULL)
		CFRelease(answer);
	mach_port_deallocate(mach_task_self(), target);
	return result;
}

#endif

static int64_t timeoutToMs(long ticks)
{
	if (ticks == kNoTimeOut)
		return 10 * 60 * 1000;
	if (ticks == kAEDefaultTimeout || ticks < 0)
		return 60 * 1000;
	return ticks * 1000 / 60;
}

static OSStatus sendEvent(const AppleEvent* event, AppleEvent* reply, AESendMode sendMode, long timeOutInTicks)
{
	AEDesc target;
	OSErr err = AEGetAttributeDesc(event, keyAddressAttr, typeWildCard, &target);
	if (err != noErr)
		return err;

	pid_t pid = 0;
	char bundleID[512] = "";
	Size size;
	if (target.descriptorType == typeKernelProcessID) {
		SInt32 value = 0;
		err = AEGetDescData(&target, &value, sizeof(value));
		pid = value;
	} else if (target.descriptorType == typeProcessSerialNumber) {
		// The serial number of a process is {0, its process ID} here (as the LaunchServices ASN is the process ID);
		// kCurrentProcess names the sender. The system process and kNoProcess are no application to send to.
		UInt32 psn[2] = { 0, 0 };

		if (AEGetDescDataSize(&target) != (Size) sizeof(psn))
			err = errAEWrongDataType;
		else if ((err = AEGetDescData(&target, psn, sizeof(psn))) == noErr) {
			if (psn[0] == 0 && psn[1] == 2) // kCurrentProcess
				pid = getpid();
			else if (psn[0] == 0 && psn[1] > 2 && psn[1] <= 0x7fffffffu)
				pid = (pid_t) psn[1];
			else
				err = procNotFound;
		}
	} else if (target.descriptorType == typeApplicationBundleID || target.descriptorType == typeUTF8Text) {
		size = AEGetDescDataSize(&target);
		if (size <= 0 || size >= (Size) sizeof(bundleID))
			err = errAEUnknownAddressType;
		else {
			err = AEGetDescData(&target, bundleID, size);
			bundleID[size] = 0;
		}
	} else {
		err = errAEUnknownAddressType;
	}
	AEDisposeDesc(&target);
	if (err != noErr)
		return err;

	int64_t timeoutMs = timeoutToMs(timeOutInTicks);
	Boolean wantReply = (sendMode & 3) == kAEWaitReply || (sendMode & 3) == kAEQueueReply;

	if (pid == getpid() && (sendMode & kAEDontExecute) != 0) {
		// An application sends itself an event with this mode for a recorder only and does the work itself (Inside
		// Macintosh: Interapplication Communication, "Recording Apple Events"; AEDataModel.h): no handler runs. There is
		// no recording here, so nothing else is done.
		return noErr;
	}

	if (pid == getpid()) {
		// An event for this process runs its handler directly, whatever the send mode (also when nobody waits for
		// the reply: macOS does not hand it to the event loop as a high-level event); the main run loop may be the
		// caller.
		return sendToSelf(event, wantReply ? reply : NULL);
	}

#if LSD_USE_MACH_TRANSPORT
	return sendToProcess(event, pid, bundleID, reply, wantReply, timeoutMs);
#else
	// Find the receiver.
	xpc_object_t lookup = xpc_dictionary_create(NULL, NULL, 0);
	xpc_dictionary_set_string(lookup, LSD_KEY_OP, LSD_OP_AE_LOOKUP);
	if (pid > 0) {
		xpc_dictionary_set_int64(lookup, LSD_KEY_PID, pid);
		xpc_dictionary_set_int64(lookup, LSD_KEY_WAIT_MS, timeoutMs);
	} else {
		xpc_dictionary_set_string(lookup, LSD_KEY_BUNDLE_ID, bundleID);
	}
	xpc_object_t found = lsdRequest(lookup, timeoutMs + 5000);
	xpc_release(lookup);
	if (found == NULL)
		return procNotFound;
	xpc_object_t endpoint = xpc_dictionary_get_value(found, LSD_KEY_ENDPOINT);
	int64_t lookupErr = xpc_dictionary_get_int64(found, LSD_KEY_ERR);
	if (lookupErr != 0 || xpc_get_type(endpoint) != XPC_TYPE_ENDPOINT) {
		xpc_release(found);
		return lookupErr != 0 ? (OSStatus) lookupErr : procNotFound;
	}
	// Without a reply wanted nobody would notice that the receiver ended: launchservicesd may not know it yet.
	mach_port_t port = xpc_endpoint_copy_listener_port_4sim((xpc_endpoint_t) endpoint);
	mach_port_type_t type = 0;
	Boolean dead = mach_port_type(mach_task_self(), port, &type) != KERN_SUCCESS || (type & MACH_PORT_TYPE_DEAD_NAME);
	if (MACH_PORT_VALID(port))
		mach_port_deallocate(mach_task_self(), port);
	xpc_connection_t connection = dead ? NULL : xpc_connection_create_from_endpoint((xpc_endpoint_t) endpoint);
	xpc_release(found);
	if (connection == NULL)
		return procNotFound;
	xpc_connection_set_event_handler(connection, ^(xpc_object_t e) {});
	xpc_connection_resume(connection);

	// Deliver it.
	Size flatSize = 0;
	AEFlattenDesc(event, NULL, 0, &flatSize);
	void* flat = flatSize > 0 ? malloc(flatSize) : NULL;
	if (flat == NULL || (err = (OSErr) AEFlattenDesc(event, flat, flatSize, &flatSize)) != noErr) {
		free(flat);
		xpc_connection_cancel(connection);
		xpc_release(connection);
		return err != noErr ? err : memFullErr;
	}
	xpc_object_t message = xpc_dictionary_create(NULL, NULL, 0);
	xpc_dictionary_set_data(message, LSD_KEY_EVENT, flat, flatSize);
	free(flat);

	OSStatus result = noErr;
	if (!wantReply) {
		// The connection is closed once the receiver has answered, without anyone waiting for it.
		xpc_connection_send_message_with_reply(connection, message, dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0),
			^(xpc_object_t r) {
				xpc_connection_cancel(connection);
				xpc_release(connection);
			});
	} else {
		__block xpc_object_t answer = NULL;
		dispatch_semaphore_t done = dispatch_semaphore_create(0);
		xpc_connection_send_message_with_reply(connection, message, dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0),
			^(xpc_object_t r) {
				if (xpc_get_type(r) == XPC_TYPE_DICTIONARY)
					answer = xpc_retain(r);
				dispatch_semaphore_signal(done);
			});
		if (dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, timeoutMs * NSEC_PER_MSEC)) != 0) {
			result = errAETimeout;
		} else if (answer == NULL) {
			result = procNotFound;
		} else {
			result = (OSStatus) xpc_dictionary_get_int64(answer, LSD_KEY_ERR);
			size_t length = 0;
			const void* data = xpc_dictionary_get_data(answer, LSD_KEY_REPLY, &length);
			if (data != NULL && reply != NULL && AEUnflattenDesc(data, reply) == noErr) {
				audit_token_t sender;
				setSender(reply, copySender(answer, &sender) ? &sender : NULL);
			}
			xpc_release(answer);
		}
		xpc_connection_cancel(connection);
		xpc_release(connection);
	}
	xpc_release(message);
	return result;
#endif
}

OSStatus AESendMessage(const AppleEvent* event, AppleEvent* reply, AESendMode sendMode, long timeOutInTicks)
{
	if (reply)
		AEInitializeDesc(reply);
	if (event == NULL)
		return paramErr;

	// A reply made by AEDecodeMessage travels back on the message's send-once right.
	mach_port_t port;
	Size size;
	if (AEGetAttributePtr(event, keyReplyPortAttr, typeReplyPortAttr, NULL, &port, sizeof(port), &size) == noErr &&
		size == sizeof(port) && port != MACH_PORT_NULL) {
		mach_port_type_t type;
		if (mach_port_type(mach_task_self(), port, &type) != KERN_SUCCESS || !(type & MACH_PORT_TYPE_SEND_ONCE))
			return errAEReplyNotValid;
		return answerMachMessage(port, noErr, event);
	}

	// The interaction level the sender asks for travels with the event, for AEInteractWithUser
	SInt32 level = sendMode & (kAENeverInteract | kAECanInteract | kAEAlwaysInteract);
	if (level == 0)
		return sendEvent(event, reply, sendMode, timeOutInTicks);

	AppleEvent copy;
	AEInitializeDesc(&copy);
	OSStatus status = AEDuplicateDesc(event, &copy);
	if (status == noErr)
		status = AEPutAttributePtr(&copy, keyInteractLevelAttr, typeSInt32, &level, sizeof(level));
	if (status == noErr)
		status = sendEvent(&copy, reply, sendMode, timeOutInTicks);
	AEDisposeDesc(&copy);
	return status;
}

OSErr AESend(const AppleEvent* theAppleEvent, AppleEvent* reply, AESendMode sendMode, AESendPriority sendPriority,
	SInt32 timeOutInTicks, AEIdleUPP idleProc, AEFilterUPP filterProc)
{
	return (OSErr) AESendMessage(theAppleEvent, reply, sendMode, timeOutInTicks);
}

// Darling has no Automation consent system and enforces nothing: Apple events are delivered by
// launchservicesd and AESendMessage never asks whether the sender may automate the target. Every
// target is therefore permitted, which the function reports as noErr; askUserIfNeeded is ignored
// because there is nothing to ask. paramErr for a NULL target is the placeholder's own choice: the
// public page gives only the declaration and availability, and the call was not run on a Mac (it can
// raise a consent prompt).
// Test: tests/src/coreservices_icon_and_automation.c
OSStatus AEDeterminePermissionToAutomateTarget(const AEAddressDesc* target, AEEventClass theAEEventClass,
	AEEventID theAEEventID, Boolean askUserIfNeeded)
{
	if (target == NULL)
		return paramErr;
	return noErr;
}

// --- Universal procedure pointers ---

// On every architecture Darling runs, a UPP is the procedure pointer itself.

AEEventHandlerUPP NewAEEventHandlerUPP(AEEventHandlerProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeAEEventHandlerUPP(AEEventHandlerUPP userUPP)
{
}

OSErr InvokeAEEventHandlerUPP(const AppleEvent* theAppleEvent, AppleEvent* reply, SRefCon handlerRefcon, AEEventHandlerUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(theAppleEvent, reply, handlerRefcon);
}
