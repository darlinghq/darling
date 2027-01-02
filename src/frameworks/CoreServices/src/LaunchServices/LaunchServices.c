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

#include <strings.h>
#include <LaunchServices/LaunchServices.h>
#include <LaunchServices/LaunchServicesPriv.h>
#include "LSHostOpen.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <limits.h>
#include <launch_priv.h>
#include <errno.h>
#include "LSLog.h"
#include <string.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <mach/machine.h>
#if defined(__x86_64__) || defined(__i386__)
#ifndef PRIVATE
#define PRIVATE
#define LS_UNDEF_PRIVATE
#endif
#include <i386/cpu_capabilities.h>
#ifdef LS_UNDEF_PRIVATE
#undef PRIVATE
#endif
#endif
#include <darling/commpage_caps.h>
#include <uuid/uuid.h>
#include <pthread.h>
#include "LSDProtocol.h"
#include "LSDMachProtocol.h"
#if !LSD_USE_MACH_TRANSPORT
#include <xpc/xpc.h>
#include <dispatch/dispatch.h>
#endif
#include "LSDeliver.h"
#include "LSClassic.h"
#include "LSIIgs.h"
#include "LSRunnableSlices.h"

static void get_main_executable_info(CFURLRef appURL, CFStringRef *exec, CFStringRef *bundleName, CFDictionaryRef *info);
static Boolean is_file_url(CFURLRef url);
/* What a launch hands the new process besides the items: arguments and environment variables. */
struct launch_parameters
{
	CFArrayRef argv;
	CFDictionaryRef environment;
	const AppleEvent *initialEvent; /* for a running application as well */
	/* for a single-file application that takes its documents as paths when it starts (file URLs), else NULL */
	CFArrayRef documents;
	Boolean printDocuments;
	/* the name of the program in Contents/MacOS to start instead of CFBundleExecutable, else NULL */
	CFStringRef executable;
};

static OSStatus launch_application_pid(CFURLRef appPath, const struct launch_parameters *params, pid_t *outPid);
static pid_t find_classic_instance(CFURLRef appURL);

// The requests to launchservicesd: an operation dictionary of LSDProtocol.h, over XPC, or as a Mach message
// (LSDMachProtocol.h) where there is no XPC.
#if LSD_USE_MACH_TRANSPORT

typedef CFMutableDictionaryRef lsd_message_t;
typedef CFDictionaryRef lsd_reply_t;

static lsd_message_t lsd_message_create(const char *op)
{
	CFMutableDictionaryRef message = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);

	lsdMachSetString(message, LSD_KEY_OP, op);
	return message;
}

#define lsd_set_string lsdMachSetString
#define lsd_set_int64 lsdMachSetInt64
#define lsd_set_data lsdMachSetData
#define lsd_get_int64 lsdMachGetInt64
#define lsd_release CFRelease

// One request to launchservicesd and its reply, or NULL when it cannot be reached in time.
static lsd_reply_t lsd_request(lsd_message_t request, int64_t timeoutMs)
{
	return lsdMachCall(lsdMachServicePort(), LSD_MACH_MSGID_REQUEST, request, MACH_PORT_NULL, 0, timeoutMs, NULL);
}

#else

typedef xpc_object_t lsd_message_t;
typedef xpc_object_t lsd_reply_t;

static lsd_message_t lsd_message_create(const char *op)
{
	xpc_object_t message = xpc_dictionary_create(NULL, NULL, 0);

	xpc_dictionary_set_string(message, LSD_KEY_OP, op);
	return message;
}

#define lsd_set_string xpc_dictionary_set_string
#define lsd_set_int64 xpc_dictionary_set_int64
#define lsd_set_data xpc_dictionary_set_data
#define lsd_get_int64 xpc_dictionary_get_int64
#define lsd_release xpc_release

// One request to launchservicesd and its reply, or NULL when it cannot be reached in time.
static lsd_reply_t lsd_request(lsd_message_t request, int64_t timeoutMs)
{
	static dispatch_once_t once;
	static xpc_connection_t connection;

	dispatch_once(&once, ^{
		const char *name = getenv(LSD_SERVICE_NAME_OVERRIDE_ENV);

		connection = xpc_connection_create_mach_service(name != NULL ? name : LSD_SERVICE_NAME,
			dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), 0);
		if (connection == NULL)
			return;
		xpc_connection_set_event_handler(connection, ^(xpc_object_t event) {
			/* Errors need no action here: a request on a broken connection fails by itself. */
		});
		xpc_connection_resume(connection);
	});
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
	if (dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, timeoutMs * NSEC_PER_MSEC)) != 0)
		return NULL;
	dispatch_release(done);
	return answer;
}

#endif

/*
 * Applications are registered in launchservicesd's database, which reads the bundle's Info.plist
 * (document types, URL schemes, ...). Registering is also how an application outside the monitored
 * directories becomes known to the lookups.
 */
OSStatus LSRegisterURL(CFURLRef inURL, Boolean inUpdate)
{
	char path[PATH_MAX];

	if (inURL == NULL || !is_file_url(inURL) || !CFURLGetFileSystemRepresentation(inURL, true, (UInt8 *) path, sizeof(path)))
		return paramErr;

	lsd_message_t request = lsd_message_create(LSD_OP_REGISTER);
	lsd_set_string(request, LSD_KEY_PATH, path);
	lsd_reply_t reply = lsd_request(request, 30000);
	lsd_release(request);
	if (reply == NULL)
		return kLSServerCommunicationErr;

	OSStatus status = (OSStatus) lsd_get_int64(reply, LSD_KEY_ERR);
	lsd_release(reply);
	return status;
}

OSStatus _LSRegisterURLWithOptions(CFURLRef url, CFOptionFlags options)
{
	// The registrar refreshes the bundle's record on each registration request.
	return LSRegisterURL(url, options != 0);
}

static Boolean is_application_url(CFURLRef url)
{
	CFStringRef extension = CFURLCopyPathExtension(url);
	Boolean ret = FALSE;

	if (extension != NULL)
	{
		ret = CFStringCompare(extension, CFSTR("app"), kCFCompareCaseInsensitive) == kCFCompareEqualTo;
		CFRelease(extension);
	}
	return ret;
}

static Boolean is_file_url(CFURLRef url)
{
	CFStringRef scheme = CFURLCopyScheme(url);
	Boolean ret = FALSE;

	if (scheme != NULL)
	{
		ret = CFStringCompare(scheme, CFSTR("file"), kCFCompareCaseInsensitive) == kCFCompareEqualTo;
		CFRelease(scheme);
	}
	return ret;
}

/* Largest wait for a running application to take an Apple event (60 ticks per second). */
#define APP_READY_TIMEOUT_TICKS (60 * 15)

static pid_t find_running_instance(const char *bundleID);

pid_t _LSFindRunningApplication(CFURLRef appURL)
{
	CFBundleRef bundle = CFBundleCreate(kCFAllocatorDefault, appURL);
	CFStringRef identifier = bundle != NULL ? CFBundleGetIdentifier(bundle) : NULL;
	char bundleID[512];
	pid_t pid = 0;

	if (identifier != NULL && CFStringGetCString(identifier, bundleID, sizeof(bundleID), kCFStringEncodingUTF8))
		pid = find_running_instance(bundleID);
	if (bundle != NULL)
		CFRelease(bundle);
	return pid;
}

/* The running process of an application that can receive Apple events, or 0. */
static pid_t find_running_instance(const char *bundleID)
{
	pid_t pid = 0;
	lsd_message_t request = lsd_message_create(LSD_OP_AE_LOOKUP);

	lsd_set_string(request, LSD_KEY_BUNDLE_ID, bundleID);
	lsd_reply_t reply = lsd_request(request, 5000);
	lsd_release(request);

	if (reply != NULL)
	{
		if (lsd_get_int64(reply, LSD_KEY_ERR) == 0)
			pid = (pid_t) lsd_get_int64(reply, LSD_KEY_PID);
		lsd_release(reply);
	}
	return pid;
}

/*
 * Gives the event to the process. A process that was just started (queue) is not waited for:
 * launchservicesd keeps the event and delivers it when the process checks in, as its first event.
 * A running process gets it at once.
 */
static OSStatus send_event(AppleEvent *event, pid_t pid, AEEventID eventID, Boolean queue)
{
	Size size = 0;
	void *flat;
	OSStatus status;

	if (!queue)
		return AESendMessage(event, NULL, kAENoReply, APP_READY_TIMEOUT_TICKS);

	AEFlattenDesc(event, NULL, 0, &size);
	flat = size > 0 ? malloc(size) : NULL;
	if (flat == NULL)
		return memFullErr;
	status = AEFlattenDesc(event, flat, size, &size);
	if (status == noErr)
	{
		lsd_message_t request = lsd_message_create(LSD_OP_AE_QUEUE);

		lsd_set_int64(request, LSD_KEY_PID, pid);
		lsd_set_int64(request, LSD_KEY_EVENT_ID, eventID);
		lsd_set_data(request, LSD_KEY_EVENT, flat, size);

		lsd_reply_t reply = lsd_request(request, 10000);

		lsd_release(request);
		if (reply == NULL)
			status = kLSServerCommunicationErr;
		else
		{
			status = (OSStatus) lsd_get_int64(reply, LSD_KEY_ERR);
			lsd_release(reply);
		}
	}
	free(flat);
	return status;
}

