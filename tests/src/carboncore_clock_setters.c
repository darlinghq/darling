// Copyright (C) 2026 Lubos Dolezel

#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <unistd.h>

int main(void)
{
	// Exercise the denied write as an unprivileged user without changing the clock.
	if (geteuid() == 0 && (setuid(65534) != 0 || geteuid() == 0))
	{
		fprintf(stderr, "Run this test as an unprivileged user.\n");
		return 1;
	}

	unsigned long current;
	GetDateTime(&current);
	OSErr status = SetDateTime(current);
	if (status != clkWrErr)
	{
		fprintf(stderr, "SetDateTime returned %d for an unprivileged caller.\n", status);
		return 1;
	}
	DateTimeRec date;
	GetTime(&date);
	SetTime(&date);
	return 0;
}
