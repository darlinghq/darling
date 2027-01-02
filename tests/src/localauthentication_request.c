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
#include <stdio.h>
#include <stdlib.h>

#define CHECK(test) do { \
	if (!(test)) { \
		fprintf(stderr, "line %d: %s\n", __LINE__, #test); \
		exit(EXIT_FAILURE); \
	} \
} while (0)

static void testScanStatus(void)
{
	static const struct {
		const char *status;
		enum la_prompt prompt;
	} retry[] = {
		{"verify-retry-scan", LA_PROMPT_RETRY},
		{"verify-swipe-too-short", LA_PROMPT_SHORT},
		{"verify-finger-not-centered", LA_PROMPT_CENTER},
		{"verify-remove-and-retry", LA_PROMPT_REMOVE},
		{"verify-no-match", LA_PROMPT_NO_MATCH},
	};
	struct la_lockout lockout = {0};
	for (size_t i = 0; i < sizeof(retry) / sizeof(*retry); i++) {
		struct la_transition next = la_scan(&lockout, retry[i].status, false, 1);
		CHECK(next.step == LA_STEP_WAIT);
		CHECK(next.prompt == retry[i].prompt);
		next = la_scan(&lockout, retry[i].status, true, 1);
		CHECK(next.step == LA_STEP_RESTART);
		CHECK(next.prompt == retry[i].prompt);
	}
	CHECK(lockout.failures == 1);

	struct la_transition next = la_scan(&lockout, "verify-unknown-error", true, 1);
	CHECK(next.step == LA_STEP_FINISH && next.result == kLAErrorAuthenticationFailed);
	next = la_scan(&lockout, "verify-custom-error", false, 1);
	CHECK(next.step == LA_STEP_FINISH && next.result == kLAErrorAuthenticationFailed);
	next = la_scan(&lockout, "verify-disconnected", false, 1);
	CHECK(next.step == LA_STEP_FINISH && next.result == kLAErrorSystemCancel);
	next = la_scan(&lockout, "verify-match", false, 1);
	CHECK(next.step == LA_STEP_FINISH && next.result == kLAErrorAuthenticationFailed);
	next = la_scan(&lockout, "verify-match", true, 1);
	CHECK(next.step == LA_STEP_FINISH && next.result == 0);
	CHECK(lockout.failures == 0);
}

static void testLockout(void)
{
	struct la_lockout lockout = {0};
	for (unsigned round = 0; round < 2; round++) {
		for (unsigned i = 0; i < 4; i++) {
			CHECK(la_scan(&lockout, "verify-no-match", true, 20).step == LA_STEP_RESTART);
			CHECK(!la_locked(&lockout, 20));
		}
		struct la_transition next = la_scan(&lockout, "verify-no-match", true, 20);
		CHECK(next.step == LA_STEP_FINISH && next.result == kLAErrorTouchIDLockout);
		CHECK(la_locked(&lockout, 20));
		CHECK(la_locked(&lockout, 79));
		if (round)
			la_authenticated(&lockout);
		CHECK(!la_locked(&lockout, round ? 20 : 80));
		CHECK(lockout.failures == 0);
	}
}

static void testForgetting(void)
{
	struct la_lockout lockout = {0};
	CHECK(la_forgotten(&lockout, 1));
	for (unsigned i = 0; i < 4; i++)
		la_scan(&lockout, "verify-no-match", true, 20 + i);
	CHECK(!la_forgotten(&lockout, 82));
	CHECK(lockout.failures == 4);
	// The failures before count no more, the new one does.
	CHECK(la_scan(&lockout, "verify-no-match", true, 83).step == LA_STEP_RESTART);
	CHECK(lockout.failures == 1);
	CHECK(la_forgotten(&lockout, 143));

	for (unsigned i = 0; i < 5; i++)
		la_scan(&lockout, "verify-no-match", true, 200);
	CHECK(!la_forgotten(&lockout, 259));
	CHECK(la_forgotten(&lockout, 260));
}

static void testChoices(void)
{
	for (unsigned policy = 0; policy < 2; policy++) {
		CHECK(la_choose(policy, LA_CHOICE_NONE).step == LA_STEP_WAIT);
		struct la_transition next = la_choose(policy, LA_CHOICE_CANCEL);
		CHECK(next.step == LA_STEP_FINISH && next.result == kLAErrorUserCancel);
		next = la_choose(policy, LA_CHOICE_GONE);
		CHECK(next.step == LA_STEP_FINISH && next.result == kLAErrorSystemCancel);
	}
	struct la_transition fallback = la_choose(false, LA_CHOICE_FALLBACK);
	CHECK(fallback.step == LA_STEP_FINISH && fallback.result == kLAErrorUserFallback);
	CHECK(la_choose(true, LA_CHOICE_FALLBACK).step == LA_STEP_PASSWORD);
}

int main(void)
{
	testScanStatus();
	testLockout();
	testForgetting();
	testChoices();
	puts("LocalAuthentication request state tests passed");
	return EXIT_SUCCESS;
}