/*
 * QUIRK: the events LaunchServices delivers to an application carry an 'aapd' parameter that is true: documents
 * opened in an application (kAEOpenDocuments), at launch or while it runs; an application opened again while it runs
 * (kAEReopenApplication); and the initial event of LSOpenApplication, at launch or while it runs. The kAEOpenApplication
 * of a plain launch does not. Not documented. Evidence: black-box observation on macOS 26.7.3 (tier 2), with open -a,
 * LSOpenFromURLSpec and LSOpenApplication, recorded in darling's tests/volumes.md. URLs (kAEGetURL) were not observed
 * and are left without it.
 * Test: launchservices_open_application.m (the 'aapd' in each expected event).
 */
#define keyLaunchServicesDelivered 'aapd'

static OSStatus mark_delivered(AppleEvent *event)
{
	Boolean yes = true;
	return AEPutParamPtr(event, keyLaunchServicesDelivered, typeBoolean, &yes, sizeof(yes));
}

/* Tells a running application it was opened again, with a kAEReopenApplication event. */
static OSStatus send_reopen_event(pid_t pid)
{
	AppleEvent event;
	AEDesc target;
	SInt32 targetPid = pid;
	OSStatus status = AECreateDesc(typeKernelProcessID, &targetPid, sizeof(targetPid), &target);

	if (status != noErr)
		return status;
	status = AECreateAppleEvent(kCoreEventClass, kAEReopenApplication, &target, kAutoGenerateReturnID, kAnyTransactionID, &event);
	AEDisposeDesc(&target);
	if (status != noErr)
		return status;
	status = mark_delivered(&event);
	if (status == noErr)
		status = send_event(&event, pid, kAEReopenApplication, false);
	AEDisposeDesc(&event);
	return status;
}

OSStatus _LSDeliverReopenEvent(pid_t pid)
{
	return send_reopen_event(pid);
}

OSStatus _LSDeliverEvent(const AppleEvent *event, pid_t pid, Boolean justLaunched)
{
	AppleEvent copy;
	SInt32 targetPid = pid;
	AEEventID eventID = 0;
	DescType type;
	Size size;
	OSStatus status;

	if (event == NULL)
		return paramErr;
	status = AEDuplicateDesc(event, &copy);
	if (status != noErr)
		return status;
	status = AEPutAttributePtr(&copy, keyAddressAttr, typeKernelProcessID, &targetPid, sizeof(targetPid));
	if (status == noErr)
		status = AEGetAttributePtr(&copy, keyEventIDAttr, typeType, &type, &eventID, sizeof(eventID), &size);
	if (status == noErr)
		status = mark_delivered(&copy);
	if (status == noErr)
		status = send_event(&copy, pid, eventID, justLaunched);
	AEDisposeDesc(&copy);
	return status;
}

/* Sends the URL to the process as a kAEGetURL event. */
static OSStatus send_get_url_event(pid_t pid, CFStringRef url, Boolean queue)
{
	AppleEvent event;
	AEDesc target;
	SInt32 targetPid = pid;
	char stack[1024];
	char *utf8 = stack;
	CFIndex length = CFStringGetMaximumSizeForEncoding(CFStringGetLength(url), kCFStringEncodingUTF8) + 1;
	OSStatus status;

	if (length > (CFIndex) sizeof(stack))
		utf8 = malloc(length);
	if (utf8 == NULL)
		return memFullErr;
	if (!CFStringGetCString(url, utf8, length, kCFStringEncodingUTF8))
	{
		status = paramErr;
		goto out;
	}

	status = AECreateDesc(typeKernelProcessID, &targetPid, sizeof(targetPid), &target);
	if (status != noErr)
		goto out;
	status = AECreateAppleEvent(kInternetEventClass, kAEGetURL, &target, kAutoGenerateReturnID, kAnyTransactionID, &event);
	AEDisposeDesc(&target);
	if (status != noErr)
		goto out;
	status = AEPutParamPtr(&event, keyDirectObject, typeUTF8Text, utf8, strlen(utf8));
	if (status == noErr)
		status = send_event(&event, pid, kAEGetURL, queue);
	AEDisposeDesc(&event);
out:
	if (utf8 != stack)
		free(utf8);
	return status;
}

/*
 * Sends the documents to the process as one kAEOpenDocuments event (kAEPrintDocuments to print
 * them), whose direct object is a list of file URLs.
 */
static OSStatus send_documents_event(pid_t pid, CFArrayRef urls, Boolean print, Boolean queue)
{
	AppleEvent event;
	AEDescList list;
	AEDesc target;
	SInt32 targetPid = pid;
	OSStatus status;

	status = AECreateDesc(typeKernelProcessID, &targetPid, sizeof(targetPid), &target);
	if (status != noErr)
		return status;
	status = AECreateAppleEvent(kCoreEventClass, print ? kAEPrintDocuments : kAEOpenDocuments, &target, kAutoGenerateReturnID, kAnyTransactionID, &event);
	AEDisposeDesc(&target);
	if (status != noErr)
		return status;
	status = AECreateList(NULL, 0, false, &list);
	for (CFIndex i = 0; status == noErr && i < CFArrayGetCount(urls); i++)
	{
		CFStringRef string = CFURLGetString(CFArrayGetValueAtIndex(urls, i));
		char stack[1024];
		char *utf8 = stack;
		CFIndex length = string != NULL ? CFStringGetMaximumSizeForEncoding(CFStringGetLength(string), kCFStringEncodingUTF8) + 1 : 0;

		if (length == 0)
		{
			status = paramErr;
			break;
		}
		if (length > (CFIndex) sizeof(stack))
			utf8 = malloc(length);
		if (utf8 == NULL)
			status = memFullErr;
		else if (!CFStringGetCString(string, utf8, length, kCFStringEncodingUTF8))
			status = paramErr;
		else
			status = AEPutPtr(&list, 0, typeFileURL, utf8, strlen(utf8));
		if (utf8 != stack)
			free(utf8);
	}
	if (status == noErr)
		status = AEPutParamDesc(&event, keyDirectObject, &list);
	AEDisposeDesc(&list);
	if (status == noErr)
		status = mark_delivered(&event);
	if (status == noErr)
		status = send_event(&event, pid, print ? kAEPrintDocuments : kAEOpenDocuments, queue);
	AEDisposeDesc(&event);
	return status;
}

/*
 * Opens items with an application (none: just opens it, which reopens a running instance): file URLs go to it together as a kAEOpenDocuments event (or
 * kAEPrintDocuments, with print), every other URL as its own kAEGetURL event. A running instance
 * receives them. Otherwise the application is launched (always, with kLSLaunchNewInstance) and the
 * events are queued in launchservicesd without waiting: the new process gets them as its first events
 * when it checks in, and a process that never does is simply launched. The initial event comes before
 * those of the items, and in place of the reopen event.
 */
static OSStatus deliver_items(CFURLRef appURL, CFArrayRef urls, Boolean newInstance, Boolean print,
	const struct launch_parameters *params, CFURLRef *outLaunchedURL, pid_t *outApplicationPID);

/*
 * Whether two file URLs name the same file (a trailing slash does not matter). Existing files are
 * compared as files, not as path strings: the application's path from an FSRef is the resolved one,
 * while an item may name it through a symbolic link (such as open -a with a path through a link).
 */
static Boolean same_file_path(CFURLRef a, CFURLRef b)
{
	char pathA[PATH_MAX], pathB[PATH_MAX];
	size_t lengthA, lengthB;
	struct stat statA, statB;

	if (!CFURLGetFileSystemRepresentation(a, true, (UInt8 *) pathA, sizeof(pathA)) ||
			!CFURLGetFileSystemRepresentation(b, true, (UInt8 *) pathB, sizeof(pathB)))
		return false;
	if (stat(pathA, &statA) == 0 && stat(pathB, &statB) == 0)
		return statA.st_dev == statB.st_dev && statA.st_ino == statB.st_ino;
	lengthA = strlen(pathA);
	lengthB = strlen(pathB);
	while (lengthA > 1 && pathA[lengthA - 1] == '/')
		pathA[--lengthA] = 0;
	while (lengthB > 1 && pathB[lengthB - 1] == '/')
		pathB[--lengthB] = 0;
	return strcmp(pathA, pathB) == 0;
}

