/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The documents a classic application that takes no high-level events was started with, as the Finder information that its application
   parameters hold (Inside Macintosh: Files, "Introduction to File Management", GetAppParms and the Finder information; Inside
   Macintosh volume II, "The Segment Loader"): the message (appOpen 0 or appPrint 1), the number of files, and for each a working
   directory reference number, the file type, the version number and the name, the name taking an even number of bytes. */
#ifndef CLASSIC_APPFILES_H
#define CLASSIC_APPFILES_H

#include <stdint.h>

struct cfm_host;

enum {
	CLASSIC_APPFILES_MAX = 32,                       /* documents taken; GUESS: more are left out */
	CLASSIC_APPFILES_BYTES = 4 + CLASSIC_APPFILES_MAX * (8 + 64),
};

/* The paths of the documents, which have to stay valid; print: they are to be printed */
void classic_appfiles_request(char *const *paths, int count, int print);
/* The Finder information and its length (4 bytes, no files, without a request), made when it is first asked for, which has to be
   once the classic layer can open working directories */
uint8_t *classic_appfiles(const struct cfm_host *host, uint32_t *length);

#endif
