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

// Requests that CoreServices clients (LaunchServices, AE) send to launchservicesd over XPC.
// Every request is a dictionary whose "darling-op" string names the operation. Every reply
// carries "err" (an OSStatus, 0 on success). This is Darling's own protocol and is not meant
// to be seen by applications.
#ifndef _LSD_PROTOCOL_H
#define _LSD_PROTOCOL_H

#define LSD_SERVICE_NAME "com.apple.coreservices.launchservicesd"
#define LSD_SERVICE_NAME_OVERRIDE_ENV "__LSXPCSERVICENAME"

#define LSD_KEY_OP "darling-op"
#define LSD_KEY_ERR "err"

// Nothing to do: the reply shows that the daemon has finished its first registration of the installed
// applications, which it does before it answers anything.
#define LSD_OP_SYNC "sync"

// Add or refresh an application bundle in the database.
// Request: "path" (string). Reply: "err".
#define LSD_OP_REGISTER "register"

// Snapshot of committed application registrations. The reply contains a binary
// property list of path and bundle_id records in LSD_KEY_DESKTOP_RECORDS.
#define LSD_OP_DESKTOP_SNAPSHOT "desktop-snapshot"
#define LSD_KEY_DESKTOP_RECORDS "desktop-records"
#define LSD_DESKTOP_MAX_BYTES (1024 * 1024)
#define LSD_DESKTOP_MAX_APPS 4096

// Register the running sender from its Mach audit identity for the lifetime
// of the connection. Reply: "err", "pid".
#define LSD_OP_ASN_CHECKIN "asn-checkin"
// Look up a registered running process. Request: "audit-token" (data).
// Reply: "err", "pid" on success.
#define LSD_OP_ASN_LOOKUP "asn-lookup"
#define LSD_KEY_AUDIT_TOKEN "audit-token"

// A process that can receive Apple events announces itself and the XPC endpoint they are sent to.
// The registration lasts as long as the connection the request came over.
// Request: "pid" (int64), "bundle_id" (string, optional), "endpoint" (endpoint). Reply: "err".
#define LSD_OP_AE_CHECKIN "ae-checkin"

// Find the endpoint of a process that checked in, by "pid" (int64) or by "bundle_id" (string; the
// most recent check-in wins). With "wait_ms" (int64) a pid that has not checked in yet is waited
// for, until the process exits or the time elapses.
// Reply: "err" (procNotFound when there is none), "pid" (int64), "endpoint".
#define LSD_OP_AE_LOOKUP "ae-lookup"

// Queue an Apple event for a process that was just started and has not checked in yet (or deliver
// it at once to one that did). When the process checks in, launchservicesd delivers its first event:
// the queued events in order, preceded by an open-application event unless the first queued event
// is itself one that a launch can begin with: it opens or prints documents, opens a URL, or opens
// or reopens the application. A process that checks in with nothing queued gets open-application
// (after a short grace period in which a launch may still queue its events).
// Request: "pid" (int64), "event" (data, a flattened Apple event), "event_id" (int64, the event's
// AEEventID, so that the event need not be parsed). Reply: "err".
#define LSD_OP_AE_QUEUE "ae-queue"

// The process that sends the request answers accessibility requests on a port. The registration lasts until that port
// dies or the process ends; another one of the same process replaces it. Over the Mach transport only
// (LSDMachProtocol.h). The process is known by the audit trailer of the message, whatever the request says.
// Request: a send right to the port. Not answered.
#define LSD_OP_AX_CHECKIN "ax-checkin"

// Find the accessibility port of a process by "pid" (int64). Over the Mach transport only.
// Reply: "err" (procNotFound when there is none), "pid-version" (int64, from the audit trailer of the check-in; the
// process ID can be used again, both together cannot) and a send right to the port. The process chose the port, and
// another one can receive on it: only the audit trailer of an answer tells who sent it.
#define LSD_OP_AX_LOOKUP "ax-lookup"
#define LSD_KEY_PID_VERSION "pid-version"

#define LSD_KEY_EVENT_ID "event_id"

#define LSD_KEY_PATH "path"
#define LSD_KEY_PID "pid"
#define LSD_KEY_BUNDLE_ID "bundle_id"
#define LSD_KEY_ENDPOINT "endpoint"
#define LSD_KEY_WAIT_MS "wait_ms"

// Apple event delivery, sent to the endpoint a process checked in with.
// Request: "event" (data, a flattened Apple event). Reply: "err" and "reply" (data, the flattened reply event).
// A message in which launchservicesd passes on an event (or reply) of another process also has "audit-token" (data): the
// token from the Mach trailer of the message in which it got the event, or no bytes when that does not name the sender.
// Receivers believe it from launchservicesd only.
#define LSD_KEY_EVENT "event"
#define LSD_KEY_REPLY "reply"

#endif