static OSStatus deliver_urls(CFURLRef appURL, CFArrayRef itemURLs, Boolean newInstance, Boolean print,
	const struct launch_parameters *params, CFURLRef *outLaunchedURL, pid_t *outApplicationPID)
{
	/* The application among its own items (how open -a asks for just the application) is not a document. */
	CFMutableArrayRef urls = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
	OSStatus result;

	for (CFIndex i = 0; itemURLs != NULL && i < CFArrayGetCount(itemURLs); i++)
	{
		CFURLRef item = CFArrayGetValueAtIndex(itemURLs, i);

		if (!(is_file_url(item) && same_file_path(item, appURL)))
			CFArrayAppendValue(urls, item);
	}
	result = deliver_items(appURL, urls, newInstance, print, params, outLaunchedURL, outApplicationPID);
	CFRelease(urls);
	return result;
}

static OSStatus deliver_items(CFURLRef appURL, CFArrayRef urls, Boolean newInstance, Boolean print,
	const struct launch_parameters *params, CFURLRef *outLaunchedURL, pid_t *outApplicationPID)
{
	CFBundleRef bundle = CFBundleCreate(kCFAllocatorDefault, appURL);
	CFStringRef identifier = bundle != NULL ? CFBundleGetIdentifier(bundle) : NULL;
	char bundleID[512] = "";
	pid_t pid = 0;
	Boolean started = false;
	OSStatus status;

	if (identifier != NULL)
		CFStringGetCString(identifier, bundleID, sizeof(bundleID), kCFStringEncodingUTF8);
	if (bundle != NULL)
		CFRelease(bundle);

	if (!newInstance && bundleID[0] != 0)
		pid = find_running_instance(bundleID);
	else if (!newInstance && _LSIsSingleFileApplicationURL(appURL))
		pid = find_classic_instance(appURL);

	/* A classic application that takes no high-level events gets no Apple events: the documents it is launched with are its
	   application parameters (Inside Macintosh: Files, "Introduction to File Management", GetAppParms).
	   GUESS: one that is running already is only left running; the system of the time could not hand it documents.
	   An application of the Apple IIgs gets them in the same way, from the message that the Finder left there (Apple IIGS Toolbox
	   Reference, volume 1, MessageCenter). */
	Boolean byParameters = _LSIsSingleFileApplicationURL(appURL) && !_LSClassicTakesAppleEvents(appURL);
	struct launch_parameters local = { 0 };
	CFMutableArrayRef documents = NULL;

	if (byParameters && pid == 0 && urls != NULL)
	{
		documents = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
		for (CFIndex i = 0; i < CFArrayGetCount(urls); i++)
			if (is_file_url(CFArrayGetValueAtIndex(urls, i)))
				CFArrayAppendValue(documents, CFArrayGetValueAtIndex(urls, i));
		if (params != NULL)
			local = *params;
		local.documents = documents;
		local.printDocuments = print;
		params = &local;
	}
	if (pid == 0)
	{
		status = launch_application_pid(appURL, params, &pid);
		if (documents != NULL)
			CFRelease(documents);
		if (status != noErr)
			return status;
		started = true;
	}

	if (byParameters)
		goto delivered;

	if (params != NULL && params->initialEvent != NULL)
	{
		status = _LSDeliverEvent(params->initialEvent, pid, started);
		if (status != noErr)
			return status;
	}
	/* Opening a running application without items is a reopen. */
	else if (!started && (urls == NULL || CFArrayGetCount(urls) == 0))
		send_reopen_event(pid);

	CFMutableArrayRef files = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);

	for (CFIndex i = 0; urls != NULL && i < CFArrayGetCount(urls); i++)
	{
		CFURLRef item = CFArrayGetValueAtIndex(urls, i);
		CFStringRef string = CFURLGetString(item);

		if (is_file_url(item))
		{
			CFArrayAppendValue(files, item);
			continue;
		}
		status = string != NULL ? send_get_url_event(pid, string, started) : paramErr;
		if (status != noErr)
			LS_LOG_ERROR("LaunchServices: could not deliver a URL to process %d: %d", (int) pid, (int) status);
	}
	if (CFArrayGetCount(files) > 0)
	{
		status = send_documents_event(pid, files, print, started);
		if (status != noErr)
			LS_LOG_ERROR("LaunchServices: could not deliver documents to process %d: %d", (int) pid, (int) status);
	}
	CFRelease(files);

delivered:
	if (outLaunchedURL != NULL)
	{
		if (*outLaunchedURL != NULL)
			CFRelease(*outLaunchedURL);
		*outLaunchedURL = CFRetain(appURL);
	}
	if (outApplicationPID != NULL)
		*outApplicationPID = pid;
	return noErr;
}

/* The application for the URL's scheme, or NULL. */
static CFURLRef copy_scheme_handler_app(CFURLRef url)
{
	CFStringRef scheme = CFURLCopyScheme(url);
	CFStringRef handler = scheme != NULL ? LSCopyDefaultHandlerForURLScheme(scheme) : NULL;
	CFURLRef app = NULL;

	if (handler != NULL)
	{
		CFArrayRef apps = LSCopyApplicationURLsForBundleIdentifier(handler, NULL);

		if (apps != NULL)
		{
			/* Registrations of bundles that were removed stay in the database; skip them. */
			for (CFIndex i = 0; i < CFArrayGetCount(apps) && app == NULL; i++)
			{
				CFURLRef candidate = CFArrayGetValueAtIndex(apps, i);
				char path[PATH_MAX];

				if (CFURLGetFileSystemRepresentation(candidate, true, (UInt8 *) path, sizeof(path)) && access(path, F_OK) == 0)
					app = CFRetain(candidate);
			}
			CFRelease(apps);
		}
		CFRelease(handler);
	}
	if (scheme != NULL)
		CFRelease(scheme);
	return app;
}

/*
 * launchservicesd registers the installed applications when it starts, and answers requests only after that. When the
 * system has just started (above all a new prefix, whose database is empty) a lookup made before then finds no
 * handler, so such a lookup waits for one answer and is made again. A process asks once: later lookups that find
 * nothing are about items that no application handles. A daemon that does not answer in time is not waited for again.
 */
__attribute__((visibility("hidden"))) void _LSWaitForRegistrations(void);

static void ask_for_registrations(void)
{
	lsd_message_t request = lsd_message_create(LSD_OP_SYNC);
	lsd_reply_t reply = lsd_request(request, 15000);

	lsd_release(request);
	if (reply != NULL)
		lsd_release(reply);
}

void _LSWaitForRegistrations(void)
{
	static pthread_once_t once = PTHREAD_ONCE_INIT;

	/* The daemon makes lookups of its own, and is the one that would have to answer */
	if (strcmp(getprogname(), "launchservicesd") != 0)
		pthread_once(&once, ask_for_registrations);
}

/* The application that opens the item: for a document the handler registered for its type, for another URL the one for its scheme. */
static CFURLRef copy_registered_app(CFURLRef url)
{
	if (is_file_url(url))
		return LSCopyDefaultApplicationURLForURL(url, kLSRolesAll, NULL);
	return copy_scheme_handler_app(url);
}

static CFURLRef copy_handler_app(CFURLRef url)
{
	CFURLRef app = copy_registered_app(url);

	if (app == NULL)
	{
		_LSWaitForRegistrations();
		app = copy_registered_app(url);
	}
	return app;
}

