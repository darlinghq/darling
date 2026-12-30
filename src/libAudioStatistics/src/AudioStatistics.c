/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/*
 * Fail-loud placeholder for /usr/lib/libAudioStatistics.dylib with the symbol
 * that stock Xcode 26 imports when running without Apple's dyld shared cache.
 *
 * Source: symbol name and install path from demand analysis (rung 5) of stock Xcode 26.
 * No permitted source documents its parameter list or return type, so calling it prints
 * its name to stderr and aborts rather than returning an unverified value.
 */

#include <stdio.h>
#include <stdlib.h>

__attribute__((visibility("default"), noreturn)) void CAReportingClientSendSingleMessage(void);
void CAReportingClientSendSingleMessage(void)
{
	fprintf(stderr, "libAudioStatistics: CAReportingClientSendSingleMessage is not implemented\n");
	fflush(stderr);
	abort();
}
