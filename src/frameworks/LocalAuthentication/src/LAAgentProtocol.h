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

#ifndef LA_AGENT_PROTOCOL_H
#define LA_AGENT_PROTOCOL_H

#define LA_AGENT_SERVICE "org.darlinghq.darling.local-authentication"
#define LA_AGENT_OPERATION "operation"
#define LA_AGENT_PROBE "probe"
#define LA_AGENT_EVALUATE "evaluate"
#define LA_AGENT_POLICY "policy"
// Milliseconds of CLOCK_MONOTONIC until which the caller of a probe waits
#define LA_AGENT_DEADLINE "deadline"
#define LA_AGENT_REASON "reason"
#define LA_AGENT_CANCEL_TITLE "cancel-title"
#define LA_AGENT_FALLBACK_TITLE "fallback-title"
#define LA_AGENT_ACCEPTED "accepted"
#define LA_AGENT_RESULT "result"
#define LA_AGENT_READER "reader"
#define LA_AGENT_DOMAIN_STATE "domain-state"

// A probe blocks the program's thread. It may have to wait for launchd to start the agent and for
// the host to start its services, which an evaluation has more time for.
#define LA_AGENT_PROBE_SECONDS 3
#define LA_AGENT_START_SECONDS 30
#define LA_AGENT_EVALUATION_SECONDS 60 // GUESS: how long a prompt stays
#define LA_AGENT_QUEUE_SECONDS 300
// A finger and then a password, after all the others in the queue
#define LA_AGENT_ANSWER_SECONDS (LA_AGENT_QUEUE_SECONDS + LA_AGENT_START_SECONDS + 2 * LA_AGENT_EVALUATION_SECONDS + 15)
#define LA_AGENT_IDLE_SECONDS 120
#define LA_AGENT_DOMAIN_SIZE 32

#endif