/* Items that are documents or URLs for a scheme (not links the host desktop opens), grouped by handling application. */
static OSStatus open_items_with_handlers(CFArrayRef urls, Boolean newInstance, Boolean print,
	const struct launch_parameters *params, CFURLRef *outLaunchedURL, pid_t *outApplicationPID)
{
	CFMutableDictionaryRef groups = CFDictionaryCreateMutable(kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	OSStatus ret = noErr;

	for (CFIndex i = 0; i < CFArrayGetCount(urls); i++)
	{
		CFURLRef url = CFArrayGetValueAtIndex(urls, i);
		CFURLRef app = copy_handler_app(url);
		CFMutableArrayRef group;

		if (app == NULL)
		{
			ret = kLSApplicationNotFoundErr;
			continue;
		}
		group = (CFMutableArrayRef) CFDictionaryGetValue(groups, app);
		if (group == NULL)
		{
			group = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
			CFDictionarySetValue(groups, app, group);
			CFRelease(group);
		}
		CFArrayAppendValue(group, url);
		CFRelease(app);
	}

	CFIndex n = CFDictionaryGetCount(groups);
	if (n > 0)
	{
		const void **apps = malloc(n * sizeof(void *)), **lists = malloc(n * sizeof(void *));

		if (apps != NULL && lists != NULL)
		{
			CFDictionaryGetKeysAndValues(groups, apps, lists);
			for (CFIndex i = 0; i < n; i++)
			{
				OSStatus temp = deliver_urls(apps[i], lists[i], newInstance, print, params, outLaunchedURL, outApplicationPID);
				if (temp != noErr)
					ret = temp;
			}
		}
		else
			ret = memFullErr;
		free(apps);
		free(lists);
	}
	CFRelease(groups);
	return ret;
}

/*
 * Apple Events: documents are delivered as one kAEOpenDocuments event per application (kAEPrintDocuments
 * with kLSLaunchAndPrint), URLs for a URL scheme as kAEGetURL events, a running application opened
 * without items as kAEReopenApplication. A new process gets them as its first events, through
 * launchservicesd. Without kLSLaunchNewInstance items, and an application bundle among the items, go
 * to a running instance of their application; otherwise a new instance is started. Not supported yet:
 * - passThruParams: it is ignored.
 */
static Boolean is_folder_without_handler(CFURLRef url)
{
	char path[PATH_MAX];
	struct stat st;
	CFURLRef app;

	if (!CFURLGetFileSystemRepresentation(url, true, (UInt8 *) path, sizeof(path)) || stat(path, &st) != 0 || !S_ISDIR(st.st_mode))
		return FALSE;
	app = copy_handler_app(url);
	if (app == NULL)
		return TRUE;
	CFRelease(app);
	return FALSE;
}

OSStatus LSOpenFromURLSpec(const LSLaunchURLSpec *inLaunchSpec, CFURLRef *outLaunchedURL)
{
	return _LSOpenFromURLSpecWithParameters(inLaunchSpec, NULL, NULL, outLaunchedURL, NULL);
}

static OSStatus open_from_url_spec(const LSLaunchURLSpec *inLaunchSpec, const struct launch_parameters *params,
	CFURLRef *outLaunchedURL, pid_t *outApplicationPID);

OSStatus _LSOpenFromURLSpecWithParameters(const LSLaunchURLSpec *inLaunchSpec, CFArrayRef argv,
	CFDictionaryRef environment, CFURLRef *outLaunchedURL, pid_t *outApplicationPID)
{
	return _LSOpenFromURLSpecWithInitialEvent(inLaunchSpec, argv, environment, NULL, outLaunchedURL, outApplicationPID);
}

/*
 * A URL may be relative to a base URL (a path relative to the caller's current folder, such as open gives). What leaves
 * the process, a launched program's path and the URLs of its events, has no base to resolve it against.
 */
/*
 * For the URL of a file in the Contents/MacOS directory of an application bundle, the bundle; *executable is then
 * the name of the file. NULL for any other URL.
 */
static CFURLRef copy_bundle_of_executable(CFURLRef url, CFStringRef *executable)
{
	char path[PATH_MAX];
	struct stat info;
	char *name, *directory;
	size_t length;

	if (!CFURLGetFileSystemRepresentation(url, true, (UInt8 *) path, sizeof(path)) || stat(path, &info) != 0 || !S_ISREG(info.st_mode))
		return NULL;
	name = strrchr(path, '/');
	if (name == NULL)
		return NULL;
	*name++ = '\0';
	length = strlen(path);
	directory = length > strlen("/Contents/MacOS") ? path + length - strlen("/Contents/MacOS") : NULL;
	if (directory == NULL || strcmp(directory, "/Contents/MacOS") != 0)
		return NULL;
	*directory = '\0';
	length = strlen(path);
	if (length < 4 || strcasecmp(path + length - 4, ".app") != 0)
		return NULL;
	*executable = CFStringCreateWithFileSystemRepresentation(kCFAllocatorDefault, name);
	if (*executable == NULL)
		return NULL;
	return CFURLCreateFromFileSystemRepresentation(kCFAllocatorDefault, (const UInt8 *) path, length, true);
}

OSStatus _LSOpenFromURLSpecWithInitialEvent(const LSLaunchURLSpec *inLaunchSpec, CFArrayRef argv,
	CFDictionaryRef environment, const AppleEvent *initialEvent, CFURLRef *outLaunchedURL, pid_t *outApplicationPID)
{
	struct launch_parameters params = { argv, environment, initialEvent };
	LSLaunchURLSpec spec;
	CFURLRef app = NULL;
	CFMutableArrayRef items = NULL;
	OSStatus status;

	if (inLaunchSpec == NULL)
		return open_from_url_spec(inLaunchSpec, &params, outLaunchedURL, outApplicationPID);
	spec = *inLaunchSpec;
	if (spec.appURL != NULL)
	{
		CFURLRef bundle;

		spec.appURL = app = CFURLCopyAbsoluteURL(spec.appURL);
		/*
		 * QUIRK: the application URL may be that of a program in the Contents/MacOS directory of a bundle, the main
		 * executable or another one. That program is started, as the application of the bundle. Not documented.
		 * Evidence: black-box observation of -[NSWorkspace launchApplicationAtURL:options:configuration:error:] on
		 * macOS 10.14.4 (tier 2): the running application has the bundle's identifier and URL and the named
		 * executable, which receives the arguments. Test: tests/src/launchservices_bundle_executable.m
		 */
		bundle = app != NULL ? copy_bundle_of_executable(app, &params.executable) : NULL;
		if (bundle != NULL)
		{
			CFRelease(app);
			spec.appURL = app = bundle;
		}
	}
	if (spec.itemURLs != NULL)
	{
		items = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
		for (CFIndex i = 0; i < CFArrayGetCount(spec.itemURLs); i++)
		{
			CFURLRef absolute = CFURLCopyAbsoluteURL(CFArrayGetValueAtIndex(spec.itemURLs, i));

			CFArrayAppendValue(items, absolute);
			CFRelease(absolute);
		}
		spec.itemURLs = items;
	}
	status = open_from_url_spec(&spec, &params, outLaunchedURL, outApplicationPID);
	if (app != NULL)
		CFRelease(app);
	if (items != NULL)
		CFRelease(items);
	if (params.executable != NULL)
		CFRelease(params.executable);
	return status;
}

static OSStatus open_from_url_spec(const LSLaunchURLSpec *inLaunchSpec, const struct launch_parameters *params,
	CFURLRef *outLaunchedURL, pid_t *outApplicationPID)
{
	CFIndex count, i;
	CFURLRef url;
	OSStatus ret = noErr, temp;
	CFMutableArrayRef items;
	Boolean newInstance, print;

	if (outLaunchedURL != NULL)
		*outLaunchedURL = NULL;
	if (outApplicationPID != NULL)
		*outApplicationPID = 0;

	if (inLaunchSpec == NULL)
		return paramErr;

	count = inLaunchSpec->itemURLs != NULL ? CFArrayGetCount(inLaunchSpec->itemURLs) : 0;
	newInstance = (inLaunchSpec->launchFlags & kLSLaunchNewInstance) != 0;
	print = (inLaunchSpec->launchFlags & kLSLaunchAndPrint) != 0;

	if (inLaunchSpec->appURL != NULL)
	{
		/* The application opens all items, so it is launched once and handed the items as events. */
		return deliver_urls(inLaunchSpec->appURL, inLaunchSpec->itemURLs, newInstance, print, params, outLaunchedURL, outApplicationPID);
	}

	if (count == 0)
		return paramErr;

	items = CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks);
	for (i = 0; i < count; i++)
	{
		url = CFArrayGetValueAtIndex(inLaunchSpec->itemURLs, i);

		if (is_file_url(url))
		{
			/*
			 * An application bundle, or a single-file application, is opened like an application without items: a running instance
			 * is reopened unless a new one is asked for. Any other file is opened by its handler.
			 */
			if (is_application_url(url) || _LSIsSingleFileApplicationURL(url))
				temp = deliver_items(url, NULL, newInstance, print, params, outLaunchedURL, outApplicationPID);
			else if (is_folder_without_handler(url))
				/* No application is registered for folders (Finder is not installed): the host's file manager shows it. */
				temp = _LSOpenFileOnHost(url, FALSE);
			else
			{
				CFArrayAppendValue(items, url);
				continue;
			}
		}
		else if (_LSIsHostOpenURL(url))
		{
			temp = _LSOpenURLOnHost(url);
		}
		else
		{
			CFArrayAppendValue(items, url);
			continue;
		}

		if (temp != noErr)
			ret = temp;
	}

	if (CFArrayGetCount(items) > 0)
	{
		temp = open_items_with_handlers(items, newInstance, print, params, outLaunchedURL, outApplicationPID);
		if (temp != noErr)
			ret = temp;
	}
	CFRelease(items);
	return ret;
}

OSStatus _LSLaunchApplication(CFURLRef appPath)
{
	return launch_application_pid(appPath, NULL, NULL);
}

