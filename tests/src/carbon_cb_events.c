// Copyright (C) 2026 Lubos Dolezel

#include <Carbon/Carbon.h>
#include <stdio.h>

int main(void)
{
	UInt8 oldLast = LMGetKbdLast(), oldType = LMGetKbdType();

	LMSetKbdLast(255);
	LMSetKbdType(0);
	int failed = LMGetKbdLast() != 255 || LMGetKbdType() != 0;
	LMSetKbdLast(oldLast);
	LMSetKbdType(oldType);

	puts(failed ? "FAIL carbon_cb_events" : "PASS carbon_cb_events");
	return failed;
}
