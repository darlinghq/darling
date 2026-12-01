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

#include "diag.h"
#import <Foundation/Foundation.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define MAX_KEYS 16
#define KEY_SIZE 192

static struct
{
	char key[KEY_SIZE];
	bool used;
	double lastReport;
	uint64_t heldBack;
} g_limiters[MAX_KEYS];
static pthread_mutex_t g_limitersLock = PTHREAD_MUTEX_INITIALIZER;

void _IOSurfaceLogLimited(const char* key, const char* message)
{
	struct timespec spec;
	clock_gettime(CLOCK_MONOTONIC, &spec);
	double now = spec.tv_sec + spec.tv_nsec / 1e9;

	pthread_mutex_lock(&g_limitersLock);
	int slot = -1;
	for (int i = 0; i < MAX_KEYS; i++)
	{
		if (g_limiters[i].used && strncmp(g_limiters[i].key, key, KEY_SIZE - 1) == 0)
		{
			slot = i;
			break;
		}
	}
	bool first = false;
	if (slot < 0)
	{
		// The last slot takes every key that does not fit.
		for (int i = 0; i < MAX_KEYS - 1 && slot < 0; i++)
			if (!g_limiters[i].used)
				slot = i;
		if (slot < 0)
			slot = MAX_KEYS - 1;
		if (!g_limiters[slot].used)
		{
			g_limiters[slot].used = true;
			strlcpy(g_limiters[slot].key, key, KEY_SIZE);
			first = true;
		}
	}

	bool report = first || now - g_limiters[slot].lastReport >= _IOSURFACE_DIAG_INTERVAL;
	uint64_t heldBack = g_limiters[slot].heldBack;
	if (report)
	{
		g_limiters[slot].lastReport = now;
		g_limiters[slot].heldBack = 0;
	}
	else
		g_limiters[slot].heldBack++;
	pthread_mutex_unlock(&g_limitersLock);

	if (!report)
		return;
	// NSLog, like other frameworks' reports of failures a program can only see in its output (CAMetalLayer).
	if (heldBack > 0)
		NSLog(@"%s (%llu similar reports held back since the last one)", message, (unsigned long long) heldBack);
	else
		NSLog(@"%s", message);
}