/*
 * The variables that name the host's window system (X11 or Wayland) and the AppKit backend for it.
 * On macOS an application opened through LaunchServices joins the caller's login session and so its
 * window server; here the window server is the host display the caller's own variables name, which
 * the container's launchd lacks when the container was started from a terminal without them.
 */
static const char *const window_system_variables[] = {
	"DISPLAY",
	"WAYLAND_DISPLAY",
	"XAUTHORITY",
	"XDG_RUNTIME_DIR",
	"DARLING_APPKIT_BACKEND",
};

static char *copy_cfstring_utf8(CFStringRef string)
{
	CFIndex size;
	char *result;

	if (string == NULL || CFGetTypeID(string) != CFStringGetTypeID())
		return NULL;
	size = CFStringGetMaximumSizeForEncoding(CFStringGetLength(string), kCFStringEncodingUTF8) + 1;
	result = malloc(size);
	if (result != NULL && !CFStringGetCString(string, result, size, kCFStringEncodingUTF8))
	{
		free(result);
		result = NULL;
	}
	return result;
}

static void free_string_list(char **list)
{
	if (list == NULL)
		return;
	for (char **p = list; *p != NULL; p++)
		free(*p);
	free(list);
}

/* The new process's arguments: the executable, then the CFStrings of argv. NULL if one is not a string. */
static char **copy_arguments(const char *exec, CFArrayRef argv)
{
	CFIndex count = argv != NULL ? CFArrayGetCount(argv) : 0;
	char **result = calloc(count + 2, sizeof(char *));

	if (result == NULL)
		return NULL;
	result[0] = strdup(exec);
	if (result[0] == NULL)
		goto fail;
	for (CFIndex i = 0; i < count; i++)
	{
		result[i + 1] = copy_cfstring_utf8(CFArrayGetValueAtIndex(argv, i));
		if (result[i + 1] == NULL)
			goto fail;
	}
	return result;

fail:
	free_string_list(result);
	return NULL;
}

/*
 * NAME=value entries set in the new process on top of launchd's environment: the caller's window
 * system variables, then the requested environment (which wins). NULL if an entry is not a string.
 */
static char **copy_environment(CFDictionaryRef environment)
{
	const size_t nvars = sizeof(window_system_variables) / sizeof(window_system_variables[0]);
	CFIndex count = environment != NULL ? CFDictionaryGetCount(environment) : 0;
	char **result = calloc(nvars + count + 1, sizeof(char *));
	size_t n = 0;

	if (result == NULL)
		return NULL;

	for (size_t i = 0; i < nvars; i++)
	{
		const char *value = getenv(window_system_variables[i]);
		CFStringRef key;
		Boolean requested;

		if (value == NULL)
			continue;
		key = CFStringCreateWithCString(kCFAllocatorDefault, window_system_variables[i], kCFStringEncodingUTF8);
		requested = environment != NULL && key != NULL && CFDictionaryContainsKey(environment, key);
		if (key != NULL)
			CFRelease(key);
		if (requested)
			continue;
		if (asprintf(&result[n], "%s=%s", window_system_variables[i], value) < 0)
		{
			result[n] = NULL;
			goto fail;
		}
		n++;
	}

	if (count > 0)
	{
		const void **keys = malloc(count * sizeof(void *)), **values = malloc(count * sizeof(void *));

		if (keys == NULL || values == NULL)
		{
			free(keys);
			free(values);
			goto fail;
		}
		CFDictionaryGetKeysAndValues(environment, keys, values);
		for (CFIndex i = 0; i < count; i++)
		{
			char *key = copy_cfstring_utf8(keys[i]), *value = copy_cfstring_utf8(values[i]);

			if (key == NULL || value == NULL || key[0] == 0 || strchr(key, '=') != NULL ||
					asprintf(&result[n], "%s=%s", key, value) < 0)
			{
				result[n] = NULL;
				free(key);
				free(value);
				free(keys);
				free(values);
				goto fail;
			}
			n++;
			free(key);
			free(value);
		}
		free(keys);
		free(values);
	}
	return result;

fail:
	free_string_list(result);
	return NULL;
}

/*
 * The launchd label of a new application process. Every launch is its own job, so that a new
 * instance never finds the job of a running (or exited but not yet removed) one with the same
 * name: launchd would answer with that process instead of starting a new one.
 */
static char *copy_job_label(CFURLRef appPath, const char *name)
{
	CFBundleRef bundle = CFBundleCreate(kCFAllocatorDefault, appPath);
	CFStringRef identifier = bundle != NULL ? CFBundleGetIdentifier(bundle) : NULL;
	char *base = copy_cfstring_utf8(identifier), *label = NULL;
	uuid_t uuid;
	uuid_string_t uuidString;

	if (bundle != NULL)
		CFRelease(bundle);
	uuid_generate_random(uuid);
	uuid_unparse_upper(uuid, uuidString);
	if (asprintf(&label, "application.%s.%s", base != NULL ? base : name, uuidString) < 0)
		label = NULL;
	free(base);
	return label;
}

/*
 * Which architecture of a universal application is launched.
 *
 * Launch Services passes the order of architectures to launchd as the job's BinaryOrderPreference, which becomes the
 * binary preferences of posix_spawn (posix_spawnattr_setbinpref_np). Without any of the settings below nothing is
 * passed, and the system chooses as it always has.
 *
 * The settings, in the order of their effect (Information Property List Key Reference: LSArchitecturePriority,
 * LSRequiresNativeExecution; Universal Binary Programming Guidelines, appendix on Rosetta: LSPrefersPPC and the
 * "Open using Rosetta" option of the Info window):
 *  - the user's "Open using Rosetta" setting of the application, else its Info.plist key LSPrefersPPC: the PowerPC
 *    architecture comes first;
 *  - the Info.plist array LSArchitecturePriority (i386, x86_64, ppc, ppc64) in its order;
 *  - LSRequiresNativeExecution: the PowerPC architectures are left out of the list whatever asks for them, and an
 *    application that has only PowerPC code is not launched (kLSNoExecutableErr).
 * Names this system cannot run (ppc64, ppc when it has no PowerPC support, any name it does not know) are skipped, and
 * the list ends with CPU_TYPE_ANY, so that an unusable list is the regular choice and not a failure. Black-box
 * observation of Mac OS X 10.14.4 (tier 2, a universal i386 and x86_64 application): the first usable name of
 * LSArchitecturePriority is the one launched; a list of only a PowerPC name launches the regular architecture; an
 * application that is not universal is launched whatever the list says.
 *
 * Not documented, and chosen here: the place of the user's setting is the dictionary LSOpenUsingRosetta of the
 * preferences domain com.apple.LaunchServices, which maps the application's bundle identifier (its path if it has
 * none) to a boolean; the error for a native-only launch of a PowerPC application is kLSNoExecutableErr.
 */
#define LS_BINPREF_MAX 4

static cpu_type_t ls_architecture_from_name(CFStringRef name)
{
	if (CFStringCompare(name, CFSTR("i386"), 0) == kCFCompareEqualTo)
		return CPU_TYPE_I386;
	if (CFStringCompare(name, CFSTR("x86_64"), 0) == kCFCompareEqualTo)
		return CPU_TYPE_X86_64;
	if (CFStringCompare(name, CFSTR("ppc"), 0) == kCFCompareEqualTo)
		return CPU_TYPE_POWERPC;
	return 0;
}

#if defined(__arm64__)
/* What mldr says about the programs it can run besides arm64 ones (darling/commpage_caps.h) */
static uint8_t ls_arm64_guests(void)
{
	return *(const volatile uint8_t *) DARLING_COMMPAGE_ARM64_GUESTS_ADDRESS;
}
#endif

static Boolean ls_ppc_runnable(void)
{
#if defined(__ppc__)
	return TRUE;
#elif defined(__x86_64__) || defined(__i386__)
	return (*(const uint64_t *) _COMM_PAGE_CPU_CAPABILITIES64 & DARLING_COMMPAGE_CAP_PPC_GUEST) != 0;
#elif defined(__arm64__)
	return (ls_arm64_guests() & DARLING_COMMPAGE_ARM64_PPC_GUEST) != 0;
#else
	return FALSE;
#endif
}

static Boolean ls_info_true(CFDictionaryRef info, CFStringRef key)
{
	CFTypeRef value = info != NULL ? CFDictionaryGetValue(info, key) : NULL;

	if (value != NULL && CFGetTypeID(value) == CFBooleanGetTypeID())
		return CFBooleanGetValue(value);
	if (value != NULL && CFGetTypeID(value) == CFStringGetTypeID())
		return CFStringCompare(value, CFSTR("YES"), kCFCompareCaseInsensitive) == kCFCompareEqualTo ||
			CFStringCompare(value, CFSTR("1"), 0) == kCFCompareEqualTo;
	return FALSE;
}

