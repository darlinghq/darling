// Copyright (C) 2026 Lubos Dolezel
//
// The debug log of Quesa's Mac OS platform layer (E3MacLog.h, E3Debug.h). The log of the Mac OS X build
// is a file in ~/Library/Logs written through Foundation, which the ppc slice has no build of: here the
// log is the standard error stream.

#include <stdio.h>

#include "E3Prefix.h"
#include "E3MacLog.h"

static FILE *sLogStream = nullptr;

void E3CloseLog(void)
{
	sLogStream = nullptr;
}

FILE *E3GetLogStream(bool inCreate)
{
	if (sLogStream == nullptr && inCreate)
		sLogStream = stderr;
	return sLogStream;
}

void E3LogToConsole(const char *inMsg)
{
	fputs(inMsg, stderr);
}
