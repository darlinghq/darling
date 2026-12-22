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

// What the classic screen does when the window system asks to close the window that is the screen (its close button). The
// screen is the whole of the Mac, so closing it is asking the program to quit, the way the Finder or the Process Manager of the
// classic Mac OS asks a program to quit: with the required Quit Application Apple event (Inside Macintosh: Interapplication
// Communication, "Required Apple events") for a program that takes Apple events (the highLevelEventAware flag of its SIZE
// resource), and, for one that does not or has not quit within kHIClassicCloseWait seconds, by asking the user whether to force
// it to quit. The wait is our choice. This file holds only the decision; it is plain C so that a test can run it on its own.
// ClassicScreen.c does what the decision says.
#ifndef HICLASSICCLOSE_H
#define HICLASSICCLOSE_H

#include <stdbool.h>

#define kHIClassicCloseWait 5.0

struct HIClassicClose
{
	// The program takes Apple events
	bool aware;
	// The quit Apple event was sent, at quitSentAt (seconds), and the program has not quit
	bool quitSent;
	double quitSentAt;
	// The force-quit question is on its way to the user or is being answered
	bool asking;
};

enum HIClassicCloseAction
{
	kHIClassicCloseNothing,   // a request is pending: it does not stack another
	kHIClassicCloseSendQuit,  // send the quit Apple event and wait
	kHIClassicCloseAsk        // ask the user whether to force the program to quit
};

// The window system asks to close the screen
static inline enum HIClassicCloseAction HIClassicCloseRequest(struct HIClassicClose* state, double now)
{
	if (state->asking)
		return kHIClassicCloseNothing;
	if (!state->quitSent && state->aware)
	{
		state->quitSent = true;
		state->quitSentAt = now;
		return kHIClassicCloseSendQuit;
	}
	// A program that takes no Apple events, or one asked and still there after the wait (the user asking again): the question
	if (!state->quitSent || now - state->quitSentAt >= kHIClassicCloseWait)
	{
		state->asking = true;
		return kHIClassicCloseAsk;
	}
	return kHIClassicCloseNothing;
}

// The quit Apple event could not be sent: the question instead
static inline void HIClassicCloseQuitNotSent(struct HIClassicClose* state)
{
	state->quitSent = false;
	state->asking = true;
}

// The wait for the program to quit may be over: true when the question is to be asked now
static inline bool HIClassicCloseWaitOver(struct HIClassicClose* state, double now)
{
	if (!state->quitSent || state->asking || now - state->quitSentAt < kHIClassicCloseWait)
		return false;
	state->asking = true;
	return true;
}

// The user answered the question without forcing the program to quit: a later close asks the program again
static inline void HIClassicCloseCancelled(struct HIClassicClose* state)
{
	state->asking = false;
	state->quitSent = false;
}

#endif
