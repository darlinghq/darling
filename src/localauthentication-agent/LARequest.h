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

#ifndef LA_REQUEST_H
#define LA_REQUEST_H

#include <stdbool.h>
#include <stdint.h>

enum la_choice {
	LA_CHOICE_NONE,
	LA_CHOICE_CANCEL,
	LA_CHOICE_FALLBACK,
	LA_CHOICE_GONE,
};

enum la_prompt {
	LA_PROMPT_PREPARING,
	LA_PROMPT_FINGER,
	LA_PROMPT_BUSY,
	LA_PROMPT_NO_MATCH,
	LA_PROMPT_RETRY,
	LA_PROMPT_SHORT,
	LA_PROMPT_CENTER,
	LA_PROMPT_REMOVE,
	LA_PROMPT_PASSWORD,
};

enum la_step {
	LA_STEP_WAIT,
	LA_STEP_RESTART,
	LA_STEP_PASSWORD,
	LA_STEP_FINISH,
};

struct la_transition {
	enum la_step step;
	enum la_prompt prompt;
	int result;
};

struct la_lockout {
	unsigned failures;
	uint64_t until;    // end of the lockout, or 0
	uint64_t forgetAt; // when failures before a lockout stop counting
};

bool la_locked(struct la_lockout *lockout, uint64_t now);
bool la_forgotten(struct la_lockout *lockout, uint64_t now);
void la_authenticated(struct la_lockout *lockout);
struct la_transition la_scan(struct la_lockout *lockout, const char *status, bool done, uint64_t now);
struct la_transition la_choose(bool owner_policy, enum la_choice choice);

#endif