/* The user's setting for the application: 1 for on, 0 for off, -1 when there is none. */
static int ls_user_open_using_rosetta(CFURLRef appURL, CFDictionaryRef info)
{
	CFTypeRef settings = CFPreferencesCopyAppValue(CFSTR("LSOpenUsingRosetta"), CFSTR("com.apple.LaunchServices"));
	CFStringRef key = info != NULL ? CFDictionaryGetValue(info, CFSTR("CFBundleIdentifier")) : NULL;
	CFStringRef path = NULL;
	CFTypeRef value = NULL;
	int result = -1;

	if (settings == NULL)
		return -1;
	if (CFGetTypeID(settings) == CFDictionaryGetTypeID())
	{
		if (key != NULL && CFGetTypeID(key) == CFStringGetTypeID())
			value = CFDictionaryGetValue(settings, key);
		if (value == NULL)
		{
			path = CFURLCopyFileSystemPath(appURL, kCFURLPOSIXPathStyle);
			if (path != NULL)
				value = CFDictionaryGetValue(settings, path);
		}
		if (value != NULL && CFGetTypeID(value) == CFBooleanGetTypeID())
			result = CFBooleanGetValue(value) ? 1 : 0;
	}
	if (path != NULL)
		CFRelease(path);
	CFRelease(settings);
	return result;
}

/*
 * The preferences for the application, in prefs; returns how many (0 for none: the regular choice). `user` is the
 * user's setting (see above), `ppc` whether PowerPC code can be run.
 */
static size_t ls_architecture_preferences(CFDictionaryRef info, int user, Boolean ppc, cpu_type_t prefs[LS_BINPREF_MAX])
{
	Boolean native_only = ls_info_true(info, CFSTR("LSRequiresNativeExecution"));
	CFArrayRef priority = info != NULL ? CFDictionaryGetValue(info, CFSTR("LSArchitecturePriority")) : NULL;
	Boolean prefers_ppc = user >= 0 ? user == 1 : ls_info_true(info, CFSTR("LSPrefersPPC"));
	size_t count = 0;

	if (prefers_ppc && ppc && !native_only)
		prefs[count++] = CPU_TYPE_POWERPC;

	if (priority != NULL && CFGetTypeID(priority) == CFArrayGetTypeID())
	{
		CFIndex n = CFArrayGetCount(priority);

		for (CFIndex i = 0; i < n && count < LS_BINPREF_MAX - 1; i++)
		{
			CFStringRef name = CFArrayGetValueAtIndex(priority, i);
			cpu_type_t type;
			Boolean seen = FALSE;

			if (CFGetTypeID(name) != CFStringGetTypeID())
				continue;
			type = ls_architecture_from_name(name);
			if (type == 0 || (type == CPU_TYPE_POWERPC && (native_only || !ppc)))
				continue;
			for (size_t j = 0; j < count; j++)
				seen = seen || prefs[j] == type;
			if (!seen)
				prefs[count++] = type;
		}
	}

	if (count == 0)
		return 0;
	prefs[count++] = CPU_TYPE_ANY;
	for (size_t j = count; j < LS_BINPREF_MAX; j++)
		prefs[j] = 0;
	return count;
}

static uint32_t ls_be32(const unsigned char *p)
{
	return ((uint32_t) p[0] << 24) | ((uint32_t) p[1] << 16) | ((uint32_t) p[2] << 8) | p[3];
}

/* Whether the executable has code that is not PowerPC. Anything that cannot be read or is not Mach-O counts as yes. */
static Boolean ls_executable_has_native_code(const char *path)
{
	unsigned char header[1024];
	ssize_t got;
	uint32_t magic;
	int fd = open(path, O_RDONLY);

	if (fd < 0)
		return TRUE;
	got = read(fd, header, sizeof(header));
	close(fd);
	if (got < 8)
		return TRUE;

	magic = ls_be32(header);
	if (magic == 0xcafebabe || magic == 0xcafebabf)
	{
		size_t width = magic == 0xcafebabe ? 20 : 32;
		uint32_t count = ls_be32(header + 4);

		if (count > (size_t) (got - 8) / width)
			return TRUE;
		for (uint32_t i = 0; i < count; i++)
		{
			uint32_t type = ls_be32(header + 8 + (size_t) i * width);

			if (type != CPU_TYPE_POWERPC && type != CPU_TYPE_POWERPC64)
				return TRUE;
		}
		return FALSE;
	}
	/* a thin file in the byte order of PowerPC (the magic reads as MH_MAGIC or MH_MAGIC_64 big endian) */
	if (magic == 0xfeedface || magic == 0xfeedfacf)
	{
		uint32_t type = ls_be32(header + 4);

		return type != CPU_TYPE_POWERPC && type != CPU_TYPE_POWERPC64;
	}
	return TRUE;
}

/*
 * QUIRK: an application whose executable is missing or not a program is refused before anything is started, with an
 * error for each. launchd can't tell: it reports a job whose exec failed as started. Not documented.
 * Evidence: black-box observation of LSOpenCFURLRef on macOS 26.7.3 and 10.14.4 (tier 2); a "#!" script whose
 * interpreter is not there (fnfErr) was observed on 10.14.4. Whatever Darling's execve runs is let through, also where macOS refuses it (kLSUnknownErr without execute permission), except for formats that only the
 * host's binfmt_misc knows, MacBinary files and classic programs with their resources in a .rsrc file.
 * Test: tests/src/launchservices_unusable_executable.m
 */
static OSStatus ls_check_executable(const char *path)
{
	unsigned char header[256];
	Boolean text = TRUE, classic = FALSE;
	ssize_t got;
	CFURLRef url;
	int fd = open(path, O_RDONLY);

	if (fd < 0)
		return errno == ENOENT ? kLSNoExecutableErr : noErr;
	got = read(fd, header, sizeof(header) - 1);
	close(fd);
	if (got < 0)
		return noErr;
	header[got] = '\0';

	if (got >= 4)
	{
		switch (ls_be32(header))
		{
			case 0xfeedface: case 0xcefaedfe: case 0xfeedfacf: case 0xcffaedfe: /* Mach-O */
			case 0xcafebabe: case 0xcafebabf: /* universal */
			case 0x7f454c46: /* ELF, a host program */
				return noErr;
		}
		/* a script; execve takes one without "#!" too */
		for (size_t i = 0; i < 4; i++)
			text = text && header[i] >= 0x20 && header[i] < 0x7f;
		if (header[0] == '#' && header[1] == '!')
		{
			char *interpreter = (char *) header + 2;
			struct stat info;

			interpreter += strspn(interpreter, " \t");
			interpreter[strcspn(interpreter, " \t\r\n")] = '\0';
			/* a relative one depends on the directory the job starts in */
			return interpreter[0] == '/' && stat(interpreter, &info) != 0 ? fnfErr : noErr;
		}
		if (text)
			return noErr;
	}

	/* a classic program can have an empty data fork; execve runs the applications of the Apple IIgs too */
	url = CFURLCreateFromFileSystemRepresentation(kCFAllocatorDefault, (const UInt8 *) path, strlen(path), FALSE);
	if (url != NULL)
	{
		classic = _LSIsClassicProgramURL(url) || _LSIsIIgsApplicationURL(url);
		CFRelease(url);
	}
	return classic ? noErr : kLSExecutableIncorrectFormat;
}

/*
 * An arm64 system may not be able to run Intel programs: mldr has no emulator for them, or the host's kernel gives
 * too little address space for the x86_64 one. An executable with nothing else is refused here, as an unusable one is
 * above. A process that runs as x86_64 itself has x86_64, so it is not checked.
 */
static OSStatus ls_check_architectures(const char *path)
{
#if defined(__arm64__)
	const uint8_t guests = ls_arm64_guests();
	const Boolean no_x86_64 = (guests & DARLING_COMMPAGE_ARM64_NO_X86_64) != 0;
	const Boolean no_i386 = (guests & DARLING_COMMPAGE_ARM64_NO_I386) != 0;
	unsigned char header[1024];
	ssize_t got;
	int fd;

	if (!no_x86_64 && !no_i386)
		return noErr;
	fd = open(path, O_RDONLY);
	if (fd < 0)
		return noErr;
	got = read(fd, header, sizeof(header));
	close(fd);
	if (got > 0 && ls_no_runnable_slice(header, (size_t) got, no_x86_64, no_i386))
		return kLSExecutableIncorrectFormat;
#endif
	return noErr;
}

/*
 * A classic application (a single file) is a launchd job like any application, run by the classic launcher with
 * the path of the file. Documents reach an application that takes high-level events as Apple events; one that takes
 * none gets them as further paths of the launcher, which hands them on as its application parameters.
 */
/*
 * A classic application is one file without a bundle identifier, so its running processes are known by the file: the
 * label of its launchd job starts with the file's device and inode numbers.
 */
