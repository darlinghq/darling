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
#import <GraphicsServices/GraphicsServices.h>

// Stub: there is no hardware keyboard attachment state to record here; the call has no effect. Behaviour and
// parameter types are not established.
void GSEventSetHardwareKeyboardAttachedWithCountryCodeAndType(int attached, int countryCode, int keyboardType)
{
    (void)attached;
    (void)countryCode;
    (void)keyboardType;
}

// NO on a Mac with macOS 26.7.3 as well: this is the state iOS keeps.
BOOL GSEventIsHardwareKeyboardAttached(void)
{
    return NO;
}

// Tells a running iOS application that its settings were changed. Nothing here listens for that.
void GSSendAppPreferencesChanged(CFStringRef bundleIdentifier, CFStringRef key)
{
}
