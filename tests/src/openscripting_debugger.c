/*
 * Copyright (C) 2027 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <OpenScripting/OpenScripting.h>
#include <stdio.h>

#define CHECK_UNAVAILABLE(call) do { \
	OSAError status = call; \
	if (status != badComponentSelector) { \
		fprintf(stderr, "%s returned %ld, expected badComponentSelector\n", #call, (long)status); \
		failed = 1; \
	} \
} while (0)

int main(void)
{
	ComponentInstance component = OpenDefaultComponent(kOSAComponentType, kAppleScriptSubtype);
	if (!component) {
		fputs("Could not open the AppleScript component\n", stderr);
		return 1;
	}

	OSADebugSessionRef session = kOSANullScript;
	OSADebugCallFrameRef frame = kOSANullScript;
	OSAID value = kOSANullScript;
	AEDesc result = { typeNull, NULL };
	AEDesc variable = { typeNull, NULL };
	int failed = 0;

	CHECK_UNAVAILABLE(OSADebuggerCreateSession(component, kOSANullScript, kOSANullScript, &session));
	CHECK_UNAVAILABLE(OSADebuggerDisposeCallFrame(component, frame));
	CHECK_UNAVAILABLE(OSADebuggerDisposeSession(component, session));
	CHECK_UNAVAILABLE(OSADebuggerGetBreakpoint(component, session, 0, &value));
	CHECK_UNAVAILABLE(OSADebuggerGetCallFrameState(component, frame, &result));
	CHECK_UNAVAILABLE(OSADebuggerGetCurrentCallFrame(component, session, &frame));
	CHECK_UNAVAILABLE(OSADebuggerGetDefaultBreakpoint(component, session, &value));
	CHECK_UNAVAILABLE(OSADebuggerGetPreviousCallFrame(component, frame, &frame));
	CHECK_UNAVAILABLE(OSADebuggerGetSessionState(component, session, &result));
	CHECK_UNAVAILABLE(OSADebuggerGetStatementRanges(component, session, &result));
	CHECK_UNAVAILABLE(OSADebuggerGetVariable(component, frame, &variable, &value));
	CHECK_UNAVAILABLE(OSADebuggerSessionStep(component, session, 0));
	CHECK_UNAVAILABLE(OSADebuggerSetBreakpoint(component, session, 0, value));
	CHECK_UNAVAILABLE(OSADebuggerSetVariable(component, frame, &variable, value));
	AEDisposeDesc(&result);
	failed |= CloseComponent(component) != noErr;
	failed |= OSADebuggerCreateSession(NULL, kOSANullScript, kOSANullScript, &session) != badComponentInstance;
	if (!failed)
		puts("PASS: AppleScript component debugger availability");
	return failed;
}
