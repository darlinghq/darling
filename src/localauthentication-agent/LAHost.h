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

#ifndef LA_HOST_H
#define LA_HOST_H

#import <Foundation/Foundation.h>
#include "LARequest.h"

struct la_host_result {
	int code;
	bool reader;
	NSData *domain;
};

// offer_fallback: whether the fallback button has something to offer.
typedef void (^LAPromptUpdate)(enum la_prompt prompt, bool offer_fallback);

// Whether nothing would be lost if the agent ended: no failed fingers to remember.
bool la_host_idle(void);

// The deadline is in milliseconds of CLOCK_MONOTONIC.
struct la_host_result la_host_probe(int policy, bool can_show_window, uint64_t deadline, const int *choice);
struct la_host_result la_host_evaluate(int policy, bool can_show_window, int *choice, LAPromptUpdate update);

#endif