static Boolean classic_job_prefix(const char *path, char *prefix, size_t size)
{
	struct stat st;

	if (stat(path, &st) != 0)
		return false;
	snprintf(prefix, size, "application.classic.%llu.%llu.", (unsigned long long) st.st_dev, (unsigned long long) st.st_ino);
	return true;
}

struct classic_search
{
	const char *prefix;
	pid_t pid;
};

static void match_classic_job(const launch_data_t job, const char *label, void *context)
{
	struct classic_search *search = context;
	launch_data_t pid;

	if (search->pid != 0 || strncmp(label, search->prefix, strlen(search->prefix)) != 0 ||
			launch_data_get_type(job) != LAUNCH_DATA_DICTIONARY)
		return;
	/* a job whose process has exited has no PID */
	pid = launch_data_dict_lookup(job, LAUNCH_JOBKEY_PID);
	if (pid != NULL)
		search->pid = (pid_t) launch_data_get_integer(pid);
}

/* The process that runs the classic application of the file, or 0. */
static pid_t find_classic_instance(CFURLRef appURL)
{
	char path[PATH_MAX], prefix[128];
	struct classic_search search = { prefix, 0 };
	launch_data_t request, reply;

	if (!CFURLGetFileSystemRepresentation(appURL, true, (UInt8 *) path, sizeof(path)) ||
			!classic_job_prefix(path, prefix, sizeof(prefix)))
		return 0;
	request = launch_data_new_string(LAUNCH_KEY_GETJOBS);
	reply = launch_msg(request);
	launch_data_free(request);
	if (reply == NULL)
		return 0;
	if (launch_data_get_type(reply) == LAUNCH_DATA_DICTIONARY)
		launch_data_dict_iterate(reply, match_classic_job, &search);
	launch_data_free(reply);
	return search.pid;
}

/* The job's name in the environment of its program, as launchd gives it on macOS; LaunchCFMApp knows by it that the program was
   not started from a shell. Darling's launchd sets it only for XPC services. */
static char **add_job_name(char **env, const char *label)
{
	size_t i, n = 0;
	char **result, *entry;

	for (i = 0; env[i] != NULL; i++)
		if (strncmp(env[i], "XPC_SERVICE_NAME=", sizeof("XPC_SERVICE_NAME=") - 1) != 0)
			env[n++] = env[i];
		else
			free(env[i]);
	env[n] = NULL;
	result = realloc(env, (n + 2) * sizeof(char *));
	if (result == NULL || asprintf(&entry, "XPC_SERVICE_NAME=%s", label) < 0)
		return result != NULL ? result : env;
	result[n] = entry;
	result[n + 1] = NULL;
	return result;
}

static OSStatus launch_classic_pid(CFURLRef appPath, const struct launch_parameters *params, pid_t *outPid)
{
	char path[PATH_MAX], **env = NULL, *label = NULL, **argv = NULL;
	int argc = 0;
	CFIndex documents = params != NULL && params->documents != NULL ? CFArrayGetCount(params->documents) : 0;
	Boolean printing = documents > 0 && params->printDocuments;
	Boolean iigs = !_LSIsClassicApplicationURL(appPath) && _LSIsIIgsApplicationURL(appPath);
	struct spawn_via_launchd_attr attr;
	pid_t pid;
	OSStatus status = paramErr;

	if (!CFURLGetFileSystemRepresentation(appPath, true, (UInt8 *) path, sizeof(path)))
		return paramErr;
	env = copy_environment(params != NULL ? params->environment : NULL);
	if (env == NULL)
		goto cleanup;
	status = memFullErr;
	{
		char prefix[128];
		uuid_t uuid;
		uuid_string_t text;

		uuid_generate_random(uuid);
		uuid_unparse_upper(uuid, text);
		if (!classic_job_prefix(path, prefix, sizeof(prefix)) || asprintf(&label, "%s%s", prefix, text) < 0)
			label = NULL;
	}
	if (label == NULL)
		goto cleanup;

	env = add_job_name(env, label);

	/* LaunchCFMApp <application> [-print] [document...], LaunchIIgsApp [--print] <application> [document...] */
	argv = calloc(documents + 4, sizeof(char *));
	if (argv == NULL)
		goto cleanup;
	argv[argc++] = iigs ? LS_IIGS_LAUNCHER : LS_CLASSIC_LAUNCHER;
	if (printing && iigs)
		argv[argc++] = "--print";
	argv[argc++] = path;
	if (printing && !iigs)
		argv[argc++] = "-print";
	for (CFIndex i = 0; i < documents; i++)
	{
		char document[PATH_MAX];

		if (CFURLGetFileSystemRepresentation(CFArrayGetValueAtIndex(params->documents, i), true, (UInt8 *) document, sizeof(document))
				&& (argv[argc] = strdup(document)) != NULL)
			argc++;
	}
	memset(&attr, 0, sizeof(attr));
	attr.spawn_env = (const char *const *) env;
	pid = spawn_via_launchd(label, (const char *const *) argv, &attr);
	if (pid < 0)
	{
		LS_LOG_ERROR("LaunchServices: launchd could not spawn the launcher of a single-file application: %d", errno);
		status = kLSApplicationNotFoundErr;
		goto cleanup;
	}
	if (outPid != NULL)
		*outPid = pid;
	status = noErr;

cleanup:
	if (argv != NULL)
	{
		int first = printing ? 3 : 2;

		for (int i = first; i < argc; i++)
			free(argv[i]);
		free(argv);
	}
	free(label);
	free_string_list(env);
	return status;
}

static OSStatus launch_application_pid(CFURLRef appPath, const struct launch_parameters *params, pid_t *outPid)
{
	CFStringRef executable = NULL, bundleName = NULL;
	CFDictionaryRef infoPlist = NULL;
	cpu_type_t binpref[LS_BINPREF_MAX] = { 0 };
	size_t binprefCount = 0;
	CFIndex nameSize = 0, execSize = 0;
	CFURLRef pre = NULL, url_plus_exec = NULL;
	pid_t pid = -1;
	char *name = NULL, *exec = NULL, *label = NULL, **argv = NULL, **env = NULL;
	struct spawn_via_launchd_attr attr;
	OSStatus status = kLSApplicationNotFoundErr;

	if (_LSIsClassicApplicationURL(appPath))
	{
		// Registered as any application that is opened is, so that its documents find it
		LSRegisterURL(appPath, false);
		return launch_classic_pid(appPath, params, outPid);
	}
	/* Nothing says which documents an application of the Apple IIgs opens, so it is not registered. */
	if (_LSIsIIgsApplicationURL(appPath))
		return launch_classic_pid(appPath, params, outPid);

	/* Read info.plist, find path to main executable */
	get_main_executable_info(appPath, &executable, &bundleName, &infoPlist);
	if (params != NULL && params->executable != NULL)
	{
		if (executable != NULL)
			CFRelease(executable);
		executable = CFRetain(params->executable);
	}
	if (executable == NULL)
	{
		goto cleanup;
	}

	url_plus_exec = CFURLCreateCopyAppendingPathComponent(kCFAllocatorDefault, appPath, CFSTR("Contents"), TRUE);
	if (!url_plus_exec)
		goto cleanup;

	pre = CFURLCreateCopyAppendingPathComponent(kCFAllocatorDefault, url_plus_exec, CFSTR("MacOS"), TRUE);
	CFRelease(url_plus_exec);
	url_plus_exec = NULL;
	if (!pre)
		goto cleanup;

	url_plus_exec = CFURLCreateCopyAppendingPathComponent(kCFAllocatorDefault, pre, executable, FALSE);
	CFRelease(pre);
	pre = NULL;
	if (!url_plus_exec)
		goto cleanup;

	/* Launch the executable */
	CFStringRef execPath = CFURLCopyFileSystemPath(url_plus_exec, kCFURLPOSIXPathStyle);
	CFRelease(url_plus_exec);
	url_plus_exec = NULL;
	if (!execPath)
		goto cleanup;

	/* Try to use CFBundleName first */
	if (bundleName == NULL)
		bundleName = CFStringCreateCopy(kCFAllocatorDefault, execPath);
	if (!bundleName)
	{
		CFRelease(execPath);
		goto cleanup;
	}

	nameSize = CFStringGetMaximumSizeOfFileSystemRepresentation(bundleName);
	name = malloc(nameSize);
	if (!name)
	{
		CFRelease(execPath);
		goto cleanup;
	}
	CFStringGetFileSystemRepresentation(bundleName, name, nameSize);

	execSize = CFStringGetMaximumSizeOfFileSystemRepresentation(execPath);
	exec = malloc(execSize);
	if (!exec)
	{
		CFRelease(execPath);
		goto cleanup;
	}
	CFStringGetFileSystemRepresentation(execPath, exec, execSize);
	CFRelease(execPath);

	/* Arguments and environment variables that are not strings are a bad parameter. */
	status = paramErr;
	argv = copy_arguments(exec, params != NULL ? params->argv : NULL);
	env = copy_environment(params != NULL ? params->environment : NULL);
	if (argv == NULL || env == NULL)
		goto cleanup;

	status = memFullErr;
	label = copy_job_label(appPath, name);
	if (label == NULL)
		goto cleanup;

	/* The architecture of a universal application (see ls_architecture_preferences) */
	binprefCount = ls_architecture_preferences(infoPlist, ls_user_open_using_rosetta(appPath, infoPlist),
		ls_ppc_runnable(), binpref);
	if (ls_info_true(infoPlist, CFSTR("LSRequiresNativeExecution")) && !ls_executable_has_native_code(exec))
	{
		status = kLSNoExecutableErr;
		goto cleanup;
	}

	status = ls_check_executable(exec);
	if (status == noErr)
		status = ls_check_architectures(exec);
	if (status != noErr)
		goto cleanup;

	/*
	 * QUIRK: an application opened through LaunchServices is registered before it starts, wherever it is,
	 * so its declarations (document types, exported and imported types) are known in every process by the
	 * time its main() runs. A failure to register does not stop the launch. Evidence: black-box observation
	 * on macOS 26.7.3 (tier 2): a bundle in a temporary directory declaring an exported type that conforms
	 * to com.apple.package, opened with open(1), sees NSURLIsPackageKey true for a directory of that type
	 * already at the start of main(), lsregister -dump lists it, and other processes get true too.
	 * Test: tests/src/launch_registration.m (opened cases).
	 */
	LSRegisterURL(appPath, false);

	memset(&attr, 0, sizeof(attr));
	attr.spawn_env = (const char *const *) env;
	if (binprefCount > 0)
	{
		attr.spawn_binpref = binpref;
		attr.spawn_binpref_cnt = binprefCount;
	}

	/* Applications are launchd jobs, as on macOS. */
	pid = spawn_via_launchd(label, (const char *const *) argv, &attr);
	if (pid < 0)
	{
#ifndef DARLING_NO_OS_LOG
		LS_LOG_ERROR("LaunchServices: launchd could not spawn %{public}s: %{darwin.errno}d", exec, errno);
#else
		LS_LOG_ERROR("LaunchServices: launchd could not spawn %s: %m", exec);
#endif
		status = kLSApplicationNotFoundErr;
		goto cleanup;
	}

	if (outPid != NULL)
		*outPid = pid;
	status = noErr;

cleanup:
	if (name)
		free(name);
	if (exec)
		free(exec);
	free(label);
	free_string_list(argv);
	free_string_list(env);
	if (executable)
		CFRelease(executable);
	if (bundleName)
		CFRelease(bundleName);
	if (infoPlist)
		CFRelease(infoPlist);

	return status;
}

