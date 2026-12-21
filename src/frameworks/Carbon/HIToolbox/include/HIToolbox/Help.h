/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Lubos Dolezel */
/* The Help Manager's balloon help (Inside Macintosh: More Macintosh Toolbox, "Help Manager"): Darling has no balloon help, so a program can switch
   it on and off and ask, but no balloon is ever shown. 32-bit only, as the Carbon of the 10.x releases that still had these calls. */
#ifndef HITOOLBOX_HELP_H
#define HITOOLBOX_HELP_H

#include <CoreServices/CoreServices.h>

#ifdef __cplusplus
extern "C" {
#endif

#if !__LP64__
/* whether the user has switched balloon help on, and the program's request to do so */
Boolean HMGetBalloons(void);
OSErr HMSetBalloons(Boolean flag);
/* whether a balloon is on the screen: never */
Boolean HMIsBalloon(void);
/* takes the balloon off the screen: there is none */
OSErr HMRemoveBalloon(void);
#endif

#ifdef __cplusplus
}
#endif

#endif
