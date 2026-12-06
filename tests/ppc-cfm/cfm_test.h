/* SPDX-License-Identifier: GPL-3.0-only */
/* What the host tests of LaunchCFMApp's core share. Plain C11. */
#ifndef CFM_TEST_H
#define CFM_TEST_H

#include <pef/pef.h>

#include <stdio.h>
#include <string.h>

static int checks, failures;

#define CHECK(name, cond) do { checks++; if (!(cond)) { printf("FAIL: %s\n", name); failures++; } } while (0)

#endif
