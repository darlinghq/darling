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

#include "LARequest.h"
#include <LocalAuthentication/LAPublicDefines.h>
#include <string.h>

// GUESS: the lockout ends after 60 seconds, and failures before it count for as long. macOS keeps
// its lockout until the password is entered; here a host may have no password prompt.
enum { failure_limit = 5, lockout_seconds = 60 };

bool la_locked(struct la_lockout *lockout, uint64_t now)
{
	if (lockout->until && now >= lockout->until)
		la_authenticated(lockout);
	return lockout->until != 0;
}

bool la_forgotten(struct la_lockout *lockout, uint64_t now)
{
	if (!la_locked(lockout, now) && now >= lockout->forgetAt)
		la_authenticated(lockout);
	return lockout->failures == 0 && !lockout->until;
}

void la_authenticated(struct la_lockout *lockout)
{
	*lockout = (struct la_lockout){0};
}

struct la_transition la_scan(struct la_lockout *lockout, const char *status, bool done, uint64_t now)
{
	struct la_transition next = {done ? LA_STEP_RESTART : LA_STEP_WAIT, LA_PROMPT_RETRY, 0};

	if (!strcmp(status, "verify-match") && done) {
		la_authenticated(lockout);
		return (struct la_transition){LA_STEP_FINISH, 0, 0};
	}
	if (!strcmp(status, "verify-no-match")) {
		next.prompt = LA_PROMPT_NO_MATCH;
		if (!done)
			return next;
		la_forgotten(lockout, now);
		lockout->forgetAt = now + lockout_seconds;
		if (++lockout->failures >= failure_limit) {
			lockout->until = now + lockout_seconds;
			return (struct la_transition){LA_STEP_FINISH, 0, kLAErrorTouchIDLockout};
		}
	} else if (!strcmp(status, "verify-swipe-too-short")) {
		next.prompt = LA_PROMPT_SHORT;
	} else if (!strcmp(status, "verify-finger-not-centered")) {
		next.prompt = LA_PROMPT_CENTER;
	} else if (!strcmp(status, "verify-remove-and-retry")) {
		next.prompt = LA_PROMPT_REMOVE;
	} else if (!strcmp(status, "verify-disconnected")) {
		return (struct la_transition){LA_STEP_FINISH, 0, kLAErrorSystemCancel};
	} else if (strcmp(status, "verify-retry-scan")) {
		// An unknown status, including a match without a completed scan, is not proof.
		return (struct la_transition){LA_STEP_FINISH, 0, kLAErrorAuthenticationFailed};
	}
	return next;
}

struct la_transition la_choose(bool owner_policy, enum la_choice choice)
{
	switch (choice) {
	case LA_CHOICE_FALLBACK:
		if (owner_policy)
			return (struct la_transition){LA_STEP_PASSWORD, LA_PROMPT_PASSWORD, 0};
		return (struct la_transition){LA_STEP_FINISH, 0, kLAErrorUserFallback};
	case LA_CHOICE_CANCEL:
		return (struct la_transition){LA_STEP_FINISH, 0, kLAErrorUserCancel};
	case LA_CHOICE_GONE:
		return (struct la_transition){LA_STEP_FINISH, 0, kLAErrorSystemCancel};
	case LA_CHOICE_NONE:
		return (struct la_transition){LA_STEP_WAIT, 0, 0};
	}
	return (struct la_transition){LA_STEP_FINISH, 0, kLAErrorSystemCancel};
}