static void get_main_executable_info(CFURLRef appURL, CFStringRef *exec, CFStringRef *bundleName, CFDictionaryRef *info)
{
	CFURLRef pre = CFURLCreateCopyAppendingPathComponent(kCFAllocatorDefault, appURL, CFSTR("Contents"), TRUE);
	CFURLRef info_plist_url = CFURLCreateCopyAppendingPathComponent(kCFAllocatorDefault, pre, CFSTR("Info.plist"), FALSE);
	CFReadStreamRef rs = CFReadStreamCreateWithFile(kCFAllocatorDefault, info_plist_url);
	CFDictionaryRef info_plist;
	CFStringRef ret = NULL;

	/* TODO: Simplify by using CFBundleGetInfoDictionary */

	*exec = NULL;
	*bundleName = NULL;
	*info = NULL;

	CFRelease(pre);

	if (!CFReadStreamOpen(rs))
		goto err_pre_info;

	info_plist = CFPropertyListCreateWithStream(kCFAllocatorDefault, rs, 0, 0, NULL, NULL);
	if (info_plist == NULL)
		goto err_close;

	if (CFGetTypeID(info_plist) != CFDictionaryGetTypeID())
		goto err;

	ret = CFDictionaryGetValue(info_plist, CFSTR("CFBundleExecutable"));
	if (ret != NULL)
		ret = CFStringCreateCopy(kCFAllocatorDefault, ret);

	*exec = ret;

	ret = CFDictionaryGetValue(info_plist, CFSTR("CFBundleName"));
	if (ret != NULL)
		*bundleName = CFStringCreateCopy(kCFAllocatorDefault, ret);

	*info = CFRetain(info_plist);

err:
	CFRelease(info_plist);
err_close:
	CFReadStreamClose(rs);
err_pre_info:
	CFRelease(rs);
	CFRelease(info_plist_url);
}

// QUIRK: the macOS CoreServicesInternal calls this private function. When Darling's LaunchServices does not
// define it, dyld keeps the shared cache's own definition, which allocates through the cache's libc++abi
// (whose libc++ initializer never runs) and aborts with "typed operator new being invoked before its static
// initializer" (darlinghq/darling#1733, seen starting Xcode). The name comes from a public crash trace
// (https://github.com/bambulab/BambuStudio/issues/12747); the signature is unknown, so this takes no
// arguments it reads, registers nothing and returns NULL so a caller that reads a result gets a defined one.
void* _LSRegisterFilePropertyProvider(void)
{
	return NULL;
}

// Stubs: private LaunchServices functions that programs import by name. Their parameters are not established; each
// returns NULL. The version helpers _LSGetVersionFromString and _LSVersionNumberCompare (the comparator) were
// probed on macOS by X75 and X75b, but the layouts tried crashed or were ambiguous, so their semantics are
// unknown and no probe is pending. A NULL from _LSVersionNumberCompare reads as 0, which a caller takes as
// "equal"; that is accepted only because the alternative on this path today is a dyld trap. The NULL is only the
// return value: the layouts tried for _LSGetVersionFromString pass an out-parameter the stub cannot declare, so a
// caller that expects one reads its own uninitialized buffer. _LSOpenURLWithCompletionHandler takes a completion
// block that the stub never runs, so a caller awaiting the callback waits forever.
// Test: tests/launchservices-private-symbols.c
void* _LSCompareASNs(void)
{
	return NULL;
}

void* _LSCopyApplicationsWithPath(void)
{
	return NULL;
}

void* _LSCopyFrontUIApplication(void)
{
	return NULL;
}

void* _LSGetVersionFromString(void)
{
	return NULL;
}

void* _LSKillApplication(void)
{
	return NULL;
}

void* _LSOpenApplicationURL(void)
{
	return NULL;
}

void* _LSOpenURLWithCompletionHandler(void)
{
	return NULL;
}

void* _LSSetApplicationInformation(void)
{
	return NULL;
}

void* _LSVersionNumberCompare(void)
{
	return NULL;
}

// Observed on macOS 26.7.3: up to three numbers with a dot between them. What comes before the first digit is skipped,
// and the first other character ends the version. Test: tests/src/launchservices_version_numbers.c
LSVersionNumber _LSMakeVersionNumber(uint64_t major, uint64_t minor, uint64_t patch)
{
	return (LSVersionNumber) { major, minor, patch, 0 };
}

LSVersionNumber _LSVersionNumberMakeWithString(CFStringRef string)
{
	uint64_t parts[3] = { 0, 0, 0 };
	CFIndex length = string ? CFStringGetLength(string) : 0, i = 0;
	CFStringInlineBuffer buffer;
	if (string)
		CFStringInitInlineBuffer(string, &buffer, CFRangeMake(0, length));
	#define DIGIT_AT(index) ((index) < length ? (unsigned) CFStringGetCharacterFromInlineBuffer(&buffer, index) - '0' : 10u)
	while (i < length && DIGIT_AT(i) > 9)
		i++;
	for (int part = 0; part < 3; part++) {
		for (; DIGIT_AT(i) <= 9; i++)
			parts[part] = parts[part] * 10 + DIGIT_AT(i);
		if (i >= length || CFStringGetCharacterFromInlineBuffer(&buffer, i) != '.')
			break;
		i++;
	}
	#undef DIGIT_AT
	return _LSMakeVersionNumber(parts[0], parts[1], parts[2]);
}

uint64_t _LSVersionNumberGetMajorComponent(LSVersionNumber version)
{
	return version.major;
}

// 0 on a hosted Mac with macOS 26.7.3, which has no AirDrop either.
Boolean _CSDeviceSupportsAirDrop(void)
{
	return false;
}

// Observed via clean-room probe (in6-probe8-20261226, p-qt-cs) on macOS 26: call(0) == NULL.
// Non-zero session IDs (including kLSDefaultSessionID = -2) are unprobed and return NULL.
CFArrayRef _LSCopyRunningApplicationArray(LSSessionID sessionID)
{
	(void)sessionID;
	return NULL;
}
