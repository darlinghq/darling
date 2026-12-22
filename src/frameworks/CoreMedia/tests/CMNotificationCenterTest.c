/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#include <CoreMedia/CoreMedia.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { printf("FAIL: cmnotificationcenter line %d: %s\n", __LINE__, #c); return 1; } } while (0)

static int countA, countB, countAny, lastWasCenter;
static const void *lastObject;

static void onA(CMNotificationCenterRef center, const void *listener, CFStringRef name, const void *object, CFTypeRef payload)
{
	countA++;
	lastObject = object;
	lastWasCenter = center == CMNotificationCenterGetDefaultLocalCenter() && listener == &countA;
}
static void onB(CMNotificationCenterRef center, const void *listener, CFStringRef name, const void *object, CFTypeRef payload)
{
	countB++;
}
// Removes itself and adds another listener from inside a callback.
static void onAny(CMNotificationCenterRef center, const void *listener, CFStringRef name, const void *object, CFTypeRef payload)
{
	countAny++;
	CMNotificationCenterRemoveListener(center, listener, onAny, NULL, NULL);
	CMNotificationCenterAddListener(center, &countB, onB, CFSTR("Other"), NULL);
}

int main(void)
{
	CMNotificationCenterRef c = CMNotificationCenterGetDefaultLocalCenter();
	CHECK(c != NULL);
	CHECK(c == CMNotificationCenterGetDefaultLocalCenter());
	CHECK(CFGetTypeID(c) == CMNotificationCenterGetTypeID());

	int obj;
	CHECK(CMNotificationCenterAddListener(c, &countA, onA, CFSTR("Ping"), &obj) == 0);
	CHECK(CMNotificationCenterAddListener(c, &countB, onB, CFSTR("Ping"), NULL) == 0);
	CHECK(CMNotificationCenterPostNotification(c, CFSTR("Ping"), &obj, NULL) == 0);
	CHECK(countA == 1 && countB == 1 && lastObject == &obj && lastWasCenter);
	CHECK(CMNotificationCenterPostNotification(c, CFSTR("Ping"), &countA, NULL) == 0);
	CHECK(countA == 1 && countB == 2);
	CHECK(CMNotificationCenterPostNotification(c, CFSTR("Pong"), &obj, NULL) == 0);
	CHECK(countA == 1 && countB == 2);

	CHECK(CMNotificationCenterRemoveListener(c, &countA, onA, CFSTR("Ping"), &obj) == 0);
	CHECK(CMNotificationCenterPostNotification(c, CFSTR("Ping"), &obj, NULL) == 0);
	CHECK(countA == 1 && countB == 3);

	CHECK(CMNotificationCenterAddListener(c, &countAny, onAny, NULL, NULL) == 0);
	CHECK(CMNotificationCenterPostNotification(c, CFSTR("Whatever"), NULL, NULL) == 0);
	CHECK(countAny == 1);
	CHECK(CMNotificationCenterPostNotification(c, CFSTR("Other"), NULL, NULL) == 0);
	CHECK(countAny == 1 && countB == 4);

	CMNotificationCenterRef own = NULL;
	CHECK(CMNotificationCenterCreate(kCFAllocatorDefault, &own) == 0 && own != NULL && own != c);
	CFRelease(own);
	CHECK(CMNotificationCenterPostNotification(NULL, CFSTR("Ping"), NULL, NULL) != 0);
	CHECK(CMNotificationCenterBarrier(c) == 0);

	puts("PASS: cmnotificationcenter");
	return 0;
}
