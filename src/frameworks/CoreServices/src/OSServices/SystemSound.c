/* Copyright (C) 2026 Lubos Dolezel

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

#include <OSServices/SystemSound.h>

#if !__LP64__
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MixedModeCallable.h>

SystemSoundCompletionUPP NewSystemSoundCompletionUPP(SystemSoundCompletionProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeSystemSoundCompletionUPP(SystemSoundCompletionUPP userUPP)
{
}

OSStatus InvokeSystemSoundCompletionUPP(SystemSoundActionID actionID, void* userData, SystemSoundCompletionUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(actionID, userData);
}

// Audio Services does not register or play system sounds in Darling.
void AlertSoundPlay(void) {}
void AlertSoundPlayCustomSound(SystemSoundActionID inAction) {}
void SystemSoundPlay(SystemSoundActionID inAction) {}

OSStatus SystemSoundGetActionID(const FSRef* userFile, SystemSoundActionID* outAction)
{
	return userFile && outAction ? kSystemSoundUnspecifiedError : paramErr;
}

OSStatus SystemSoundRemoveActionID(SystemSoundActionID inAction)
{
	return kSystemSoundUnspecifiedError;
}

OSStatus SystemSoundSetCompletionRoutine(SystemSoundActionID inAction, CFRunLoopRef inRunLoop,
	CFStringRef inRunLoopMode, SystemSoundCompletionUPP inCompletionRoutine, void* inUserData)
{
	return inCompletionRoutine ? kSystemSoundUnspecifiedError : paramErr;
}

void SystemSoundRemoveCompletionRoutine(SystemSoundActionID inAction) {}

#endif
