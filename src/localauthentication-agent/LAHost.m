/*
This file is part of Darling.

Copyright (C) 2027 Lubos Dolezel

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

#import "LAHost.h"
#include "LAAgentProtocol.h"
#include <CommonCrypto/CommonDigest.h>
#include <LocalAuthentication/LAPublicDefines.h>
#include <darling_dbus.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define FPRINT "net.reactivated.Fprint"
#define FPRINT_MANAGER FPRINT ".Manager"
#define FPRINT_MANAGER_PATH "/net/reactivated/Fprint/Manager"
#define FPRINT_DEVICE FPRINT ".Device"
#define POLKIT "org.freedesktop.PolicyKit1"
#define POLKIT_AUTHORITY POLKIT ".Authority"
#define POLKIT_PATH "/org/freedesktop/PolicyKit1/Authority"
#define POLKIT_ACTION "org.darlinghq.darling.authenticate-user"

enum {
	// The host starts fprintd on demand, and the device calls open a USB device and talk to it.
	start_ms = 15000,
	method_ms = 10000,
	setup_ms = 20000,
	// How long the other way to authenticate waits for a service that does not answer.
	alternative_ms = 5000,
	// For an availability check after one that a service left without an answer.
	silent_ms = 250,
	cleanup_ms = 3000,
	retry_ms = 500,
	reader_check_ms = 2000,
	unavailable_ms = 5000,
	poll_ms = 40,
};

struct host_bus {
	const struct darling_dbus *api;
	DBusConnection *connection;
	NSString *name;
	NSString *fingerOwner;
	NSString *device;
	NSMutableArray *signals;
	bool deviceLost;
	bool probe;
	uint64_t deadline; // no call waits longer
};

enum unavailable_service { SYSTEM_BUS, FINGERPRINT, PASSWORD, SERVICE_COUNT };

static pthread_mutex_t sharedLock = PTHREAD_MUTEX_INITIALIZER;
static uint64_t unavailableUntil[SERVICE_COUNT];
static bool silent[SERVICE_COUNT];
static struct la_lockout lockout;

static uint64_t milliseconds(void)
{
	struct timespec time;
	clock_gettime(CLOCK_MONOTONIC, &time);
	return (uint64_t)time.tv_sec * 1000 + time.tv_nsec / 1000000;
}

static enum la_choice currentChoice(const int *choice)
{
	return choice ? __atomic_load_n(choice, __ATOMIC_ACQUIRE) : LA_CHOICE_NONE;
}

static bool unavailable(enum unavailable_service service)
{
	pthread_mutex_lock(&sharedLock);
	bool cached = milliseconds() < unavailableUntil[service];
	pthread_mutex_unlock(&sharedLock);
	return cached;
}

static void rememberUnavailable(enum unavailable_service service)
{
	pthread_mutex_lock(&sharedLock);
	unavailableUntil[service] = milliseconds() + unavailable_ms;
	pthread_mutex_unlock(&sharedLock);
}

// A service that does not answer may be starting. It counts as silent, not as missing: the
// next availability checks wait only a moment for it, until it has answered once.
static void rememberAnswer(enum unavailable_service service, bool answered)
{
	pthread_mutex_lock(&sharedLock);
	silent[service] = !answered;
	pthread_mutex_unlock(&sharedLock);
}

static unsigned patience(struct host_bus *bus, enum unavailable_service service, unsigned limit)
{
	pthread_mutex_lock(&sharedLock);
	bool brief = bus->probe && silent[service];
	pthread_mutex_unlock(&sharedLock);
	return brief ? silent_ms : limit;
}

static bool same(const char *a, const char *b)
{
	return a && b && !strcmp(a, b);
}

static const char *readString(struct host_bus *bus, DBusMessageIter *iter)
{
	const char *value = NULL;
	int type = bus->api->message_iter_get_arg_type(iter);
	if (type == DBUS_TYPE_STRING || type == DBUS_TYPE_OBJECT_PATH)
		bus->api->message_iter_get_basic(iter, &value);
	return value;
}

static NSString *singleString(struct host_bus *bus, DBusMessage *message, const char *signature)
{
	DBusMessageIter iter;
	if (!message || bus->api->message_get_type(message) != DBUS_MESSAGE_TYPE_METHOD_RETURN ||
	    !same(bus->api->message_get_signature(message), signature) ||
	    !bus->api->message_iter_init(message, &iter))
		return nil;
	return [NSString stringWithUTF8String:readString(bus, &iter)];
}

static void collectSignal(struct host_bus *bus, DBusMessage *message)
{
	const struct darling_dbus *api = bus->api;
	const char *sender = api->message_get_sender(message);
	DBusMessageIter iter;
	if (!bus->fingerOwner)
		return;

	if (same(sender, DBUS_SERVICE_DBUS) && same(api->message_get_path(message), DBUS_PATH_DBUS) &&
	    api->message_is_signal(message, DBUS_INTERFACE_DBUS, "NameOwnerChanged") &&
	    same(api->message_get_signature(message), "sss") && api->message_iter_init(message, &iter)) {
		if (same(readString(bus, &iter), [bus->fingerOwner UTF8String]))
			bus->deviceLost = true;
		return;
	}

	if (!same(sender, [bus->fingerOwner UTF8String]) ||
	    !same(api->message_get_path(message), [bus->device UTF8String]) ||
	    !api->message_is_signal(message, FPRINT_DEVICE, "VerifyStatus") ||
	    !same(api->message_get_signature(message), "sb") || !api->message_iter_init(message, &iter))
		return;

	NSString *status = [NSString stringWithUTF8String:readString(bus, &iter)];
	dbus_bool_t done;
	api->message_iter_next(&iter);
	api->message_iter_get_basic(&iter, &done);
	if ([bus->signals count] < 32)
		[bus->signals addObject:@[status, [NSNumber numberWithBool:done]]];
}

// The bus supplies sender names. Match replies to the particular service owner
// and serial, and accept transport errors only from the bus itself.
static DBusMessage *receive(struct host_bus *bus, const char *sender, dbus_uint32_t serial,
                            uint64_t deadline, const int *choice)
{
	const struct darling_dbus *api = bus->api;
	while (currentChoice(choice) == LA_CHOICE_NONE) {
		uint64_t now = milliseconds();
		if (now >= deadline)
			break;

		DBusMessage *message = api->connection_pop_message(bus->connection);
		if (!message) {
			int wait = (int)MIN(deadline - now, poll_ms);
			if (!api->connection_read_write(bus->connection, wait))
				break;
			continue;
		}

		int type = api->message_get_type(message);
		const char *from = api->message_get_sender(message);
		if (serial && api->message_get_reply_serial(message) == serial &&
		    ((type == DBUS_MESSAGE_TYPE_METHOD_RETURN && same(from, sender)) ||
		     (type == DBUS_MESSAGE_TYPE_ERROR && (same(from, sender) || same(from, DBUS_SERVICE_DBUS)))))
			return message;

		collectSignal(bus, message);
		api->message_unref(message);
		if (!serial && (bus->deviceLost || [bus->signals count]))
			break;
	}
	return NULL;
}

static DBusMessage *sendCall(struct host_bus *bus, DBusMessage *call, const char *sender,
                             unsigned timeout, const int *choice, bool *sent)
{
	if (!call)
		return NULL;

	dbus_uint32_t serial = 0;
	bool queued = currentChoice(choice) == LA_CHOICE_NONE &&
	              bus->api->connection_send(bus->connection, call, &serial);
	bus->api->message_unref(call);
	if (sent)
		*sent = queued;
	return queued ? receive(bus, sender, serial, MIN(milliseconds() + timeout, bus->deadline), choice) : NULL;
}

static DBusMessage *call(struct host_bus *bus, const char *owner, const char *path,
                         const char *interface, const char *method, const char *argument,
                         unsigned timeout, const int *choice, bool *sent)
{
	const struct darling_dbus *api = bus->api;
	DBusMessage *message = api->message_new_method_call(owner, path, interface, method);
	if (message && argument) {
		DBusMessageIter iter;
		api->message_iter_init_append(message, &iter);
		if (!api->message_iter_append_basic(&iter, DBUS_TYPE_STRING, &argument)) {
			api->message_unref(message);
			return NULL;
		}
	}
	return sendCall(bus, message, owner, timeout, choice, sent);
}

static void discard(struct host_bus *bus, DBusMessage *message)
{
	if (message)
		bus->api->message_unref(message);
}

static void closeBus(struct host_bus *bus)
{
	if (!bus->connection)
		return;
	bus->api->connection_close(bus->connection);
	bus->api->connection_unref(bus->connection);
}

// An address is a list of alternatives, "transport:key=value,..." separated by ';'. Keep the ones
// that are Unix sockets, with all their keys (such as guid): the others could wait for a network or run a program.
static NSString *localAddress(const char *value)
{
	// libdbus opens it on the host, where this is the system bus's well-known address.
	if (!value || !*value)
		return @"unix:path=/var/run/dbus/system_bus_socket";

	NSMutableArray *local = [NSMutableArray array];
	for (NSString *entry in [[NSString stringWithUTF8String:value] componentsSeparatedByString:@";"]) {
		if ([entry hasPrefix:@"unix:"])
			[local addObject:entry];
	}
	return [local count] ? [local componentsJoinedByString:@";"] : nil;
}

static bool openBus(struct host_bus *bus, const int *choice)
{
	if (unavailable(SYSTEM_BUS) || currentChoice(choice) != LA_CHOICE_NONE)
		return false;

	bus->api = darling_dbus_get(0);
	if (!bus->api || !bus->api->threads_init_default())
		goto unavailable;

	NSString *address = localAddress(getenv("DBUS_SYSTEM_BUS_ADDRESS"));
	if (!address)
		goto unavailable;

	bus->connection = bus->api->connection_open_private([address UTF8String], NULL);
	if (!bus->connection)
		goto unavailable;

	bus->api->connection_set_exit_on_disconnect(bus->connection, false);
	// Register with a bounded Hello rather than libdbus's blocking bus_register.
	DBusMessage *hello = call(bus, DBUS_SERVICE_DBUS, DBUS_PATH_DBUS, DBUS_INTERFACE_DBUS,
	                          "Hello", NULL, method_ms, choice, NULL);
	bus->name = singleString(bus, hello, "s");
	discard(bus, hello);
	if ([bus->name hasPrefix:@":"])
		return true;
	closeBus(bus);

unavailable:
	if (currentChoice(choice) == LA_CHOICE_NONE)
		rememberUnavailable(SYSTEM_BUS);
	return false;
}

static NSString *lookupOwner(struct host_bus *bus, const char *service, const int *choice)
{
	DBusMessage *reply = call(bus, DBUS_SERVICE_DBUS, DBUS_PATH_DBUS, DBUS_INTERFACE_DBUS,
	                          "GetNameOwner", service, method_ms, choice, NULL);
	NSString *owner = singleString(bus, reply, "s");
	discard(bus, reply);
	return [owner hasPrefix:@":"] ? owner : nil;
}

static DBusMessage *startCall(struct host_bus *bus, const char *service)
{
	const struct darling_dbus *api = bus->api;
	DBusMessage *message = api->message_new_method_call(DBUS_SERVICE_DBUS, DBUS_PATH_DBUS,
	                                                   DBUS_INTERFACE_DBUS, "StartServiceByName");
	DBusMessageIter iter;
	dbus_uint32_t flags = 0;
	if (!message)
		return NULL;
	api->message_iter_init_append(message, &iter);
	if (api->message_iter_append_basic(&iter, DBUS_TYPE_STRING, &service) &&
	    api->message_iter_append_basic(&iter, DBUS_TYPE_UINT32, &flags))
		return message;
	api->message_unref(message);
	return NULL;
}

static NSString *serviceOwner(struct host_bus *bus, const char *service, enum unavailable_service which,
                              const int *choice)
{
	if (unavailable(which) || currentChoice(choice) != LA_CHOICE_NONE)
		return nil;

	NSString *owner = lookupOwner(bus, service, choice);
	if (owner)
		return owner;

	DBusMessage *reply = sendCall(bus, startCall(bus, service), DBUS_SERVICE_DBUS,
	                              patience(bus, which, start_ms), choice, NULL);
	if (!reply) {
		rememberAnswer(which, false);
		return nil;
	}
	bool started = bus->api->message_get_type(reply) == DBUS_MESSAGE_TYPE_METHOD_RETURN;
	discard(bus, reply);
	if (started)
		return lookupOwner(bus, service, choice);
	// The bus knows no such service, or could not start it.
	rememberUnavailable(which);
	return nil;
}

static bool succeeded(struct host_bus *bus, DBusMessage *reply)
{
	return reply && bus->api->message_get_type(reply) == DBUS_MESSAGE_TYPE_METHOD_RETURN;
}

static bool addMatch(struct host_bus *bus, NSString *rule, const int *choice)
{
	DBusMessage *reply = call(bus, DBUS_SERVICE_DBUS, DBUS_PATH_DBUS, DBUS_INTERFACE_DBUS,
	                          "AddMatch", [rule UTF8String], method_ms, choice, NULL);
	bool ok = succeeded(bus, reply);
	discard(bus, reply);
	return ok;
}

// Programs keep this value and compare it later, so it depends only on what the host reports: the
// reader's name (its object path is a counter) and the names of the enrolled fingers.
static NSData *domainState(NSString *reader, NSSet *fingers)
{
	NSMutableArray *parts = [NSMutableArray arrayWithObjects:
		@"org.darlinghq.LocalAuthentication.domain-state.1", reader, nil];
	[parts addObjectsFromArray:[[fingers allObjects] sortedArrayUsingSelector:@selector(compare:)]];

	unsigned char digest[CC_SHA256_DIGEST_LENGTH];
	CC_SHA256_CTX hash;
	CC_SHA256_Init(&hash);
	for (NSString *part in parts) {
		// The terminating zero separates the parts.
		const char *text = [part UTF8String];
		CC_SHA256_Update(&hash, text, (CC_LONG)strlen(text) + 1);
	}
	CC_SHA256_Final(digest, &hash);
	_Static_assert(sizeof(digest) == LA_AGENT_DOMAIN_SIZE, "size of the domain state");
	return [NSData dataWithBytes:digest length:sizeof(digest)];
}

static DBusMessage *fingerCall(struct host_bus *bus, const char *method, const char *argument,
                               const int *choice, bool *sent)
{
	return call(bus, [bus->fingerOwner UTF8String], [bus->device UTF8String], FPRINT_DEVICE, method,
	            argument, patience(bus, FINGERPRINT, method_ms), choice, sent);
}

static NSString *getDevice(struct host_bus *bus, const int *choice, bool *timedOut)
{
	DBusMessage *reply = call(bus, [bus->fingerOwner UTF8String], FPRINT_MANAGER_PATH, FPRINT_MANAGER,
	                          "GetDefaultDevice", NULL, patience(bus, FINGERPRINT, method_ms), choice, NULL);
	NSString *path = singleString(bus, reply, "o");
	if (timedOut)
		*timedOut = !reply;
	discard(bus, reply);
	return path;
}

// The reader's "name" property, an empty string if it has none, or nil without an answer.
static NSString *readerName(struct host_bus *bus, const int *choice)
{
	const struct darling_dbus *api = bus->api;
	const char *interface = FPRINT_DEVICE, *property = "name";
	DBusMessageIter iter, value;
	DBusMessage *message = api->message_new_method_call([bus->fingerOwner UTF8String], [bus->device UTF8String],
	                                                   DBUS_INTERFACE_PROPERTIES, "Get");
	if (!message)
		return nil;
	api->message_iter_init_append(message, &iter);
	if (!api->message_iter_append_basic(&iter, DBUS_TYPE_STRING, &interface) ||
	    !api->message_iter_append_basic(&iter, DBUS_TYPE_STRING, &property)) {
		api->message_unref(message);
		return nil;
	}

	DBusMessage *reply = sendCall(bus, message, [bus->fingerOwner UTF8String],
	                              patience(bus, FINGERPRINT, method_ms), choice, NULL);
	NSString *name = reply ? @"" : nil;
	if (reply && api->message_get_type(reply) == DBUS_MESSAGE_TYPE_METHOD_RETURN &&
	    same(api->message_get_signature(reply), "v") && api->message_iter_init(reply, &iter)) {
		api->message_iter_recurse(&iter, &value);
		if (api->message_iter_get_arg_type(&value) == DBUS_TYPE_STRING)
			name = [NSString stringWithUTF8String:readString(bus, &value)];
	}
	discard(bus, reply);
	return name;
}

static struct la_host_result findReader(struct host_bus *bus, const int *choice)
{
	struct la_host_result result = {kLAErrorTouchIDNotAvailable, false, nil};
	bus->fingerOwner = serviceOwner(bus, FPRINT, FINGERPRINT, choice);
	if (!bus->fingerOwner)
		return result;

	bool timedOut;
	bus->device = getDevice(bus, choice, &timedOut);
	rememberAnswer(FINGERPRINT, !timedOut);
	if (!bus->device)
		return result;

	DBusMessage *reply = fingerCall(bus, "ListEnrolledFingers", "", choice, NULL);
	const struct darling_dbus *api = bus->api;
	DBusMessageIter array, iter;
	if (!reply) {
		rememberAnswer(FINGERPRINT, false);
	} else if (succeeded(bus, reply) && same(api->message_get_signature(reply), "as") &&
	           api->message_iter_init(reply, &array)) {
		NSMutableSet *fingers = [NSMutableSet set];
		api->message_iter_recurse(&array, &iter);
		while (api->message_iter_get_arg_type(&iter) == DBUS_TYPE_STRING) {
			[fingers addObject:[NSString stringWithUTF8String:readString(bus, &iter)]];
			api->message_iter_next(&iter);
		}
		result.reader = true;
		result.code = [fingers count] ? 0 : kLAErrorTouchIDNotEnrolled;
		NSString *name = [fingers count] ? readerName(bus, choice) : nil;
		if (name)
			result.domain = domainState(name, fingers);
	} else if (same(api->message_get_error_name(reply), FPRINT ".Error.NoEnrolledPrints")) {
		result.reader = true;
		result.code = kLAErrorTouchIDNotEnrolled;
	}
	discard(bus, reply);

	pthread_mutex_lock(&sharedLock);
	if (!result.code && la_locked(&lockout, milliseconds() / 1000))
		result.code = kLAErrorTouchIDLockout;
	pthread_mutex_unlock(&sharedLock);
	return result;
}

static bool appendString(const struct darling_dbus *api, DBusMessageIter *iter, const char *text)
{
	return api->message_iter_append_basic(iter, DBUS_TYPE_STRING, &text);
}

static DBusMessage *authorizationCall(struct host_bus *bus, const char *owner, const char *id,
                                      dbus_uint32_t flags)
{
	const struct darling_dbus *api = bus->api;
	DBusMessage *message = api->message_new_method_call(owner, POLKIT_PATH, POLKIT_AUTHORITY,
	                                                   "CheckAuthorization");
	if (!message)
		return NULL;

	DBusMessageIter root, subject, attributes, entry, variant, details;
	api->message_iter_init_append(message, &root);
	// A nonempty details dictionary requires a trusted caller. The local window
	// carries the requester's name and reason throughout the password prompt.
	if (api->message_iter_open_container(&root, DBUS_TYPE_STRUCT, NULL, &subject) &&
	    appendString(api, &subject, "system-bus-name") &&
	    api->message_iter_open_container(&subject, DBUS_TYPE_ARRAY, "{sv}", &attributes) &&
	    api->message_iter_open_container(&attributes, DBUS_TYPE_DICT_ENTRY, NULL, &entry) &&
	    appendString(api, &entry, "name") &&
	    api->message_iter_open_container(&entry, DBUS_TYPE_VARIANT, "s", &variant) &&
	    appendString(api, &variant, [bus->name UTF8String]) &&
	    api->message_iter_close_container(&entry, &variant) &&
	    api->message_iter_close_container(&attributes, &entry) &&
	    api->message_iter_close_container(&subject, &attributes) &&
	    api->message_iter_close_container(&root, &subject) &&
	    appendString(api, &root, POLKIT_ACTION) &&
	    api->message_iter_open_container(&root, DBUS_TYPE_ARRAY, "{ss}", &details) &&
	    api->message_iter_close_container(&root, &details) &&
	    api->message_iter_append_basic(&root, DBUS_TYPE_UINT32, &flags) &&
	    appendString(api, &root, id))
		return message;

	api->message_unref(message);
	return NULL;
}

struct authorization {
	bool valid;
	bool authorized;
	bool challenge;
	bool dismissed;
};

static struct authorization authorizationResult(struct host_bus *bus, DBusMessage *reply)
{
	struct authorization result = {0};
	const struct darling_dbus *api = bus->api;
	DBusMessageIter root, record, details;
	if (!succeeded(bus, reply) || !same(api->message_get_signature(reply), "(bba{ss})") ||
	    !api->message_iter_init(reply, &root))
		return result;

	dbus_bool_t authorized, challenge;
	api->message_iter_recurse(&root, &record);
	api->message_iter_get_basic(&record, &authorized);
	api->message_iter_next(&record);
	api->message_iter_get_basic(&record, &challenge);
	api->message_iter_next(&record);
	result = (struct authorization){true, authorized, challenge, false};

	api->message_iter_recurse(&record, &details);
	while (api->message_iter_get_arg_type(&details) == DBUS_TYPE_DICT_ENTRY) {
		DBusMessageIter entry;
		api->message_iter_recurse(&details, &entry);
		if (same(readString(bus, &entry), "polkit.dismissed")) {
			api->message_iter_next(&entry);
			result.dismissed = same(readString(bus, &entry), "true");
		}
		api->message_iter_next(&details);
	}
	return result;
}

static NSString *passwordAuthority(struct host_bus *bus, const int *choice)
{
	NSString *owner = serviceOwner(bus, POLKIT, PASSWORD, choice);
	if (!owner)
		return nil;

	const char *name = [owner UTF8String];
	DBusMessage *reply = sendCall(bus, authorizationCall(bus, name, "", 0), name,
	                              patience(bus, PASSWORD, method_ms), choice, NULL);
	struct authorization result = authorizationResult(bus, reply);
	rememberAnswer(PASSWORD, reply != NULL);
	discard(bus, reply);

	// Require a challenge: an action that currently grants implicit or retained
	// authorization cannot establish that the user is here.
	return result.valid && !result.authorized && result.challenge ? owner : nil;
}

static int verifyPassword(struct host_bus *bus, NSString *owner, const int *choice, uint64_t deadline)
{
	const char *name = [owner UTF8String];
	const char *id = [[[NSUUID UUID] UUIDString] UTF8String];
	DBusMessage *message = authorizationCall(bus, name, id, 1);
	uint64_t now = milliseconds();
	unsigned remaining = now < deadline ? (unsigned)(deadline - now) : 0;
	bool sent = false;
	DBusMessage *reply = remaining ? sendCall(bus, message, name, remaining, choice, &sent) : NULL;
	if (!remaining)
		discard(bus, message);
	struct authorization result = authorizationResult(bus, reply);
	bool cancelled = reply && same(bus->api->message_get_error_name(reply), POLKIT ".Error.Cancelled");
	bool endedEarly = sent && (!reply || currentChoice(choice) != LA_CHOICE_NONE);
	discard(bus, reply);

	if (endedEarly) {
		bus->deadline = milliseconds() + cleanup_ms;
		discard(bus, call(bus, name, POLKIT_PATH, POLKIT_AUTHORITY, "CancelCheckAuthorization", id,
		                  cleanup_ms, NULL, NULL));
	}
	if (currentChoice(choice) != LA_CHOICE_NONE)
		return la_choose(true, currentChoice(choice)).result;
	if (!result.valid && !cancelled)
		return sent && milliseconds() >= deadline ? kLAErrorSystemCancel : kLAErrorPasscodeNotSet;
	if (cancelled || result.dismissed)
		return kLAErrorUserCancel;
	// polkit asks for a challenge even though it may interact: there is nobody to show its dialog.
	if (result.challenge)
		return kLAErrorPasscodeNotSet;
	if (!result.authorized)
		return kLAErrorAuthenticationFailed;

	pthread_mutex_lock(&sharedLock);
	la_authenticated(&lockout);
	pthread_mutex_unlock(&sharedLock);
	return 0;
}

static struct la_transition verifyFinger(struct host_bus *bus, bool ownerPolicy, bool offer,
                                         const int *choice, LAPromptUpdate update)
{
	struct la_transition next = {LA_STEP_FINISH, 0, kLAErrorTouchIDNotAvailable};
	uint64_t deadline = bus->deadline;
	bool cleanup = false, prompted = false;
	bus->signals = [NSMutableArray array];
	NSString *statusRule = [NSString stringWithFormat:
		@"type='signal',sender='%@',path='%@',interface='%s',member='VerifyStatus'",
		bus->fingerOwner, bus->device, FPRINT_DEVICE];
	NSString *ownerRule = [NSString stringWithFormat:
		@"type='signal',sender='%s',path='%s',interface='%s',member='NameOwnerChanged',arg0='%@'",
		DBUS_SERVICE_DBUS, DBUS_PATH_DBUS, DBUS_INTERFACE_DBUS, bus->fingerOwner];
	if (!addMatch(bus, statusRule, choice) || !addMatch(bus, ownerRule, choice))
		goto finish;

	update(LA_PROMPT_PREPARING, offer);
	while (milliseconds() < deadline && currentChoice(choice) == LA_CHOICE_NONE && !bus->deviceLost) {
		bool sent = false;
		DBusMessage *reply = fingerCall(bus, "Claim", "", choice, &sent);
		bool claimed = succeeded(bus, reply);
		const char *error = reply ? bus->api->message_get_error_name(reply) : NULL;
		bool busy = same(error, FPRINT ".Error.AlreadyInUse") ||
		            same(error, FPRINT ".Error.AlreadyClaimed");
		// If Claim was sent and its answer was lost, it may still have taken effect.
		cleanup = claimed || (sent && !reply);
		discard(bus, reply);

		if (claimed)
			break;
		if (!busy)
			goto finish;
		update(LA_PROMPT_BUSY, offer);
		receive(bus, NULL, 0, milliseconds() + retry_ms, choice);
		if (!bus->deviceLost && currentChoice(choice) == LA_CHOICE_NONE &&
		    ![getDevice(bus, choice, NULL) isEqualToString:bus->device])
			bus->deviceLost = true;
	}
	if (!cleanup || bus->deviceLost)
		goto finish;

	while (milliseconds() < deadline && currentChoice(choice) == LA_CHOICE_NONE && !bus->deviceLost) {
		[bus->signals removeAllObjects];
		DBusMessage *reply = fingerCall(bus, "VerifyStart", "any", choice, NULL);
		bool started = succeeded(bus, reply);
		next = (struct la_transition){LA_STEP_FINISH, 0,
			reply ? kLAErrorTouchIDNotAvailable : kLAErrorSystemCancel};
		discard(bus, reply);
		if (!started)
			break;
		// Later scans keep the message about the one before.
		if (!prompted)
			update(LA_PROMPT_FINGER, offer);
		prompted = true;

		next.step = LA_STEP_WAIT;
		uint64_t checkAt = milliseconds() + reader_check_ms;
		do {
			@autoreleasepool {
				if (![bus->signals count])
					receive(bus, NULL, 0, MIN(deadline, checkAt), choice);
				if (bus->deviceLost || currentChoice(choice) != LA_CHOICE_NONE ||
				    !bus->api->connection_get_is_connected(bus->connection))
					goto finish;

				if ([bus->signals count]) {
					NSArray *signal = [[[bus->signals objectAtIndex:0] retain] autorelease];
					[bus->signals removeObjectAtIndex:0];
					pthread_mutex_lock(&sharedLock);
					next = la_scan(&lockout, [[signal objectAtIndex:0] UTF8String],
					               [[signal objectAtIndex:1] boolValue], milliseconds() / 1000);
					pthread_mutex_unlock(&sharedLock);
					if (next.step == LA_STEP_FINISH)
						goto finish;
					update(next.prompt, offer);
				}

				if (milliseconds() >= checkAt && milliseconds() < deadline) {
					if (![getDevice(bus, choice, NULL) isEqualToString:bus->device]) {
						bus->deviceLost = true;
						goto finish;
					}
					checkAt = milliseconds() + reader_check_ms;
				}
			}
		} while (next.step != LA_STEP_RESTART && milliseconds() < deadline);

		if (next.step == LA_STEP_RESTART) {
			DBusMessage *stop = fingerCall(bus, "VerifyStop", NULL, choice, NULL);
			bool stopped = succeeded(bus, stop) || (stop &&
				same(bus->api->message_get_error_name(stop), FPRINT ".Error.NoActionInProgress"));
			discard(bus, stop);
			if (!stopped)
				break;
		}
	}

finish:;
	bool expired = milliseconds() >= deadline;
	if (cleanup) {
		// Keep both calls independent. Even a vanished owner or a failed stop
		// must not prevent an attempt to release the claim.
		bus->deadline = milliseconds() + cleanup_ms;
		discard(bus, fingerCall(bus, "VerifyStop", NULL, NULL, NULL));
		bus->deadline = milliseconds() + cleanup_ms;
		discard(bus, fingerCall(bus, "Release", NULL, NULL, NULL));
		bus->deadline = deadline;
	}
	enum la_choice selected = currentChoice(choice);
	if (selected != LA_CHOICE_NONE)
		return la_choose(ownerPolicy, selected);
	if (next.step == LA_STEP_FINISH && next.result == 0)
		return next;
	if (bus->deviceLost || next.step != LA_STEP_FINISH || expired)
		return (struct la_transition){LA_STEP_FINISH, 0, kLAErrorSystemCancel};
	return next;
}

bool la_host_idle(void)
{
	pthread_mutex_lock(&sharedLock);
	bool idle = la_forgotten(&lockout, milliseconds() / 1000);
	pthread_mutex_unlock(&sharedLock);
	return idle;
}

struct la_host_result la_host_probe(int policy, bool can_show_window, uint64_t deadline, const int *choice)
{
	bool ownerPolicy = policy == kLAPolicyDeviceOwnerAuthentication;
	struct la_host_result result = {ownerPolicy ? kLAErrorPasscodeNotSet : kLAErrorTouchIDNotAvailable, false, nil};
	uint64_t now = milliseconds();
	struct host_bus bus = {0};
	bus.probe = true;
	bus.deadline = deadline;
	if (now >= deadline || !openBus(&bus, choice))
		return result;

	// Either service may be slow to start. Leave the fingerprint service half of the time.
	bool password = false;
	if (ownerPolicy) {
		// Let it start meanwhile. findReader() waits for the answer to a request of its own.
		DBusMessage *message = unavailable(FINGERPRINT) ? NULL : startCall(&bus, FPRINT);
		if (message)
			bus.api->connection_send(bus.connection, message, NULL);
		discard(&bus, message);
		bus.deadline = now + (deadline - now) / 2;
		password = passwordAuthority(&bus, choice) != nil;
		bus.deadline = deadline;
	}
	result = findReader(&bus, choice);
	// The fingerprint prompt needs the agent's window.
	if (!result.code && !can_show_window)
		result.code = kLAErrorTouchIDNotAvailable;
	if (ownerPolicy && result.code) {
		if (password)
			result.code = 0;
		else if (result.code != kLAErrorTouchIDLockout)
			result.code = kLAErrorPasscodeNotSet;
	}
	if (result.code)
		result.domain = nil;
	closeBus(&bus);
	return result;
}

struct la_host_result la_host_evaluate(int policy, bool can_show_window, int *choice, LAPromptUpdate update)
{
	bool ownerPolicy = policy == kLAPolicyDeviceOwnerAuthentication;
	int unavailableCode = ownerPolicy ? kLAErrorPasscodeNotSet : kLAErrorTouchIDNotAvailable;
	struct la_host_result result = {unavailableCode, false, nil};
	struct host_bus bus = {0};
	bus.deadline = milliseconds() + setup_ms;
	if (!openBus(&bus, choice))
		return result;

	if (ownerPolicy)
		bus.deadline = MIN(bus.deadline, milliseconds() + alternative_ms);
	result = findReader(&bus, choice);
	NSData *domain = result.domain;
	result.domain = nil;
	NSString *authority = nil;
	bool password = ownerPolicy && result.code;
	if (!result.code && can_show_window && currentChoice(choice) == LA_CHOICE_NONE) {
		// Offer the password only if the host can ask for it.
		if (ownerPolicy) {
			bus.deadline = milliseconds() + alternative_ms;
			authority = passwordAuthority(&bus, choice);
		}
		bus.deadline = milliseconds() + LA_AGENT_EVALUATION_SECONDS * 1000;
		struct la_transition next = verifyFinger(&bus, ownerPolicy, !ownerPolicy || authority, choice, update);
		password = next.step == LA_STEP_PASSWORD || (ownerPolicy &&
		           (next.result == kLAErrorTouchIDNotAvailable || next.result == kLAErrorTouchIDLockout));
		result.code = next.result;
		if (!password && !next.result)
			result.domain = domain;
	} else if (!result.code) {
		result.code = unavailableCode;
		password = ownerPolicy;
	}

	if (password) {
		// Consume the password button once. Cancellation can replace it before or
		// during CheckAuthorization.
		int fallback = LA_CHOICE_FALLBACK;
		__atomic_compare_exchange_n(choice, &fallback, LA_CHOICE_NONE, false,
		                            __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
		if (!authority) {
			bus.deadline = milliseconds() + setup_ms;
			authority = passwordAuthority(&bus, choice);
		}
		if (authority && currentChoice(choice) == LA_CHOICE_NONE) {
			update(LA_PROMPT_PASSWORD, false);
			bus.deadline = milliseconds() + LA_AGENT_EVALUATION_SECONDS * 1000;
			int passwordCode = verifyPassword(&bus, authority, choice, bus.deadline);
			if (passwordCode != kLAErrorPasscodeNotSet || result.code != kLAErrorTouchIDLockout)
				result.code = passwordCode;
		} else if (result.code != kLAErrorTouchIDLockout) {
			result.code = kLAErrorPasscodeNotSet;
		}
	}
	enum la_choice selected = currentChoice(choice);
	if (selected == LA_CHOICE_CANCEL || selected == LA_CHOICE_GONE)
		result = (struct la_host_result){la_choose(ownerPolicy, selected).result, result.reader, nil};
	closeBus(&bus);
	return result;
}
